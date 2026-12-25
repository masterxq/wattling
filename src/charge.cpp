// SPDX-License-Identifier: GPL-3.0-or-later
#include "charge.h"

#include <QDir>
#include <QFile>
#include <cmath>

namespace wattling {

namespace {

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

bool throttled(const QString &root)
{
    const QString base = root + QStringLiteral("/sys/class/thermal");
    for (const QString &e : entries(base, QStringLiteral("cooling_device*"))) {
        const QString d = base + QLatin1Char('/') + e + QLatin1Char('/');
        const QString type = text(d + QStringLiteral("type"));
        if ((type.endsWith(QLatin1String("-chg")) || type.startsWith(QLatin1String("sc8551")))
            && number(d + QStringLiteral("cur_state")) > 0)
            return true;
    }
    return false;
}

}

Reading::Reading()
    : chargerVolt(nan), chargerAmp(nan), chargerMaxWatt(nan), batteryVolt(nan), batteryAmp(nan), celsius(nan),
      fullAh(nan), nowAh(nan)
{
}

Reading readSupplies(const QString &root)
{
    Reading r;
    const QString base = root + QStringLiteral("/sys/class/power_supply");
    QString status;
    bool online = false, contract = false, pd = false, direct = false;

    for (const QString &name : entries(base)) {
        const QString d = base + QLatin1Char('/') + name + QLatin1Char('/');
        const QString type = text(d + QStringLiteral("type"));
        if (type == QLatin1String("Battery")) {
            if (text(d + QStringLiteral("scope")) == QLatin1String("Device") || !status.isEmpty())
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
        if (!(number(d + QStringLiteral("online")) > 0))
            continue;
        online = true;
        const double volt = number(d + QStringLiteral("voltage_now"), 1e-6);
        const double amp = number(d + QStringLiteral("current_now"), 1e-6);
        if (name.startsWith(QLatin1String("tcpm-source-psy")) || name.startsWith(QLatin1String("ucsi-source-psy"))) {
            // the port reports what was agreed, not what flows
            contract = true;
            const QString usb = text(d + QStringLiteral("usb_type"));
            pd = usb.contains(QLatin1String("[PD"));
            const double max = number(d + QStringLiteral("current_max"), 1e-6);
            r.chargerMaxWatt = better(r.chargerMaxWatt, better(volt, number(d + QStringLiteral("voltage_max"), 1e-6)) * max);
            continue;
        }
        if (type == QLatin1String("Mains") && name.startsWith(QLatin1String("sc8551")))
            direct = true;
        // chargers in parallel hang on the same input: one voltage, the currents add up
        if (!std::isnan(volt) && !std::isnan(amp)) {
            r.chargerVolt = better(r.chargerVolt, volt);
            r.chargerAmp = (std::isnan(r.chargerAmp) ? 0 : r.chargerAmp) + std::max(0.0, amp);
        }
    }

    const QString typec = root + QStringLiteral("/sys/class/typec");
    for (const QString &e : entries(typec, QStringLiteral("port*-partner"))) {
        const QString port = typec + QLatin1Char('/') + e.chopped(int(qstrlen("-partner")));
        if (!text(port + QStringLiteral("/power_role")).contains(QLatin1String("[sink]")))
            continue; // the phone feeds a device
        r.plugged = true;
        r.chargerMaxWatt = better(r.chargerMaxWatt, offeredWatt(typec + QLatin1Char('/') + e));
    }
    r.plugged = r.plugged || online;

    if (!r.plugged) {
        r.state = Reading::Battery;
        return r;
    }
    const bool charging = status == QLatin1String("Charging");
    if (status == QLatin1String("Full"))
        r.state = Reading::Full;
    else if (r.limit < 100 && r.percent >= r.limit)
        r.state = Reading::Limit;
    else if (!online)
        r.state = Reading::Connecting;
    else if (!charging && r.celsius <= 1)
        r.state = Reading::TooCold;
    else if (!charging && r.celsius >= 50)
        r.state = Reading::TooHot;
    else if (!charging)
        r.state = Reading::Paused;
    else if (throttled(root))
        r.state = Reading::Warm;
    else if (direct)
        r.state = Reading::Direct;
    else if (pd && r.chargerVolt > 6)
        r.state = Reading::PowerDelivery;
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
    : QObject(parent), m_root(qEnvironmentVariable("WATTLING_ROOT"))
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

void Charge::update()
{
    const Reading old = m_r;
    m_r = readSupplies(m_root);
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
