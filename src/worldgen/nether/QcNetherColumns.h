// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcChunk.h"
#include "worldgen/nether/QcNetherDefinitions.h"

#include <QHash>
#include <QList>

#include <memory>
#include <mutex>
#include <optional>

class QcNetherTerrain;

/*! \brief The clusters of stone columns on the floors of the basalt deltas (decision E-1420),
    like the role model's basalt columns, from version 2 of the nether generator on.

    Each chunk plans its clusters from its own position and the rock of the terrain alone: on
    every floor of a few columns of the chunk a cluster of each kind of
    QcNetherDefinitions::columns. A cluster scatters columns round its middle, each lower by its
    distance from it, and every column stands on a floor near the cluster's height, with two free
    cells left under any roof; where it finds no floor, it is left out. A chunk builds the parts
    of the clusters of itself and its eight neighbours that lie in it, so a cluster crosses chunk
    borders whole. Thread-safe. */
class QcNetherColumns
{
public:
    /*! The first version of the nether generator with columns. */
    static constexpr int firstVersion = 2;
    /*! The free cells a column leaves between its top and a roof above. */
    static constexpr int roofClearance = 2;

    /*! Builds them from \a definitions and \a terrain, which outlive them. */
    QcNetherColumns(const QcNetherDefinitions &definitions, const QcNetherTerrain &terrain);

    /*! Builds the columns in \a chunk, whose rock, pools and plants are finished. */
    void build(QcChunk &chunk) const;

private:
    // One cluster: its kind, the cell on the floor at its middle, its height and the seed of its
    // columns.
    struct Cluster
    {
        const QcNetherDefinitions::Columns *kind = nullptr;
        QcBlockPos middle;
        int height = 0;
        bool wide = false;
        quint64 seed = 0;
    };
    // A column in a chunk: the cells from `start` up to `top`, its block.
    struct Column
    {
        int localX = 0;
        int localZ = 0;
        int start = 0;
        int top = 0;
        QcBlockId block = qcAirBlockId;
    };
    using Plan = QList<Cluster>;

    // The clusters planned for the chunk `pos`, from the cache.
    [[nodiscard]] std::shared_ptr<const Plan> planOf(QcChunkPos pos) const;
    [[nodiscard]] Plan plan(QcChunkPos pos) const;
    // The floors of the column `x`, `z` from the top down: the free cells on rock above the sea.
    [[nodiscard]] QList<int> floorsOf(int x, int z) const;
    // The columns of `cluster` that lie in `chunk`, against its blocks as they are.
    [[nodiscard]] QList<Column> columnsOf(const QcChunk &chunk, const Cluster &cluster) const;
    // The columns of the square of `reach` round `centre` of `cluster` that lie in `chunk`, its
    // middle `left` cells tall at most.
    [[nodiscard]] QList<Column> squareOf(const QcChunk &chunk, const Cluster &cluster, QcBlockPos centre, int reach, int left) const;
    // The column from the floor near `height` at `localX`, `localZ` of `chunk`, `rise` cells tall
    // at most, searching `search` cells up or down for its floor; none without a floor.
    [[nodiscard]] std::optional<Column> columnAt(const QcChunk &chunk, QcBlockPos local, int search, int rise) const;
    // Whether a column may stand on `block`: not on the lava, the pools, their rims or bedrock.
    [[nodiscard]] bool carries(QcBlockId block) const;

    const QcNetherDefinitions &m_definitions;
    const QcNetherTerrain &m_terrain;
    // Every thread that generates with this generator shares the plans under this mutex.
    mutable std::mutex m_mutex;
    mutable QHash<qint64, std::shared_ptr<const Plan>> m_plans; // NOLINT(qc-member-access): read and written only in planOf()
};
