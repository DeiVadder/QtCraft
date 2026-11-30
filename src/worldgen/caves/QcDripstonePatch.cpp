// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/caves/QcDripstonePatch.h"

#include <array>
#include <cstddef>
#include <optional>

namespace {

// The chances of the role model's pointed_dripstone. \qcshared
constexpr double tallerChance = 0.2;
constexpr double directionalSpread = 0.7;
constexpr double spreadRadius2 = 0.5;
constexpr double spreadRadius3 = 0.5;

// The four sides in the order of the role model (north, east, south, west).
constexpr std::array<QcBlockFace, 4> sides = {QcBlockFace::North, QcBlockFace::East, QcBlockFace::South, QcBlockFace::West};

// Which way a spike at `at` points: down from rock above, up from rock below, either when both.
std::optional<QcBlockFace> tipDirection(const QcDripstoneCanvas &canvas, QcBlockPos at, QcFeatureRandom &random)
{
    const bool above = canvas.isBase(at.offset(0, 1, 0));
    const bool below = canvas.isBase(at.offset(0, -1, 0));
    if (above && below) {
        return random.next() < 0.5 ? QcBlockFace::Down : QcBlockFace::Up;
    }
    if (above) {
        return QcBlockFace::Down;
    }
    if (below) {
        return QcBlockFace::Up;
    }
    return std::nullopt;
}

// The patch of the block of dripstone around `base` (createPatchOfDripstoneBlocks).
void patch(QcDripstoneCanvas &canvas, QcBlockPos base, QcFeatureRandom &random)
{
    canvas.replaceStone(base);
    for (const QcBlockFace side : sides) {
        if (random.next() > directionalSpread) {
            continue;
        }
        const QcBlockPos first = qcNeighbour(base, side);
        canvas.replaceStone(first);
        if (random.next() > spreadRadius2) {
            continue;
        }
        const QcBlockPos second = qcNeighbour(first, qcAllBlockFaces[static_cast<std::size_t>(random.between(0, qcBlockFaceCount - 1))]);
        canvas.replaceStone(second);
        if (random.next() > spreadRadius3) {
            continue;
        }
        canvas.replaceStone(qcNeighbour(second, qcAllBlockFaces[static_cast<std::size_t>(random.between(0, qcBlockFaceCount - 1))]));
    }
}

} // namespace

bool QcDripstonePatch::place(QcDripstoneCanvas &canvas, QcBlockPos origin, QcFeatureRandom &random)
{
    if (!canvas.isOpen(origin)) {
        return false;
    }
    const std::optional<QcBlockFace> towards = tipDirection(canvas, origin, random);
    if (!towards) {
        return false;
    }
    const QcBlockFace back = *towards == QcBlockFace::Up ? QcBlockFace::Down : QcBlockFace::Up;
    patch(canvas, qcNeighbour(origin, back), random);
    const bool taller = random.next() < tallerChance && canvas.isOpen(qcNeighbour(origin, *towards));
    canvas.growSpike(origin, *towards, taller ? 2 : 1, false);
    return true;
}
