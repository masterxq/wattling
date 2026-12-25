// SPDX-License-Identifier: GPL-3.0-or-later
#include "charge.h"
#include "screen.h"

#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QSettings>

using namespace wattling;

static const QString Service = QStringLiteral("io.github.masterxq.Wattling");
static const QString Path = QStringLiteral("/");

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    KLocalizedString::setApplicationDomain("wattling");
    app.setApplicationName(QStringLiteral("wattling"));
    app.setApplicationDisplayName(QStringLiteral("Wattling"));
    app.setApplicationVersion(QStringLiteral(WATTLING_VERSION));
    app.setDesktopFileName(Service);
    app.setWindowIcon(QIcon::fromTheme(Service));

    QCommandLineParser args;
    args.addHelpOption();
    args.addVersionOption();
    const QCommandLineOption plugged(QStringLiteral("plugged"),
                                     i18n("Show for a few seconds above everything, as after plugging in a charger."));
    args.addOption(plugged);
    args.process(app);
    const bool overlay = args.isSet(plugged);

    const QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("wattling"),
                             QStringLiteral("wattling"));
    if (overlay && !settings.value(QStringLiteral("ShowWhenPlugged"), true).toBool())
        return 0;
    const int seconds = qBound(3, settings.value(QStringLiteral("Seconds"), 10).toInt(), 120);

    QDBusConnection bus = QDBusConnection::sessionBus();
    QDBusInterface other(Service, Path, Service, bus);
    if (overlay) {
        // nothing to add when the window is already in front
        if (bus.interface() && bus.interface()->isServiceRegistered(Service)
            && QDBusReply<bool>(other.call(QStringLiteral("Visible"))).value())
            return 0;
        if (!bus.registerService(Service + QStringLiteral(".Overlay")))
            return 0;
    } else if (bus.isConnected() && !bus.registerService(Service)) {
        other.call(QStringLiteral("Raise"), qEnvironmentVariable("XDG_ACTIVATION_TOKEN"));
        return 0;
    }

    Charge charge;
    Screen screen(&charge, overlay, seconds);
    bus.registerObject(Path, &screen, QDBusConnection::ExportScriptableSlots);
    qmlRegisterSingletonInstance("Wattling", 1, 0, "Charge", &charge);
    qmlRegisterSingletonInstance("Wattling", 1, 0, "Shell", &screen);

    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    auto *window = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window)
        return 1;
    screen.show(window);
    return app.exec();
}
