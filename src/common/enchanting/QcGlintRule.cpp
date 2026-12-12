// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/enchanting/QcGlintRule.h"

#include "common/content/registry/QcContentRegistry.h"

namespace QcGlintRule {

bool enchanted(const QcItemStack &stack)
{
    return !stack.isEmpty() && !stack.enchantments().isEmpty();
}

bool shows(const QcContentRegistry &content, const QcItemStack &stack)
{
    if (stack.isEmpty()) {
        return false;
    }
    return enchanted(stack) || (content.isValidItem(stack.item) && content.item(stack.item).glint);
}

} // namespace QcGlintRule
