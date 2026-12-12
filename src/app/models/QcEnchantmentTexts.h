// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/inventory/QcItemStack.h"

#include <QString>
#include <QStringList>

class QcContentRegistry;

// How the client names enchantments (decision E-864): the translated name and the level as a Roman
// numeral ("Efficiency III"), for tooltips and the enchanting table's clues.
namespace QcEnchantmentTexts {

// "Efficiency III"; the level is left out for an enchantment with one level. An enchantment the
// content does not know keeps its name.
[[nodiscard]] QString nameOf(const QcContentRegistry &content, const QcEnchantment &enchantment, const QString &language);
// One line per enchantment of `stack`, in its order.
[[nodiscard]] QStringList linesOf(const QcContentRegistry &content, const QcItemStack &stack, const QString &language);
// The indices in linesOf() of the curses (QcEnchantmentDefinition::curse), which tooltips show in
// red as in the reference (decision E-1246).
[[nodiscard]] QList<int> curseLinesOf(const QcContentRegistry &content, const QcItemStack &stack);
// 1 → "I" … 10 → "X"; larger levels as digits.
[[nodiscard]] QString roman(int level);

} // namespace QcEnchantmentTexts
