// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndSmallIslands.h"

#include "common/core/QcWorldConstants.h"
#include "worldgen/terrain/QcNoise.h"

#include <cmath>
#include <cstdlib>

using namespace Qt::StringLiterals;

namespace {

// One chunk in this many of the biome gets islands; a second one comes with this chance.
// \qcshared
constexpr int oneChunkIn = 14;
constexpr int secondIn = 4;
// The heights of an island's top layer, both inclusive. \qcshared
constexpr int lowestTop = 55;
constexpr int highestTop = 70;
// The smallest starting radius and how many more it may get; the layers end at this radius.
// \qcshared
constexpr int smallestRadius = 4;
constexpr int radiusChoices = 3;
constexpr int lastHalves = 1;
static_assert(QcEndSmallIslands::reach == smallestRadius + radiusChoices - 1);

// The islands of one chunk, drawn one number after another from its seed (stateless mixing per
// draw).
class IslandDraws
{
public:
    explicit IslandDraws(quint64 seed)
        : m_seed(seed)
    {
    }

    // A number from 0 to below `bound`.
    [[nodiscard]] int below(int bound) { return static_cast<int>(qcMixSeed(m_seed, ++m_drawn) % static_cast<quint64>(bound)); }

    // The next island of the chunk `pos`: its column, its height, then its radii.
    [[nodiscard]] QcEndSmallIsland island(QcChunkPos pos)
    {
        const int x = pos.x * QcWorld::chunkSize + below(QcWorld::chunkSize);
        const int z = pos.z * QcWorld::chunkSize + below(QcWorld::chunkSize);
        const int y = lowestTop + below(highestTop - lowestTop + 1);
        QcEndSmallIsland made{.top = {x, y, z}};
        // The role model draws the first radius, then after each layer how much it shrinks (0.5 or
        // 1.5). Counted in half blocks, so every radius is exact.
        for (int halves = 2 * (smallestRadius + below(radiusChoices)); halves > lastHalves; halves -= 2 * below(2) + 1) {
            made.radii.append(halves / 2.0);
        }
        return made;
    }

private:
    quint64 m_seed = 0;
    quint64 m_drawn = 0;
};

} // namespace

std::optional<QcEndColumn> QcEndSmallIsland::columnAt(int x, int z) const
{
    const int dx = x - top.x;
    const int dz = z - top.z;
    int layers = 0;
    // The layers narrow downwards: once a cell falls outside, it stays outside.
    for (const double radius : radii) {
        const double square = std::ceil(radius);
        if (std::abs(dx) > square || std::abs(dz) > square || dx * dx + dz * dz > (radius + 1.0) * (radius + 1.0)) {
            break;
        }
        ++layers;
    }
    if (layers == 0) {
        return std::nullopt;
    }
    return QcEndColumn{top.y - layers + 1, top.y + 1};
}

QcEndSmallIslands::QcEndSmallIslands(quint64 seed)
    : m_seed(qcMixSeed(seed, qcNameSalt(u"qtcraft:end_small_islands"_s)))
{
}

QList<QcEndSmallIsland> QcEndSmallIslands::inChunk(QcChunkPos pos) const
{
    IslandDraws draws(qcMixSeed(m_seed, qcMixSeed(static_cast<quint64>(static_cast<qint64>(pos.x)), static_cast<quint64>(static_cast<qint64>(pos.z)))));
    QList<QcEndSmallIsland> islands;
    if (draws.below(oneChunkIn) != 0) {
        return islands;
    }
    const int count = draws.below(secondIn) == 0 ? 2 : 1;
    for (int i = 0; i < count; ++i) {
        islands.append(draws.island(pos));
    }
    return islands;
}
