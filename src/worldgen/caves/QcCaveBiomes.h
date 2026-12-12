// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/worldgen/QcWorldgenDefinitions.h"
#include "worldgen/terrain/QcTerrainColumn.h"

#include <QList>

struct QcTerrainDefinitions;

/*! \brief Where the cave biomes lie (decision E-1495), as the role model's biomes of the depth:
    a cave biome takes the cells of a column whose climate humidity reaches the biome's
    \c {humidity} (the role model's vegetation noise, which has no height either) and whose
    continent value reaches its \c {continentalness} (decision E-1518), from
    \c {minDepth} to \c {maxDepth} blocks of the role model below the column's surface, converted
    to the heights of this world (decision E-1480). The first cave biome of the content that fits
    wins; a column fits none of them above or below their bands.

    Generic: every biome with a \c {"cave"} object is one, the lush caves and the dripstone caves
    alike. Only the biomes the generator version knows count (decision E-1460). */
class QcCaveBiomes
{
public:
    /*! \brief The band of cells of a column a cave biome may take: from \c {bottom} to \c {top},
        both included; empty when \c {top} lies below \c {bottom}. \qcfields */
    struct Band // NOLINT(qc-duplicate-struct): top is included, QcEndColumn::top is the first air above
    {
        int bottom = 0;
        int top = -1;
    };

    /*! The cave biomes among \a biomes (the content's, in the order of \a definitions). */
    QcCaveBiomes(const QcTerrainDefinitions &definitions, const QList<QcBiomeDefinition> &biomes);

    /*! Returns whether the content has a cave biome the current generator version knows. */
    [[nodiscard]] bool any() const;
    /*! Returns the index of the cave biome (in QcTerrainDefinitions::biomes) at the height \a y
        of \a column; -1 for none. */
    [[nodiscard]] int at(const QcTerrainColumn &column, int y) const;
    /*! Returns the band of cells any cave biome may take in \a column: empty where none fits its
        climate. */
    [[nodiscard]] Band band(const QcTerrainColumn &column) const;

    /*! Returns the height of this world for the height \a vanillaY of the role model (decision
        E-1480): compressed up to the sea level, one lower above it. */
    [[nodiscard]] static int ownHeight(double vanillaY);
    /*! Returns the height of the role model for the height \a ownY of this world (the inverse of
        ownHeight). */
    [[nodiscard]] static double vanillaHeight(int ownY);

private:
    // One cave biome: its index, the humidity it needs and its depth band (role model blocks).
    struct Biome
    {
        int index = 0;
        double humidity = 0.0;
        double continentalness = 0.0;
        int minDepth = 0;
        int maxDepth = 0;
    };

    [[nodiscard]] bool known(const Biome &biome) const;
    // Whether the version knows `biome` and the climate of `column` fits it.
    [[nodiscard]] bool fits(const Biome &biome, const QcTerrainColumn &column) const;
    [[nodiscard]] static Band bandOf(const Biome &biome, const QcTerrainColumn &column);

    const QcTerrainDefinitions &m_definitions;
    QList<Biome> m_biomes;
};
