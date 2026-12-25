// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Wattling

Window {
    id: window
    visible: false
    width: 412
    height: 915
    title: "Wattling"
    color: Shell.blackout ? "#000000" : "#0E1118"

    property real watt: 0 // follows Charge.watt smoothly
    property real phase: 0

    function num(v: real, digits: int, unit: string): string {
        return isNaN(v) ? "–" : v.toLocaleString(Qt.locale(), "f", digits) + "\u00a0" + unit
    }

    function kind(state: int): string {
        switch (state) {
        case Charge.Connecting: return i18nc("@info charger", "Connecting…")
        case Charge.Slow: return i18nc("@info charger", "Slow charging, USB")
        case Charge.Normal: return i18nc("@info charger", "Charging")
        case Charge.PowerDelivery: return i18nc("@info charger", "Fast charging, USB PD")
        case Charge.Direct: return i18nc("@info charger", "Direct charging")
        case Charge.Warm: return i18nc("@info charger", "Reduced, the phone is warm")
        case Charge.Full: return i18nc("@info charger", "Battery full")
        case Charge.Limit: return i18nc("@info charger", "Charge limit reached")
        case Charge.TooCold: return i18nc("@info charger", "Paused, the battery is too cold")
        case Charge.TooHot: return i18nc("@info charger", "Paused, the battery is too hot")
        case Charge.Paused: return i18nc("@info charger", "Not charging")
        }
        return i18nc("@info charger", "On battery")
    }

    function duration(seconds: int): string {
        const m = seconds < 3600 ? Math.max(1, Math.round(seconds / 60)) : Math.round(seconds / 300) * 5
        return m < 60 ? i18nc("@info duration", "%1 min", m)
                      : i18nc("@info duration hours minutes", "%1 h %2", Math.floor(m / 60), String(m % 60).padStart(2, "0"))
    }

    function remaining(): string {
        if (Charge.seconds < 0 || Charge.seconds > 48 * 3600)
            return ""
        const t = duration(Charge.seconds)
        if (Charge.state === Charge.Battery)
            return i18nc("@info time on battery", "%1 left", t)
        return Charge.limit < 100 ? i18nc("@info percent, duration", "%1% in %2", Charge.limit, t)
                                  : i18nc("@info duration", "full in %1", t)
    }

    FrameAnimation {
        running: window.visible
        onTriggered: {
            const dt = Math.min(frameTime, 0.1)
            window.watt += (Charge.watt - window.watt) * (1 - Math.exp(-dt / 0.35))
            if (Charge.batteryAmp > 0.05)
                window.phase = (window.phase + 2 * dt) % (2 * Math.PI)
        }
    }

    Item {
        id: content
        anchors.fill: parent
        opacity: Shell.leaving ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: 200 } }

        ShaderEffect {
            anchors.fill: parent
            property real level: Math.min(1, window.watt / 35)
            property size size: Qt.size(width / design.scale, height / design.scale)
            fragmentShader: "qrc:/qml/sky.frag.qsb"
        }

        Item {
            id: design
            width: 412
            height: 860
            anchors.centerIn: parent
            scale: Math.min(parent.width / width, parent.height / height)

            Gauge {
                x: -16
                y: 58
                scale: 412 / 444
                scaleFactor: design.scale * scale
                watt: window.watt
                mark: Charge.plugged ? Charge.chargerMaxWatt : NaN
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 206
                spacing: 7
                Text {
                    id: number
                    text: window.watt.toLocaleString(Qt.locale(), "f", 1)
                    color: "#DDE6EE"
                    font.pixelSize: 84
                    font.weight: Font.DemiBold
                    font.letterSpacing: -3
                    font.features: ({ "tnum": 1 })
                }
                Text {
                    anchors.baseline: number.baseline
                    text: "W"
                    color: "#E8833A"
                    font.pixelSize: 30
                    font.weight: Font.Medium
                }
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 312
                width: 230
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: window.kind(Charge.state)
                color: "#9CC9E0"
                font.pixelSize: 16
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 470
                spacing: 24
                Penguin {
                    level: Math.max(0, Charge.percent) / 100
                    phase: window.phase
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 6
                    Text {
                        text: Charge.percent < 0 ? "–" : i18nc("@info battery charge", "%1%", Charge.percent)
                        color: "#DDE6EE"
                        font.pixelSize: 46
                        font.weight: Font.DemiBold
                    }
                    Text {
                        text: window.remaining() || " "
                        color: "#8A95A3"
                        font.pixelSize: 16
                    }
                }
            }

            Details {
                x: 30
                y: 636
                width: 162
                title: i18nc("@title:column", "Charger")
                rows: [
                    [i18nc("@label", "Voltage"), Charge.plugged ? window.num(Charge.chargerVolt, 1, "V") : "–"],
                    [i18nc("@label", "Current"), Charge.plugged ? window.num(Charge.chargerAmp, 2, "A") : "–"],
                    [i18nc("@label most power the charger offers", "Up to"),
                     Charge.plugged ? window.num(Charge.chargerMaxWatt, 0, "W") : "–"]
                ]
            }
            Details {
                x: 220
                y: 636
                width: 162
                title: i18nc("@title:column", "Battery")
                rows: [
                    [i18nc("@label", "Voltage"), window.num(Charge.batteryVolt, 2, "V")],
                    [i18nc("@label", "Current"), window.num(Charge.batteryAmp, 2, "A")],
                    [i18nc("@label", "Temperature"), window.num(Charge.celsius, 0, "°C")]
                ]
            }
        }

        TapHandler {
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: Shell.close()
        }
    }

    Shortcut {
        sequences: ["Escape", "Back"]
        onActivated: Shell.close()
    }
}
