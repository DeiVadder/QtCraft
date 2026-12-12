// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/inventory/QcItemStack.h"

class QcContentRegistry;

/*! \brief Which item stacks glint when drawn (decisions E-1273, E-1275): the one rule that the
    client's looks and icons and the server's entity sync share.

    The client draws the glint (QcGlint); the server tells it for items that others hold, of which
    the client knows only the item (QcMsg::EntitySpawn::heldGlints). */
namespace QcGlintRule {

/*! Returns whether \a stack carries enchantments, or as an enchanted book stores them
    (QcItemStack::enchantments holds both); false for an empty stack. */
[[nodiscard]] bool enchanted(const QcItemStack &stack);

/*! Returns whether \a stack shimmers when drawn, as in the reference: it is enchanted(), or its
    item always glints (QcItemDefinition::glint of \a content). */
[[nodiscard]] bool shows(const QcContentRegistry &content, const QcItemStack &stack);

} // namespace QcGlintRule
