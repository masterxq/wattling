// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Shapes

// The tuxling mark; its belly fills with the charge of the battery
Shape {
    id: penguin
    required property real level // 0..1
    required property real phase // moves the waves
    width: 76
    height: 110
    preferredRendererType: Shape.CurveRenderer

    // The belly up to a wavy line: the outline is clipped point by point, half the width at a height
    function belly(level: real, phase: real): string {
        const top = 98 - level * 63
        let left = [], right = []
        const half = y => y > 88 ? 12 + 10 * Math.sqrt(Math.max(0, 1 - (y - 88) * (y - 88) / 100)) : y >= 48 ? 22 : 0
        const wave = x => top + (level > 0.02 && level < 0.98 ? 1.4 * Math.sin(x / 6 + phase) : 0)
        let d = ""
        for (let x = 38; x <= 82; x += 2) {
            // upper edge of the belly: two bumps with a dip in the middle
            const u = Math.abs(x - 60) / 22
            const edge = x === 60 ? 40 : 34 + (u < 0.45 ? 6 * (1 - u / 0.45) : 14 * Math.pow((u - 0.45) / 0.55, 2.2))
            d += (d ? " L" : "M") + x + " " + Math.max(edge, Math.min(98, wave(x))).toFixed(2)
        }
        for (let y = Math.max(48, Math.min(97.9, top + 2)); y < 98; y += 2)
            right.push([60 + half(y), y])
        right.push([72, 98], [48, 98])
        for (let y = 97; y > Math.max(48, top + 2); y -= 2)
            right.push([60 - half(y), y])
        for (const p of right)
            d += " L" + p[0].toFixed(2) + " " + p[1].toFixed(2)
        return d + " Z"
    }

    transform: Translate { x: -22; y: -4 }

    ShapePath {
        fillColor: "#E8833A"
        strokeWidth: -1
        PathRectangle { x: 34; y: 104; width: 18; height: 8; radius: 4 }
        PathRectangle { x: 68; y: 104; width: 18; height: 8; radius: 4 }
    }
    ShapePath {
        fillColor: "#2B313A"
        strokeWidth: -1
        PathRectangle { x: 28; y: 8; width: 64; height: 100; radius: 18 }
    }
    ShapePath {
        fillColor: "#0F1216"
        strokeWidth: -1
        PathRectangle { x: 52; y: 15; width: 16; height: 4; radius: 2 }
    }
    ShapePath {
        fillColor: "#56616e"
        strokeWidth: -1
        PathSvg { path: "M38 48 C38 32 52 28 60 40 C68 28 82 32 82 48 L82 88 Q82 98 72 98 L48 98 Q38 98 38 88 Z" }
    }
    ShapePath {
        fillColor: "#DDE6EE"
        strokeWidth: -1
        PathSvg { path: penguin.belly(penguin.level, penguin.phase) }
    }
    ShapePath {
        fillColor: "#0F1216"
        strokeWidth: -1
        PathAngleArc { centerX: 51; centerY: 45; radiusX: 3.2; radiusY: 3.2; startAngle: 0; sweepAngle: 360 }
        PathAngleArc { centerX: 69; centerY: 45; radiusX: 3.2; radiusY: 3.2; startAngle: 0; sweepAngle: 360; moveToStart: true }
    }
    ShapePath {
        fillColor: "#E8833A"
        strokeWidth: -1
        PathSvg { path: "M53 53 L67 53 L60 62 Z" }
    }
}
