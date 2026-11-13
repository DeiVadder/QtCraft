// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndRockGrid.h"

#include "common/core/QcIntMath.h"
#include "worldgen/end/QcEndIslandField.h"

namespace {

constexpr int width = QcEndDensity::cellWidth;
constexpr int height = QcEndDensity::cellHeight;
// The density of the blocks outside the corner levels and of an empty column.
constexpr double air = -1.0;

// The value a share `t` of the way from `a` to `b`, written out so every compiler rounds alike.
double blend(double t, double a, double b)
{
    return a + t * (b - a);
}

// Where the column `x` lies between the corners `x8` and `x8 + 1`: 0 to 7/8, exact.
double shareOf(int x, int x8)
{
    return static_cast<double>(x - x8 * width) / width;
}

} // namespace

double QcEndRockColumn::densityAt(int y) const
{
    const std::optional<QcEndDensity::Levels> &corners = levels();
    if (!corners.has_value() || y < QcEndDensity::lowestY || y >= QcEndDensity::highestY) {
        return air;
    }
    const int above = y - QcEndDensity::lowestY;
    const auto level = static_cast<std::size_t>(above / height);
    const double share = static_cast<double>(above % height) / height;
    return blend(share, (*corners)[level], (*corners)[level + 1]);
}

std::optional<QcEndColumn> QcEndRockColumn::topRun() const
{
    if (isEmpty()) {
        return std::nullopt;
    }
    int top = QcEndDensity::highestY;
    while (top > QcEndDensity::lowestY && !solidAt(top - 1)) {
        --top;
    }
    if (top == QcEndDensity::lowestY) {
        return std::nullopt;
    }
    int bottom = top - 1;
    while (solidAt(bottom - 1)) {
        --bottom;
    }
    return QcEndColumn{bottom, top};
}

QcEndRockGrid::QcEndRockGrid(const QcEndDensity &density, const QcEndIslandField &field, QcXzRect blocks)
    : m_minX8(qcFloorDiv(blocks.minX, width))
    , m_minZ8(qcFloorDiv(blocks.minZ, width))
    , m_width(qcFloorDiv(blocks.maxX, width) + 2 - m_minX8)
{
    const int rows = qcFloorDiv(blocks.maxZ, width) + 2 - m_minZ8;
    // The island values first: where none may hold rock, no noise at all.
    QList<double> values;
    values.reserve(qsizetype{rows} * m_width);
    bool rock = false;
    for (int z8 = m_minZ8; z8 < m_minZ8 + rows; ++z8) {
        for (int x8 = m_minX8; x8 < m_minX8 + m_width; ++x8) {
            values.append(field.heightAt(x8, z8));
            rock = rock || QcEndDensity::mayHoldRock(values.constLast());
        }
    }
    if (!rock) {
        return;
    }
    m_corners.reserve(values.size());
    for (qsizetype i = 0; i < values.size(); ++i) {
        const int x8 = m_minX8 + static_cast<int>(i % m_width);
        const int z8 = m_minZ8 + static_cast<int>(i / m_width);
        m_corners.append(density.cornerAt(values.at(i), x8 * width, z8 * width));
    }
}

QcEndRockColumn QcEndRockGrid::columnAt(int x, int z) const
{
    if (isEmpty()) {
        return {};
    }
    const int x8 = qcFloorDiv(x, width);
    const int z8 = qcFloorDiv(z, width);
    const double tx = shareOf(x, x8);
    const double tz = shareOf(z, z8);
    const QcEndDensity::Levels &northWest = corner(x8, z8);
    const QcEndDensity::Levels &northEast = corner(x8 + 1, z8);
    const QcEndDensity::Levels &southWest = corner(x8, z8 + 1);
    const QcEndDensity::Levels &southEast = corner(x8 + 1, z8 + 1);
    QcEndDensity::Levels levels{};
    for (std::size_t i = 0; i < levels.size(); ++i) {
        const double north = blend(tx, northWest[i], northEast[i]);
        const double south = blend(tx, southWest[i], southEast[i]);
        levels[i] = blend(tz, north, south);
    }
    return QcEndRockColumn(levels);
}

const QcEndDensity::Levels &QcEndRockGrid::corner(int x8, int z8) const
{
    return m_corners.at(qsizetype{z8 - m_minZ8} * m_width + x8 - m_minX8);
}
