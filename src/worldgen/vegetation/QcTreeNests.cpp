// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/vegetation/QcTreeNests.h"

#include "common/world/QcChunk.h"
#include "common/world/QcGeneratorVersion.h"
#include "worldgen/terrain/QcNoise.h"

#include <QHash>

#include <algorithm>
#include <array>

// Nests change what a version generates, so only an open version may bring them (decision E-922);
// the release that freezes version 4 drops this check with the nests' last changes.
static_assert(QcTreeNests::firstVersion > QcGeneratorVersion::lastFrozen);

namespace QcTreeNests {

bool chosen(double chance, quint64 featureSeed, QcBlockPos base)
{
    // Salted, so the roll does not follow the feature's density roll on the same column.
    constexpr quint64 nestSalt = 0x6265655F6E657374ULL;
    return chance > 0.0 && qcPositionRandom(featureSeed ^ nestSalt, base.x, base.y, base.z) < chance;
}

std::optional<QcBlockPos> spot(const QcTreeShape::Params &params, QcBlockPos base, double random, quint64 seed)
{
    if (params.nest == qcAirBlockId || params.type != QcFeatureDefinition::Type::Tree) {
        return std::nullopt;
    }

    // What the tree takes, and the height of its lowest leaves and its top log.
    QHash<QcBlockPos, QcBlockId> tree;
    std::optional<int> lowestLeaves;
    int top = base.y;
    QcTreeShape::build(params, base, random, seed, [&](QcBlockPos pos, QcBlockId block, bool) {
        tree.insert(pos, block);
        if (block == params.leaves) {
            lowestLeaves = std::min(lowestLeaves.value_or(pos.y), pos.y);
        } else if (pos.x == base.x && pos.z == base.z) {
            top = std::max(top, pos.y);
        }
        return true;
    });

    // Just below the leaves, at least one above the ground block of the trunk (the role model's).
    const int pick = static_cast<int>(qcPositionRandom(seed, base.x, base.y, base.z) * 3.0);
    const int y = lowestLeaves ? std::max(*lowestLeaves - 1, base.y + 1) : std::min(base.y + 1 + pick, top);
    const std::array<QcBlockPos, 3> sides{QcBlockPos{base.x, y, base.z + 1}, QcBlockPos{base.x + 1, y, base.z}, QcBlockPos{base.x - 1, y, base.z}};
    const auto free = [&tree](QcBlockPos pos) { return !tree.contains(pos) && !tree.contains(pos.offset(0, 0, 1)); };
    const int first = static_cast<int>(qcPositionRandom(seed, base.x, y, base.z) * 3.0);
    for (int step = 0; step < 3; ++step) {
        const QcBlockPos side = sides[static_cast<std::size_t>((first + step) % 3)];
        if (free(side)) {
            return side;
        }
    }
    return std::nullopt;
}

bool placeInChunk(QcChunk &chunk, const QcTreeShape::Params &params, QcBlockPos base, double random, quint64 seed)
{
    const std::optional<QcBlockPos> nest = spot(params, base, random, seed);
    if (!nest || nest->chunk() != chunk.pos() || nest->y < 0 || nest->y >= QcWorld::worldHeight) {
        return false;
    }
    const int lx = nest->localX();
    const int lz = nest->localZ();
    if (chunk.block(lx, nest->y, lz) != qcAirBlockId) {
        return false;
    }
    chunk.setBlock(lx, nest->y, lz, params.nest);
    return true;
}

} // namespace QcTreeNests
