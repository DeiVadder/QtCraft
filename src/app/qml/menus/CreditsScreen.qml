// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCraft

// The credits after the first way home from the End (decision E-1265): our own short text rising
// over a dark screen that hides the world, or over the camera flight of the content's credits track
// around the End's main island while it shows (decision E-1668). They end by themselves once the
// last line is gone, or with "Skip" (the button or Esc); the world loads behind them.
Rectangle {
    id: screen

    required property GameController game
    // How long the text takes to rise past the screen.
    readonly property int riseMs: 40000

    // The lines from top to bottom, each with its size, whether it is bold and whether it stands
    // out; empty ones leave a gap between the groups.
    readonly property var lines: [
        { text: "QtCraft", size: Ui.type.title, bold: true, accent: false },
        { text: "", size: Ui.type.body, bold: false, accent: false },
        { text: qsTr("The shade dragon has fallen."), size: Ui.type.body, bold: false, accent: false },
        { text: qsTr("The way home is open, and the End lies open behind you."), size: Ui.type.body, bold: false, accent: false },
        { text: "", size: Ui.type.body, bold: false, accent: false },
        { text: qsTr("Made by"), size: Ui.type.section, bold: true, accent: true },
        { text: qsTr("The QtCraft authors"), size: Ui.type.body, bold: false, accent: false },
        { text: "", size: Ui.type.body, bold: false, accent: false },
        { text: qsTr("Built with"), size: Ui.type.section, bold: true, accent: true },
        { text: qsTr("Qt and C++"), size: Ui.type.body, bold: false, accent: false },
        { text: qsTr("Textures, sounds and music made by the game itself"), size: Ui.type.body, bold: false, accent: false },
        { text: "", size: Ui.type.body, bold: false, accent: false },
        { text: qsTr("Inspired by"), size: Ui.type.section, bold: true, accent: true },
        { text: qsTr("The block games that came before"), size: Ui.type.body, bold: false, accent: false },
        { text: "", size: Ui.type.body, bold: false, accent: false },
        { text: qsTr("Thank you for playing"), size: Ui.type.title, bold: true, accent: false }
    ]

    // Opaque like the main menu: the world loads unseen behind it; the flight shows through.
    gradient: Gradient {
        GradientStop { position: 0.0; color: screen.game.screens.sceneryShown ? Qt.alpha(Theme.menuTop, 0.2) : Theme.menuTop }
        GradientStop { position: 1.0; color: screen.game.screens.sceneryShown ? Qt.alpha(Theme.menuBottom, 0.45) : Theme.menuBottom }
    }
    focus: visible
    onVisibleChanged: if (visible) forceActiveFocus()
    // Takes the keyboard like the death screen; Esc skips.
    Keys.onPressed: event => {
        if (screen.game.settings.keys.screenKey(event.key, event.isAutoRepeat, KeyControls.ClosingKey.EscOnly) === KeyControls.ScreenKey.Close)
            screen.game.player.closeCredits()
        event.accepted = event.key !== Qt.Key_Tab && event.key !== Qt.Key_Backtab
    }

    ColumnLayout {
        id: column

        width: Math.min(screen.width - 2 * Ui.space.xxl, Ui.screen.m)
        x: (screen.width - width) / 2
        spacing: Ui.space.s

        NumberAnimation on y {
            running: screen.visible
            from: screen.height * 0.3
            to: -column.height
            duration: screen.riseMs
            onFinished: screen.game.player.closeCredits()
        }

        Repeater {
            model: screen.lines

            Label {
                required property var modelData

                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: modelData.text
                color: modelData.accent ? Theme.heading : Theme.text
                font.pixelSize: modelData.size
                font.bold: modelData.bold
            }
        }
    }

    // The default button: the pad's focus starts here, and its B (Esc) skips too.
    GameButton {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Ui.space.xl
        kind: GameButton.Primary
        text: qsTr("Skip")
        onClicked: screen.game.player.closeCredits()
    }
}
