// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/inventory/QcItemStack.h"

#include <array>

class QcContentRegistry;

/*! \brief The grindstone's rules (decision E-1243), pure so that tests and the server share
    them, as in the reference game: one item or enchanted book in either slot loses every
    enchantment that is not a curse (a book left without any becomes the item that enchants into
    it, a plain book); two items of the same kind become one, repaired by the durability left on
    both plus repairBonusPercent of the maximum, with the curses of both and no other
    enchantment. The output's prior work counts one anvil use per curse it keeps, none without.

    The removed enchantments give experience (experienceOf, experienceDrop). */
namespace QcGrindstone {

/*! The two input slots, in screen order. */
enum class Slot : quint8 {
    Top, // The upper input.
    Bottom // The lower input.
};

/*! The number of input slots. */
inline constexpr int slotCount = 2;
/*! The share of the maximum durability a repair of two items adds, in percent (the reference's
    five). */
inline constexpr int repairBonusPercent = 5;

/*! \brief The stacks in the two input slots, by Slot. */
using Inputs = std::array<QcItemStack, slotCount>;

/*! Returns what \a inputs make in \a content; empty when nothing fits: a stack of more than one
    item, a single stack without any enchantment (an enchanted book that stores none included)
    or one that would come out unchanged, two stacks of different items, or two items without
    durability that are not exactly alike or do not stack. */
[[nodiscard]] QcItemStack output(const QcContentRegistry &content, const Inputs &inputs);
/*! Returns \a stack without the enchantments of \a content that are not curses (unknown ones
    go too), with one anvil use of prior work per curse kept; a book that stores enchantments
    and keeps none becomes the item of \a content that enchants into it, if there is one. */
[[nodiscard]] QcItemStack withoutEnchantments(const QcContentRegistry &content, const QcItemStack &stack);
/*! Returns the experience the enchantments of \a inputs give, before the random draw: for each
    enchantment of \a content that is not a curse, the lowest enchanting power of its level
    (QcEnchantmentDefinition::lowestPower, the reference's minimum cost). 0 when \a inputs make
    nothing. */
[[nodiscard]] int experienceOf(const QcContentRegistry &content, const Inputs &inputs);
/*! Returns the points a grind of \a experience (experienceOf) drops with \a roll in [0, 1): half
    of it rounded up plus as much again times \a roll, rounded down, so between half and all of
    it, as in the reference. 0 for none. */
[[nodiscard]] int experienceDrop(int experience, double roll);
/*! Returns whether a shift-click puts \a stack of \a content into the grindstone: it has
    durability, carries enchantments or stores them. */
[[nodiscard]] bool accepts(const QcContentRegistry &content, const QcItemStack &stack);

} // namespace QcGrindstone
