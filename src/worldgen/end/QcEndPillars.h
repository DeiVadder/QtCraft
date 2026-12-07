// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcPlacedBlock.h"
#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcXzRect.h"
#include "common/world/QcChunk.h"

#include <QList>

class QcEndBlocks;

/*! \brief One obsidian pillar of the main island of the end (decision E-1183): its middle column
    \c {x}, \c {z}, its \c {radius}, the height \c {height} its obsidian reaches (the top block lies
    one below) and whether a cage of iron bars stands around its top (\c {caged}). \qcfields */
struct QcEndPillar
{
    int x = 0;
    int z = 0;
    int radius = 2;
    int height = 76;
    bool caged = false;

    /*! Returns where the end crystal of the pillar stands: its feet, above the block of bedrock
        on the top. */
    [[nodiscard]] QcBlockPos crystal() const { return {x, height + 1, z}; }
    /*! Returns the columns the pillar and its cage reach. */
    [[nodiscard]] QcXzRect columns() const { return QcXzRect{x, z, x, z}.grown(radius); }
};

/*! \brief The ten obsidian pillars on a circle of radius 42 around the exit portal, as in the role
    model (decision E-1183): heights 76 to 103 in steps of 3 and radii 2 to 5 shuffled over the
    places by the seed, cages around the second and third lowest, a block of bedrock on each top
    as the seat of an end crystal.

    The crystals themselves are creatures of the dragon fight (stage 91.1): crystals() names where
    they stand, the generator places none. Thread-safe. */
class QcEndPillars
{
public:
    /*! The number of pillars. */
    static constexpr int count = 10;
    /*! The radius of the circle they stand on. */
    static constexpr int circleRadius = 42;
    /*! The height of the lowest pillar and the step from one to the next. \qcshared */
    static constexpr int lowestHeight = 76;
    static constexpr int heightStep = 3;

    /*! Plans the pillars of \a seed (the end's own seed). */
    explicit QcEndPillars(quint64 seed);

    /*! Returns the pillars in the order of their places on the circle, from east (+x) towards
        south (+z). */
    [[nodiscard]] const QList<QcEndPillar> &pillars() const { return m_pillars; }
    /*! Returns where the end crystals stand, one per pillar in the same order. */
    [[nodiscard]] QList<QcBlockPos> crystals() const;
    /*! Builds the parts of the pillars that lie in \a chunk with \a blocks: the obsidian from the
        bottom of the world, the room above cleared, the cages and the seats of the crystals. */
    void build(QcChunk &chunk, const QcEndBlocks &blocks) const;
    /*! How far round the top of a pillar the role model clears every block before it rebuilds
        the pillar when the dragon is revived. */
    static constexpr int rebuildReach = 10;
    /*! Returns the blocks that rebuild the pillar \a index with \a blocks (decision E-1380; the
        role model's respawn of the spikes): air within rebuildReach of its top, then the pillar as
        build() makes it, in world coordinates from the bottom up; none for an index out of
        range. */
    [[nodiscard]] QList<QcPlacedBlock> rebuilt(int index, const QcEndBlocks &blocks) const;

private:
    QList<QcEndPillar> m_pillars;
};
