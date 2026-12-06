// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCraft

// The label above a form field (LanScreen, MultiplayerPage); a HelpLine may follow the field.
Label {
    Layout.fillWidth: true
    Layout.topMargin: Ui.space.s
    font.pixelSize: Ui.type.body
    color: Theme.text
    wrapMode: Text.Wrap
}
