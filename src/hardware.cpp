// SPDX-License-Identifier: GPL-3.0-or-later
#include "hardware.h"

#include <QDebug>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>

namespace wattling {

bool matches(const QStringList &patterns, const QString &name)
{
    return QDir::match(patterns, name);
}

Hardware Hardware::fromFiles(const QStringList &files)
{
    Hardware h;
    for (const QString &file : files) {
        const QSettings s(file, QSettings::IniFormat);
        if (s.status() != QSettings::NoError)
            qWarning() << "Cannot read" << file;
        const auto list = [&s](const char *key, QStringList &value) {
            const QString k = QLatin1String(key);
            if (!s.contains(k))
                return;
            value.clear();
            for (const QString &v : s.value(k).toStringList())
                if (!v.trimmed().isEmpty())
                    value << v.trimmed();
        };
        const auto number = [&s, &file](const char *key, double &value) {
            const QString k = QLatin1String(key);
            if (!s.contains(k))
                return;
            bool ok = false;
            const double v = s.value(k).toDouble(&ok);
            if (ok)
                value = v;
            else
                qWarning() << file << k << "is not a number";
        };
        list("Board/Sensors", h.boardSensors);
        h.batteryName = s.value(QStringLiteral("Battery/Supply"), h.batteryName).toString();
        number("Battery/ColdUpTo", h.coldUpTo);
        number("Battery/HotFrom", h.hotFrom);
        list("Charger/Direct", h.direct);
        list("Charger/Dash", h.dash);
        list("Charger/Contract", h.contract);
        list("Charger/Ignore", h.ignore);
        list("Charger/Throttle", h.throttle);
        number("Gauge/MaxWatt", h.gaugeWatt);
    }
    h.gaugeWatt = std::clamp(h.gaugeWatt, 5.0, 300.0);
    return h;
}

Hardware Hardware::load()
{
    QStringList files = QStandardPaths::locateAll(QStandardPaths::GenericConfigLocation,
                                                  QStringLiteral("wattling/device.ini"));
    std::reverse(files.begin(), files.end()); // the user comes first there
    return fromFiles(files);
}

}
