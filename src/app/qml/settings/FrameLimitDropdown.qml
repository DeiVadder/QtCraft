// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtCraft

// A frame rate limit chosen from a list of { text, value } entries (GraphicsPage.limitModel):
// the limit while playing and the one in menus and in the background.
SettingDropdown {
    textRole: "text"
    valueRole: "value"
}
