// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Shapes

// A speedometer over 270 degrees, drawn around the centre of an item of 444 x 444
Item {
    id: gauge
    required property real watt
    required property real mark // what the charger can deliver, NaN: unknown
    property real scaleFactor: 1
    required property real max
    // 5 W between the numbers, more on a longer scale
    readonly property int step: max <= 40 ? 5 : max <= 80 ? 10 : max <= 160 ? 20 : 50
    readonly property real sweep: 270
    width: 444
    height: 444

    function turn(w: real): real { // degrees from the top
        return -135 + sweep * Math.min(1, w / max)
    }

    ShaderEffect {
        anchors.fill: parent
        property real value: Math.max(0, Math.min(1, gauge.watt / gauge.max))
        property real extent: 222
        property real pixel: 0.75 / (gauge.scaleFactor * Screen.devicePixelRatio)
        fragmentShader: "qrc:/qml/gauge.frag.qsb"
    }

    Repeater {
        model: Math.floor(10 * gauge.max / gauge.step + 0.01) + 1
        Item {
            id: tick
            required property int index
            readonly property bool big: index % 10 === 0
            x: 222
            y: 222
            rotation: gauge.turn(index * gauge.step / 10)
            Rectangle {
                width: tick.big ? 2 : 1.2
                height: tick.big ? 12 : 5
                x: -width / 2
                y: -172 - height
                color: tick.big ? "#DDE6EE" : "#5b6672"
                antialiasing: true
            }
        }
    }
    Repeater {
        model: Math.floor(gauge.max / gauge.step + 0.01) + 1
        Text {
            required property int index
            readonly property real angle: (gauge.turn(index * gauge.step) - 90) * Math.PI / 180
            x: 222 + 197 * Math.cos(angle) - width / 2
            y: 222 + 197 * Math.sin(angle) - height / 2
            text: index * gauge.step
            color: "#8A95A3"
            font.pixelSize: 14
        }
    }

    Item {
        x: 222
        y: 222
        visible: gauge.mark > 0
        rotation: gauge.turn(gauge.mark)
        Behavior on rotation { RotationAnimation { duration: 500; easing.type: Easing.OutCubic } }
        Rectangle {
            x: -1.25
            y: -188
            width: 2.5
            height: 42
            color: "#DDE6EE"
            opacity: 0.55
            antialiasing: true
        }
    }

    Item {
        x: 222
        y: 222
        rotation: gauge.turn(gauge.watt)
        Shape {
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: "#E8833A"
                strokeWidth: -1
                PathSvg { path: "M-8 -139 L8 -139 L0 -119 Z" }
            }
        }
    }
}
