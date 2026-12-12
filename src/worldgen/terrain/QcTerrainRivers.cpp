// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcTerrainGenerator.h"

#include "common/world/QcGeneratorVersion.h"

#include <QList>

#include <algorithm>
#include <cmath>

// The rivers and river deltas of the terrain generator (decisions E-840, E-850): the river and delta
// biomes and how they cut a terrain column.

namespace {

// touchesDelta() reads the continent in the middle of pieces of at most bandProbeStep columns
// and widens the band along the coasts by bandPad for it.
constexpr int bandProbeStep = 8;
constexpr double bandPad = 0.08;

// The probes along one axis from `from` to `to` (inclusive): the middles of pieces of at most
// bandProbeStep columns, so no column lies more than 4 columns from one.
QList<int> probeLine(int from, int to)
{
    QList<int> line;
    for (int start = from; start <= to; start += bandProbeStep) {
        line.append((start + std::min(start + bandProbeStep - 1, to)) / 2);
    }
    return line;
}

// The terrain's maps as the river pieces and deltas read them (decisions E-850, E-851): without the
// river valleys, which read the pieces (decision E-1440).
class TerrainLand final : public QcRiverField::Land
{
public:
    explicit TerrainLand(const QcTerrainGenerator &terrain)
        : m_terrain(terrain)
    {
    }

    [[nodiscard]] double continentAt(int x, int z) const override { return m_terrain.continentAt(x, z); }
    [[nodiscard]] QcTerrainClimate::Point climateAt(int x, int z) const override { return m_terrain.baseClimateAt(x, z); }
    [[nodiscard]] std::optional<QcTerrainClimate::Point> dryClimateAt(int x, int z) const override
    {
        return m_terrain.dryClimateAt(x, z);
    }

private:
    const QcTerrainGenerator &m_terrain;
};

} // namespace

QcRiverField::Sample QcTerrainGenerator::riverAt(int x, int z) const
{
    // Where column() asks no river (no rivers, ground too deep under water) there is none.
    if (!m_definitions.rivers || column(x, z).riverDistance >= QcRiverField::far) {
        return {};
    }
    return riverField().at(x, z, climateAt(x, z));
}

QcTerrainClimate::Point QcTerrainGenerator::climateAt(int x, int z) const
{
    const QcRiverField::Point warped = warpedAt(x, z);
    return withValley(x, z, warped, climateMaps().at(x, z, warped.x, warped.z));
}

QcTerrainClimate::Point QcTerrainGenerator::baseClimateAt(int x, int z) const
{
    const QcRiverField::Point warped = warpedAt(x, z);
    return climateMaps().at(x, z, warped.x, warped.z);
}

QcTerrainClimate::Point QcTerrainGenerator::withValley(int x, int z, QcRiverField::Point warped, QcTerrainClimate::Point climate) const
{
    // Up to version 3 (no valleys) the climate stays exactly as it is.
    if (!valleys().enabled()) {
        return climate;
    }
    climate.ruggedness *= 1.0 - valleys().shareAt(x, z, warped, climate, TerrainLand(*this));
    return climate;
}

double QcTerrainGenerator::landHeightAt(int x, int z) const
{
    return groundAt(x, z).height;
}

std::optional<QcTerrainClimate::Point> QcTerrainGenerator::dryClimateAt(int x, int z) const
{
    // A puddle one block deep is no outlet: a river crossing it ends on land beside it (decision E-907).
    // The land before the valleys: they read the pieces that read this (decision E-1440).
    const Ground ground = baseGroundAt(x, z);
    return ground.height >= seaLevel() - 1 ? std::optional(ground.climate) : std::nullopt;
}

bool QcTerrainGenerator::isRiverBiome(int biome) const
{
    return biome >= 0 && biome < m_definitions.biomes.size() && m_definitions.biomes[biome].river;
}

QcTerrainGenerator::RiverCut QcTerrainGenerator::riverCut(int x, int z, const QcTerrainClimate::Point &climate, double height,
                                                          int biome) const
{
    const QcRiverField::Cut cut = riverField().cut(x, z, climate, height, seaLevel());
    // A closed piece of a river (ending on land at both ends, decision E-851) is not built. From
    // generator version 2 on also where only the near distance lies within reach: the freezing
    // ramp reads the river there (decision E-969); the column's blocks are the same either way.
    const bool near = cut.river.distance < QcRiverField::reach || (version() >= QcGeneratorVersion::longRivers && cut.river.nearDistance < QcRiverField::reach);
    if (near && cut.river.strength > 0.0 && !m_riverPieces.leadsOn(cut.river, TerrainLand(*this))) {
        return {height, biome, biome, false, {.value = cut.river.value}};
    }
    // Lands without a river biome keep their own biome along their rivers.
    Q_ASSERT_X(biome >= 0 && biome < m_definitions.biomes.size(), "QcTerrainGenerator::riverCut", "biome index out of range");
    const int riverBiome = m_definitions.biomes[biome].riverBiome;
    return {cut.height, cut.water && riverBiome >= 0 ? riverBiome : biome, biome, cut.bank && riverBiome >= 0, cut.river};
}


std::optional<QcTerrainGenerator::DeltaCut> QcTerrainGenerator::deltaCut(int x, int z, double continent, const RiverCut &river) const
{
    const int deltaBiome = m_definitions.biomes[river.land].deltaBiome;
    if (deltaBiome < 0) {
        return std::nullopt;
    }
    const std::optional<QcRiverDelta::Fan> fan = m_deltas.fanAt(x, z, continent, river.river.value);
    if (!fan) {
        return std::nullopt;
    }
    const QcRiverDelta::Shape shape = m_deltas.shape(*fan, TerrainLand(*this), {river.height, river.biome != river.land});
    if (shape.weight <= 0.0) {
        return std::nullopt;
    }
    // The delta's biome where the delta proper outweighs the land (not on the banks sunk further out).
    return DeltaCut{shape.height, shape.core > 0.5 ? deltaBiome : river.biome};
}

bool QcTerrainGenerator::isDeltaBiome(int biome) const
{
    return biome >= 0 && biome < m_definitions.biomes.size() && m_definitions.biomes[biome].delta;
}

bool QcTerrainGenerator::touchesDelta(QcXzRect footprint) const
{
    // As in column(): no delta without rivers and deltas. Then the two gates, and only near a delta
    // every column of the footprint.
    if (!m_definitions.rivers || !m_definitions.deltas || !nearDeltaBand(footprint) || !deltaSiteUnder(footprint)) {
        return false;
    }
    for (int z = footprint.minZ; z <= footprint.maxZ; ++z) {
        for (int x = footprint.minX; x <= footprint.maxX; ++x) {
            if (isDeltaBiome(column(x, z).biome)) {
                return true;
            }
        }
    }
    return false;
}

bool QcTerrainGenerator::nearDeltaBand(QcXzRect footprint) const
{
    // Every column lies at most 4 columns from a probe along each axis, under 6 blocks, and the
    // continent changes by at most 0.078 over 8 blocks (measured over 10^6 samples of five seeds):
    // the band widened by bandPad holds a probe near every column of the band.
    const QList<int> xs = probeLine(footprint.minX, footprint.maxX);
    const QList<int> zs = probeLine(footprint.minZ, footprint.maxZ);
    for (const int z : zs) {
        for (const int x : xs) {
            if (QcRiverDelta::mayReach(continentAt(x, z), bandPad)) {
                return true;
            }
        }
    }
    return false;
}

bool QcTerrainGenerator::deltaSiteUnder(QcXzRect footprint) const
{
    // Every column of a cell of sites reads the same site: one reading per cell (the columns read it
    // again from the thread's memory).
    const auto cellOf = [](int at) { return static_cast<int>(std::floor(at / QcDeltaSites::siteCell)); };
    const int cell = static_cast<int>(QcDeltaSites::siteCell);
    const TerrainLand land(*this);
    for (int cz = cellOf(footprint.minZ); cz <= cellOf(footprint.maxZ); ++cz) {
        for (int cx = cellOf(footprint.minX); cx <= cellOf(footprint.maxX); ++cx) {
            if (m_deltas.hasSiteAt(cx * cell + cell / 2, cz * cell + cell / 2, land)) {
                return true;
            }
        }
    }
    return false;
}
