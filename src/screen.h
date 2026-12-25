// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KScreenDpms/Dpms>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QTimer>

namespace wattling {

class Charge;

// How the window comes and goes. Opened by hand it is a normal full-screen window that stays until a tap. After
// plugging in it lies above everything, the lock screen included, for a few seconds and leaves the phone as it was: a
// display that was off goes off again.
class Screen : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.masterxq.Wattling")
    Q_PROPERTY(bool leaving READ leaving NOTIFY leavingChanged)
    Q_PROPERTY(bool blackout READ blackout NOTIFY leavingChanged)
public:
    Screen(Charge *charge, bool pluggedIn, int seconds, QObject *parent = nullptr);
    void show(QQuickWindow *window);
    bool leaving() const { return m_leaving; }
    bool blackout() const { return m_blackout; } // leaving with the display switched off
    Q_INVOKABLE void close(); // tap

public Q_SLOTS:
    Q_SCRIPTABLE void Raise(const QString &activationToken); // second start by hand
    Q_SCRIPTABLE bool Visible() const;

Q_SIGNALS:
    void leavingChanged();

private:
    void dpms(KScreen::Dpms::Mode mode);
    void finish();
    static bool justResumed();

    Charge *m_charge;
    QPointer<QQuickWindow> m_window;
    KScreen::Dpms m_dpms;
    QTimer m_timeout, m_noCharger;
    const bool m_overlay;
    bool m_wasDark = false, m_seenOn = false, m_leaving = false, m_goingDark = false, m_blackout = false;
};

}
