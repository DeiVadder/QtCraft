// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcChunk.h"
#include "worldgen/terrain/QcNoise.h"

class QcContentRegistry;
struct QcOreVeinSettings;

/*! \brief The rock of the depths from generator version 4 on: the deepslate layer (decision
    E-1480) and the large copper and iron veins (decision E-1485), both before the caves.

    Below the layer's top the stone turns into deepslate the more often the deeper, from its full
    height down all of it. Large veins are ribbons where two vein noises are both near zero, in
    the band of their kind, which the sign of a slow toggle noise chooses; inside a ribbon the ore
    takes part of the cells, a few of them its raw block, the filler rock the rest. */
class QcDeepRock
{
public:
    /*! The first generator version with the deep rock. */
    static constexpr int firstVersion = 4;

    /*! The deep rock of the world with \a seed from the terrain settings of \a content and its
        \a stone. */
    QcDeepRock(const QcContentRegistry &content, QcBlockId stone, quint64 seed);

    /*! Sets the world generator version to \a version: no deep rock before firstVersion. */
    void setVersion(int version) { m_enabled = version >= firstVersion; }
    /*! Returns the deepslate block; air without a layer. */
    QcBlockId deepslate() const { return m_deepslate; }

    /*! Turns the stone of \a chunk into deepslate in the layer and lays the large veins into it;
        nothing before version 4. */
    void build(QcChunk &chunk) const;

    /*! Returns the block a large vein puts at \a x, \a y, \a z in place of \a rock, or air where
        there is none (also before version 4). */
    QcBlockId veinBlockAt(int x, int y, int z, QcBlockId rock) const;

private:
    // One kind of large vein with its blocks resolved.
    struct Vein
    {
        QcBlockId ore = qcAirBlockId;
        QcBlockId deepslateOre = qcAirBlockId;
        QcBlockId raw = qcAirBlockId;
        QcBlockId filler = qcAirBlockId;
        int minY = 0;
        int maxY = -1;
    };

    // The vein fields at the lattice points of one chunk.
    struct Lattice;

    static Vein veinOf(const QcContentRegistry &content, const QcOreVeinSettings &settings);
    // layer() turns the stone into deepslate, one height `y` at a time in layerSlice().
    void layer(QcChunk &chunk) const;
    void layerSlice(QcChunk &chunk, int y) const;
    // The vein fields at the lattice points of the chunk at `pos` up to the height `top`.
    Lattice lattice(QcChunkPos pos, int top) const;
    // lay() lays the large veins, one height `y` at a time in laySlice().
    void lay(QcChunk &chunk) const;
    void laySlice(QcChunk &chunk, const Lattice &lattice, int y) const;
    double noiseAt(int field, int x, int y, int z) const;
    QcBlockId veinBlock(double toggle, double ridge, double gap, QcBlockPos at, QcBlockId rock) const;

    // The current version by default, as the generator's own (QcWorldGenerator::version).
    bool m_enabled = true;
    quint64 m_seed = 0;
    QcBlockId m_stone = qcAirBlockId;
    QcBlockId m_deepslate = qcAirBlockId;
    int m_top = 0;
    int m_full = 0;
    Vein m_positive;
    Vein m_negative;
    QcNoise m_toggle;
    QcNoise m_ridgeA;
    QcNoise m_ridgeB;
    QcNoise m_gap;
};
