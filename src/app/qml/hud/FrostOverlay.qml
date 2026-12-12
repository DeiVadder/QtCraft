// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtCraft

// Freezing in powder snow (decision E-1505): a rim of ice grows in from the four edges of the
// view with the frost (0..1) and reaches further once the player is fully frozen.
Item {
    id: overlay

    required property real frost
    // How far the rim reaches in from each edge, as a share of the shorter side of the view.
    readonly property real depth: Math.min(width, height) * (frost >= 1 ? 0.45 : 0.3)

    visible: frost > 0
    opacity: Math.min(1, frost)

    // Top, bottom, left and right; the second of each pair is the first turned around.
    Repeater {
        model: 4

        Rectangle {
            id: edge

            required property int index
            readonly property bool across: index < 2

            x: index === 3 ? overlay.width - width : 0
            y: index === 1 ? overlay.height - height : 0
            width: across ? overlay.width : overlay.depth
            height: across ? overlay.depth : overlay.height
            rotation: index % 2 === 0 ? 0 : 180
            gradient: Gradient {
                orientation: edge.across ? Gradient.Vertical : Gradient.Horizontal

                GradientStop {
                    position: 0.0
                    color: Theme.frost
                }
                GradientStop {
                    position: 1.0
                    color: Qt.alpha(Theme.frost, 0.0)
                }
            }
        }
    }
}
