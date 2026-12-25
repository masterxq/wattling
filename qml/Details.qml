// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// A heading and rows [name, value]
Column {
    id: details
    required property string title
    required property var rows

    Text {
        text: details.title
        color: "#DDE6EE"
        font.pixelSize: 16
        font.weight: Font.Medium
        bottomPadding: 9
    }
    Repeater {
        model: details.rows.length // the values change twice a second, the rows stay
        Item {
            id: row
            required property int index
            width: details.width
            height: 40
            Rectangle {
                width: parent.width
                height: 1
                color: "#17ffffff"
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - value.width - 6
                elide: Text.ElideRight
                text: details.rows[row.index][0]
                color: "#8A95A3"
                font.pixelSize: 16
            }
            Text {
                id: value
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: details.rows[row.index][1]
                color: "#DDE6EE"
                font.pixelSize: 16
                font.features: ({ "tnum": 1 })
            }
        }
    }
}
