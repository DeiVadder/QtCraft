// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndIslandField.h"

#include "common/core/QcIntMath.h"
#include "worldgen/terrain/QcSimplexNoise.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

// Below this noise a cell beyond the empty ring bears an island.
constexpr double islandNoise = -0.9;
// The side of a point of the island grid and of a cell, in blocks. \qcshared
constexpr int pointBlocks = 8;
constexpr int pointsPerCell = 2;

// The cell of the point x8 (rounded towards zero, as the role model divides).
int cellOf(int point)
{
    return point / pointsPerCell;
}

// The cells whose islands reach a point of the grid at the columns `blocks`.
QcXzRect cellsAround(QcXzRect blocks)
{
    const int reach = QcEndIslandField::reach;
    return {cellOf(qcFloorDiv(blocks.minX, pointBlocks)) - reach, cellOf(qcFloorDiv(blocks.minZ, pointBlocks)) - reach,
            cellOf(qcFloorDiv(blocks.maxX, pointBlocks) + 1) + reach, cellOf(qcFloorDiv(blocks.maxZ, pointBlocks) + 1) + reach};
}

// Whether the cell lies beyond the empty ring around the main island.
bool beyondTheRing(int o, int p)
{
    constexpr qint64 ring = qint64{QcEndIslandField::emptyCells} * QcEndIslandField::emptyCells;
    return qint64{o} * o + qint64{p} * p > ring;
}

// Whether the cells lie wholly within the empty ring: their farthest corner from the middle decides.
bool withinTheRing(QcXzRect cells)
{
    const int farX = std::max(std::abs(cells.minX), std::abs(cells.maxX));
    const int farZ = std::max(std::abs(cells.minZ), std::abs(cells.maxZ));
    return !beyondTheRing(farX, farZ);
}

} // namespace

QcEndIslandField::QcEndIslandField(const QcSimplexNoise &noise, QcXzRect blocks)
    : m_cells(cellsAround(blocks))
{
    if (withinTheRing(m_cells)) {
        return;
    }
    m_rows.resize(static_cast<std::size_t>(qint64{m_cells.maxZ} - m_cells.minZ + 1));
    for (int p = m_cells.minZ; p <= m_cells.maxZ; ++p) {
        std::vector<int> &row = m_rows[static_cast<std::size_t>(p - m_cells.minZ)];
        for (int o = m_cells.minX; o <= m_cells.maxX; ++o) {
            if (beyondTheRing(o, p) && noise.noise2(o, p) < islandNoise) {
                row.push_back(o);
            }
        }
        m_count += static_cast<int>(row.size());
    }
}

const std::vector<int> *QcEndIslandField::rowAt(int p) const
{
    if (m_rows.empty() || p < cells().minZ || p > cells().maxZ) {
        return nullptr;
    }
    return &m_rows[static_cast<std::size_t>(p - cells().minZ)];
}

bool QcEndIslandField::bearsIsland(int o, int p) const
{
    const std::vector<int> *row = rowAt(p);
    return row && std::ranges::binary_search(*row, o);
}

double QcEndIslandField::heightAt(int x8, int z8) const
{
    if (islandCount() == 0) {
        return lowest;
    }
    const int i = cellOf(x8);
    const int j = cellOf(z8);
    // Where the point lies in its cell (-1 to 1, the role model's remainder).
    const int k = x8 % pointsPerCell;
    const int l = z8 % pointsPerCell;
    double height = lowest;
    for (int n = -reach; n <= reach; ++n) {
        const int p = j + n;
        const std::vector<int> *row = rowAt(p);
        if (!row) {
            continue;
        }
        for (auto it = std::ranges::lower_bound(*row, i - reach); it != row->end() && *it <= i + reach; ++it) {
            const int m = *it - i;
            // How steeply the island falls off: 9 to 21 from the cell, as in the role model.
            const auto steepness = static_cast<double>((qint64{std::abs(*it)} * 3439 + qint64{std::abs(p)} * 147) % 13 + 9);
            const auto dx = static_cast<double>(k - m * pointsPerCell);
            const auto dz = static_cast<double>(l - n * pointsPerCell);
            height = std::max(height, std::clamp(100.0 - std::sqrt(dx * dx + dz * dz) * steepness, lowest, highest));
        }
    }
    return height;
}
