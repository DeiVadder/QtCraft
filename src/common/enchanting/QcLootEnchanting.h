// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/recipes/QcLootTableDefinition.h"
#include "common/inventory/QcItemStack.h"

#include <QStringList>

class QcContentRegistry;
struct QcEnchantmentDefinition;
struct QcItemDefinition;

/*! \brief Enchanted loot (decision E-1241), as the reference's loot functions: an entry's
    \c {"enchant"} (QcLootTableDefinition::Enchant) either draws like the enchanting table at a
    number of levels (\c {enchant_with_levels}, treasures only when it says so) or gives one
    enchantment that applies, treasures and curses included, at a random level
    (\c {enchant_randomly}). A book becomes the item it enchants into (an enchanted book).
    Pure: the same seed gives the same stack. */
namespace QcLootEnchanting {

/*! Returns \a stack of \a content enchanted as \a enchant says, drawn with \a seed; the stack
    unchanged when nothing applies or the enchantments do not fit its data. */
[[nodiscard]] QcItemStack enchant(const QcContentRegistry &content, const QcItemStack &stack, const QcLootTableDefinition::Enchant &enchant,
                                  quint32 seed);
/*! Returns whether random loot with \a options (QcLootTableDefinition::Enchant::options) may
    give \a enchantment to \a item: it applies, and it is one of the options or, without any, not
    left out of random loot (QcEnchantmentDefinition::randomLoot, decision E-1470). */
[[nodiscard]] bool randomCandidate(const QcEnchantmentDefinition &enchantment, const QcItemDefinition &item, const QStringList &options);
/*! Returns one enchantment of \a content that random loot with \a options may give \a stack
    (randomCandidate; all of them for a book), drawn with \a seed at a level from 1 to its highest;
    none when none applies. */
[[nodiscard]] QList<QcEnchantment> randomEnchantment(const QcContentRegistry &content, const QcItemStack &stack, const QStringList &options,
                                                     quint32 seed);
/*! Returns a load warning for each loot table entry of \a content whose \c {"enchant"} can give
    its item nothing (no enchantment applies, or none the table chooses for it): the entry gives
    the item plain. */
[[nodiscard]] QStringList problems(const QcContentRegistry &content);

} // namespace QcLootEnchanting
