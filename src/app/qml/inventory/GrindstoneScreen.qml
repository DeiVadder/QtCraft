// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCraft

// The grindstone's screen (SlotScreen, decision E-1245), laid out like the reference's: the top
// and bottom slots one above the other, an arrow and the output, a line on what it does and the
// button that takes the output (it goes into the top slot), and the inventory below. Built from
// the workbench parts of the anvil (MachineSlotRow, PixelArt, WorkbenchOutput). The slots are the
// inventory model's machine rows; the server decides and sends them back.
SlotScreen {
    id: screen

    readonly property var grindstone: game.workstations.grindstone
    readonly property int topRow: InventoryModel.MachineFirst

    title: qsTr("Grindstone")
    handbookTarget: screen.grindstone.handbookTarget

    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        spacing: Ui.space.m

        Column {
            Layout.alignment: Qt.AlignVCenter
            spacing: Ui.space.s

            MachineSlotRow {
                owner: screen
                first: screen.topRow
                names: ["grindstoneTop"]
            }

            MachineSlotRow {
                owner: screen
                first: screen.topRow + 1
                names: ["grindstoneBottom"]
            }
        }

        PixelArt {
            Layout.alignment: Qt.AlignVCenter
            picture: "arrow/textSecondary"
        }

        WorkbenchOutput {
            owner: screen
            row: screen.topRow + 2
            slotName: "grindstoneOutput"
        }
    }

    // What it does (IV-8 of docs/Menue-Pruefung.md); the rest is in the handbook.
    Label {
        Layout.alignment: Qt.AlignHCenter
        text: qsTr("Removes enchantments except curses · two of a kind repair each other")
        color: Theme.textMuted
        font.pixelSize: Ui.type.help
    }

    GameButton {
        Layout.alignment: Qt.AlignHCenter
        objectName: "grindstoneGrind"
        enabled: screen.grindstone.hasOutput
        text: qsTr("Grind")
        onClicked: screen.grindstone.grind()
    }
}
