// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/entitymeshes/QcGlint.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/physics/QcPhysics.h"

#include <cmath>

namespace QcGlint {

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

float seconds(double ticks)
{
    if (!std::isfinite(ticks) || ticks <= 0.0) {
        return 0.0f;
    }
    return static_cast<float>(std::fmod(ticks / QcPhysics::tickRate, periodSeconds));
}

} // namespace QcGlint
