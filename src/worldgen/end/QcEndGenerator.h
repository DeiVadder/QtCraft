// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/end/QcEndBlocks.h"
#include "worldgen/end/QcEndChorus.h"
#include "worldgen/end/QcEndGateways.h"
#include "worldgen/end/QcEndIslands.h"
#include "worldgen/end/QcEndPillars.h"
#include "worldgen/end/QcEndPodium.h"
#include "worldgen/end/QcEndStation.h"
#include "worldgen/endcity/QcEndCities.h"
#include "worldgen/generators/QcWorldGenerator.h"

#include <array>
#include <memory>

/*! \brief World generator of the end (decisions E-1180 to E-1184, E-1350 to E-1352, E-1364,
    E-1370): a void with islands of end stone, the main island around the origin with ten obsidian
    pillars and the exit portal in its middle, beyond an empty ring the outer islands in their four
    biomes, with chorus plants on the highlands (QcEndChorus) and end cities on the highlands and
    midlands (QcEndCities).

    Its versions are those of QcGeneratorVersion::end. Travellers arrive on the platform the
    dimension's \c {arrival} makes (dimensions/end.json), which the generator does not build.
    A demonstration world's end builds a station round the platform (QcEndStation, decision
    E-1203) and a small end city beside it (decision E-1374). Deterministic per seed and
    thread-safe. */
class QcEndGenerator : public QcWorldGenerator
{
public:
    /*! The biome of the main island and the empty ring around it. */
    static constexpr auto biome = "qtcraft:the_end";
    /*! The biomes of the end in the content, indexed by QcEndBiome (decision E-1351). */
    static constexpr std::array<const char *, 5> biomes{biome, "qtcraft:end_highlands", "qtcraft:end_midlands", "qtcraft:end_barrens",
                                                        "qtcraft:end_small_islands"};
    static_assert(biomes.size() == static_cast<std::size_t>(QcEndBiome::SmallIslands) + 1);
    /*! Where travellers arrive, as dimensions/end.json says: their feet above the platform of
        obsidian off the coast of the main island, as in the role model. */
    static constexpr QcBlockPos arrival{100, 49, 0};

    /*! Builds the generator of \a seed with the blocks of \a content; with \a station the
        station of a demonstration world round the arrival. */
    QcEndGenerator(const std::shared_ptr<const QcContentRegistry> &content, qint64 seed, bool station = false);

    std::shared_ptr<QcChunk> generate(QcChunkPos pos) const override;
    QcBlockPos spawnPoint() const override { return arrival; }
    QString biomeAt(int x, int z) const override;
    /*! Returns the name of the biome \a kind in the content. */
    [[nodiscard]] static QString biomeName(QcEndBiome kind);
    bool isNaturalGround(QcBlockId block) const override { return block == blocks().rock(); }
    [[nodiscard]] std::optional<QcBlockId> platformBlock() const override { return blocks().pillar(); }
    QList<QcWorldLabel> labelsIn(QcChunkPos pos) const override;
    QcChunkFurnishing furnishingIn(QcChunkPos pos) const override { return cities().furnishingIn(pos); }
    [[nodiscard]] bool hasResidentsIn(QcChunkPos pos) const override { return cities().hasResidentsIn(pos); }
    QcStructureSites structureSitesNear(QcBlockPos from, int reach) const override;
    [[nodiscard]] std::optional<QcStructureSites> plannedStructureSitesNear(QcBlockPos from, int reach) const override;
    QStringList locatableNames() const override { return {QcEndCities::locatable.toString()}; }
    [[nodiscard]] QcLocateResult locate(QStringView kind, QcBlockPos from, int reach) const override;
    [[nodiscard]] std::optional<QString> structureAt(QcBlockPos at) const override;
    [[nodiscard]] QList<QcXzRect> structuresTouching(QcChunkPos pos) const override;
    /*! Returns the crystals on the pillars, the open exit portal of block \a portal and the egg's
        cell on its column; none in a demonstration world, whose dragon stands in a pen of the
        showcase. */
    [[nodiscard]] std::optional<QcBossArena> bossArena(QcBlockId portal) const override;
    /*! Returns the blocks that rebuild the pillar \a index (QcEndPillars::rebuilt); none in a
        demonstration world. */
    [[nodiscard]] QList<QcPlacedBlock> bossPillar(int index) const override;

    /*! Returns the islands. */
    const QcEndIslands &islands() const { return m_islands; }
    /*! Returns the chorus plants of the highlands. */
    const QcEndChorus &chorus() const { return m_chorus; }
    /*! Returns the end cities. */
    const QcEndCities &cities() const { return m_cities; }
    /*! Returns the obsidian pillars and where their crystals stand. */
    const QcEndPillars &pillars() const { return m_pillars; }
    /*! Returns the exit portal. */
    const QcEndPodium &podium() const { return m_podium; }
    /*! Returns the block states it places. */
    const QcEndBlocks &blocks() const { return m_blocks; }
    /*! Returns the station of a demonstration world; null without one. */
    const QcEndStation *station() const { return m_station ? &*m_station : nullptr; }

private:
    QcEndBlocks m_blocks;
    QcEndIslands m_islands;
    QcEndChorus m_chorus;
    QcEndCities m_cities;
    QcEndPillars m_pillars;
    QcEndPodium m_podium;
    std::optional<QcEndStation> m_station;
    // The spots of the end gateways in the order victories open them (QcEndGateways::order).
    QList<QcBlockPos> m_gateways;
};
