// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/vegetation/QcAzaleaCrown.h"

#include "worldgen/terrain/QcNoise.h"
#include "worldgen/vegetation/QcTreeLayout.h"

#include <QList>

#include <algorithm>
#include <array>

namespace QcAzaleaCrown {

namespace {

// A whole number in [0, bound) from the random value of `pos` in draw `draw` of `seed`.
int drawn(quint64 seed, QcBlockPos pos, int draw, int bound)
{
    const double value = qcPositionRandom(qcMixSeed(seed, static_cast<quint64>(draw) + 0x4A2Eu), pos.x, pos.y, pos.z);
    return std::min(bound - 1, static_cast<int>(value * bound));
}

// The role model's random spread foliage around one trunk block: offsets of nextInt(3) -
// nextInt(3) sideways and nextInt(2) - nextInt(2) up and down, one in four leaves flowering.
void spreadLeaves(const QcTreeShape::Params &params, QcBlockPos attachment, quint64 seed, QcTreeLayout &layout)
{
    for (int attempt = 0; attempt < leafAttempts; ++attempt) {
        const int draw = attempt * 7;
        const int dx = drawn(seed, attachment, draw, 3) - drawn(seed, attachment, draw + 1, 3);
        const int dy = drawn(seed, attachment, draw + 2, 2) - drawn(seed, attachment, draw + 3, 2);
        const int dz = drawn(seed, attachment, draw + 4, 3) - drawn(seed, attachment, draw + 5, 3);
        const bool flowering = params.flowering != qcAirBlockId && drawn(seed, attachment, draw + 6, 4) == 0;
        layout.leaf(attachment.offset(dx, dy, dz), flowering ? params.flowering : params.leaves, false);
    }
}

} // namespace

void build(const QcTreeShape::Params &params, QcBlockPos base, int trunkHeight, quint64 seed, QcTreeLayout &layout)
{
    // The bending trunk (the role model's BendingTrunkPlacer): upright, the top block by chance
    // a step to the side, then two or three blocks above it leaning further that way.
    static constexpr std::array<std::pair<int, int>, 4> sides{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};
    const auto [stepX, stepZ] = sides[static_cast<std::size_t>(drawn(seed, base, 0, 4))];
    const int bendAt = trunkHeight + drawn(seed, base, 1, 2);
    const int bendLength = 1 + drawn(seed, base, 2, 2);

    QList<QcBlockPos> attachments;
    QcBlockPos pos = base;
    for (int i = 0; i < trunkHeight; ++i) {
        if (i + 1 >= bendAt) {
            pos = pos.offset(stepX, 0, stepZ);
        }
        const QcBlockPos log = pos.offset(0, i, 0);
        layout.log(log, params.trunk, false);
        if (i >= firstLeafHeight) {
            attachments.append(log);
        }
    }
    QcBlockPos tip = pos.offset(0, trunkHeight, 0);
    for (int j = 0; j <= bendLength; ++j) {
        layout.log(tip, params.trunk, false);
        attachments.append(tip);
        tip = tip.offset(stepX, 0, stepZ);
    }

    for (const QcBlockPos &attachment : std::as_const(attachments)) {
        spreadLeaves(params, attachment, seed, layout);
    }
}

} // namespace QcAzaleaCrown
