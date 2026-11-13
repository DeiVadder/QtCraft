// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcChorusSketch.h"

#include "common/blockrules/QcBlockRules.h"

#include <array>
#include <cstdlib>
#include <utility>

namespace {

// The sides in the order the role model draws them from (Direction.Plane.HORIZONTAL).
constexpr std::array<QcBlockFace, 4> sides{QcBlockFace::North, QcBlockFace::East, QcBlockFace::South, QcBlockFace::West};
// The branches a flower or a storey of a generated plant tries at most, before the bonus of the
// ground or the first storey (the role model's nextInt(4)).
constexpr int branchChoices = 4;
// The stems of a generated column beyond the first (nextInt(4) + 1), and the storeys of branches.
// \qcshared
constexpr int columnChoices = 4;
constexpr int storeys = 4;
// The most stems below a flower that count, and the draws that let a column of them grow on.
// \qcshared
constexpr int countedStems = 4;
constexpr int rootedChoices = 5;
constexpr int floatingChoices = 4;

QcBlockFace drawnSide(const QcChorusSketch::Draw &draw)
{
    return sides[static_cast<std::size_t>(draw(static_cast<int>(sides.size())))];
}

} // namespace

QcChorusSketch::QcChorusSketch(Look look)
    : m_look(std::move(look))
{
}

QcChorusSketch::Cell QcChorusSketch::at(QcBlockPos pos) const
{
    const auto found = m_index.constFind(pos);
    return found != m_index.cend() ? m_grown.at(*found).cell : m_look(pos);
}

void QcChorusSketch::place(QcBlockPos pos, Cell cell, int age)
{
    const Grown grown{.pos = pos, .cell = cell, .age = age};
    const auto found = m_index.constFind(pos);
    if (found != m_index.cend()) {
        m_grown[*found] = grown;
        return;
    }
    m_index.insert(pos, m_grown.size());
    m_grown.append(grown);
}

bool QcChorusSketch::emptyAround(QcBlockPos pos, std::optional<QcBlockFace> except) const
{
    for (const QcBlockFace face : sides) {
        if (face != except && at(qcNeighbour(pos, face)) != Cell::Empty) {
            return false;
        }
    }
    return true;
}

QcChorusSketch::StemRun QcChorusSketch::stemBelow(QcBlockPos flower) const
{
    StemRun run{.height = 1, .rooted = false};
    for (int i = 0; i < countedStems; ++i) {
        const Cell cell = at(flower.offset(0, -(run.height + 1), 0));
        if (cell != Cell::Stem) {
            run.rooted = cell == Cell::Ground;
            break;
        }
        ++run.height;
    }
    return run;
}

bool QcChorusSketch::growsUp(QcBlockPos flower, StemRun stems, const Draw &draw) const
{
    const Cell below = at(flower.offset(0, -1, 0));
    if (below == Cell::Stem) {
        // A short column always grows on; a taller one less often, on the ground more often.
        return stems.height < 2 || stems.height <= draw(stems.rooted ? rootedChoices : floatingChoices);
    }
    return below == Cell::Ground || below == Cell::Empty;
}

void QcChorusSketch::growFlower(QcBlockPos flower, int age, const Draw &draw)
{
    const QcBlockPos above = flower.offset(0, 1, 0);
    if (age >= deadAge || !above.isInsideWorldHeight() || at(above) != Cell::Empty) {
        return;
    }

    const StemRun stems = at(flower.offset(0, -1, 0)) == Cell::Stem ? stemBelow(flower) : StemRun{};
    if (growsUp(flower, stems, draw) && emptyAround(above) && at(flower.offset(0, 2, 0)) == Cell::Empty) {
        place(flower, Cell::Stem);
        place(above, Cell::Flower, age);
        return;
    }
    if (age >= deadAge - 1) {
        place(flower, Cell::Flower, deadAge);
        return;
    }

    // Branches to the sides, each into a free cell over free air with nothing else beside it.
    const int branches = draw(branchChoices) + (stems.rooted ? 1 : 0);
    bool grew = false;
    for (int i = 0; i < branches; ++i) {
        const QcBlockFace face = drawnSide(draw);
        const QcBlockPos side = qcNeighbour(flower, face);
        if (at(side) == Cell::Empty && at(side.offset(0, -1, 0)) == Cell::Empty && emptyAround(side, QcBlockRules::opposite(face))) {
            place(side, Cell::Flower, age + 1);
            grew = true;
        }
    }
    if (grew) {
        place(flower, Cell::Stem);
    } else {
        place(flower, Cell::Flower, deadAge);
    }
}

void QcChorusSketch::growPlant(QcBlockPos origin, const Draw &draw, int spread)
{
    place(origin, Cell::Stem);
    growBranch(origin, draw, origin, spread, 0);
}

void QcChorusSketch::growBranch(QcBlockPos branch, const Draw &draw, QcBlockPos origin, int spread, int storey)
{
    const int height = draw(columnChoices) + 1 + (storey == 0 ? 1 : 0);
    for (int j = 1; j <= height; ++j) {
        // A column that would touch something beside it ends without a flower.
        const QcBlockPos stem = branch.offset(0, j, 0);
        if (!emptyAround(stem)) {
            return;
        }
        place(stem, Cell::Stem);
    }

    const QcBlockPos top = branch.offset(0, height, 0);
    bool grew = false;
    if (storey < storeys) {
        const int branches = draw(branchChoices) + (storey == 0 ? 1 : 0);
        for (int i = 0; i < branches; ++i) {
            const QcBlockFace face = drawnSide(draw);
            const QcBlockPos side = qcNeighbour(top, face);
            const bool near = std::abs(side.x - origin.x) < spread && std::abs(side.z - origin.z) < spread;
            if (near && at(side) == Cell::Empty && at(side.offset(0, -1, 0)) == Cell::Empty
                && emptyAround(side, QcBlockRules::opposite(face))) {
                grew = true;
                place(side, Cell::Stem);
                growBranch(side, draw, origin, spread, storey + 1);
            }
        }
    }
    if (!grew) {
        place(top, Cell::Flower, deadAge);
    }
}
