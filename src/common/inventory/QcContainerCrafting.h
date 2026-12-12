// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/inventory/QcItemStack.h"

#include <QList>

#include <optional>

class QcContentRegistry;

/*! \brief Crafting with a portable container (decision E-1215; dyeing a shell box): a stack with
    contents is no ingredient of an ordinary recipe (QcCrafting::match), but a recipe with
    QcRecipeDefinition::keepsContents takes one container, filled or not, and gives its data
    (contents, custom name and all) to its result. */
namespace QcContainerCrafting {

/*! Returns the result of the cells \a grid (\a size x \a size, row-major, items of \a content)
    when exactly one of them is a portable container and the grid without its data matches a
    recipe that keeps contents: its result with the data of that stack; nothing otherwise. */
[[nodiscard]] std::optional<QcItemStack> result(const QcContentRegistry &content, const QList<QcItemStack> &grid, int size);

} // namespace QcContainerCrafting
