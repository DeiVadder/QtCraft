// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/worldgen/QcVegetationDefinition.h"

#include <QList>
#include <QString>
#include <QStringList>

/*! \brief A layer a cave biome lays over the rock of its floors or its ceilings (decision
    E-1495): \c {block} in the share \c {cover} of the cells, in patches, and on it the
    \c {plants} with their \c {density} per covered cell (the role model's vegetation patches).
    Read from \c {"floor"} and \c {"ceiling"} of a biome's \c {"cave"}. \qcfields */
struct QcCaveCover
{
    QString block;
    double cover = 0.0;
    QcVegetationLayer plants;
};

/*! \brief Plants that hang from a cave biome's ceilings in columns (cave vines, decision E-1495):
    under a cell of the ceiling \c {block} (any ceiling when empty) with \c {chance}, \c {block}
    hangs down in a column whose length comes from \c {lengths}, each block \c {lit} (its glowing
    variant, glow berries) with \c {litChance}. \qcfields */
struct QcCaveHanging
{
    /*! \brief Lengths drawn evenly from \c {min} to \c {max}, picked by \c {weight} among the
        others (the role model's weighted column heights). \qcfields */
    struct Length
    {
        int min = 1;
        int max = 1;
        int weight = 1;
    };

    QString block;
    QString lit;
    QString ceiling;
    double chance = 0.0;
    double litChance = 0.0;
    QList<Length> lengths;
};

/*! \brief Patches of clay in a cave biome's floors, some of them pools (decision E-1495): the
    share \c {cover} of the floor cells becomes \c {block}, \c {depth} deep; in the share
    \c {pools} of the patches the floor cells walled in by the patch become \c {liquid}; the
    \c {plants} (dripleaves) grow on the patches with their density. \qcfields */
struct QcCavePools
{
    QString block;
    QString liquid;
    double cover = 0.0;
    double pools = 0.0;
    int depth = 3;
    QcVegetationLayer plants;
};

/*! \brief Trees that grow above a cave biome from its ceilings (the rooted azalea trees, decision
    E-1496): about \c {perChunk} sites per chunk; from a site on a ceiling a column of \c {root}
    blocks rises through the rock to the surface, the tree \c {feature} grows on top, and
    \c {hanging} roots hang from the ceiling around the column. \qcfields */
struct QcCaveTrees
{
    QString feature;
    QString root;
    QString hanging;
    double perChunk = 0.0;
};

/*! \brief Dripstone a cave biome grows in its caves (the dripstone caves, decision E-1518): large
    columns of \c {block}, clusters of it on floors and ceilings with spikes of \c {pointed} and
    small water pools, and patches of spikes, in the rock the biome \c {replaces}. An empty
    \c {block} grows none. \qcfields */
struct QcCaveDripstone
{
    QString block;
    QString pointed;
};

/*! \brief What makes a biome a cave biome (the biome's \c {"cave"} object, decision E-1495): it
    lies under columns whose climate humidity reaches \c {humidity} and whose continent value
    reaches \c {continentalness} (the role model's multi-noise parameters), from \c {minDepth} to
    \c {maxDepth} blocks of the role model below the surface (converted to the height of this
    world, decision E-1480); the climate never chooses it for a surface. Its floors and ceilings
    get covers, hanging plants, clay pools, trees and dripstone; \c {replaces} names the rock they
    lay over. \qcfields */
struct QcCaveBiomeDefinition
{
    bool cave = false;
    double humidity = 0.0;
    double continentalness = lowestContinent;
    int minDepth = 25;
    int maxDepth = 115;
    QStringList replaces;
    QcCaveCover floor;
    QcCaveCover ceiling;
    QcCaveHanging hanging;
    QcCavePools pools;
    QcCaveTrees trees;
    QcCaveDripstone dripstone;

    /*! The lowest continent value a cave biome may ask for: below the deepest ocean, so a biome
        without \c {continentalness} takes any column. */
    static constexpr double lowestContinent = -2.0;
};
