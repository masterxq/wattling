// SPDX-License-Identifier: GPL-3.0-or-later
#include "charge.h"

#include <QDir>
#include <QFile>
#include <cmath>

namespace wattling {

namespace {

constexpr int SettleMs = 6000; // after plugging in, until the contract stands
constexpr int ResetMs = 2500;  // the longest a charger is away for a reset

const double nan = std::numeric_limits<double>::quiet_NaN();

QString text(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Unbuffered))
        return QString();
    return QString::fromUtf8(f.read(4096)).trimmed();
}

// Number at the start of the file, so "9000mV" is 9000; micro units and the like through `scale`
double number(const QString &path, double scale = 1)
{
    const QString t = text(path);
    qsizetype n = 0;
    while (n < t.size() && (t[n].isDigit() || (n == 0 && t[n] == QLatin1Char('-'))))
        ++n;
    bool ok = false;
    const double v = QStringView(t).left(n).toDouble(&ok);
    return ok ? v * scale : nan;
}

double better(double a, double b)
{
    return std::isnan(a) ? b : std::isnan(b) ? a : std::max(a, b);
}

QStringList entries(const QString &dir, const QString &filter = QString())
{
    return QDir(dir).entryList(filter.isEmpty() ? QStringList() : QStringList(filter),
                               QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
}

// The most a USB Power Delivery charger offers
double offeredWatt(const QString &partner)
{
    const QString caps = partner + QStringLiteral("/usb_power_delivery/source-capabilities");
    double watt = nan;
    for (const QString &e : entries(caps)) {
        const QString d = caps + QLatin1Char('/') + e + QLatin1Char('/');
        const double amp = number(d + QStringLiteral("maximum_current"), 1e-3);
        watt = better(watt, number(d + QStringLiteral("voltage"), 1e-3) * amp);
        watt = better(watt, number(d + QStringLiteral("maximum_voltage"), 1e-3) * amp);
    }
    return watt;
}

// The hottest of the thermal zones with these types
double hottest(const QString &root, const QStringList &types)
{
    double celsius = nan;
    if (types.isEmpty())
        return celsius;
    const QString base = root + QStringLiteral("/sys/class/thermal");
    for (const QString &e : entries(base, QStringLiteral("thermal_zone*"))) {
        const QString d = base + QLatin1Char('/') + e + QLatin1Char('/');
        if (matches(types, text(d + QStringLiteral("type"))))
            celsius = better(celsius, number(d + QStringLiteral("temp"), 1e-3));
    }
    return celsius;
}

// A computer has set up the phone as a USB device
bool usbData(const QString &root)
{
    const QString base = root + QStringLiteral("/sys/class/udc");
    for (const QString &e : entries(base))
        if (text(base + QLatin1Char('/') + e + QStringLiteral("/state")) == QLatin1String("configured"))
            return true;
    return false;
}

bool throttled(const QString &root, const QStringList &types)
{
    const QString base = root + QStringLiteral("/sys/class/thermal");
    for (const QString &e : entries(base, QStringLiteral("cooling_device*"))) {
        const QString d = base + QLatin1Char('/') + e + QLatin1Char('/');
        if (matches(types, text(d + QStringLiteral("type"))) && number(d + QStringLiteral("cur_state")) > 0)
            return true;
    }
    return false;
}

}

Reading::Reading()
    : chargerVolt(nan), chargerAmp(nan), chargerMaxWatt(nan), batteryVolt(nan), batteryAmp(nan), celsius(nan),
      boardCelsius(nan), fullAh(nan), nowAh(nan)
{
}

Reading readSupplies(const QString &root, const Hardware &hw)
{
    Reading r;
    const QString base = root + QStringLiteral("/sys/class/power_supply");
    QString status, bc; // bc: what the data lines tell about the charger
    bool online = false, contract = false, pd = false, pps = false, direct = false, dash = false;
    bool unmeasured = false; // Dash that nobody measures at the input
    double limitWatt = nan; // at the input, as set by the driver

    for (const QString &name : entries(base)) {
        const QString d = base + QLatin1Char('/') + name + QLatin1Char('/');
        const QString type = text(d + QStringLiteral("type"));
        if (type == QLatin1String("Battery")) {
            if (hw.batteryName.isEmpty()
                    ? text(d + QStringLiteral("scope")) == QLatin1String("Device") || !status.isEmpty()
                    : name != hw.batteryName)
                continue; // a mouse, or a second battery
            status = text(d + QStringLiteral("status"));
            r.percent = int(number(d + QStringLiteral("capacity")));
            r.batteryVolt = number(d + QStringLiteral("voltage_now"), 1e-6);
            r.batteryAmp = number(d + QStringLiteral("current_now"), 1e-6);
            r.celsius = number(d + QStringLiteral("temp"), 0.1);
            r.fullAh = number(d + QStringLiteral("charge_full"), 1e-6);
            r.nowAh = number(d + QStringLiteral("charge_now"), 1e-6);
            const double limit = number(d + QStringLiteral("charge_control_end_threshold"));
            if (limit > 0 && limit < 100)
                r.limit = int(limit);
            continue;
        }
        const double on = number(d + QStringLiteral("online"));
        if (!(on > 0) || matches(hw.ignore, name))
            continue;
        online = true;
        const double volt = number(d + QStringLiteral("voltage_now"), 1e-6);
        const double amp = number(d + QStringLiteral("current_now"), 1e-6);
        if (matches(hw.contract, name)) {
            // the port reports what was agreed, not what flows
            contract = true;
            pd = text(d + QStringLiteral("usb_type")).contains(QLatin1String("[PD"));
            pps = pd && on > 1; // 1: a fixed voltage, 2: a programmable one
            const double max = number(d + QStringLiteral("current_max"), 1e-6);
            r.chargerMaxWatt = better(r.chargerMaxWatt, better(volt, number(d + QStringLiteral("voltage_max"), 1e-6)) * max);
            continue;
        }
        const bool isDash = matches(hw.dash, name);
        if (isDash || matches(hw.direct, name)) {
            direct = true;
            dash = dash || isDash;
            unmeasured = unmeasured || (isDash && std::isnan(amp));
        } else {
            const QString usb = text(d + QStringLiteral("usb_type"));
            const qsizetype open = usb.indexOf(QLatin1Char('['));
            if (open >= 0)
                bc = usb.sliced(open + 1, std::max<qsizetype>(0, usb.indexOf(QLatin1Char(']')) - open - 1));
            limitWatt = better(limitWatt, volt * number(d + QStringLiteral("input_current_limit"), 1e-6));
        }
        // chargers in parallel hang on the same input: one voltage, the currents add up
        if (!std::isnan(volt) && !std::isnan(amp)) {
            r.chargerVolt = better(r.chargerVolt, volt);
            r.chargerAmp = (std::isnan(r.chargerAmp) ? 0 : r.chargerAmp) + std::max(0.0, amp);
        }
    }

    // the charger only sees what does not go directly into the battery; the power there is what counts then
    if (unmeasured)
        r.chargerAmp = nan;

    r.boardCelsius = hottest(root, hw.boardSensors);

    bool feeds = false, strong = false; // strong: a USB-C charger that announces 1.5 A or 3 A
    const QString typec = root + QStringLiteral("/sys/class/typec");
    for (const QString &e : entries(typec, QStringLiteral("port*-partner"))) {
        const QString port = typec + QLatin1Char('/') + e.chopped(int(qstrlen("-partner")));
        if (!text(port + QStringLiteral("/power_role")).contains(QLatin1String("[sink]"))) {
            feeds = true;
            continue;
        }
        r.plugged = true;
        const QString power = text(port + QStringLiteral("/power_operation_mode"));
        strong = strong || power == QLatin1String("1.5A") || power == QLatin1String("3.0A");
        r.chargerMaxWatt = better(r.chargerMaxWatt, offeredWatt(typec + QLatin1Char('/') + e));
    }
    r.plugged = r.plugged || online;

    if (!r.plugged) {
        r.state = Reading::Battery;
        r.mode = feeds ? Reading::FeedsDevice : Reading::OnBattery;
        return r;
    }

    const bool dcp = bc == QLatin1String("DCP");
    if (dash)
        r.mode = Reading::Dash;
    else if (direct || pps)
        r.mode = Reading::PdPps;
    else if (pd)
        r.mode = Reading::PdFixed;
    else if (dcp && r.chargerVolt > 6.5) // nobody else leaves 5 V without a contract
        r.mode = Reading::QuickCharge;
    else if (dcp)
        r.mode = Reading::Adapter;
    else if (usbData(root))
        r.mode = Reading::ComputerData;
    else if (strong)
        r.mode = Reading::TypeC;
    else if (bc == QLatin1String("SDP") || bc == QLatin1String("CDP"))
        r.mode = Reading::Computer;
    else
        r.mode = Reading::UnknownMode;
    // what the port knows is for 5 V
    if (r.mode == Reading::QuickCharge)
        r.chargerMaxWatt = limitWatt;
    else if (r.mode == Reading::Dash)
        r.chargerMaxWatt = nan;

    const bool charging = status == QLatin1String("Charging");
    if (status == QLatin1String("Full"))
        r.state = Reading::Full;
    else if (r.limit < 100 && r.percent >= r.limit)
        r.state = Reading::Limit;
    else if (!online)
        r.state = Reading::Connecting;
    else if (!charging && r.celsius <= hw.coldUpTo)
        r.state = Reading::TooCold;
    else if (!charging && r.celsius >= hw.hotFrom)
        r.state = Reading::TooHot;
    else if (!charging)
        r.state = Reading::Paused;
    else if (throttled(root, hw.throttle))
        r.state = Reading::Warm;
    else if (direct)
        r.state = Reading::Direct;
    else if (pd && r.chargerVolt > 6)
        r.state = Reading::PowerDelivery;
    else if (r.mode == Reading::QuickCharge)
        r.state = Reading::Quick;
    else if (contract && r.chargerMaxWatt < 4)
        r.state = Reading::Slow;
    else
        r.state = Reading::Normal;
    return r;
}

int secondsToFull(double nowAh, double fullAh, double amp, int limit, double termAmp)
{
    if (std::isnan(nowAh) || !(fullAh > 0) || !(amp > 0.05))
        return -1;
    const double knee = 0.85 * fullAh, end = fullAh * limit / 100;
    if (nowAh >= end)
        return 0;
    double hours = 0;
    if (nowAh < knee)
        hours += (std::min(knee, end) - nowAh) / amp;
    if (end > knee) {
        // exponential fall from amp to termAmp over the rest up to full
        const double mean = amp > termAmp * 1.05 ? (amp - termAmp) / std::log(amp / termAmp) : amp;
        hours += (end - std::max(knee, nowAh)) / mean;
    }
    return int(hours * 3600);
}

Charge::Charge(QObject *parent)
    : QObject(parent), m_root(qEnvironmentVariable("WATTLING_ROOT")), m_hw(Hardware::load())
{
    m_timer.setInterval(500);
    connect(&m_timer, &QTimer::timeout, this, &Charge::update);
    update();
}

void Charge::setRunning(bool running)
{
    if (running == m_timer.isActive())
        return;
    if (running) {
        update();
        m_timer.start();
    } else {
        m_timer.stop();
    }
}

double Charge::watt() const
{
    if (m_r.state == Reading::Battery) // what the phone uses
        return std::isnan(m_r.batteryVolt * m_r.batteryAmp) ? 0 : std::max(0.0, -m_r.batteryVolt * m_r.batteryAmp);
    const double in = m_r.chargerVolt * m_r.chargerAmp;
    if (!std::isnan(in))
        return in;
    const double bat = m_r.batteryVolt * m_r.batteryAmp; // no measurement at the input
    return std::isnan(bat) ? 0 : std::max(0.0, bat);
}

int Charge::seconds() const
{
    if (!m_steady.isValid() || m_steady.elapsed() < 2500)
        return -1;
    if (m_r.state == Reading::Battery)
        return m_avgAmp < -0.02 && m_r.nowAh > 0 ? int(m_r.nowAh / -m_avgAmp * 3600) : -1;
    if (m_r.state == Reading::Full || m_r.state == Reading::Limit)
        return -1;
    return secondsToFull(m_r.nowAh, m_r.fullAh, m_avgAmp, m_r.limit);
}

// Some USB Power Delivery chargers reset while the contract is negotiated: the partner and the voltage are gone for a
// good second. That is neither unplugging nor a pause.
void Charge::settle(const Reading &old)
{
    if (m_r.plugged) {
        m_gone.invalidate();
        if (!old.plugged)
            m_pluggedFor.start();
        if (m_r.state == Reading::Paused && m_pluggedFor.elapsed() < SettleMs)
            m_r.state = Reading::Connecting;
        return;
    }
    if (!old.plugged || m_r.mode == Reading::FeedsDevice)
        return;
    if (!m_gone.isValid()) {
        if (m_pluggedFor.elapsed() >= SettleMs)
            return;
        m_gone.start();
    } else if (m_gone.elapsed() >= ResetMs) {
        m_gone.invalidate();
        return;
    }
    m_r.plugged = true;
    m_r.state = Reading::Connecting;
    m_r.mode = old.mode;
}

void Charge::update()
{
    const Reading old = m_r;
    m_r = readSupplies(m_root, m_hw);
    settle(old);
    if (!std::isnan(m_r.batteryAmp)) {
        // the current ramps up after plugging in: start over when it changes a lot
        if (!m_steady.isValid() || m_r.state != old.state
            || std::abs(m_r.batteryAmp - m_avgAmp) > 0.3 + 0.3 * std::abs(m_avgAmp)) {
            m_avgAmp = m_r.batteryAmp;
            m_steady.start();
        } else {
            m_avgAmp += (m_r.batteryAmp - m_avgAmp) * 0.15;
        }
    }
    if (m_r.plugged != old.plugged)
        Q_EMIT pluggedChanged(m_r.plugged);
    Q_EMIT changed();
}

}
