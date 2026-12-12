// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/inventory/QcContainerCrafting.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/inventory/QcCrafting.h"

#include <algorithm>

namespace QcContainerCrafting {

std::optional<QcItemStack> result(const QcContentRegistry &content, const QList<QcItemStack> &grid, int size)
{
    const auto isContainer = [&content](const QcItemStack &stack) { return !stack.isEmpty() && content.item(stack.item).portableContainer; };
    if (std::ranges::count_if(grid, isContainer) != 1) {
        return std::nullopt;
    }

    // The grid as if the container carried no data decides the recipe.
    const qsizetype carrier = std::ranges::find_if(grid, isContainer) - grid.begin();
    QList<QcItemStack> plain = grid;
    plain[carrier] = grid.at(carrier).withData(QcItemData{});
    const std::optional<qsizetype> index = QcCrafting::match(content, plain, size);
    if (!index) {
        return std::nullopt;
    }
    const QcRecipeDefinition &recipe = content.recipes()[*index];
    const std::optional<QcItemId> item = content.itemId(recipe.resultItem);
    if (!recipe.keepsContents || !item) {
        return std::nullopt;
    }
    return QcItemStack{*item, recipe.resultCount, 0}.withData(grid.at(carrier).itemData());
}

} // namespace QcContainerCrafting
