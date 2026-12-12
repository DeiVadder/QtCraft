// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcPlacedBlock.h"
#include "common/geometry/QcBlockPos.h"
#include "worldgen/generators/QcWorldSetup.h"

#include <QHash>
#include <QList>
#include <QStringList>

/*! \brief The layout of a prepared benchmark world (decision E-1331): flat ground, the blocks
    built on it by chunk, what the world gets once when it is created and where a player spawns.
    QcBenchmarkWorlds makes one per world from code and the content; QcBenchmarkGenerator
    generates its chunks. \qcfields */
struct QcBenchmarkPlan
{
    /*! Block per height of the flat ground, from y 0 to the top layer. */
    QList<QcBlockId> groundColumn;
    /*! What the world gets once when it is created: rules, creatures. */
    QcWorldSetup setup;
    /*! Where a player spawns without a spawn column of their own. */
    QcBlockPos spawn;
    /*! The blocks built on the ground by chunk, in world coordinates, in the order they were
        put. */
    QHash<QcChunkPos, QList<QcPlacedBlock>> blocksByChunk;
    /*! What the content lacked (unknown blocks or creatures), for the generator's warnings. */
    QStringList warnings;

    /*! Returns the height of the ground's top layer. */
    [[nodiscard]] int groundTop() const { return static_cast<int>(groundColumn.size()) - 1; }
    /*! Builds \a block at \a pos (a later block at the same cell wins). */
    void put(QcBlockPos pos, QcBlockId block) { blocksByChunk[pos.chunk()].append({pos, block}); }
    /*! Builds every block of \a blocks, in their order. */
    void putAll(const QList<QcPlacedBlock> &blocks)
    {
        for (const QcPlacedBlock &placed : blocks) {
            put(placed.pos, placed.block);
        }
    }
    /*! Returns the number of blocks built in all chunks. */
    [[nodiscard]] qsizetype blockCount() const;
};
