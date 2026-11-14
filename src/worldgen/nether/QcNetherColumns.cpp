// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/nether/QcNetherColumns.h"

#include "worldgen/nether/QcNetherTerrain.h"

#include <algorithm>
#include <bitset>
#include <cstdlib>
#include <ranges>

namespace {

// Most clusters crowd 50 columns within 5 blocks of their middle, the others scatter 15 within 8
// (the role model's basalt columns).
constexpr double wideShare = 0.9;
constexpr int wideSpread = 5;
constexpr int wideTries = 50;
constexpr int looseSpread = 8;
constexpr int looseTries = 15;
// The cells a column looks up or down for its floor at least.
constexpr int minSearch = 3;
// Plans the cache keeps before it starts anew.
constexpr qsizetype cacheCapacity = 4096;

// A stream of values from one seed, the same on every platform.
class Draws
{
public:
    explicit Draws(quint64 seed)
        : m_seed(seed)
    {
    }

    quint64 raw() { return qcMixSeed(m_seed, ++m_count); }
    // A value in [0, 1).
    double unit() { return static_cast<double>(raw() >> 11) * 0x1.0p-53; }
    // A whole number from `low` to `high`, both included.
    int between(int low, int high) { return low + static_cast<int>(unit() * (high - low + 1)); }

private:
    quint64 m_seed = 0;
    quint64 m_count = 0;
};

qint64 keyOf(QcChunkPos pos)
{
    return static_cast<qint64>((static_cast<quint64>(static_cast<quint32>(pos.x)) << 32) | static_cast<quint32>(pos.z));
}

} // namespace

QcNetherColumns::QcNetherColumns(const QcNetherDefinitions &definitions, const QcNetherTerrain &terrain)
    : m_definitions(definitions)
    , m_terrain(terrain)
{
}

std::shared_ptr<const QcNetherColumns::Plan> QcNetherColumns::planOf(QcChunkPos pos) const
{
    const qint64 key = keyOf(pos);
    {
        const std::scoped_lock lock(m_mutex);
        if (const auto it = m_plans.constFind(key); it != m_plans.cend()) {
            return *it;
        }
    }
    // Planned outside the lock; two threads planning the same chunk get the same plan.
    auto planned = std::make_shared<const Plan>(plan(pos));
    const std::scoped_lock lock(m_mutex);
    if (m_plans.size() >= cacheCapacity) {
        m_plans.clear();
    }
    return *m_plans.insert(key, std::move(planned));
}

QcNetherColumns::Plan QcNetherColumns::plan(QcChunkPos pos) const
{
    Plan clusters;
    for (const QcNetherDefinitions::Columns &kind : m_definitions.columns) {
        Draws draws(qcMixSeed(kind.seed, static_cast<quint64>(keyOf(pos))));
        for (int i = 0; i < kind.count; ++i) {
            const int x = pos.x * QcWorld::chunkSize + draws.between(0, QcWorld::chunkSize - 1);
            const int z = pos.z * QcWorld::chunkSize + draws.between(0, QcWorld::chunkSize - 1);
            Draws own(draws.raw());
            if (!kind.biomes.contains(m_definitions.biomes[m_terrain.biomeAt(x, z)].name)) {
                continue;
            }
            // A cluster on every floor of the column, as the role model counts on every layer.
            const QList<int> floors = floorsOf(x, z);
            for (const int floor : floors) {
                const int height = own.between(kind.minHeight, kind.maxHeight);
                const bool wide = own.unit() < wideShare;
                clusters.append({&kind, {x, floor, z}, height, wide, own.raw()});
            }
        }
    }
    return clusters;
}

QList<int> QcNetherColumns::floorsOf(int x, int z) const
{
    const std::bitset<QcWorld::worldHeight> solid = m_terrain.solidColumn(x, z);
    QList<int> floors;
    for (int y = m_definitions.settings.roof - 1 - roofClearance; y > m_definitions.settings.liquidLevel + 1; --y) {
        if (solid[static_cast<std::size_t>(y - 1)] && !solid[static_cast<std::size_t>(y)]) {
            floors.append(y);
        }
    }
    return floors;
}

bool QcNetherColumns::carries(QcBlockId block) const
{
    const bool pool = std::ranges::any_of(m_definitions.pools, [block](const QcNetherDefinitions::Pool &each) { return block == each.block || block == each.rim; });
    return !pool && block != m_definitions.liquid && block != m_definitions.bedrock && m_definitions.isGround(block);
}

std::optional<QcNetherColumns::Column> QcNetherColumns::columnAt(const QcChunk &chunk, QcBlockPos local, int search, int rise) const
{
    if (rise < 0) {
        return std::nullopt;
    }
    const int roof = m_definitions.settings.roof;
    const auto open = [&](int y) { return y > 0 && y < roof && chunk.block(local.x, y, local.z) == qcAirBlockId; };

    // Down to the floor from a free cell, up out of the rock from a full one.
    int start = local.y;
    const int step = open(start) ? -1 : 1;
    for (int steps = search; step < 0 ? open(start - 1) : !open(start); --steps) {
        if (steps == 0) {
            return std::nullopt;
        }
        start += step;
    }
    if (!carries(chunk.block(local.x, start - 1, local.z))) {
        return std::nullopt;
    }

    // Up while the cell and the cells of the clearance above it are free.
    int top = start - 1;
    const auto clear = [&](int y) { return std::ranges::all_of(std::views::iota(y, y + roofClearance + 1), open); };
    while (top < start + rise && clear(top + 1)) {
        ++top;
    }
    if (top < start) {
        return std::nullopt;
    }
    return Column{local.x, local.z, start, top, qcAirBlockId};
}

QList<QcNetherColumns::Column> QcNetherColumns::squareOf(const QcChunk &chunk, const Cluster &cluster, QcBlockPos centre, int reach, int left) const
{
    const int chunkX = chunk.pos().x * QcWorld::chunkSize;
    const int chunkZ = chunk.pos().z * QcWorld::chunkSize;
    QList<Column> columns;
    for (int dz = -reach; dz <= reach; ++dz) {
        for (int dx = -reach; dx <= reach; ++dx) {
            const QcBlockPos local{centre.x + dx - chunkX, centre.y, centre.z + dz - chunkZ};
            if (local.x < 0 || local.x >= QcWorld::chunkSize || local.z < 0 || local.z >= QcWorld::chunkSize) {
                continue;
            }
            const int distance = std::abs(dx) + std::abs(dz);
            // The role model searches only `distance` cells for the floor, so near the middle a
            // step of the floor leaves the cells above it out and the ones below it stand as a
            // wall one block thick before the step.
            const int search = std::max(distance, minSearch);
            if (std::optional<Column> column = columnAt(chunk, local, search, left - (distance + 1) / 2)) {
                column->block = cluster.kind->block;
                columns.append(*column);
            }
        }
    }
    return columns;
}

QList<QcNetherColumns::Column> QcNetherColumns::columnsOf(const QcChunk &chunk, const Cluster &cluster) const
{
    const QcBlockPos &middle = cluster.middle;
    const int spread = std::min(cluster.height, cluster.wide ? wideSpread : looseSpread);
    const int tries = cluster.wide ? wideTries : looseTries;

    QList<Column> columns;
    Draws draws(cluster.seed);
    for (int i = 0; i < tries; ++i) {
        const int x = middle.x + draws.between(-spread, spread);
        const int z = middle.z + draws.between(-spread, spread);
        const int reach = draws.between(cluster.kind->minReach, cluster.kind->maxReach);
        // Each column is lower by its distance from the middle, its cells by half theirs from it,
        // rounded up: the role model rounds down, which gives each column a top of five cells
        // in a cross whose arms join into walls one block thick along a cluster.
        const int left = cluster.height - std::abs(x - middle.x) - std::abs(z - middle.z);
        if (left >= 0) {
            columns.append(squareOf(chunk, cluster, {x, middle.y, z}, reach, left));
        }
    }
    return columns;
}

void QcNetherColumns::build(QcChunk &chunk) const
{
    if (m_definitions.columns.isEmpty()) {
        return;
    }

    // Every column is found against the blocks before any is built, so the order of the clusters
    // does not matter and overlapping columns join.
    QList<Column> columns;
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            const std::shared_ptr<const Plan> clusters = planOf({chunk.pos().x + dx, chunk.pos().z + dz});
            for (const Cluster &cluster : *clusters) {
                columns.append(columnsOf(chunk, cluster));
            }
        }
    }
    for (const Column &column : std::as_const(columns)) {
        for (int y = column.start; y <= column.top; ++y) {
            chunk.setBlock(column.localX, y, column.localZ, column.block);
        }
    }
}
