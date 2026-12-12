// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/blending/QcStandingMoves.h"

#include "common/geometry/QcBlockPos.h"


namespace {

// The six neighbours of a block.
constexpr std::array<std::array<int, 3>, 6> faces{{{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}}};

} // namespace

QcStandingMoves::QcStandingMoves(const QcBlendSources &sources, const QcBlendGrid &grid)
    : m_sources(sources)
    , m_grid(grid)
{
}

const QcColumnShape *QcStandingMoves::shapeOf(bool newer, int x, int z) const
{
    const QcBlockPos pos{x, 0, z};
    const auto source = m_sources.constFind(pos.chunk());
    if (source == m_sources.cend()) {
        return nullptr;
    }
    return &(newer ? source->newerShape : source->olderShape)->column(pos.localX(), pos.localZ());
}

std::optional<int> QcStandingMoves::target(bool newer, int x, int z, int y) const
{
    const QcBlendGrid::Cell *cell = m_grid.cell(x, z);
    const QcColumnShape *shape = shapeOf(newer, x, z);
    if (cell == nullptr || shape == nullptr) {
        return std::nullopt;
    }
    if (cell->whole) {
        return cell->newerSurface == newer ? std::optional<int>{y} : std::nullopt;
    }
    const Move own{cell->newerSurface == newer, cell->height - shape->ground};
    const bool standing = y <= shape->ground + shape->stack;
    if (!standing && y == shape->water + 1) {
        // On the water: a lily pad goes where the water goes.
        return own.kept && cell->water >= 0 ? std::optional<int>{cell->water + 1} : std::nullopt;
    }
    const Move move = shape->isRoot() || !standing ? crownMove(newer, x, z) : own;
    const int to = y + move.shift;
    if (!move.kept || to <= cell->height || to >= QcWorld::worldHeight) {
        return std::nullopt;
    }
    // Water plants stay in water, the others out of it.
    const bool wasInWater = y <= shape->water;
    const bool isInWater = to <= cell->water;
    return wasInWater == isInWater ? std::optional<int>{to} : std::nullopt;
}

bool QcStandingMoves::staysAttached(bool newer, int x, int z, std::pair<int, int> fromTo) const
{
    const auto [from, to] = fromTo;
    const QcBlendGrid::Cell &cell = *m_grid.cell(x, z);
    // On the ground, or a lily pad on the water as in its version.
    if (to == cell.height + 1 || (from == shapeOf(newer, x, z)->water + 1 && to == cell.water + 1)) {
        return true;
    }
    for (const auto &[stepX, stepY, stepZ] : faces) {
        const QcBlendGrid::Cell *next = m_grid.cell(x + stepX, z + stepZ);
        const QcColumnShape *shape = shapeOf(newer, x + stepX, z + stepZ);
        if (next == nullptr || shape == nullptr || (stepY == 0 && isSolidGround(x + stepX, z + stepZ, to))) {
            return true;
        }
        const std::optional<bool> filled = shape->isFilled(from + stepY);
        if (!filled) {
            return true;
        }
        if (!*filled) {
            continue;
        }
        const bool above = from + stepY > shape->ground;
        if (above && target(newer, x + stepX, z + stepZ, from + stepY) == std::optional<int>{to + stepY}) {
            return true;
        }
    }
    return false;
}

bool QcStandingMoves::isSolidGround(int x, int z, int y) const
{
    const QcBlendGrid::Cell &cell = *m_grid.cell(x, z);
    if (y > cell.height) {
        return false;
    }
    // As QcBlendedChunk writes the ground: caves of a version, sealed beside the water.
    if (cell.whole) {
        const bool sealed = y >= cell.sealedFrom && y <= cell.sealedTo;
        // Above the blocks the shape records it holds no ground.
        return sealed || shapeOf(cell.newerSurface, x, z)->isFilled(y).value_or(false);
    }
    if (y > cell.height - QcBlendGrid::surfaceLayers || y >= cell.sealedFrom) {
        return true;
    }
    const QcColumnShape &under = *shapeOf(cell.share >= 0.5F, x, z);
    // Below the ground the shape always knows; the default never applies.
    return y > under.ground - QcBlendGrid::surfaceLayers || under.isFilled(y).value_or(true);
}

QcStandingMoves::Move QcStandingMoves::crownMove(bool newer, int x, int z) const
{
    QHash<std::pair<int, int>, Move> &known = m_crowns[newer ? 1 : 0];
    if (const auto found = known.constFind({x, z}); found != known.cend()) {
        return *found;
    }
    const QcBlendGrid::Cell &own = *m_grid.cell(x, z);
    Move move{own.newerSurface == newer, own.height - shapeOf(newer, x, z)->ground};
    const std::optional<QcChunkShape::Root> root = QcBlendGrid::nearestRoot(m_sources, newer, x, z);
    if (const QcBlendGrid::Cell *trunk = root ? m_grid.cell(root->x, root->z) : nullptr; root && trunk != nullptr) {
        // A tree of dry land does not stand in the water the blend put there.
        const bool chosen = trunk->newerSurface == newer || trunk->keepsTree(newer);
        move = {chosen && trunk->water < 0, trunk->height - root->ground};
    }
    known.insert({x, z}, move);
    return move;
}
