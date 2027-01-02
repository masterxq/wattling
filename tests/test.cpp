// SPDX-License-Identifier: GPL-3.0-or-later
#include "charge.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>
#include <cmath>

using namespace wattling;

class Tests : public QObject
{
    Q_OBJECT
    QTemporaryDir *m_dir = nullptr;

    void put(const char *path, const char *value)
    {
        const QString p = m_dir->path() + QStringLiteral("/sys/class/") + QLatin1String(path);
        QDir().mkpath(QFileInfo(p).path());
        QFile f(p);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(value);
        f.write("\n");
    }
    void battery(const char *status, const char *percent, const char *amp, const char *temp)
    {
        put("power_supply/battery/type", "Battery");
        put("power_supply/battery/status", status);
        put("power_supply/battery/capacity", percent);
        put("power_supply/battery/current_now", amp);
        put("power_supply/battery/voltage_now", "4000000");
        put("power_supply/battery/temp", temp);
        put("power_supply/battery/charge_control_end_threshold", "100");
    }
    void charger(const char *online, const char *volt, const char *amp, const char *usb)
    {
        put("power_supply/mt6360-chg.5.auto/type", "USB");
        put("power_supply/mt6360-chg.5.auto/online", online);
        put("power_supply/mt6360-chg.5.auto/voltage_now", volt);
        put("power_supply/mt6360-chg.5.auto/current_now", amp);
        put("power_supply/tcpm-source-psy-x/type", "USB");
        put("power_supply/tcpm-source-psy-x/online", online);
        put("power_supply/tcpm-source-psy-x/voltage_now", volt);
        put("power_supply/tcpm-source-psy-x/current_now", "2220000");
        put("power_supply/tcpm-source-psy-x/current_max", "2220000");
        put("power_supply/tcpm-source-psy-x/usb_type", usb);
    }
    void partner(const char *role)
    {
        put("typec/port0/power_role", role);
        put("typec/port0-partner/type", "unknown");
    }
    Reading read(const Hardware &hw = Hardware()) { return readSupplies(m_dir->path(), hw); }

private Q_SLOTS:
    void init() { m_dir = new QTemporaryDir; }
    void cleanup() { delete m_dir; }

    void onBattery()
    {
        battery("Discharging", "50", "-400000", "250");
        charger("0", "0", "0", "[C] PD PD_PPS");
        const Reading r = read();
        QCOMPARE(r.state, Reading::Battery);
        QVERIFY(!r.plugged);
        QCOMPARE(r.batteryAmp, -0.4);
    }
    void powerDelivery()
    {
        battery("Charging", "50", "3000000", "300");
        charger("1", "8900000", "2180000", "C [PD] PD_PPS");
        partner("source [sink]");
        put("typec/port0-partner/usb_power_delivery/source-capabilities/1:fixed_supply/voltage", "5000mV");
        put("typec/port0-partner/usb_power_delivery/source-capabilities/1:fixed_supply/maximum_current", "3000mA");
        put("typec/port0-partner/usb_power_delivery/source-capabilities/4:programmable_supply/maximum_voltage", "11000mV");
        put("typec/port0-partner/usb_power_delivery/source-capabilities/4:programmable_supply/maximum_current", "2000mA");
        const Reading r = read();
        QCOMPARE(r.state, Reading::PowerDelivery);
        QCOMPARE(r.mode, Reading::PdFixed);
        QCOMPARE(r.chargerAmp, 2.18); // the contract of the port is not a measurement
        QCOMPARE(qRound(r.chargerMaxWatt), 22);
    }
    void pumpsAddUp()
    {
        battery("Charging", "40", "5800000", "300");
        charger("1", "8800000", "50000", "C PD [PD_PPS]");
        for (const char *n : {"primary", "secondary"}) {
            put(qPrintable(QStringLiteral("power_supply/sc8551-%1/type").arg(QLatin1String(n))), "Mains");
            put(qPrintable(QStringLiteral("power_supply/sc8551-%1/online").arg(QLatin1String(n))), "1");
            put(qPrintable(QStringLiteral("power_supply/sc8551-%1/voltage_now").arg(QLatin1String(n))), "8850000");
            put(qPrintable(QStringLiteral("power_supply/sc8551-%1/current_now").arg(QLatin1String(n))), "1500000");
        }
        const Reading r = read();
        QCOMPARE(r.state, Reading::Direct);
        QCOMPARE(r.mode, Reading::PdPps);
        QCOMPARE(r.chargerAmp, 3.05);
        QCOMPARE(r.chargerVolt, 8.85);
    }
    void dash()
    {
        Hardware hw;
        hw.dash = QStringList{QStringLiteral("oneplus-dash")};
        battery("Charging", "50", "3500000", "300");
        charger("1", "4200000", "0", "[C] PD PD_PPS");
        put("power_supply/mt6360-chg.5.auto/usb_type", "Unknown SDP [DCP] CDP");
        put("power_supply/oneplus-dash/type", "USB");
        put("power_supply/oneplus-dash/online", "0");
        partner("source [sink]");
        Reading r = read(hw);
        QCOMPARE(r.mode, Reading::Adapter);
        QCOMPARE(r.chargerAmp, 0.0);
        put("power_supply/oneplus-dash/online", "1");
        r = read(hw);
        QCOMPARE(r.state, Reading::Direct);
        QCOMPARE(r.mode, Reading::Dash);
        QCOMPARE(r.chargerVolt, 4.2);
        QVERIFY(std::isnan(r.chargerAmp)); // the power is that of the battery
        QVERIFY(std::isnan(r.chargerMaxWatt));
    }
    void resetKeepsPlugged()
    {
        battery("Discharging", "50", "-400000", "250");
        charger("0", "0", "0", "[C] PD PD_PPS");
        partner("source [sink]");
        QCOMPARE(read().state, Reading::Connecting);
        partner("[source] sink"); // a USB stick
        QVERIFY(!read().plugged);
    }
    void chargerResets()
    {
        qputenv("WATTLING_ROOT", m_dir->path().toUtf8());
        const auto partnerGone = [this] {
            QDir(m_dir->path() + QStringLiteral("/sys/class/typec/port0-partner")).removeRecursively();
            charger("0", "0", "0", "[C] PD PD_PPS");
        };
        battery("Not charging", "50", "-100000", "250");
        charger("1", "5000000", "100000", "[C] PD PD_PPS");
        partner("source [sink]");
        Charge c;
        int unplugged = 0;
        connect(&c, &Charge::pluggedChanged, this, [&](bool p) { unplugged += !p; });
        QCOMPARE(c.state(), int(Reading::Connecting)); // not "Not charging" yet
        partnerGone();
        c.update();
        QTest::qWait(1500);
        c.update();
        QVERIFY(c.plugged());
        QCOMPARE(c.state(), int(Reading::Connecting));
        battery("Charging", "50", "3000000", "250");
        charger("1", "8900000", "2180000", "C [PD] PD_PPS");
        partner("source [sink]");
        c.update();
        QCOMPARE(c.state(), int(Reading::PowerDelivery));
        QCOMPARE(unplugged, 0);
        // gone for good
        partnerGone();
        c.update();
        QVERIFY(c.plugged());
        QTest::qWait(2600);
        c.update();
        QVERIFY(!c.plugged());
        QCOMPARE(unplugged, 1);
        // once the charger has settled, unplugging shows at once and a pause is a pause
        battery("Not charging", "50", "-100000", "250");
        charger("1", "5000000", "100000", "[C] PD PD_PPS");
        c.update();
        QTest::qWait(6100);
        c.update();
        QCOMPARE(c.state(), int(Reading::Paused));
        partnerGone();
        c.update();
        QVERIFY(!c.plugged());
        qunsetenv("WATTLING_ROOT");
    }
    void reasons()
    {
        charger("1", "5000000", "100000", "[C] PD PD_PPS");
        battery("Not charging", "50", "-100000", "-20");
        QCOMPARE(read().state, Reading::TooCold);
        battery("Not charging", "50", "-100000", "530");
        QCOMPARE(read().state, Reading::TooHot);
        battery("Full", "100", "0", "300");
        QCOMPARE(read().state, Reading::Full);
        battery("Not charging", "80", "0", "300");
        put("power_supply/battery/charge_control_end_threshold", "80");
        QCOMPARE(read().state, Reading::Limit);
        battery("Charging", "50", "900000", "300");
        put("thermal/cooling_device3/type", "mt6360-chg");
        put("thermal/cooling_device3/cur_state", "2");
        QCOMPARE(read().state, Reading::Warm);
    }
    void modes()
    {
        battery("Charging", "50", "900000", "300");
        const auto bc = [this](const char *v) { put("power_supply/mt6360-chg.5.auto/usb_type", v); };
        partner("source [sink]");
        put("typec/port0/power_operation_mode", "default");
        charger("1", "5000000", "1000000", "[C] PD PD_PPS");
        QCOMPARE(read().mode, Reading::UnknownMode);
        bc("Unknown SDP [DCP] CDP");
        QCOMPARE(read().mode, Reading::Adapter);
        bc("Unknown [SDP] DCP CDP");
        QCOMPARE(read().mode, Reading::Computer);
        put("typec/port0/power_operation_mode", "3.0A");
        QCOMPARE(read().mode, Reading::TypeC);
        put("udc/11201000.usb/state", "configured");
        QCOMPARE(read().mode, Reading::ComputerData);
        bc("Unknown SDP [DCP] CDP");
        put("power_supply/mt6360-chg.5.auto/input_current_limit", "1500000");
        charger("1", "9000000", "1300000", "[C] PD PD_PPS");
        QCOMPARE(read().mode, Reading::QuickCharge);
        QCOMPARE(read().state, Reading::Quick);
        QCOMPARE(read().chargerMaxWatt, 13.5); // not the 5 V of the port
        charger("2", "9000000", "1300000", "C PD [PD_PPS]");
        QCOMPARE(read().mode, Reading::PdPps);
        charger("0", "0", "0", "[C] PD PD_PPS");
        partner("[source] sink");
        QCOMPARE(read().mode, Reading::FeedsDevice);
    }
    void board()
    {
        battery("Discharging", "50", "-400000", "250");
        put("thermal/thermal_zone0/type", "ntc-a");
        put("thermal/thermal_zone0/temp", "41000");
        put("thermal/thermal_zone1/type", "ntc-b");
        put("thermal/thermal_zone1/temp", "42400");
        put("thermal/thermal_zone2/type", "cpu");
        put("thermal/thermal_zone2/temp", "70000");
        QVERIFY(std::isnan(read().boardCelsius));
        Hardware hw;
        hw.boardSensors = {QStringLiteral("ntc-*")};
        QCOMPARE(read(hw).boardCelsius, 42.4);
    }
    void hardware()
    {
        const auto file = [this](const char *name, const char *content) {
            const QString p = m_dir->filePath(QLatin1String(name));
            QFile f(p);
            if (f.open(QIODevice::WriteOnly))
                f.write(content);
            return p;
        };
        const QString phone = file("phone.ini", "[Board]\nSensors=ntc-a, ntc-b\n[Gauge]\nMaxWatt=68\n");
        const QString user = file("user.ini", "[Board]\nSensors=ntc-c\n[Battery]\nHotFrom=nonsense\n[Charger]\nDirect=\n");
        Hardware h = Hardware::fromFiles({phone});
        QCOMPARE(h.boardSensors, QStringList({QStringLiteral("ntc-a"), QStringLiteral("ntc-b")}));
        h = Hardware::fromFiles({phone, user});
        QCOMPARE(h.boardSensors, QStringList(QStringLiteral("ntc-c")));
        QCOMPARE(h.gaugeWatt, 68.0); // the user replaces single keys
        QCOMPARE(h.hotFrom, 50.0);
        QVERIFY(h.direct.isEmpty());
        // the example shows the defaults
        const Hardware e = Hardware::fromFiles({QStringLiteral(SOURCE_DIR "/data/device.ini")}), d;
        QCOMPARE(e.direct, d.direct);
        QCOMPARE(e.contract, d.contract);
        QCOMPARE(e.throttle, d.throttle);
        QCOMPARE(e.ignore, d.ignore);
        QCOMPARE(e.coldUpTo, d.coldUpTo);
        QCOMPARE(e.hotFrom, d.hotFrom);
        QCOMPARE(e.gaugeWatt, d.gaugeWatt);
    }
    void timeToFull()
    {
        QCOMPARE(secondsToFull(2, 4, 0, 100), -1);
        QCOMPARE(secondsToFull(std::nan(""), 4, 1, 100), -1);
        QCOMPARE(secondsToFull(2, 4, 1, 75), 3600); // below the knee: plain division
        QVERIFY(secondsToFull(3.4, 4, 3, 100) > 720); // the current falls
        QCOMPARE(secondsToFull(4, 4, 1, 100), 0);
    }
};

QTEST_GUILESS_MAIN(Tests)
#include "test.moc"
