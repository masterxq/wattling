// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "hardware.h"

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

namespace wattling {

// One look at the power supplies in sysfs. Values are NaN where the hardware reports nothing.
struct Reading {
    enum State { Battery, Connecting, Slow, Normal, Quick, PowerDelivery, Direct, Warm, Full, Limit, TooCold, TooHot, Paused };
    // How the port is used
    enum Mode { UnknownMode, OnBattery, FeedsDevice, Computer, ComputerData, Adapter, TypeC, QuickCharge, PdFixed, PdPps, Dash };
    State state = Battery;
    Mode mode = OnBattery;
    bool plugged = false; // a charger is on the port, also while it resets the contract
    double chargerVolt, chargerAmp, chargerMaxWatt;
    double batteryVolt, batteryAmp; // current into the battery is positive
    double celsius;
    double boardCelsius;
    double fullAh, nowAh;
    int percent = -1;
    int limit = 100;
    Reading();
};

// root: "" for the running system, a directory with the same tree in tests
Reading readSupplies(const QString &root, const Hardware &hardware = Hardware());

// Seconds until the battery is at `limit` percent, -1 if unknown. The current falls once the battery reaches its
// voltage limit; `termAmp` is the current at which charging ends.
int secondsToFull(double nowAh, double fullAh, double amp, int limit, double termAmp = 0.25);

class Charge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int state READ state NOTIFY changed)
    Q_PROPERTY(int mode READ mode NOTIFY changed)
    Q_PROPERTY(bool plugged READ plugged NOTIFY changed)
    Q_PROPERTY(double watt READ watt NOTIFY changed)
    Q_PROPERTY(double chargerVolt READ chargerVolt NOTIFY changed)
    Q_PROPERTY(double chargerAmp READ chargerAmp NOTIFY changed)
    Q_PROPERTY(double chargerMaxWatt READ chargerMaxWatt NOTIFY changed)
    Q_PROPERTY(double batteryVolt READ batteryVolt NOTIFY changed)
    Q_PROPERTY(double batteryAmp READ batteryAmp NOTIFY changed)
    Q_PROPERTY(double celsius READ celsius NOTIFY changed)
    Q_PROPERTY(double boardCelsius READ boardCelsius NOTIFY changed)
    Q_PROPERTY(bool hasBoard READ hasBoard CONSTANT)
    Q_PROPERTY(double gaugeWatt READ gaugeWatt CONSTANT)
    Q_PROPERTY(int percent READ percent NOTIFY changed)
    Q_PROPERTY(int limit READ limit NOTIFY changed)
    Q_PROPERTY(int seconds READ seconds NOTIFY changed)
public:
    enum State {
        Battery = Reading::Battery,
        Connecting = Reading::Connecting,
        Slow = Reading::Slow,
        Normal = Reading::Normal,
        Quick = Reading::Quick,
        PowerDelivery = Reading::PowerDelivery,
        Direct = Reading::Direct,
        Warm = Reading::Warm,
        Full = Reading::Full,
        Limit = Reading::Limit,
        TooCold = Reading::TooCold,
        TooHot = Reading::TooHot,
        Paused = Reading::Paused,
    };
    Q_ENUM(State)
    enum Mode {
        UnknownMode = Reading::UnknownMode,
        OnBattery = Reading::OnBattery,
        FeedsDevice = Reading::FeedsDevice,
        Computer = Reading::Computer,
        ComputerData = Reading::ComputerData,
        Adapter = Reading::Adapter,
        TypeC = Reading::TypeC,
        QuickCharge = Reading::QuickCharge,
        PdFixed = Reading::PdFixed,
        PdPps = Reading::PdPps,
        Dash = Reading::Dash,
    };
    Q_ENUM(Mode)

    explicit Charge(QObject *parent = nullptr);
    void setRunning(bool running);

    int state() const { return m_r.state; }
    int mode() const { return m_r.mode; }
    bool plugged() const { return m_r.plugged; }
    double watt() const;
    double chargerVolt() const { return m_r.chargerVolt; }
    double chargerAmp() const { return m_r.chargerAmp; }
    double chargerMaxWatt() const { return m_r.chargerMaxWatt; }
    double batteryVolt() const { return m_r.batteryVolt; }
    double batteryAmp() const { return m_r.batteryAmp; }
    double celsius() const { return m_r.celsius; }
    double boardCelsius() const { return m_r.boardCelsius; }
    bool hasBoard() const { return !m_hw.boardSensors.isEmpty(); }
    double gaugeWatt() const { return m_hw.gaugeWatt; }
    int percent() const { return m_r.percent; }
    int limit() const { return m_r.limit; }
    int seconds() const; // to full, or on battery to empty; -1 unknown

    void update();

Q_SIGNALS:
    void changed();
    void pluggedChanged(bool plugged);

private:
    void settle(const Reading &old);

    QString m_root;
    Hardware m_hw;
    Reading m_r;
    QTimer m_timer;
    QElapsedTimer m_pluggedFor; // since the charger came
    QElapsedTimer m_gone; // since it disappeared while still negotiating
    QElapsedTimer m_steady; // since the current has a meaning for the remaining time
    double m_avgAmp = 0;
};

}
