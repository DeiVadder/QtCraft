// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtCraft

// A vertical Flickable that scrolls a focused item into view (SettingsPage, WorldCard): the pad
// and Tab move the focus, reveal() keeps it visible.
Flickable {
    id: area

    // Scrolls the content so that `item` (in the content) shows whole, with a small margin; nothing
    // while all of the content fits.
    function reveal(item: Item) {
        if (!item || area.contentHeight <= area.height)
            return;

        const top = item.mapToItem(area.contentItem, 0, 0).y;
        if (top < area.contentY)
            area.contentY = Math.max(0, top - Ui.space.s);
        else if (top + item.height > area.contentY + area.height)
            area.contentY = Math.min(area.contentHeight - area.height, top + item.height - area.height + Ui.space.s);
    }
}
