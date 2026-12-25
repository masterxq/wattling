// SPDX-License-Identifier: GPL-3.0-or-later
#include "screen.h"
#include "charge.h"
#include "lockscreen.h"

#include <LayerShellQt/Window>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDebug>
#include <time.h>

namespace wattling {

static constexpr int FadeMs = 220;
static constexpr int UnplugMs = 900;     // the needle falls to zero first
static constexpr int NoChargerMs = 4000; // something was plugged in, but it does not feed the phone

Screen::Screen(Charge *charge, bool pluggedIn, int seconds, QObject *parent)
    : QObject(parent), m_charge(charge), m_overlay(pluggedIn)
{
    if (!m_overlay)
        return;
    m_wasDark = justResumed();
    connect(&m_dpms, &KScreen::Dpms::modeChanged, this, [this](KScreen::Dpms::Mode mode, QScreen *) { dpms(mode); });

    m_timeout.setSingleShot(true);
    m_timeout.setInterval(seconds * 1000);
    connect(&m_timeout, &QTimer::timeout, this, &Screen::close);
    m_noCharger.setSingleShot(true);
    m_noCharger.setInterval(NoChargerMs);
    connect(&m_noCharger, &QTimer::timeout, this, &Screen::close);
    connect(m_charge, &Charge::pluggedChanged, this, [this](bool plugged) {
        if (plugged) {
            m_noCharger.stop();
        } else {
            m_noCharger.setInterval(UnplugMs);
            m_noCharger.start();
        }
    });
}

// The cable wakes the phone, and the display is on before this process runs: a sleep that ended a moment ago means
// that it was dark.
bool Screen::justResumed()
{
    auto call = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.systemd1"),
                                               QStringLiteral("/org/freedesktop/systemd1/unit/systemd_2dsuspend_2eservice"),
                                               QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    call << QStringLiteral("org.freedesktop.systemd1.Service") << QStringLiteral("ExecMainExitTimestampMonotonic");
    const QDBusMessage reply = QDBusConnection::systemBus().call(call, QDBus::Block, 500);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return false;
    const quint64 end = reply.arguments().constFirst().value<QDBusVariant>().variant().toULongLong();
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    const quint64 us = quint64(now.tv_sec) * 1000000 + quint64(now.tv_nsec) / 1000;
    return end > 0 && us - end < 8000000;
}

void Screen::show(QQuickWindow *window)
{
    m_window = window;
    if (!m_overlay) {
        window->showFullScreen();
        connect(window, &QWindow::visibilityChanged, this,
                [this](QWindow::Visibility v) { m_charge->setRunning(v != QWindow::Hidden && v != QWindow::Minimized); });
        m_charge->setRunning(true);
        return;
    }
    if (auto *layer = LayerShellQt::Window::get(window)) {
        using L = LayerShellQt::Window;
        // KWin makes this the window type. It animates normal windows when they close; with the display switched off
        // that waits for the next time it is on, and the window would show up once more.
        layer->setScope(QStringLiteral("utility"));
        layer->setLayer(L::LayerOverlay);
        layer->setAnchors(L::Anchors(L::AnchorTop | L::AnchorBottom | L::AnchorLeft | L::AnchorRight));
        layer->setExclusiveZone(-1);
        layer->setKeyboardInteractivity(L::KeyboardInteractivityNone);
        layer->setCloseOnDismissed(true);
    }
    window->show();
    if (!showAboveLockScreen(window))
        qWarning() << "The compositor does not let the window above the lock screen";
    m_charge->setRunning(true);
    if (!m_charge->plugged())
        m_noCharger.start();
    m_timeout.start();
}

void Screen::dpms(KScreen::Dpms::Mode mode)
{
    if (mode == KScreen::Dpms::On) {
        m_seenOn = true;
        return;
    }
    if (m_goingDark || m_seenOn) { // by us, by the power key or by the idle time
        QCoreApplication::quit();
        return;
    }
    m_wasDark = true;
    m_dpms.switchMode(KScreen::Dpms::On);
}

void Screen::close()
{
    if (m_leaving)
        return;
    m_leaving = true;
    m_timeout.stop();
    m_noCharger.stop();
    if (m_overlay && m_wasDark) {
        // Stay on top until the display is off, so that the lock screen does not flash up. The display keeps the last
        // picture and shows it again when it is switched on next: let that be black.
        m_blackout = true;
        Q_EMIT leavingChanged();
        QTimer::singleShot(FadeMs + 80, this, [this] {
            m_goingDark = true;
            m_dpms.switchMode(KScreen::Dpms::Off);
        });
        QTimer::singleShot(1500, this, &Screen::finish);
        return;
    }
    Q_EMIT leavingChanged();
    QTimer::singleShot(FadeMs, this, &Screen::finish);
}

void Screen::finish()
{
    if (m_window)
        m_window->hide();
    QCoreApplication::quit();
}

void Screen::Raise(const QString &activationToken)
{
    if (!m_window || m_overlay)
        return;
    if (!activationToken.isEmpty())
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toUtf8());
    m_window->requestActivate();
}

bool Screen::Visible() const
{
    return m_window && m_window->isActive();
}

}
