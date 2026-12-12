// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtCraft

// Looking through a spyglass (decision E-1529): a round lens in the middle of the view, dark all
// around it, with a soft dark edge inside the lens like the role model's scope.
Item {
    id: overlay

    // The lens nearly fills the shorter side of the view.
    readonly property real lens: Math.min(width, height) * 0.92
    // The dark reaches from the lens past the corners of the view.
    readonly property real surround: Math.hypot(width, height) / 2

    Rectangle {
        anchors.centerIn: parent
        width: overlay.lens + 2 * overlay.surround
        height: width
        radius: width / 2
        color: Theme.clear
        border.width: overlay.surround
        border.color: Theme.lens
    }

    // The edge of the lens: two rings fading towards its middle.
    Repeater {
        model: 2

        Rectangle {
            required property int index

            anchors.centerIn: parent
            width: overlay.lens
            height: width
            radius: width / 2
            color: Theme.clear
            border.width: overlay.lens * (index === 0 ? 0.035 : 0.08)
            border.color: Qt.alpha(Theme.lens, index === 0 ? 0.7 : 0.3)
        }
    }
}
