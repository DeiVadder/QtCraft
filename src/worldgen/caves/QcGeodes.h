// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/content/blocks/QcPlacedBlock.h"
#include "common/geometry/QcBlockPos.h"
#include "common/world/QcChunk.h"
#include "common/world/QcGeneratorVersion.h"
#include "worldgen/terrain/QcNoise.h"

#include <QList>

#include <array>
#include <optional>

class QcContentRegistry;
class QcTerrainGenerator;

/*! \brief The amethyst geodes of the terrain from generator version 4 on (decision E-1525), as
    the role model's \c {GeodeFeature} with the configuration \c {amethyst_geode}.

    About one chunk in QcGeodeSettings::rarity holds the origin of a geode at a height between
    its \c {minY} and \c {maxY}. Three or four points 4 to 6 blocks beyond the origin on each axis
    span the geode: a cell belongs to it where the sum of the inverse distances to the points,
    plus a little noise, reaches the threshold of a layer, from the outside in smooth basalt,
    calcite, amethyst (budding with a chance of 0.083) and the hollow inside; in 95 % of the
    geodes a crack of three more points opens the shell to one side. A geode whose points lie in
    more than one liquid or bedrock cell is left out. Buds grow on a third of the budding blocks
    into the first free cell around them, down first.

    Each geode is a pure function of the seed and its chunk, the same whatever chunk builds it:
    every chunk writes its own cells of the geodes of the chunks around it. */
class QcGeodes
{
public:
    /*! The first generator version with geodes. */
    static constexpr int firstVersion = QcGeneratorVersion::deepWorld;
    /*! A geode reaches this many blocks from its origin on each axis (the role model's
        \c {min_gen_offset} and \c {max_gen_offset}). */
    static constexpr int reach = 16;
    /*! \brief The cells of one geode: the blocks of the box from \c {corner} on, untouched cells
        as \c {untouched}. \qcfields */
    struct Cells
    {
        QcBlockPos corner;
        QList<QcBlockId> blocks;

        /*! Edge of the box. */
        static constexpr int size = 2 * reach + 1;
        /*! The value of a cell the geode leaves as it is. */
        static constexpr QcBlockId untouched = ~QcBlockId{0};

        /*! Returns the block of the geode at \a at, untouched outside the box. */
        QcBlockId at(QcBlockPos at) const;
        /*! Sets the block of the geode at \a at inside the box to \a block. */
        void set(QcBlockPos at, QcBlockId block);
    };

    /*! The geodes of the world with \a seed in the terrain of \a terrain, from the terrain
        settings of \a content. */
    QcGeodes(const QcTerrainGenerator &terrain, const QcContentRegistry &content, quint64 seed);

    /*! Sets the world generator version to \a version: no geodes before firstVersion. */
    void setVersion(int version) { m_enabled = version >= firstVersion; }
    /*! Returns whether geodes are made (version and settings). */
    bool enabled() const { return m_enabled && inner() != qcAirBlockId; }

    /*! Returns the origin of the geode of the chunk at \a pos, if it has one (also before
        version 4). */
    [[nodiscard]] std::optional<QcBlockPos> originIn(QcChunkPos pos) const;
    /*! Returns the cells of the geode of the chunk at \a pos; none without one or when its
        points rule it out. */
    [[nodiscard]] std::optional<Cells> geodeOf(QcChunkPos pos) const;
    /*! Writes the cells of the geodes around \a chunk into it, keeping its bedrock; nothing
        before version 4. */
    void build(QcChunk &chunk) const;

private:
    // The thresholds of the layers and the crack of one geode.
    struct Layers;
    // A deterministic random sequence of one geode.
    class Random;
    // What a cell of a geode is, by the sums of its inverse distances.
    enum class Layer : quint8 {
        Outside,
        Outer,
        Middle,
        Inner,
        Hollow,
    };

    // The cells of the geode at `origin` spanned by `points` (each with its offset), opened by
    // `cracks`, with the thresholds `layers`, drawing from `random`.
    [[nodiscard]] Cells fill(QcBlockPos origin, const QList<std::pair<QcBlockPos, int>> &points, const QList<QcBlockPos> &cracks, const Layers &layers,
                             Random &random) const;
    // What `cell` is in the geode spanned by `points` and opened by `cracks`, with the thresholds
    // `layers` and the noise.
    [[nodiscard]] Layer layerAt(QcBlockPos cell, const QList<std::pair<QcBlockPos, int>> &points, const QList<QcBlockPos> &cracks,
                                const Layers &layers) const;
    [[nodiscard]] static Layer layerOf(double sum, double crack, const Layers &layers);
    // Whether a point that spans a geode lies in liquid or bedrock (the role model's
    // geode_invalid_blocks), from the terrain noise.
    [[nodiscard]] bool ruledOut(QcBlockPos at) const;
    // Whether the terrain holds water or lava at `at` (the sea, or a cave the aquifers fill).
    [[nodiscard]] bool liquidAt(QcBlockPos at) const;
    // The `hollow` cells of `cells` beside a cell outside the geode that holds liquid: the shell
    // closes there, so that no generated liquid runs into the geode.
    [[nodiscard]] QList<QcBlockPos> leaksOf(const Cells &cells, const QList<QcBlockPos> &hollow) const;
    // The buds next to the `budding` cells of `cells` where a cell is free.
    [[nodiscard]] QList<QcPlacedBlock> budsOf(const Cells &cells, const QList<QcBlockPos> &budding, Random &random) const;
    // Writes the cells of `geode` that lie in `chunk`, whose west and north edge are `baseX` and
    // `baseZ`.
    void write(QcChunk &chunk, const Cells &geode, int baseX, int baseZ) const;
    // Writes the cells of `geode` in the column `x`, `z` of `chunk` (chunk coordinates).
    void writeColumn(QcChunk &chunk, const Cells &geode, int x, int z) const;

    quint64 mixedSeed() const { return m_seed; }
    QcBlockId inner() const { return m_inner; }
    const QList<std::array<QcBlockId, qcBlockFaceCount>> &buds() const { return m_buds; }

    const QcTerrainGenerator &m_terrain;
    bool m_enabled = true;
    quint64 m_seed = 0;
    int m_bedrockLayers = 0;
    QcNoise m_noise;
    QcBlockId m_outer = qcAirBlockId;
    QcBlockId m_middle = qcAirBlockId;
    QcBlockId m_inner = qcAirBlockId;
    QcBlockId m_budding = qcAirBlockId;
    QcBlockId m_bedrock = qcAirBlockId;
    // The buds by stage, each facing out of every face (indexed like qcAllBlockFaces).
    QList<std::array<QcBlockId, qcBlockFaceCount>> m_buds;
    int m_rarity = 24;
    int m_minY = 3;
    int m_maxY = 46;
};
