// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcAquifers.h"

#include "common/core/QcIntMath.h"
#include "common/core/QcWorldConstants.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace {

// Aquifers whose centre lies this close under the surface (or above it) take the sea level.
constexpr int nearSurface = 6;
// Floodedness and spread noise scales; the reference's spread cells of 40 blocks and their ±10
// at half the height below the sea (decision E-1480).
constexpr double floodScale = 96.0;
constexpr double floodVerticalScale = 48.0;
constexpr int spreadCell = 20;
constexpr double spreadRange = 5.0;
constexpr int spreadStep = 2;
// Levels at or below this may be lava (the reference's -10).
constexpr int lavaPoolLevel = 26;
// Squared distances to the two nearest centres closer than this keep a wall between aquifers of
// different levels.
constexpr int wallWidth = 20;

int cellXz(int value)
{
    return qcFloorDiv(value - 5, QcAquifers::cellWidth);
}

int cellY(int value)
{
    return qcFloorDiv(value + 1, QcAquifers::cellHeight);
}

} // namespace

QcAquifers::QcAquifers(quint64 seed, Settings settings, SurfaceAt surfaceAt)
    : m_settings(settings)
    , m_surfaceAt(std::move(surfaceAt))
    , m_seed(qcMixSeed(seed, 1011))
    , m_floodedness(qcMixSeed(seed, 1012))
    , m_spread(qcMixSeed(seed, 1013))
    , m_lava(qcMixSeed(seed, 1014))
{
}

QcAquifers::Centre QcAquifers::centreOf(int cellX, int cellY, int cellZ) const
{
    // Inside the cell as in the reference: 10 of 16 blocks across, 6 of 8 up. Across, the offset
    // is the same for all cells of a column, so they share one surface height.
    return {cellX * cellWidth + static_cast<int>(10.0 * qcPositionRandom(m_seed, cellX, 0, cellZ)),
            cellY * cellHeight + static_cast<int>(6.0 * qcPositionRandom(m_seed + 1, cellX, cellY, cellZ)),
            cellZ * cellWidth + static_cast<int>(10.0 * qcPositionRandom(m_seed + 2, cellX, 0, cellZ))};
}

int QcAquifers::levelOf(int cellX, int cellY, int cellZ) const
{
    const Centre centre = centreOf(cellX, cellY, cellZ);
    return levelAt(centre, m_surfaceAt(centre.x, centre.z));
}

int QcAquifers::levelAt(Centre centre, int surface) const
{
    const int sea = m_settings.seaLevel - 1;
    if (centre.y >= surface - nearSurface) {
        return sea;
    }

    // Under the sea floor aquifers flood more often, the more the closer to it.
    const double ocean = surface < m_settings.seaLevel ? std::clamp(1.0 - (surface - centre.y) / 32.0, 0.0, 1.0) : 0.0;
    const double flood = std::clamp(m_floodedness.noise3(centre.x / floodScale, centre.y / floodVerticalScale, centre.z / floodScale), -1.0, 1.0);
    if (flood > 0.8 - 1.1 * ocean) {
        return sea;
    }
    if (flood <= 0.4 - 1.2 * ocean) {
        return -1;
    }

    const int middle = qcFloorDiv(centre.y, spreadCell) * spreadCell + spreadCell / 2;
    const double spread = m_spread.noise3(centre.x / 16.0 + 0.31, centre.y / 40.0 + 0.47, centre.z / 16.0 + 0.73) * spreadRange;
    const int level = middle + static_cast<int>(std::floor(spread / spreadStep)) * spreadStep;
    return std::min(level, surface - nearSurface);
}

QcBlockId QcAquifers::liquidOf(int cellX, int cellY, int cellZ, int level) const
{
    if (level < 0 || level > lavaPoolLevel) {
        return m_settings.water;
    }
    const Centre centre = centreOf(cellX, cellY, cellZ);
    const double lava = m_lava.noise3(qcFloorDiv(centre.x, 64) + 0.37, qcFloorDiv(centre.y, spreadCell) + 0.53, qcFloorDiv(centre.z, 64) + 0.19);
    return std::abs(lava) > 0.3 ? m_settings.lava : m_settings.water;
}

QcAquifers::Nearest QcAquifers::nearestCentres(int x, int y, int z) const
{
    Nearest found{.firstDistance = std::numeric_limits<int>::max(), .secondDistance = std::numeric_limits<int>::max()};
    const int baseX = cellXz(x);
    const int baseY = cellY(y);
    const int baseZ = cellXz(z);
    for (int i = 0; i < 12; ++i) {
        // dx 0..1, dy -1..1, dz 0..1 in the order x, y, z (z fastest).
        const int dx = i / 6;
        const int dy = i / 2 % 3 - 1;
        const int dz = i % 2;
        const Centre centre = centreOf(baseX + dx, baseY + dy, baseZ + dz);
        const int distance = (centre.x - x) * (centre.x - x) + (centre.y - y) * (centre.y - y) + (centre.z - z) * (centre.z - z);
        if (distance < found.firstDistance) {
            found.second = found.first;
            found.secondDistance = found.firstDistance;
            found.first = {baseX + dx, baseY + dy, baseZ + dz};
            found.firstDistance = distance;
        } else if (distance < found.secondDistance) {
            found.second = {baseX + dx, baseY + dy, baseZ + dz};
            found.secondDistance = distance;
        }
    }
    return found;
}

template<typename AquiferOf>
QcAquifers::Fill QcAquifers::fill(int x, int y, int z, const AquiferOf &aquiferOf) const
{
    if (y <= m_settings.lavaLevel) {
        return {.block = m_settings.lava};
    }

    const Nearest found = nearestCentres(x, y, z);
    const Aquifer nearest = aquiferOf(found.first[0], found.first[1], found.first[2]);
    const Aquifer next = aquiferOf(found.second[0], found.second[1], found.second[2]);
    if (nearest.level != next.level && found.secondDistance - found.firstDistance < wallWidth && y <= std::max(nearest.level, next.level)) {
        return {.wall = true};
    }
    return {.block = y <= nearest.level ? nearest.liquid : qcAirBlockId};
}

QcAquifers::Fill QcAquifers::at(int x, int y, int z) const
{
    return fill(x, y, z, [this](int cellX, int cellY, int cellZ) {
        const int level = levelOf(cellX, cellY, cellZ);
        return Aquifer{level, liquidOf(cellX, cellY, cellZ, level)};
    });
}

QcAquifers::Near::Near(const QcAquifers &aquifers, QcChunkPos pos, int top)
    : m_aquifers(aquifers)
    , m_cellX(cellXz(pos.x * QcWorld::chunkSize))
    , m_cellZ(cellXz(pos.z * QcWorld::chunkSize))
    // Cells from one below the bottom row to one above the top one; x and z from the first cell
    // of the chunk to two beyond its last.
    , m_columns(cellXz(pos.x * QcWorld::chunkSize + QcWorld::chunkSize - 1) - m_cellX + 2)
    , m_rows(std::max(0, cellY(top)) + 3)
{
    m_levels.resize(static_cast<qsizetype>(m_columns) * m_columns * m_rows);
    m_liquids.resize(m_levels.size());
    for (qsizetype i = 0; i < m_levels.size(); i += m_rows) {
        const int x = m_cellX + static_cast<int>(i / m_rows % m_columns);
        const int z = m_cellZ + static_cast<int>(i / m_rows / m_columns);
        const Centre column = aquifers.centreOf(x, 0, z);
        const int surface = aquifers.m_surfaceAt(column.x, column.z);
        for (int row = 0; row < m_rows; ++row) {
            const int level = aquifers.levelAt(aquifers.centreOf(x, row - 1, z), surface);
            m_levels[i + row] = level;
            m_liquids[i + row] = aquifers.liquidOf(x, row - 1, z, level);
        }
    }
}

QcAquifers::Fill QcAquifers::Near::at(int x, int y, int z) const
{
    const int columns = m_columns;
    return m_aquifers.fill(x, y, z, [this, columns](int cellX, int cellY, int cellZ) {
        const int row = cellY + 1;
        const int ix = cellX - m_cellX;
        const int iz = cellZ - m_cellZ;
        if (row < 0 || row >= m_rows || ix < 0 || ix >= columns || iz < 0 || iz >= columns) {
            const int level = m_aquifers.levelOf(cellX, cellY, cellZ);
            return Aquifer{level, m_aquifers.liquidOf(cellX, cellY, cellZ, level)};
        }
        const qsizetype index = (static_cast<qsizetype>(iz) * columns + ix) * m_rows + row;
        return Aquifer{m_levels[index], m_liquids[index]};
    });
}
