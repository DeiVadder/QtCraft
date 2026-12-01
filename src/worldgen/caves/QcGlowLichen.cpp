// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/caves/QcGlowLichen.h"

#include "common/blockrules/QcBlockRules.h"
#include "common/blockrules/QcMultifaceRules.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcBlockAccess.h"
#include "worldgen/terrain/QcNoise.h"
#include "worldgen/terrain/QcTerrainColumnGrid.h"

#include <QRandomGenerator>

#include <array>

using namespace Qt::StringLiterals;

namespace {

// The blocks of the chunk being grown; beside it the world reads as air, so nothing holds on a
// neighbour's block and nothing grows into it.
class ChunkCells final : public QcBlockAccess
{
public:
    ChunkCells(const QcChunk &chunk, const QcContentRegistry &content)
        : m_chunk(chunk)
        , m_content(content)
    {
    }

    [[nodiscard]] std::optional<QcBlockId> blockAt(QcBlockPos pos) const override
    {
        if (pos.y < 0) {
            return std::nullopt;
        }
        if (pos.chunk() != m_chunk.pos() || pos.y >= QcWorld::worldHeight) {
            return qcAirBlockId;
        }
        return m_chunk.block(pos.localX(), pos.y, pos.localZ());
    }
    const QcContentRegistry &content() const override { return m_content; }

private:
    const QcChunk &m_chunk;
    const QcContentRegistry &m_content;
};

// A random generator of the chunk at `pos` from `seed`: the same draws on every platform.
QRandomGenerator chunkRandom(quint64 seed, QcChunkPos pos)
{
    const quint64 mixed = qcMixSeed(qcMixSeed(seed, static_cast<quint32>(pos.x)), static_cast<quint32>(pos.z));
    const std::array<quint32, 2> words{static_cast<quint32>(mixed), static_cast<quint32>(mixed >> 32U)};
    return QRandomGenerator(words.data(), static_cast<qsizetype>(words.size()));
}

} // namespace

QcGlowLichen::QcGlowLichen(const QcContentRegistry &content, quint64 seed)
    : m_content(content)
    , m_settings(content.worldgen().terrainSettings().lichen)
    , m_seed(qcMixSeed(seed, 0x11C4E))
{
    const std::optional<QcBlockId> block = m_settings.block.isEmpty() ? std::nullopt : content.blockId(m_settings.block);
    if (!block || !content.block(*block).property(QcMultifaceRules::propertyOf(QcBlockFace::Up))) {
        return;
    }
    m_bare = *block;
    for (const QcBlockFace face : qcAllBlockFaces) {
        m_bare = content.withProperty(m_bare, QcMultifaceRules::propertyOf(face), u"false"_s);
    }
    m_on = QSet<QString>(m_settings.on.cbegin(), m_settings.on.cend());
}

void QcGlowLichen::place(QcChunk &chunk, const QcTerrainColumnGrid &columns) const
{
    if (!m_enabled || m_bare == qcAirBlockId || m_settings.maxTries <= 0) {
        return;
    }
    QRandomGenerator random = chunkRandom(m_seed, chunk.pos());
    const int tries = m_settings.minTries + static_cast<int>(random.bounded(static_cast<quint32>(m_settings.maxTries - m_settings.minTries + 1)));
    const int baseX = chunk.pos().x * QcWorld::chunkSize;
    const int baseZ = chunk.pos().z * QcWorld::chunkSize;
    for (int attempt = 0; attempt < tries; ++attempt) {
        const int lx = static_cast<int>(random.bounded(static_cast<quint32>(QcWorld::chunkSize)));
        const int lz = static_cast<int>(random.bounded(static_cast<quint32>(QcWorld::chunkSize)));
        const int y = m_settings.minY + static_cast<int>(random.bounded(static_cast<quint32>(m_settings.maxY - m_settings.minY + 1)));

        // Only deep enough below the column's surface, from an open cell (the role model's
        // surface-relative filter and air check).
        if (y > columns.at(baseX + lx, baseZ + lz).height - m_settings.depth || chunk.block(lx, y, lz) != qcAirBlockId) {
            continue;
        }
        growFrom(chunk, {baseX + lx, y, baseZ + lz}, random);
    }
}

bool QcGlowLichen::growFrom(QcChunk &chunk, QcBlockPos origin, QRandomGenerator &random) const
{
    const std::vector<QcBlockFace> directions = sides(random);
    if (coverSide(chunk, origin, directions, random)) {
        return true;
    }

    // Along each side in turn up to the range, through air and lichen, never out of the chunk.
    for (const QcBlockFace direction : directions) {
        const std::vector<QcBlockFace> around = sides(random, QcBlockRules::opposite(direction));
        QcBlockPos cell = origin;
        for (int step = 0; step < m_settings.range; ++step) {
            cell = qcNeighbour(cell, direction);
            if (cell.chunk() != chunk.pos() || cell.y < 1 || cell.y >= QcWorld::worldHeight - 1) {
                break;
            }
            const QcBlockId there = chunk.block(cell.localX(), cell.y, cell.localZ());
            if (there != qcAirBlockId && !m_content.isSameBlock(there, m_bare)) {
                break;
            }
            if (coverSide(chunk, cell, around, random)) {
                return true;
            }
        }
    }
    return false;
}

bool QcGlowLichen::coverSide(QcChunk &chunk, QcBlockPos pos, const std::vector<QcBlockFace> &sides, QRandomGenerator &random) const
{
    const QcBlockId there = chunk.block(pos.localX(), pos.y, pos.localZ());
    const ChunkCells cells(chunk, m_content);
    for (const QcBlockFace side : sides) {
        if (!growsOn(chunk, qcNeighbour(pos, side))) {
            continue;
        }
        // A side already covered ends the try, as in the role model.
        const QcBlockId base = there == qcAirBlockId ? m_bare : there;
        if (QcMultifaceRules::covers(cells, base, side)) {
            return false;
        }
        const QcBlockId state = m_content.withProperty(base, QcMultifaceRules::propertyOf(side), u"true"_s);
        chunk.setBlock(pos.localX(), pos.y, pos.localZ(), state);
        if (random.generateDouble() < m_settings.spread) {
            const std::optional<QcPlacedBlock> grown = QcMultifaceRules::spread(cells, pos, state, random.generate64());
            if (grown && grown->pos.chunk() == chunk.pos()) {
                chunk.setBlock(grown->pos.localX(), grown->pos.y, grown->pos.localZ(), grown->block);
            }
        }
        return true;
    }
    return false;
}

std::vector<QcBlockFace> QcGlowLichen::sides(QRandomGenerator &random, QcBlockFace except) const
{
    std::vector<QcBlockFace> allowed;
    for (const QcBlockFace face : QcMultifaceRules::shuffledFaces(random)) {
        const bool wall = face != QcBlockFace::Up && face != QcBlockFace::Down;
        if (face != except && ((face == QcBlockFace::Up && m_settings.ceilings) || (wall && m_settings.walls))) {
            allowed.push_back(face);
        }
    }
    return allowed;
}

bool QcGlowLichen::growsOn(const QcChunk &chunk, QcBlockPos pos) const
{
    if (pos.chunk() != chunk.pos() || pos.y < 0 || pos.y >= QcWorld::worldHeight) {
        return false;
    }
    return m_on.contains(m_content.block(chunk.block(pos.localX(), pos.y, pos.localZ())).name);
}
