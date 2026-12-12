// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcChunk.h"
#include "worldgen/terrain/QcTerrainDefinitions.h"

#include <QVarLengthArray>

class QcTerrainColumnGrid;

/*! \brief Veins of ore inside one chunk, for the terrain and the nether generator. */
namespace QcOreVeins {

/*! The cells of one vein, chunk-local; on the stack up to the largest vein the content allows
    (\c {veinSize} at most 64, QcWorldgenParser). */
using Vein = QVarLengthArray<QcBlockPos, 64>;

/*! Returns vein number \a vein of \a ore in the chunk at \a pos: a compact clump grown from its
    first cell, each block on a free face of an earlier one, kept inside the chunk, so veins never
    depend on neighbours. The first cell's height is even between the ore's heights, or thins out
    from its peak (QcTerrainDefinitions::Ore::peakY, decision E-1482). */
[[nodiscard]] Vein grown(const QcTerrainDefinitions::Ore &ore, int vein, QcChunkPos pos);
/*! Sets the cells of \a cells in \a chunk that hold the block \a ore replaces to the ore, and
    those in the deep rock to the ore's deepslate block (decision E-1481); a hidden ore leaves out
    the cells with air on a face (only faces inside the chunk count, so veins never depend on
    neighbours). */
void place(QcChunk &chunk, const QcTerrainDefinitions::Ore &ore, const Vein &cells);
/*! Places the veins of every ore of \a ores that the overworld generator of \a version places
    (decision E-1482) into \a chunk; a vein bound to biomes lies where the column of its first
    block in \a columns has one of them. */
void placeAll(QcChunk &chunk, const QList<QcTerrainDefinitions::Ore> &ores, const QcTerrainColumnGrid &columns, int version);

} // namespace QcOreVeins
