// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

namespace wattling {

// One look at the power supplies in sysfs. Values are NaN where the hardware reports nothing.
struct Reading {
    enum State { Battery, Connecting, Slow, Normal, PowerDelivery, Direct, Warm, Full, Limit, TooCold, TooHot, Paused };
    State state = Battery;
    bool plugged = false; // a charger is on the port, also while it resets the contract
    double chargerVolt, chargerAmp, chargerMaxWatt;
    double batteryVolt, batteryAmp; // current into the battery is positive
    double celsius;
    double fullAh, nowAh;
    int percent = -1;
    int limit = 100;
    Reading();
};

// root: "" for the running system, a directory with the same tree in tests
Reading readSupplies(const QString &root);

// Seconds until the battery is at `limit` percent, -1 if unknown. The current falls once the battery reaches its
// voltage limit; `termAmp` is the current at which charging ends.
int secondsToFull(double nowAh, double fullAh, double amp, int limit, double termAmp = 0.25);

class Charge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int state READ state NOTIFY changed)
    Q_PROPERTY(bool plugged READ plugged NOTIFY changed)
    Q_PROPERTY(double watt READ watt NOTIFY changed)
    Q_PROPERTY(double chargerVolt READ chargerVolt NOTIFY changed)
    Q_PROPERTY(double chargerAmp READ chargerAmp NOTIFY changed)
    Q_PROPERTY(double chargerMaxWatt READ chargerMaxWatt NOTIFY changed)
    Q_PROPERTY(double batteryVolt READ batteryVolt NOTIFY changed)
    Q_PROPERTY(double batteryAmp READ batteryAmp NOTIFY changed)
    Q_PROPERTY(double celsius READ celsius NOTIFY changed)
    Q_PROPERTY(int percent READ percent NOTIFY changed)
    Q_PROPERTY(int limit READ limit NOTIFY changed)
    Q_PROPERTY(int seconds READ seconds NOTIFY changed)
public:
    enum State {
        Battery = Reading::Battery,
        Connecting = Reading::Connecting,
        Slow = Reading::Slow,
        Normal = Reading::Normal,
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

    explicit Charge(QObject *parent = nullptr);
    void setRunning(bool running);

    int state() const { return m_r.state; }
    bool plugged() const { return m_r.plugged; }
    double watt() const;
    double chargerVolt() const { return m_r.chargerVolt; }
    double chargerAmp() const { return m_r.chargerAmp; }
    double chargerMaxWatt() const { return m_r.chargerMaxWatt; }
    double batteryVolt() const { return m_r.batteryVolt; }
    double batteryAmp() const { return m_r.batteryAmp; }
    double celsius() const { return m_r.celsius; }
    int percent() const { return m_r.percent; }
    int limit() const { return m_r.limit; }
    int seconds() const; // to full, or on battery to empty; -1 unknown

    void update();

Q_SIGNALS:
    void changed();
    void pluggedChanged(bool plugged);

private:
    QString m_root;
    Reading m_r;
    QTimer m_timer;
    QElapsedTimer m_steady; // since the current has a meaning for the remaining time
    double m_avgAmp = 0;
};

}
