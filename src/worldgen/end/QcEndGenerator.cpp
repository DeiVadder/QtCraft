// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndGenerator.h"

#include "worldgen/terrain/QcNoise.h"

using namespace Qt::StringLiterals;

namespace {

quint64 endSeed(qint64 seed)
{
    return qcMixSeed(static_cast<quint64>(seed), qcNameSalt(u"qtcraft:end"_s));
}

// Where the first house of a demonstration world's end city stands: south of the arrival, on the
// height of its platform.
constexpr QcBlockPos demonstrationCity{QcEndGenerator::arrival.x, QcEndGenerator::arrival.y - 1, QcEndGenerator::arrival.z + 56};
// The columns round the arrival the demonstration city keeps clear of.
constexpr int arrivalClearance = 16;

// The height of the exit portal's cells: on the top of the main island at the origin.
int podiumFloor(const QcEndIslands &islands)
{
    constexpr int fallback = 64;
    const std::optional<QcEndColumn> middle = islands.columnAt(0, 0);
    return middle ? middle->top : fallback;
}

} // namespace

QcEndGenerator::QcEndGenerator(const std::shared_ptr<const QcContentRegistry> &content, qint64 seed, bool station)
    : m_blocks(*content)
    , m_islands(endSeed(seed))
    , m_chorus(endSeed(seed))
    , m_cities(*this, m_islands, content, endSeed(seed))
    , m_pillars(endSeed(seed))
    , m_podium(podiumFloor(m_islands))
    , m_gateways(QcEndGateways::order(endSeed(seed)))
{
    m_warnings = m_blocks.warnings();
    m_warnings.append(m_cities.warnings());
    if (station) {
        m_station.emplace(*content, arrival);
        m_warnings.append(m_station->warnings());
        const QcXzRect around{arrival.x - arrivalClearance, arrival.z - arrivalClearance, arrival.x + arrivalClearance, arrival.z + arrivalClearance};
        m_cities.setDemonstration(demonstrationCity, around);
    }
}

std::shared_ptr<QcChunk> QcEndGenerator::generate(QcChunkPos pos) const
{
    auto chunk = std::make_shared<QcChunk>(pos);
    islands().fill(*chunk, blocks().rock());
    m_chorus.build(*chunk, islands(), blocks());
    cities().build(*chunk, blocks().rock());
    pillars().build(*chunk, blocks());
    podium().build(*chunk, blocks());
    if (station() != nullptr) {
        station()->build(*chunk);
    }
    return chunk;
}

QString QcEndGenerator::biomeAt(int x, int z) const
{
    return biomeName(islands().biomeAt(x, z));
}

QString QcEndGenerator::biomeName(QcEndBiome kind)
{
    return QString::fromLatin1(biomes.at(static_cast<std::size_t>(kind)));
}

std::optional<QcBossArena> QcEndGenerator::bossArena(QcBlockId portal) const
{
    if (station() != nullptr) {
        return std::nullopt;
    }
    return QcBossArena{.crystals = pillars().crystals(),
                       .openPortal = podium().blocks(blocks(), portal),
                       .closedPortal = podium().blocks(blocks()),
                       .egg = podium().eggCell(),
                       .gateways = m_gateways,
                       .revivalCells = podium().revivalCells()};
}

QList<QcPlacedBlock> QcEndGenerator::bossPillar(int index) const
{
    return station() != nullptr ? QList<QcPlacedBlock>{} : pillars().rebuilt(index, blocks());
}

QList<QcWorldLabel> QcEndGenerator::labelsIn(QcChunkPos pos) const
{
    QList<QcWorldLabel> labels = cities().labelsIn(pos);
    if (station() != nullptr) {
        labels.append(station()->labelsIn(pos));
    }
    return labels;
}

QcStructureSites QcEndGenerator::structureSitesNear(QcBlockPos from, int reach) const
{
    // Plans the cities near, so that structureAt() knows them; they bring forth nothing of
    // their own.
    static_cast<void>(cities().plansIn({from.x - reach, from.z - reach, from.x + reach, from.z + reach}));
    return {};
}

std::optional<QcStructureSites> QcEndGenerator::plannedStructureSitesNear(QcBlockPos from, int reach) const
{
    const QcXzRect area{from.x - reach, from.z - reach, from.x + reach, from.z + reach};
    return cities().plannedIn(area) ? std::optional(QcStructureSites{}) : std::nullopt;
}

QcLocateResult QcEndGenerator::locate(QStringView kind, QcBlockPos from, int reach) const
{
    return kind == QcEndCities::locatable ? cities().nearest(from, reach) : QcLocateResult{std::nullopt, reach};
}

std::optional<QString> QcEndGenerator::structureAt(QcBlockPos at) const
{
    const std::optional<bool> inCity = cities().plannedHolds(at);
    if (!inCity) {
        return std::nullopt;
    }
    return *inCity ? QcEndCities::locatable.toString() : QString();
}

QList<QcXzRect> QcEndGenerator::structuresTouching(QcChunkPos pos) const
{
    QList<QcXzRect> touching;
    const QList<std::shared_ptr<const QcEndCityPlan>> plans = cities().plansIn(QcXzRect::ofChunk(pos));
    for (const std::shared_ptr<const QcEndCityPlan> &plan : plans) {
        touching.append(plan->bounds);
    }
    return touching;
}
