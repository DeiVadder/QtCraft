// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/handbook/QcHandbookEntry.h"

#include <QString>

struct QcHandbookContext;
struct QcEnchantmentDefinition;

/*! \brief The table of every enchantment of the content (decision E-1476), a section that a
    chapter names in \c {"tables": ["enchantments"]} (the base game's chapter "enchanting"): one
    line per enchantment, by translated name, with its highest level, the items it applies to
    (and those the enchanting table offers it for), its effect from
    \c {enchantment.<namespace>.<name>.description}, whether it is a treasure, a curse or only
    in loot that names it, and the enchantments it excludes. */
namespace QcHandbookEnchantmentTable {

/*! The name a chapter's \c {"tables"} gives the table. */
inline constexpr auto name = "enchantments";

/*! Returns the section, built with the shared parts of \a context; an enchantment without a
    description is reported as a problem. */
QcHandbookEntry::Section section(const QcHandbookContext &context);

/*! Returns the line of \a enchantment in the table (without the list mark), built with the
    shared parts of \a context. */
QString row(const QcHandbookContext &context, const QcEnchantmentDefinition &enchantment);

} // namespace QcHandbookEnchantmentTable
