// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcShapeCondition.h"

#include <QList>
#include <QString>
#include <QtGlobal>

#include <algorithm>

/*! \brief How an enchantment raises a drop (decisions E-1251, E-1252), as the reference's loot
    functions \c {apply_bonus}, \c {enchanted_count_increase}, \c {table_bonus} and
    \c {random_chance_with_enchanted_bonus}: fortune for block drops (\c {"fortune"}), looting
    for creature drops (\c {"looting"}). The level is the enchantment's level on the tool or
    weapon; 0 leaves the drop as it was, except that a binomial drop always draws its extra
    trials. Server side only. */
struct QcDropBonus
{
    /*! \brief How the count grows with the level. */
    enum class Formula : quint8 {
        /*! The count stays. */
        None,
        /*! The reference's ore drops (\c {"ore"}): the count times a number chosen evenly
            between 1 and level + 1, where every number above 1 is as likely and 1 takes the
            rest (two chances in level + 2). */
        Ore,
        /*! Plus a number chosen evenly between 0 and \c {extra} × level (\c {"uniform"}). */
        Uniform,
        /*! Plus one for each of level + \c {extra} trials that succeeds with \c {probability}
            (\c {"binomial"}). */
        Binomial,
        /*! Plus level × a number drawn evenly from 0 to 1 × \c {extra}, rounded
            (\c {"rounded"}, the reference's \c {enchanted_count_increase} of creature
            drops). */
        Rounded,
    };

    /*! The most entries of \c {chances}. */
    static constexpr qsizetype maxChances = 8;

    /*! How the count grows (\c {"ore"}, \c {"uniform"}, \c {"binomial"}, \c {"rounded"}). */
    Formula formula = Formula::None;
    /*! The uniform and rounded formulas' factor, the binomial one's extra trials (0 to 8). */
    int extra = 0;
    /*! The binomial formula's chance per trial (\c {"probability"}, 0 to 1). */
    double probability = 0.0;
    /*! The drop's chance by level instead of QcItemDrop::chance (\c {"chances"}, the
        reference's table bonus: level 0 first, levels beyond the list take its last entry);
        empty: QcItemDrop::chance. The parser (QcDropBonusParser::withBonus) sets
        QcItemDrop::chance to the first entry. */
    QList<double> chances = {}; // NOLINT(readability-redundant-member-init): keeps aggregate initialisations warning-free
    /*! Added to the drop's chance per level (\c {"chancePerLevel"}, 0 to 1; the reference's
        rare creature drops: 2.5 % plus 1 % per level). */
    double chancePerLevel = 0.0;
    /*! The most items after the bonus (\c {"limit"}, 1 to 64; glowstone 4, a melon 9); 0 for
        no limit. */
    int limit = 0;

    /*! Returns whether the bonus changes nothing. */
    bool isEmpty() const { return formula == Formula::None && chances.isEmpty() && chancePerLevel == 0.0 && limit == 0; }
    bool operator==(const QcDropBonus &) const = default;
};

/*! \brief An item that a block (or other content) drops, with count, chance and conditions. */
struct QcItemDrop
{
    /*! Qualified name of the dropped item (\c {"item"}). */
    QString item;
    /*! Number of items dropped (\c {"count"}, 1 to 64 for blocks). */
    int count = 1;
    /*! Probability in [0, 1] that this drop appears at all. */
    double chance = 1.0;
    /*! Block drops only: states that drop it (every condition holds); empty for all states.
        Server side only (crops drop their harvest only when ripe, decision E-289). */
    QList<QcShapeCondition> when = {}; // NOLINT(readability-redundant-member-init): keeps aggregate initialisations warning-free
    /*! More than \c {count} items, chosen evenly between \c {count} and this (lapis lazuli drops
        4 to 9, a squid 1 to 3 ink sacs); 0 for exactly \c {count}. The bonus raises it. */
    int maxCount = 0;
    /*! Creature drops only: it drops only when a player dealt the killing blow (\c {"byPlayer"},
        decision E-1059). Server side only. */
    bool byPlayer = false;
    /*! Creature drops only: the loot table (QcLootTables) drawn instead of an \c {item}
        (\c {"table"}, decision E-1106; the witch's draws). Server side only. */
    QString table = {}; // NOLINT(readability-redundant-member-init): keeps aggregate initialisations warning-free
    /*! What fortune (blocks) or looting (creatures) adds (\c {"fortune"}, \c {"looting"};
        QcDropRolls). Server side only. */
    QcDropBonus bonus = {}; // NOLINT(readability-redundant-member-init): keeps aggregate initialisations warning-free
    /*! Drops only when the entry before it did not drop (\c {"otherwise"}, the reference's
        alternatives: gravel drops flint or itself, decision E-1252). Only pairs are supported:
        an entry with \c {otherwise} after another one with it looks only at that one. Server
        side only. */
    bool otherwise = false;
    /*! Block drops only: it drops only when the block is mined with a tool of its \c {tool} kind
        (\c {"withTool"}, the reference's \c {match_tool}: an amethyst cluster gives four shards to
        a pickaxe, decision E-1528). Server side only. */
    bool withTool = false;

    /*! Returns the most items this drop gives without a bonus. */
    int mostCount() const { return std::max(count, maxCount); }
};
