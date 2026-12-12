// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcChunkPos.h"
#include "worldgen/structures/QcSurfacePlanner.h"
#include "worldgen/terrain/QcTerrainDefinitions.h"

#include <QList>

#include <optional>

class QcChunk;
class QcTerrainGenerator;
struct QcVillagePlan;

/*! \brief Trees placed per cell instead of per column, because they reach further than the
    columns of a chunk's margin: giant trees on a 2×2 trunk (decision E-822) in cells of
    QcTerrainDefinitions::giantCell blocks, wide trees such as the cherry tree (decision E-1490)
    in cells of QcTerrainDefinitions::wideCell blocks. Each cell (aligned with the chunks) holds at
    most one, with the chance of the biome at a random spot in it, on dry, level ground the tree
    may stand on and that no cave opened; a tree with a nest block gets its nest with the biome's
    chance (QcTreeNests).

    Decided from the columns alone, so every chunk a crown reaches into sees the same trees.
    Thread-safe (only reads). */
class QcGiantTreePlacer
{
public:
    /*! \brief Which trees a placer places. */
    enum class Kind : quint8 {
        Giant, // Giant trees on a 2×2 trunk (QcTerrainDefinitions::Biome::giants).
        Wide, // Wide trees on one trunk (QcTerrainDefinitions::Biome::wideTrees).
    };
    /*! \brief One tree: where it stands and which feature it is. */
    struct Giant
    {
        /*! The trunk block (of a giant the north-west one). */
        QcBlockPos base;
        /*! Index into QcTerrainDefinitions::features. */
        int feature = 0;
    };
    /*! How far a giant and a wide tree reach sideways from their base, at most. \qcshared */
    static constexpr int maxReach = 5;
    static constexpr int maxWideReach = 8;

    /*! A placer of the trees of \a kind for \a generator with \a definitions and the world
        \a seed. */
    QcGiantTreePlacer(const QcTerrainGenerator &generator, const QcTerrainDefinitions &definitions, quint64 seed,
                      Kind kind = Kind::Giant);

    /*! Returns the trees whose crowns may reach into the chunk at \a pos (villages and
        structures not checked). */
    [[nodiscard]] QList<Giant> giantsNear(QcChunkPos pos) const;
    /*! Builds the trees reaching into \a chunk, none near \a village (may be null) or a surface
        structure or coastal tower. */
    void build(QcChunk &chunk, const QcVillagePlan *village) const;

private:
    // Whether `giant` would reach into `village` (may be null) or one of the `structures` footprints.
    [[nodiscard]] bool blocked(Giant giant, const QcVillagePlan *village, const QList<QcXzRect> &structures) const;
    // The cell size, the reach, the trunk width and the trees per biome of the kind.
    [[nodiscard]] int cell() const;
    [[nodiscard]] int reach() const { return m_kind == Kind::Giant ? maxReach : maxWideReach; }
    [[nodiscard]] int width() const { return m_kind == Kind::Giant ? 2 : 1; }
    [[nodiscard]] const QList<std::pair<int, double>> &treesOf(int biome) const;
    [[nodiscard]] double maxChance() const;
    // The giant of the cell (cellX, cellZ), if it has one.
    [[nodiscard]] std::optional<Giant> giantIn(int cellX, int cellZ) const;
    // The feature of the giant chosen by `roll` among the giants of `biome`, if any.
    [[nodiscard]] std::optional<int> chosen(int biome, double roll) const;
    // The height of the lowest of the trunk's ground columns (four for a giant) plus one, when they
    // are dry, level, free of cave openings and of ground the feature may stand on.
    [[nodiscard]] std::optional<int> baseHeight(int x, int z, const QcTerrainDefinitions::Feature &feature) const;

    const QcTerrainGenerator &m_generator;
    const QcTerrainDefinitions &m_definitions;
    Kind m_kind = Kind::Giant;
    quint64 m_seed = 0;
    // The world seed, for the shapes of the trees as QcTerrainGenerator builds them.
    quint64 m_shapeSeed = 0;
};
