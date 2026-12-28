// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QStringList>

namespace wattling {

// What differs between phones. The values here are for a phone without a description of its own; names are those of
// the kernel and may contain * and ?.
struct Hardware {
    QStringList boardSensors; // types of thermal zones, the hottest one is shown; empty: no line for the board
    QString batteryName;      // power supply of the battery, empty: the first one
    double coldUpTo = 1;     // battery temperatures at which the charger pauses
    double hotFrom = 50;
    QStringList direct{QStringLiteral("sc8551*")}; // power supplies of charge pumps
    QStringList dash; // power supplies that charge the battery directly from a OnePlus Dash charger
    QStringList contract{QStringLiteral("tcpm-source-psy*"), QStringLiteral("ucsi-source-psy*")};
    QStringList ignore; // power supplies that are no charger of their own
    QStringList throttle{QStringLiteral("*-chg"), QStringLiteral("sc8551*")}; // cooling devices that slow charging down
    double gaugeWatt = 35;

    // Reads the files in ascending priority, key by key
    static Hardware fromFiles(const QStringList &files);
    // wattling/device.ini in the configuration folders of the user and the system
    static Hardware load();
};

bool matches(const QStringList &patterns, const QString &name);

}
