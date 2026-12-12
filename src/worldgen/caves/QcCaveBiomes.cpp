// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/caves/QcCaveBiomes.h"

#include "worldgen/terrain/QcTerrainDefinitions.h"

#include <algorithm>
#include <cmath>

namespace {

// The sea level of the role model and of this world, and the bottom of the role model's world
// (decision E-1480). \qcshared
constexpr double vanillaSea = 63.0;
constexpr int ownSea = 62;
constexpr double vanillaBottom = -64.0;

} // namespace

QcCaveBiomes::QcCaveBiomes(const QcTerrainDefinitions &definitions, const QList<QcBiomeDefinition> &biomes)
    : m_definitions(definitions)
{
    for (qsizetype i = 0; i < biomes.size() && i < definitions.biomes.size(); ++i) {
        const QcCaveBiomeDefinition &cave = biomes[i].cave;
        if (cave.cave) {
            m_biomes.append({static_cast<int>(i), cave.humidity, cave.continentalness, cave.minDepth, cave.maxDepth});
        }
    }
}

bool QcCaveBiomes::known(const Biome &biome) const
{
    return m_definitions.biomes[biome.index].inVersion;
}

bool QcCaveBiomes::fits(const Biome &biome, const QcTerrainColumn &column) const
{
    return known(biome) && column.humidity >= biome.humidity && column.continent >= biome.continentalness;
}

bool QcCaveBiomes::any() const
{
    return std::ranges::any_of(m_biomes, [this](const Biome &biome) { return known(biome); });
}

int QcCaveBiomes::ownHeight(double vanillaY)
{
    if (vanillaY <= vanillaSea) {
        return static_cast<int>(std::lround((vanillaY - vanillaBottom) * ownSea / (vanillaSea - vanillaBottom)));
    }
    return static_cast<int>(std::lround(vanillaY)) - 1;
}

double QcCaveBiomes::vanillaHeight(int ownY)
{
    if (ownY <= ownSea) {
        return ownY * (vanillaSea - vanillaBottom) / ownSea + vanillaBottom;
    }
    return ownY + 1.0;
}

QcCaveBiomes::Band QcCaveBiomes::bandOf(const Biome &biome, const QcTerrainColumn &column)
{
    // The depth counts from the top solid block, in blocks of the role model.
    const double surface = vanillaHeight(column.height - 1);
    return {std::max(1, ownHeight(surface - biome.maxDepth)), ownHeight(surface - biome.minDepth)};
}

QcCaveBiomes::Band QcCaveBiomes::band(const QcTerrainColumn &column) const
{
    Band whole;
    for (const Biome &biome : m_biomes) {
        if (fits(biome, column)) {
            const Band own = bandOf(biome, column);
            whole = whole.top < whole.bottom ? own : Band{std::min(whole.bottom, own.bottom), std::max(whole.top, own.top)};
        }
    }
    return whole;
}

int QcCaveBiomes::at(const QcTerrainColumn &column, int y) const
{
    for (const Biome &biome : m_biomes) {
        if (!fits(biome, column)) {
            continue;
        }
        const Band own = bandOf(biome, column);
        if (y >= own.bottom && y <= own.top) {
            return biome.index;
        }
    }
    return -1;
}
