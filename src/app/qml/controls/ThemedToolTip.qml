// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtCraft

// The tooltip of every screen (decision E-279): text and background from the palette, nearly
// opaque, so it reads the same over panels, headings and the world. The style's tooltip takes the
// system's tooltip colours, which on macOS in the dark scheme are black text on a translucent
// light background. Screens declare it inside the item it explains instead of the attached
// ToolTip (test_ui_palette checks that). The popup exists only while it is shown: screens have
// hundreds of slots, and a popup per slot made them slower to create than the shared attached one.
Loader {
    id: holder

    property string text
    // Whether the tooltip shows, e.g. while the item is hovered.
    property bool shown
    // Whether the first line is a custom name (decision E-866), shown in italics.
    property bool italicTitle
    // The numbers of the lines (0 is the title) shown in red: curses (decision E-1246).
    property list<int> redLines

    active: shown

    sourceComponent: ToolTip {
        id: tip

        parent: holder.parent
        visible: true
        text: holder.text

        // The lines wrap at a width of their own (Ui.size.tooltip, at most the window less the
        // tooltip's margins and padding), never at the tooltip's: its width comes from this column,
        // and a bound on availableWidth went round in a circle that could settle at 0 (decision E-874).
        contentItem: Column {
            id: lines

            // A popup's margins are -1 while unset.
            readonly property real roomInWindow: (holder.Window.window ? holder.Window.window.width : Ui.size.tooltip)
                - Math.max(0, tip.leftMargin) - Math.max(0, tip.rightMargin) - tip.leftPadding - tip.rightPadding
            readonly property real wrapWidth: Math.max(0, Math.min(Ui.size.tooltip, roomInWindow))

            Text {
                width: Math.min(implicitWidth, lines.wrapWidth)
                text: tip.text.split("\n")[0]
                font.pixelSize: tip.font.pixelSize
                font.family: tip.font.family
                font.italic: holder.italicTitle
                color: Theme.text
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }

            Repeater {
                model: tip.text.split("\n").slice(1)

                Text {
                    required property string modelData
                    required property int index

                    width: Math.min(implicitWidth, lines.wrapWidth)
                    text: modelData
                    font: tip.font
                    color: holder.redLines.includes(index + 1) ? Theme.error : Theme.text
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
            }
        }

        background: Rectangle {
            color: Theme.tooltipBackground
            border.color: Theme.panelBorder
            radius: Ui.radius
        }
    }
}
