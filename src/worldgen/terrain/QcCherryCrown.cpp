// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcCherryCrown.h"

#include "worldgen/terrain/QcNoise.h"
#include "worldgen/terrain/QcTreeLayout.h"

#include <QList>
#include <QSet>

#include <algorithm>
#include <array>
#include <cstdlib>

namespace {

// The role model's cherry tree (Java 1.21, TreeFeatures.CHERRY): CherryTrunkPlacer(7, 1, 0,
// branch count 1, 2 or 3 alike, branch length 2–4, branch start 4 or 3 below the top, the end 1 or
// 0 below it) and CherryFoliagePlacer(radius 4, offset 0, height 5, holes 0.25 in the wide bottom
// row and 0.25 at the corners, hanging leaves 1/6, their extension 1/3).
constexpr int branchLengthMin = 2;
constexpr int branchLengthMax = 4;
constexpr int firstBranchFromTopMin = -4;
constexpr int firstBranchFromTopMax = -3;
// The second branch starts 4 below the top (the first's range less its highest value).
constexpr int secondBranchFromTop = -4;
constexpr int branchEndFromTopMin = -1;
constexpr int branchEndFromTopMax = 0;
// The foliage radius less one: the widest rows reach three blocks from the centre.
constexpr int crownRadius = 3;
constexpr double wideBottomHoleChance = 0.25;
constexpr double cornerHoleChance = 0.25;
constexpr double hangingChance = 1.0 / 6.0;
constexpr double hangingExtensionChance = 1.0 / 3.0;
// Hanging leaves stay nearer than this (Manhattan) to the cell below a crown's centre.
constexpr int hangingDistance = 7;
// A branch reaches its end in fewer steps than this.
constexpr int longestBranch = 32;

constexpr quint64 drawSalt = 0xC4E77ED7A5ULL;
constexpr quint64 crownSalt = 0xC4E77EC70ULL;

// North, east, south and west.
constexpr std::array<std::pair<int, int>, 4> sides{{{0, -1}, {1, 0}, {0, 1}, {-1, 0}}};

int manhattan(QcBlockPos a, QcBlockPos b)
{
    return std::abs(a.x - b.x) + std::abs(a.y - b.y) + std::abs(a.z - b.z);
}

// The random draws of one tree, one after the other, as the role model draws them.
class Draws
{
public:
    Draws(quint64 seed, QcBlockPos base)
        : m_seed(qcMixSeed(seed, drawSalt))
        , m_base(base)
    {
    }

    double next() { return qcPositionRandom(m_seed + m_count++, m_base.x, m_base.y, m_base.z); }

    // An even draw from `lowest` to `highest`, both included.
    int between(int lowest, int highest)
    {
        return lowest + std::min(highest - lowest, static_cast<int>(next() * (highest - lowest + 1)));
    }

private:
    quint64 m_seed = 0;
    QcBlockPos m_base;
    quint64 m_count = 0;
};

// The branches and crowns of one tree.
class Builder
{
public:
    Builder(const QcTreeShape::Params &params, QcBlockPos base, int treeHeight, quint64 seed, QcTreeLayout &layout)
        : m_params(params)
        , m_layout(layout)
        , m_base(base)
        , m_treeHeight(treeHeight)
        , m_seed(qcMixSeed(seed, crownSalt))
    {
    }

    // A branch leaving the trunk from the height `start` in the unit step `step` (x, z),
    // that first goes out one block (two when `extra`, or when it ends below its start); returns
    // the centre of its crown, one above its end.
    QcBlockPos branch(std::pair<int, int> step, int start, bool extra, Draws &draws);
    // The rest of a branch from `from` to `end`: logs up (or down) or out along `step`.
    void climb(QcBlockPos from, QcBlockPos end, std::pair<int, int> step, Draws &draws);
    // The crown around `centre`: rows of radius 1, 2, 3, 3, 2 from two above to two below it,
    // leaves hanging from the lower two.
    void crown(QcBlockPos centre);

private:
    // Whether `cell` of a row of `range`, `ay` above the crown's centre and `distance` (along x and
    // z) beside it, stays free.
    [[nodiscard]] bool skipped(QcBlockPos cell, int ay, std::pair<int, int> distance, int range) const;
    void row(QcBlockPos centre, int range, int dy);
    void hangBelow(QcBlockPos centre, int range, int dy);
    void hang(QcBlockPos cell, QcBlockPos limit);
    bool leaf(QcBlockPos pos);
    [[nodiscard]] double roll(QcBlockPos pos, quint64 salt) const { return qcPositionRandom(m_seed + salt, pos.x, pos.y, pos.z); }

    const QcTreeShape::Params &m_params;
    QcTreeLayout &m_layout;
    // The foot of the trunk and the height of the tree.
    QcBlockPos m_base;
    int m_treeHeight = 0;
    quint64 m_seed = 0;
    // The leaves this tree holds so far: hanging leaves hang only under them.
    QSet<QcBlockPos> m_leaves;
};

QcBlockPos Builder::branch(std::pair<int, int> step, int start, bool extra, Draws &draws)
{
    const auto [dx, dz] = step;
    const int endHeight = m_treeHeight - 1 + draws.between(branchEndFromTopMin, branchEndFromTopMax);
    const bool longer = extra || endHeight < start;
    const int length = draws.between(branchLengthMin, branchLengthMax) + (longer ? 1 : 0);
    const QcBlockPos end = m_base.offset(dx * length, endHeight, dz * length);
    const QcBlockId lying = dx != 0 ? m_params.trunkX : m_params.trunkZ;

    // Branch logs go in like the trunk, also through the leaves of a neighbour, so every crown
    // keeps the log it hangs from (leaf decay, QcPlantManager::leafReach).
    QcBlockPos at = m_base.offset(0, start, 0);
    for (int out = 0; out < (longer ? 2 : 1); ++out) {
        at = at.offset(dx, 0, dz);
        m_layout.log(at, lying, false);
    }

    climb(at, end, step, draws);
    return end.offset(0, 1, 0);
}

void Builder::climb(QcBlockPos from, QcBlockPos end, std::pair<int, int> step, Draws &draws)
{
    const auto [dx, dz] = step;
    const QcBlockId lying = dx != 0 ? m_params.trunkX : m_params.trunkZ;

    // Up (or down) or out towards the end, up the likelier the more of the way is height.
    QcBlockPos at = from;
    const int up = end.y > at.y ? 1 : -1;
    for (int steps = 0; at != end && steps < longestBranch; ++steps) {
        const double rise = static_cast<double>(std::abs(end.y - at.y)) / manhattan(at, end);
        const bool vertical = draws.next() < rise;
        at = vertical ? at.offset(0, up, 0) : at.offset(dx, 0, dz);
        m_layout.log(at, vertical ? m_params.trunk : lying, false);
    }
}

bool Builder::skipped(QcBlockPos cell, int ay, std::pair<int, int> distance, int range) const
{
    const auto [ax, az] = distance;
    if (ay == -1 && (ax == range || az == range) && roll(cell, 1) < wideBottomHoleChance) {
        return true;
    }

    const bool corner = ax == range && az == range;
    if (range > 2) {
        return corner || (ax + az > range * 2 - 2 && roll(cell, 2) < cornerHoleChance);
    }
    return corner && roll(cell, 2) < cornerHoleChance;
}

bool Builder::leaf(QcBlockPos pos)
{
    if (!m_layout.leaf(pos, m_params.leaves, false) && !m_leaves.contains(pos)) {
        return false;
    }
    m_leaves.insert(pos);
    return true;
}

void Builder::row(QcBlockPos centre, int range, int dy)
{
    for (int dx = -range; dx <= range; ++dx) {
        for (int dz = -range; dz <= range; ++dz) {
            const QcBlockPos cell = centre.offset(dx, dy, dz);
            if (!skipped(cell, dy, {std::abs(dx), std::abs(dz)}, range)) {
                static_cast<void>(leaf(cell));
            }
        }
    }
}

void Builder::hang(QcBlockPos cell, QcBlockPos limit)
{
    if (manhattan(cell, limit) >= hangingDistance || roll(cell, 3) >= hangingChance || !leaf(cell)) {
        return;
    }

    const QcBlockPos below = cell.offset(0, -1, 0);
    if (manhattan(below, limit) < hangingDistance && roll(below, 4) < hangingExtensionChance) {
        static_cast<void>(leaf(below));
    }
}

void Builder::hangBelow(QcBlockPos centre, int range, int dy)
{
    // Under the leaves of the row's rim, one cell down and now and then one more.
    const QcBlockPos limit = centre.offset(0, -1, 0);
    for (int dx = -range; dx <= range; ++dx) {
        for (int dz = -range; dz <= range; ++dz) {
            const bool rim = std::abs(dx) == range || std::abs(dz) == range;
            const QcBlockPos above = centre.offset(dx, dy, dz);
            if (rim && m_leaves.contains(above)) {
                hang(above.offset(0, -1, 0), limit);
            }
        }
    }
}

void Builder::crown(QcBlockPos centre)
{
    row(centre, crownRadius - 2, 2);
    row(centre, crownRadius - 1, 1);
    row(centre, crownRadius, 0);
    row(centre, crownRadius, -1);
    hangBelow(centre, crownRadius, -1);
    row(centre, crownRadius - 1, -2);
    hangBelow(centre, crownRadius - 1, -2);
}

} // namespace

namespace QcCherryCrown {

void build(const QcTreeShape::Params &params, QcBlockPos base, int treeHeight, quint64 seed, QcTreeLayout &layout)
{
    Draws draws(seed, base);
    const int first = std::max(0, treeHeight - 1 + draws.between(firstBranchFromTopMin, firstBranchFromTopMax));
    int second = std::max(0, treeHeight - 1 + secondBranchFromTop);
    if (second >= first) {
        ++second;
    }
    const int branches = draws.between(1, 3);

    // Three branches: the trunk goes on to the top and carries a crown of its own.
    const int trunkHeight = branches == 3 ? treeHeight : (branches == 2 ? std::max(first, second) + 1 : first + 1);
    for (int dy = 0; dy < trunkHeight; ++dy) {
        layout.log(base.offset(0, dy, 0), params.trunk, false);
    }

    Builder builder(params, base, treeHeight, seed, layout);
    QList<QcBlockPos> crowns;
    if (branches == 3) {
        crowns.append(base.offset(0, trunkHeight, 0));
    }
    const auto [dx, dz] = sides[static_cast<std::size_t>(draws.between(0, 3))];
    crowns.append(builder.branch({dx, dz}, first, first < trunkHeight - 1, draws));
    if (branches >= 2) {
        crowns.append(builder.branch({-dx, -dz}, second, second < trunkHeight - 1, draws));
    }
    for (const QcBlockPos &centre : std::as_const(crowns)) {
        builder.crown(centre);
    }
}

} // namespace QcCherryCrown
