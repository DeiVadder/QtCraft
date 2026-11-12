// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/end/QcEndBlocks.h"
#include "worldgen/end/QcEndIslands.h"
#include "worldgen/end/QcEndPillars.h"
#include "worldgen/end/QcEndPodium.h"
#include "worldgen/end/QcEndStation.h"
#include "worldgen/generators/QcWorldGenerator.h"

#include <memory>

/*! \brief World generator of the end (decisions E-1180 to E-1184): a void with islands of end
    stone, the main island around the origin with ten obsidian pillars and the exit portal in its
    middle.

    Its versions are those of QcGeneratorVersion::end. Travellers arrive on the platform the
    dimension's \c {arrival} makes (dimensions/end.json), which the generator does not build.
    A demonstration world's end builds a station round the platform (QcEndStation, decision
    E-1203). Deterministic per seed and thread-safe. */
class QcEndGenerator : public QcWorldGenerator
{
public:
    /*! The biome of every column of the end. */
    static constexpr auto biome = "qtcraft:the_end";
    /*! Where travellers arrive, as dimensions/end.json says: their feet above the platform of
        obsidian off the coast of the main island, as in the role model. */
    static constexpr QcBlockPos arrival{100, 49, 0};

    /*! Builds the generator of \a seed with the blocks of \a content; with \a station the
        station of a demonstration world round the arrival. */
    QcEndGenerator(const std::shared_ptr<const QcContentRegistry> &content, qint64 seed, bool station = false);

    std::shared_ptr<QcChunk> generate(QcChunkPos pos) const override;
    QcBlockPos spawnPoint() const override { return arrival; }
    QString biomeAt(int x, int z) const override;
    bool isNaturalGround(QcBlockId block) const override { return block == blocks().rock(); }
    [[nodiscard]] std::optional<QcBlockId> platformBlock() const override { return blocks().pillar(); }
    QList<QcWorldLabel> labelsIn(QcChunkPos pos) const override { return station() ? station()->labelsIn(pos) : QList<QcWorldLabel>(); }
    /*! Returns the crystals on the pillars, the open exit portal of block \a portal and the egg's
        cell on its column; none in a demonstration world, whose dragon stands in a pen of the
        showcase. */
    [[nodiscard]] std::optional<QcBossArena> bossArena(QcBlockId portal) const override;

    /*! Returns the islands. */
    const QcEndIslands &islands() const { return m_islands; }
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
    QcEndPillars m_pillars;
    QcEndPodium m_podium;
    std::optional<QcEndStation> m_station;
};
