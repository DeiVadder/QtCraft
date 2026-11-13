// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcChorusRules.h"

#include "common/blockrules/QcBlockRules.h"
#include "common/content/registry/QcContentRegistry.h"

#include <array>

using namespace Qt::StringLiterals;

namespace {

using Cell = QcChorusSketch::Cell;

constexpr std::array<QcBlockFace, 4> sides{QcBlockFace::North, QcBlockFace::East, QcBlockFace::South, QcBlockFace::West};

// The cells a part of a chorus plant reads, remembering whether one of them lies in a chunk that is
// not loaded.
class Reader
{
public:
    Reader(const QcBlockAccess &world, const QcBlockDefinition &part)
        : m_world(world)
        , m_part(part)
    {
    }

    [[nodiscard]] Cell operator()(QcBlockPos pos)
    {
        if (!m_world.blockAt(pos)) {
            m_unknown = true;
        }
        return QcChorusRules::cellAt(m_world, pos, m_part);
    }
    [[nodiscard]] bool unknown() const { return m_unknown; }

private:
    const QcBlockAccess &m_world;
    const QcBlockDefinition &m_part;
    bool m_unknown = false;
};

// ChorusPlantBlock.canSurvive.
bool stemHeld(Reader &read, QcBlockPos pos)
{
    const Cell below = read(pos.offset(0, -1, 0));
    const bool between = read(pos.offset(0, 1, 0)) != Cell::Empty && below != Cell::Empty;
    for (const QcBlockFace face : sides) {
        const QcBlockPos side = qcNeighbour(pos, face);
        if (read(side) != Cell::Stem) {
            continue;
        }
        if (between) {
            return false;
        }
        const Cell under = read(side.offset(0, -1, 0));
        if (under == Cell::Stem || under == Cell::Ground) {
            return true;
        }
    }
    return below == Cell::Stem || below == Cell::Ground;
}

// ChorusFlowerBlock.canSurvive.
bool flowerHeld(Reader &read, QcBlockPos pos)
{
    const Cell below = read(pos.offset(0, -1, 0));
    if (below == Cell::Stem || below == Cell::Ground) {
        return true;
    }
    if (below != Cell::Empty) {
        return false;
    }

    // Over air: exactly one stem beside it and air on the other sides.
    bool stem = false;
    for (const QcBlockFace face : sides) {
        const Cell cell = read(qcNeighbour(pos, face));
        if (cell == Cell::Stem) {
            if (stem) {
                return false;
            }
            stem = true;
        } else if (cell != Cell::Empty) {
            return false;
        }
    }
    return stem;
}

} // namespace

namespace QcChorusRules {

QcChorusSketch::Cell cellAt(const QcBlockAccess &world, QcBlockPos pos, const QcBlockDefinition &part)
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    const QcContentRegistry &content = world.content();
    if (!block || !content.isValidBlock(*block)) {
        return Cell::Other;
    }
    if (*block == qcAirBlockId) {
        return Cell::Empty;
    }

    const QcBlockDefinition &other = content.block(*block);
    if (other.chorus.isChorus() && other.chorus.plant == part.chorus.plant) {
        return other.chorus.flower ? Cell::Flower : Cell::Stem;
    }
    return part.groundBlocks.contains(other.name) ? Cell::Ground : Cell::Other;
}

QcChorusSketch::Look look(const QcBlockAccess &world, const QcBlockDefinition &part)
{
    return [&world, &part](QcBlockPos pos) { return cellAt(world, pos, part); };
}

bool isHeld(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id)
{
    const QcBlockDefinition &part = world.content().block(id);
    Reader read(world, part);
    const bool held = part.chorus.flower ? flowerHeld(read, pos) : stemHeld(read, pos);
    return held || read.unknown();
}

QcBlockId connectedState(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id)
{
    const QcContentRegistry &content = world.content();
    const QcBlockDefinition &part = content.block(id);
    QcBlockId state = id;
    for (const QcBlockFace face : qcAllBlockFaces) {
        const QcBlockPos neighbour = qcNeighbour(pos, face);
        const QString side = QcBlockRules::faceName(face);
        // Towards an unloaded chunk the side stays as it is; loading the chunk updates it.
        if (!world.blockAt(neighbour)) {
            continue;
        }
        const Cell cell = cellAt(world, neighbour, part);
        const bool joined = cell == Cell::Stem || cell == Cell::Flower || (face == QcBlockFace::Down && cell == Cell::Ground);
        state = content.withProperty(state, side, joined ? u"true"_s : u"false"_s);
    }
    return state;
}

std::optional<QcBlockId> blockOf(const QcContentRegistry &content, QcBlockId flower, const QcChorusSketch::Grown &grown)
{
    if (grown.cell == Cell::Stem) {
        return content.blockId(content.block(flower).chorus.plant);
    }
    if (grown.cell != Cell::Flower) {
        return std::nullopt;
    }
    return content.withProperty(content.stateTable().firstState(content.state(flower).type), u"age"_s, QString::number(grown.age));
}

} // namespace QcChorusRules
