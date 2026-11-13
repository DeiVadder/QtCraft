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
    , m_pillars(endSeed(seed))
    , m_podium(podiumFloor(m_islands))
{
    m_warnings = m_blocks.warnings();
    if (station) {
        m_station.emplace(*content, arrival);
        m_warnings.append(m_station->warnings());
    }
}

std::shared_ptr<QcChunk> QcEndGenerator::generate(QcChunkPos pos) const
{
    auto chunk = std::make_shared<QcChunk>(pos);
    islands().fill(*chunk, blocks().rock());
    m_chorus.build(*chunk, islands(), blocks());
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
    return QcBossArena{.crystals = pillars().crystals(), .openPortal = podium().blocks(blocks(), portal), .egg = podium().eggCell()};
}
