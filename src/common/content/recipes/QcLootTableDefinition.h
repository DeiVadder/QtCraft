// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

/*! \brief A loot table (loot/<name>.json, decision E-521): what a chest the world generator places
    holds (dungeons; later mine shafts and surface structures).

    Each pool draws a number of times between \c {minRolls} and \c {maxRolls}, each draw one
    entry by weight; an entry without an item stands for nothing. Server side only. */
struct QcLootTableDefinition
{
    /*! \brief How a drawn item is enchanted (\c {"enchant"}, decision E-1241), as the reference's
        loot functions: with \c {"levels"} (a number or [min, max], 1 to 100) like the enchanting
        table at that cost (\c {enchant_with_levels}), with \c {"treasure"} also treasures;
        \c {"enchant": "random"} gives one enchantment that applies, treasures and curses
        included, at a random level (\c {enchant_randomly}), but none that is left out of random
        loot (QcEnchantmentDefinition::randomLoot); \c {"enchant": {"options": [...]}} gives one of
        the \c {options} that applies, at a random level (\c {enchant_randomly} with options,
        decision E-1470). A book becomes an enchanted book. \qcfields */
    struct Enchant
    {
        int minLevels = 0;
        int maxLevels = 0;
        bool treasure = false;
        QStringList options = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
        /*! Returns whether it is \c {"random"}: one enchantment instead of a table's draw. */
        bool isRandom() const { return maxLevels <= 0; }
        bool operator==(const Enchant &) const = default;
    };

    /*! The most levels an \c {"enchant"} may name. */
    static constexpr int maxEnchantLevels = 100;

    /*! \brief One entry of a pool: an item and how many of it, drawn by weight. */
    struct Entry
    {
        /*! How the item is enchanted (\c {"enchant"}); none: not at all. */
        std::optional<Enchant> enchant;
        /*! Content name of the item; empty: the draw gives nothing. */
        QString item;
        /*! Relative chance against the other entries of the pool (\c {"weight"}, 0 to
            maxWeight, default 1). */
        int weight = 1;
        /*! Fewest items a draw gives (\c {"count"}, a number or the first of [min, max];
            0 or more). */
        int minCount = 1;
        /*! Most items a draw gives (\c {"count"}, the number or the second of [min, max]). */
        int maxCount = 1;
    };

    /*! \brief A pool of entries drawn from a number of times. */
    struct Pool
    {
        /*! Fewest draws (\c {"rolls"}, a number or the first of [min, max], 0 to maxRolls). */
        int minRolls = 1;
        /*! Most draws (\c {"rolls"}, the number or the second of [min, max]). */
        int maxRolls = 1;
        /*! The entries (\c {"entries"}, 1 to maxEntries). */
        QList<Entry> entries;
    };

    /*! Upper limit of a pool's rolls. */
    static constexpr int maxRolls = 64;
    /*! Upper limit of an entry's weight. */
    static constexpr int maxWeight = 1000000;
    /*! Most pools of a table. */
    static constexpr int maxPools = 16;
    /*! Most entries of a pool. */
    static constexpr int maxEntries = 256;

    /*! Qualified name (\c {"name"}, required). */
    QString name;
    /*! The pools, each drawn in turn (\c {"pools"}, 1 to maxPools). */
    QList<Pool> pools;
};
