// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/caves/QcDripstoneCanvas.h"

#include "common/blockrules/QcDripstoneRules.h"
#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/terrain/QcTerrainColumnGrid.h"

#include <cstddef>

using QcDripstoneRules::Thickness;

QcDripstoneCanvas::QcDripstoneCanvas(QcChunk &chunk, const QcContentRegistry &content, const Blocks &blocks, const QcTerrainColumnGrid &columns)
    : m_chunk(chunk)
    , m_content(content)
    , m_blocks(blocks)
    , m_columns(columns)
{
}

bool QcDripstoneCanvas::contains(QcBlockPos at) const
{
    return at.x >= 0 && at.x < QcWorld::chunkSize && at.z >= 0 && at.z < QcWorld::chunkSize && at.y > 0 && at.y < QcWorld::worldHeight;
}

QcBlockId QcDripstoneCanvas::at(QcBlockPos at) const
{
    return m_chunk.block(at.x, at.y, at.z);
}

void QcDripstoneCanvas::set(QcBlockPos at, QcBlockId block)
{
    if (contains(at)) {
        m_chunk.setBlock(at.x, at.y, at.z, block);
    }
}

bool QcDripstoneCanvas::isOpen(QcBlockPos at) const
{
    return contains(at) && (this->at(at) == qcAirBlockId || this->at(at) == m_blocks.water);
}

bool QcDripstoneCanvas::isFluidOrAir(QcBlockPos at) const
{
    return isOpen(at) || isLava(at);
}

bool QcDripstoneCanvas::isStone(QcBlockPos at) const
{
    if (!contains(at)) {
        return false;
    }
    const QcBlockId block = this->at(at);
    const auto known = m_stone.constFind(block);
    if (known != m_stone.cend()) {
        return *known;
    }
    const bool stone = m_content.isValidBlock(block) && m_blocks.stone.contains(m_content.block(block).name);
    m_stone.insert(block, stone);
    return stone;
}

bool QcDripstoneCanvas::isBase(QcBlockPos at) const
{
    return isStone(at) || (contains(at) && this->at(at) == m_blocks.dripstone);
}

bool QcDripstoneCanvas::isLava(QcBlockPos at) const
{
    return contains(at) && this->at(at) == m_blocks.lava;
}

bool QcDripstoneCanvas::isWater(QcBlockPos at) const
{
    return contains(at) && this->at(at) == m_blocks.water;
}

int QcDripstoneCanvas::surface(int x, int z) const
{
    const QcChunkPos pos = m_chunk.pos();
    return m_columns.at(pos.x * QcWorld::chunkSize + x, pos.z * QcWorld::chunkSize + z).height;
}

std::optional<QcDripstoneCanvas::Column> QcDripstoneCanvas::scan(QcBlockPos from, int reach, Edge edge) const
{
    if (!isOpen(from)) {
        return std::nullopt;
    }
    const auto ends = [this, edge](QcBlockPos cell) { return edge == Edge::Solid ? contains(cell) : isBase(cell) || isLava(cell); };
    const auto edgeTowards = [&](int step) -> std::optional<int> {
        for (int distance = 1; distance <= reach; ++distance) {
            const QcBlockPos cell = from.offset(0, step * distance, 0);
            if (!isOpen(cell)) {
                return ends(cell) ? std::optional<int>{cell.y} : std::nullopt;
            }
        }
        return std::nullopt;
    };
    return Column{.floor = edgeTowards(-1), .ceiling = edgeTowards(1)};
}

void QcDripstoneCanvas::setDripstone(QcBlockPos at)
{
    set(at, m_blocks.dripstone);
}

void QcDripstoneCanvas::setWater(QcBlockPos at)
{
    set(at, m_blocks.water);
}

bool QcDripstoneCanvas::replaceStone(QcBlockPos at)
{
    if (!isStone(at)) {
        return false;
    }
    setDripstone(at);
    return true;
}

void QcDripstoneCanvas::growSpike(QcBlockPos start, QcBlockFace towards, int length, bool merge)
{
    const QcBlockFace back = towards == QcBlockFace::Up ? QcBlockFace::Down : QcBlockFace::Up;
    if (length <= 0 || !isBase(qcNeighbour(start, back))) {
        return;
    }

    // From the base to the tip, as buildBaseToTipColumn: base and middle blocks for three and
    // more, the frustum for two and more, then the tip.
    const std::array<QcBlockId, 5> &states = m_blocks.spikes[towards == QcBlockFace::Up ? 0 : 1];
    const auto state = [&states](Thickness thickness) { return states[static_cast<std::size_t>(thickness)]; };
    QcBlockPos cell = start;
    for (int index = 0; index < length; ++index) {
        Thickness thickness = Thickness::Middle;
        if (index == length - 1) {
            thickness = merge ? Thickness::TipMerge : Thickness::Tip;
        } else if (index == length - 2) {
            thickness = Thickness::Frustum;
        } else if (index == 0) {
            thickness = Thickness::Base;
        }
        set(cell, state(thickness));
        cell = qcNeighbour(cell, towards);
    }
}
