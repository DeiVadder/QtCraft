// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/caves/QcDripstoneCluster.h"

#include <QtGlobal>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace {

using Column = QcDripstoneCanvas::Column;

// The ranges of the role model's dripstone_cluster. \qcshared
constexpr int minHeight = 3;
constexpr int maxHeight = 6;
constexpr int maxHeightDifference = 1;
constexpr double heightDeviation = 3.0;
constexpr int minLayer = 2;
constexpr int maxLayer = 4;
constexpr double minDensity = 0.3;
constexpr double maxDensity = 0.7;
constexpr double wetnessMean = 0.3;
constexpr double wetnessDeviation = 0.1;
constexpr double minWetness = 0.1;
constexpr double maxWetness = 0.9;
constexpr double edgeChance = 0.1;
constexpr int edgeReach = 3;
constexpr int centreReach = 8;

// What one cluster draws once: the longest spike, its wetness and density; and its middle.
struct Cluster
{
    int centreX = 0;
    int centreZ = 0;
    int height = 0;
    double wetness = 0.0;
    double density = 0.0;
};

// The chance of a spike in a column `dx`, `dz` from the middle of a cluster of radii `radiusX`,
// `radiusZ`: 1 inside, falling to edgeChance at its edge (getChanceOfStalagmiteOrStalactite).
double columnChance(int radiusX, int radiusZ, int dx, int dz)
{
    const int fromEdge = std::min(radiusX - std::abs(dx), radiusZ - std::abs(dz));
    const double share = std::clamp(static_cast<double>(fromEdge) / edgeReach, 0.0, 1.0);
    return edgeChance + share * (1.0 - edgeChance);
}

// The length of a spike up to `longest` in a column `dx`, `dz` from the middle: none with the
// density's chance, else about half of it in the middle and shorter outside (getDripstoneHeight).
int spikeLength(QcFeatureRandom &random, int dx, int dz, double density, int longest)
{
    if (random.next() > density) {
        return 0;
    }
    const double share = std::clamp(static_cast<double>(std::abs(dx) + std::abs(dz)) / centreReach, 0.0, 1.0);
    const double mean = (1.0 - share) * longest / 2.0;
    return static_cast<int>(random.clampedNormal(mean, heightDeviation, 0.0, longest));
}

// Whether the floor cell `at` takes a pool: rock or water beside and below it, no water above
// (canPlacePool).
bool takesPool(const QcDripstoneCanvas &canvas, QcBlockPos at)
{
    if (canvas.isWater(at) || !canvas.isStone(at) || canvas.isWater(at.offset(0, 1, 0))) {
        return false;
    }
    const auto holds = [&canvas](QcBlockPos cell) { return canvas.isStone(cell) || canvas.isWater(cell); };
    static constexpr std::array<std::array<int, 2>, 4> sides = {{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};
    return std::ranges::all_of(sides, [&](const std::array<int, 2> &side) { return holds(at.offset(side[0], 0, side[1])); })
           && holds(at.offset(0, -1, 0));
}

// The layer of the block of dripstone from `at` towards `step` (replaceBlocksWithDripstoneBlocks).
void layer(QcDripstoneCanvas &canvas, QcBlockPos at, int thickness, int step)
{
    for (int index = 0; index < thickness; ++index) {
        if (!canvas.replaceStone(at.offset(0, step * index, 0))) {
            return;
        }
    }
}

// The lengths of the stalactite and the stalagmite of a column.
struct Lengths
{
    int down = 0;
    int up = 0;
};

// The lengths shortened where the spikes would overlap: they meet at a cell between them.
Lengths fitted(QcFeatureRandom &random, Lengths lengths, int floor, int ceiling)
{
    if (ceiling - lengths.down > floor + lengths.up) {
        return lengths;
    }
    const int low = std::max(ceiling - lengths.down, floor + 1);
    const int high = std::min(floor + lengths.up, ceiling - 1);
    const int meet = random.between(low, high + 1);
    return {.down = ceiling - meet, .up = meet - 1 - floor};
}

void placeColumn(QcDripstoneCanvas &canvas, QcFeatureRandom &random, QcBlockPos at, const Cluster &cluster, double chance)
{
    const std::optional<Column> scanned = canvas.scan(at, QcDripstoneCluster::searchRange, QcDripstoneCanvas::Edge::Solid);
    if (!scanned || (!scanned->floor && !scanned->ceiling)) {
        return;
    }
    const std::optional<int> ceiling = scanned->ceiling;
    std::optional<int> floor = scanned->floor;
    if (random.next() < cluster.wetness && floor && takesPool(canvas, {at.x, *floor, at.z})) {
        canvas.setWater({at.x, *floor, at.z});
        floor = *floor - 1;
    }

    const int dx = at.x - cluster.centreX;
    const int dz = at.z - cluster.centreZ;
    Lengths lengths;
    if (random.next() < chance && ceiling && !canvas.isLava({at.x, *ceiling, at.z})) {
        layer(canvas, {at.x, *ceiling, at.z}, random.between(minLayer, maxLayer), 1);
        const int longest = floor ? std::min(cluster.height, *ceiling - *floor) : cluster.height;
        lengths.down = spikeLength(random, dx, dz, cluster.density, longest);
    }
    if (random.next() < chance && floor && !canvas.isLava({at.x, *floor, at.z})) {
        layer(canvas, {at.x, *floor, at.z}, random.between(minLayer, maxLayer), -1);
        lengths.up = ceiling ? std::max(0, lengths.down + random.between(-maxHeightDifference, maxHeightDifference))
                             : spikeLength(random, dx, dz, cluster.density, cluster.height);
    }
    if (ceiling && floor) {
        lengths = fitted(random, lengths, *floor, *ceiling);
    }

    const bool full = scanned->floor && scanned->ceiling && lengths.down + lengths.up == *scanned->ceiling - *scanned->floor - 1;
    const bool merge = random.next() < 0.5 && lengths.down > 0 && lengths.up > 0 && full;
    if (ceiling) {
        canvas.growSpike({at.x, *ceiling - 1, at.z}, QcBlockFace::Down, lengths.down, merge);
    }
    if (floor) {
        canvas.growSpike({at.x, *floor + 1, at.z}, QcBlockFace::Up, lengths.up, merge);
    }
}

} // namespace

bool QcDripstoneCluster::place(QcDripstoneCanvas &canvas, QcBlockPos origin, QcFeatureRandom &random)
{
    if (!canvas.isOpen(origin)) {
        return false;
    }
    Cluster cluster;
    cluster.height = random.between(minHeight, maxHeight);
    cluster.wetness = random.clampedNormal(wetnessMean, wetnessDeviation, minWetness, maxWetness);
    cluster.density = random.uniform(minDensity, maxDensity);
    const int radiusX = std::min(random.between(minRadius, roleModelMaxRadius), maxRadius);
    const int radiusZ = std::min(random.between(minRadius, roleModelMaxRadius), maxRadius);

    // The middle moves away from the chunk's edges so the cluster fits.
    cluster.centreX = std::clamp(origin.x, radiusX, QcWorld::chunkSize - 1 - radiusX);
    cluster.centreZ = std::clamp(origin.z, radiusZ, QcWorld::chunkSize - 1 - radiusZ);
    for (int dx = -radiusX; dx <= radiusX; ++dx) {
        for (int dz = -radiusZ; dz <= radiusZ; ++dz) {
            const QcBlockPos at{cluster.centreX + dx, origin.y, cluster.centreZ + dz};
            placeColumn(canvas, random, at, cluster, columnChance(radiusX, radiusZ, dx, dz));
        }
    }
    return true;
}
