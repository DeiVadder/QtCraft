// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndGateways.h"

#include "worldgen/terrain/QcNoise.h"

#include <QRandomGenerator>

#include <array>
#include <cmath>
#include <cstdlib>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

// The spots as the role model works them out with its table of sines (Mth.cos, Mth.sin), written
// out so that no platform's rounding moves one.
constexpr std::array<std::pair<int, int>, QcEndGateways::count> spots{{{96, 0},
                                                                       {91, 29},
                                                                       {77, 56},
                                                                       {56, 77},
                                                                       {29, 91},
                                                                       {0, 96},
                                                                       {-30, 91},
                                                                       {-57, 77},
                                                                       {-78, 56},
                                                                       {-92, 29},
                                                                       {-96, 0},
                                                                       {-92, -30},
                                                                       {-78, -57},
                                                                       {-57, -78},
                                                                       {-30, -92},
                                                                       {0, -96},
                                                                       {29, -92},
                                                                       {56, -78},
                                                                       {77, -57},
                                                                       {91, -30}}};

// The cell (dx, dy, dz) of a gateway's frame round its middle: the gateway, bedrock or air.
enum class Cell { Gateway, Bedrock, Air };

Cell cellOf(int dx, int dy, int dz)
{
    const bool middle = dx == 0 && dz == 0;
    if (dy == 0) {
        return middle ? Cell::Gateway : Cell::Air;
    }
    if (std::abs(dy) == 2) {
        return middle ? Cell::Bedrock : Cell::Air;
    }
    // One above and one below: a cross of bedrock.
    return dx == 0 || dz == 0 ? Cell::Bedrock : Cell::Air;
}

// One layer of an end island of radius `r` round `middle`: the cells with dx² + dz² ≤ (r + 1)².
QList<QcPlacedBlock> islandLayer(QcBlockPos middle, double r, QcBlockId stone)
{
    QList<QcPlacedBlock> blocks;
    const int reach = static_cast<int>(std::ceil(r));
    for (int dx = -reach; dx <= reach; ++dx) {
        for (int dz = -reach; dz <= reach; ++dz) {
            if (dx * dx + dz * dz <= (r + 1.0) * (r + 1.0)) {
                blocks.append({middle.offset(dx, 0, dz), stone});
            }
        }
    }
    return blocks;
}

} // namespace

QcBlockPos QcEndGateways::spot(int index)
{
    const auto [x, z] = spots[static_cast<std::size_t>(((index % count) + count) % count)];
    return {x, height, z};
}

QList<QcBlockPos> QcEndGateways::order(quint64 seed)
{
    QList<QcBlockPos> order;
    for (int i = 0; i < count; ++i) {
        order.append(spot(i));
    }
    const quint64 salted = qcMixSeed(seed, qcNameSalt(u"qtcraft:end_gateways"_s));
    for (int i = count - 1; i > 0; --i) {
        const auto j = static_cast<qsizetype>(qcMixSeed(salted, static_cast<quint64>(i)) % static_cast<quint64>(i + 1));
        order.swapItemsAt(i, j);
    }
    return order;
}

QList<QcPlacedBlock> QcEndGateways::frame(QcBlockPos at, QcBlockId gateway, QcBlockId bedrock)
{
    QList<QcPlacedBlock> blocks;
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) {
                const Cell cell = cellOf(dx, dy, dz);
                const QcBlockId block = cell == Cell::Gateway ? gateway : cell == Cell::Bedrock ? bedrock : qcAirBlockId;
                blocks.append({at.offset(dx, dy, dz), block});
            }
        }
    }
    return blocks;
}

QList<QcPlacedBlock> QcEndGateways::island(QcBlockPos top, quint64 seed, QcBlockId stone)
{
    QRandomGenerator random(static_cast<quint32>(qcMixSeed(seed, static_cast<quint64>(qcPositionRandom(seed, top.x, top.y, top.z) * 4294967296.0))));
    double r = 4.0 + random.bounded(3);
    QList<QcPlacedBlock> blocks;
    for (int dy = 0; r > 0.5; --dy) {
        blocks.append(islandLayer(top.offset(0, dy, 0), r, stone));
        r -= random.bounded(2) + 0.5;
    }
    return blocks;
}
