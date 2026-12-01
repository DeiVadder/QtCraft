// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>
#include <QtGlobal>

/*! \brief What bone meal does to a block of the lush caves (\c {"boneMeal"}, decision E-1498),
    as in the role model. Server side only. */
struct QcBoneMealDefinition
{
    /*! \brief The kind of growth (\c {"rule"}). */
    enum class Rule : quint8 {
        /*! Bone meal does nothing of this kind. */
        None,
        /*! A patch of the floor cover of the cave biome \c {biome} spreads around the block, with
            its plants ("patch", moss). */
        Patch,
        /*! The block turns into \c {block} ("into", cave vines growing glow berries). */
        Into,
        /*! \c {block} grows into the free cell below it ("below", hanging roots under rooted
            dirt). */
        Below,
        /*! The block becomes the dripleaf \c {block} two to five blocks tall ("dripleaf", a small
            dripleaf). */
        Dripleaf,
        /*! The dripleaf grows one block taller ("grow", a big dripleaf). */
        Grow,
        /*! A block of faces grows a side into its cell, the next cell on the same plane or around
            the corner ("spread", glow lichen, QcMultifaceRules::spread, decision E-1535). */
        Spread,
    };

    /*! What bone meal does (\c {"rule"}); \c {None} leaves the block as it is. */
    Rule rule = Rule::None;
    /*! The block of \c {Into}, \c {Below} and \c {Dripleaf}. */
    QString block;
    /*! The cave biome whose floor cover \c {Patch} spreads. */
    QString biome;
};

/*! \brief A block picked with an empty hand or any item (\c {"picks"}, decision E-1498; cave vines
    with glow berries): it turns into \c {into} and drops \c {count} of \c {drop}, with
    \c {sound}. Server side only. \qcfields */
struct QcPickDefinition
{
    QString into;
    QString drop;
    int count = 1;
    QString sound;
};

/*! \brief The head of a big dripleaf (\c {"dripleaf"}, decision E-1499): its leaf in the state
    \c {tilt} (none, unstable, partial, full) tips under a body standing on it, and it stands on
    a column of \c {stem} blocks. Server side only. */
struct QcDripleafDefinition
{
    /*! The stem block under the head; empty for blocks that are no dripleaf head. */
    QString stem;
    /*! The sound of the leaf tipping down and of it rising again; empty for silence. \qcshared */
    QString tiltDownSound;
    QString tiltUpSound;

    /*! Returns whether the block is a dripleaf head. */
    [[nodiscard]] bool isHead() const { return !stem.isEmpty(); }
};

/*! \brief The behaviour of the plants of the lush caves (decisions E-1498, E-1499), from a
    block's data. Server side only. */
struct QcCavePlantDefinition
{
    /*! What bone meal does (\c {"boneMeal"}). */
    QcBoneMealDefinition boneMeal;
    /*! What picking yields (\c {"picks"}); \c {into} empty: nothing to pick. */
    QcPickDefinition picks;
    /*! A dripleaf head (\c {"dripleaf"}). */
    QcDripleafDefinition dripleaf;
    /*! The item a hoe that tills the block also drops (\c {"tillDrop"}, rooted dirt dropping
        hanging roots); empty for none. */
    QString tillDrop;
};
