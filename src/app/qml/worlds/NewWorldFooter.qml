// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts
import QtCraft

// The bottom of the new world's pages (NewWorldPage, WorldOptionsPage): a separator line, then the
// back button, the page's own buttons (children), a gap and the primary "Create and play".
ColumnLayout {
    id: footer

    // The accessible name of the back button: where it leads.
    required property string backName
    // The primary button, for focus and an objectName.
    property alias createButton: primaryButton
    default property alias buttons: extraButtons.data

    signal backRequested
    signal createRequested

    Layout.fillWidth: true
    spacing: 0

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Ui.size.line
        color: Theme.separator
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Ui.space.l
        spacing: Ui.space.s

        GameButton {
            kind: GameButton.Quiet
            text: qsTr("‹ Back")
            Accessible.name: footer.backName
            onClicked: footer.backRequested()
        }
        RowLayout {
            id: extraButtons

            spacing: Ui.space.s
        }
        Item {
            Layout.fillWidth: true
        }
        GameButton {
            id: primaryButton

            kind: GameButton.Primary
            large: true
            text: qsTr("Create and play")
            onClicked: footer.createRequested()
        }
    }
}
