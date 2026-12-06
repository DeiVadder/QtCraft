// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCraft

// A muted line of help below a form field (LanScreen, MultiplayerPage).
Label {
    Layout.fillWidth: true
    font.pixelSize: Ui.type.help
    color: Theme.textMuted
    wrapMode: Text.Wrap
}
