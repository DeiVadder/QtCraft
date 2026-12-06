// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtCraft

// The title of a screen, page or dialog: large bold text, announced as a heading.
Label {
    font.pixelSize: Ui.type.title
    font.bold: true
    color: Theme.text
    Accessible.role: Accessible.Heading
    Accessible.name: text
}
