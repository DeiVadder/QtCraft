// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtCraft

// A slot of a SlotScreen, filled from the inventory model's roles: clicks, shift-clicks, hover for
// the handbook key, a tooltip, and the dimmed look while its stack is picked up.
ItemSlot {
    id: slotItem

    required property SlotScreen owner
    required property int slot
    required property string icon
    required property int count
    required property real durability
    required property bool empty
    required property string label
    required property string itemName
    required property string tooltip
    required property string customName
    // The tooltip's lines that name a curse, shown in red (decision E-1246).
    required property list<int> curseLines
    // The stack is enchanted and shimmers (decision E-1270).
    required property bool glint

    // Clicks on slots sound like buttons (QcGameInput).
    property bool clickSound: true
    // The slot of a backpack opened from the hand: dimmed and without clicks (decision E-833).
    readonly property bool locked: slot === owner.game.player.containerHeldSlot

    infoItem: itemName
    slotLabel: label
    opacity: locked ? 0.45 : 1.0
    Accessible.description: locked ? qsTr("%1 (open, locked)").arg(tooltip) : tooltip
    infoEnabled: owner.cursor.pickedSlot < 0
    onInfoRequested: item => owner.game.handbook.open(item)
    slotIcon: icon
    slotCount: count
    slotDurability: durability
    slotEmpty: empty
    slotGlint: glint
    selected: slot === owner.cursor.pickedSlot
    picked: slot === owner.cursor.pickedSlot
    onPickedChanged: {
        if (picked)
            owner.pickedFrom = mapToItem(owner, width * 0.75, height * 0.75);
    }
    highlighted: hover.hovered

    ThemedToolTip {
        shown: hover.hovered && !slotItem.empty && slotItem.owner.cursor.pickedSlot < 0
        text: slotItem.tooltip
        italicTitle: slotItem.customName !== ""
        redLines: slotItem.curseLines
    }

    HoverHandler {
        id: hover

        onHoveredChanged: slotItem.owner.hoveredItem = hovered && !slotItem.empty ? slotItem.itemName : ""
    }

    TapHandler {
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        acceptedModifiers: Qt.NoModifier
        onTapped: (eventPoint, button) => slotItem.owner.cursor.click(slotItem.slot, button, false)
    }

    TapHandler {
        acceptedButtons: Qt.LeftButton
        acceptedModifiers: Qt.ShiftModifier
        onTapped: (eventPoint, button) => slotItem.owner.cursor.click(slotItem.slot, button, true)
    }
}
