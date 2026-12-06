// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/blending/QcBlendedChunk.h"

#include "worldgen/generators/QcWorldGenerator.h"

#include <algorithm>

QcBlendedChunk::QcBlendedChunk(Versions versions, const QcBlendSources &sources, const QcBlendGrid &grid, const QcWorldGenerator &generator)
    : m_versions(versions)
    , m_pos(versions.older.pos())
    , m_grid(grid)
    , m_generator(generator)
    , m_source(*sources.constFind(m_pos))
    , m_moves(sources, grid)
{
}

QcBlendedChunk::Side QcBlendedChunk::side(bool newer) const
{
    return newer ? Side{&m_versions.newer, m_source.newerShape.get(), true} : Side{&m_versions.older, m_source.olderShape.get(), false};
}

QcBlockId QcBlendedChunk::fillerOf(const Side &side, int x, int z) const
{
    for (int y = side.shape->column(x, z).ground - QcBlendGrid::surfaceLayers; y > 0; --y) {
        const QcBlockId block = side.chunk->block(x, y, z);
        if (m_generator.isNaturalGround(block)) {
            return block;
        }
    }
    return side.chunk->block(x, side.shape->column(x, z).ground, z);
}

void QcBlendedChunk::writeGround(QcChunk &out, int x, int z, const QcBlendGrid::Cell &cell) const
{
    const Side under = side(cell.share >= 0.5F);
    const Side top = side(cell.newerSurface);
    const int underGround = under.shape->column(x, z).ground;
    const int topGround = top.shape->column(x, z).ground;
    const QcBlockId filler = fillerOf(under, x, z);

    const int layers = cell.height - QcBlendGrid::surfaceLayers;
    for (int y = 0; y <= layers; ++y) {
        const QcBlockId block = y <= underGround - QcBlendGrid::surfaceLayers ? under.chunk->block(x, y, z) : filler;
        out.setBlock(x, y, z, block == qcAirBlockId && y >= cell.sealedFrom ? filler : block);
    }
    for (int y = std::max(layers + 1, 0); y <= cell.height; ++y) {
        const QcBlockId block = top.chunk->block(x, topGround - (cell.height - y), z);
        out.setBlock(x, y, z, m_generator.isNaturalGround(block) ? block : filler);
    }

    for (int y = cell.height + 1; y <= cell.water; ++y) {
        out.setBlock(x, y, z, m_generator.waterBlock());
    }
    // Water or the ice on it, as the chosen version has it.
    if (const int wetTop = top.shape->column(x, z).water; cell.water >= 0 && wetTop >= 0) {
        out.setBlock(x, cell.water, z, top.chunk->block(x, wetTop, z));
    }
}

void QcBlendedChunk::writeStanding(QcChunk &out, const Side &side, int x, int z) const
{
    const int top = side.chunk->highestNonAir(x, z);
    for (int y = side.shape->column(x, z).ground + 1; y <= top; ++y) {
        const QcBlockId block = side.chunk->block(x, y, z);
        if (block == qcAirBlockId || m_generator.isWaterBlock(block)) {
            continue;
        }
        const std::optional<int> target = m_moves.target(side.newer, worldX(x), worldZ(z), y);
        if (target && m_moves.staysAttached(side.newer, worldX(x), worldZ(z), {y, *target})) {
            out.setBlock(x, *target, z, block);
        }
    }
}

void QcBlendedChunk::writeWhole(QcChunk &out, int x, int z, const QcBlendGrid::Cell &cell) const
{
    const Side source = side(cell.newerSurface);
    const int top = source.chunk->highestNonAir(x, z);
    for (int y = 0; y <= top; ++y) {
        out.setBlock(x, y, z, source.chunk->block(x, y, z));
    }
    const int sealedTop = std::min(cell.sealedTo, cell.height);
    for (int y = cell.sealedFrom; y <= sealedTop; ++y) {
        if (source.chunk->block(x, y, z) == qcAirBlockId) {
            out.setBlock(x, y, z, fillerOf(source, x, z));
        }
    }
}

std::shared_ptr<QcChunk> QcBlendedChunk::build() const
{
    auto out = std::make_shared<QcChunk>(pos());
    for (int z = 0; z < QcWorld::chunkSize; ++z) {
        for (int x = 0; x < QcWorld::chunkSize; ++x) {
            const QcBlendGrid::Cell &cell = *m_grid.cell(worldX(x), worldZ(z));
            if (cell.whole) {
                writeWhole(*out, x, z, cell);
                continue;
            }
            writeGround(*out, x, z, cell);
            writeStanding(*out, side(true), x, z);
            writeStanding(*out, side(false), x, z);
        }
    }
    return out;
}
