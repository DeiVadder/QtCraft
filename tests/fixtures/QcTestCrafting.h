// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcContentRegistry.h"
#include "common/inventory/QcCrafting.h"
#include "fixtures/QcTestUtil.h"

#include <QList>
#include <QString>

#include <utility>

namespace QcTestUtil {

// The result and count of a crafting grid of `size` x `size` of `content` with one item of the base
// content (named without "qtcraft:") in each listed cell; an empty name and 0 when no recipe
// matches. A name the content does not have fails the test case.
inline std::pair<QString, int> crafted(const QcContentRegistry &content, const QList<std::pair<int, const char *>> &cells, int size)
{
    QList<QcItemStack> grid(static_cast<qsizetype>(size) * size);
    for (const auto &[cell, name] : cells) {
        const std::optional<QcItemId> item = content.itemId(QStringLiteral("qtcraft:") + QString::fromLatin1(name));
        if (!item) {
            failCase(QStringLiteral("Test crafts with the item %1, which the content does not have").arg(QString::fromLatin1(name)));
            return {};
        }
        grid[cell] = {*item, 1, 0};
    }
    const std::optional<qsizetype> recipe = QcCrafting::match(content, grid, size);
    if (!recipe) {
        return {};
    }
    return {content.recipes()[*recipe].resultItem, content.recipes()[*recipe].resultCount};
}

} // namespace QcTestUtil
