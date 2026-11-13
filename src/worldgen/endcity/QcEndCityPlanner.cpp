// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/endcity/QcEndCityPlanner.h"

#include "worldgen/terrain/QcNoise.h"

#include <algorithm>
#include <utility>

namespace {

using Kind = QcEndCityPiece::Kind;
using Exits = QList<std::pair<int, QcBlockPos>>;

// Where the bridges leave a tower storey (the role model's TOWER_BRIDGES): the turn of the bridge
// against the tower and the corner of its doorway, one below the storey's floor.
const Exits &towerExits()
{
    static const Exits exits{{0, {1, -1, 0}}, {1, {6, -1, 1}}, {3, {0, -1, 5}}, {2, {5, -1, 6}}};
    return exits;
}

// Where the bridges leave a fat tower storey (the role model's FAT_TOWER_BRIDGES).
const Exits &fatTowerExits()
{
    static const Exits exits{{0, {4, -1, 0}}, {1, {12, -1, 4}}, {3, {0, -1, 8}}, {2, {8, -1, 12}}};
    return exits;
}

// The first piece of `pieces` that shares a cell with `box`, if any.
const QcEndCityPiece *firstOverlapping(const QcEndCityPlanner::Pieces &pieces, const QcBlockBox &box)
{
    const auto found = std::ranges::find_if(pieces, [&box](const QcEndCityPiece &piece) { return piece.box().intersects(box); });
    return found == pieces.end() ? nullptr : &*found;
}

} // namespace

QcEndCityPlanner::QcEndCityPlanner(quint64 seed)
    : m_seed(seed)
{
}

QcEndCityPlanner::Pieces QcEndCityPlanner::plan(QcBlockPos start, int turns)
{
    setDepth(0);
    setShipMade(false);
    QcEndCityPiece piece{Kind::BaseFloor, start, turns & 3, 0, 0};
    Pieces pieces{piece};
    piece = next(piece, {-1, 0, -1}, Kind::SecondFloor1);
    pieces.append(piece);
    piece = next(piece, {-1, 4, -1}, Kind::ThirdFloor1);
    pieces.append(piece);
    piece = next(piece, {-1, 8, -1}, Kind::ThirdRoof);
    pieces.append(piece);
    if (const std::optional<Pieces> towers = children(Step::Tower, 1, piece, {}, pieces)) {
        pieces.append(*towers);
    }
    return pieces;
}

std::optional<QcEndCityPlanner::Pieces> QcEndCityPlanner::children(Step step, int stepDepth, const QcEndCityPiece &parent, QcBlockPos offset,
                                                                   const Pieces &existing)
{
    if (stepDepth > maxDepth) {
        return std::nullopt;
    }
    const int outer = depth();
    setDepth(stepDepth);
    std::optional<Pieces> made;
    switch (step) {
    case Step::House:
        made = house(parent, offset);
        break;
    case Step::Tower:
        made = tower(parent);
        break;
    case Step::Bridge:
        made = bridge(parent);
        break;
    case Step::FatTower:
        made = fatTower(parent);
        break;
    }
    setDepth(outer);
    if (!made) {
        return std::nullopt;
    }

    // The role model looks only at the first earlier piece each new piece overlaps.
    const qint32 group = groupNumber();
    for (QcEndCityPiece &piece : *made) {
        piece.group = group;
        const QcEndCityPiece *overlap = firstOverlapping(existing, piece.box());
        if (overlap != nullptr && overlap->group != parent.group) {
            return std::nullopt;
        }
    }
    return made;
}

std::optional<QcEndCityPlanner::Pieces> QcEndCityPlanner::house(const QcEndCityPiece &parent, QcBlockPos offset)
{
    QcEndCityPiece piece = next(parent, offset, Kind::BaseFloor);
    Pieces made{piece};
    switch (below(3)) {
    case 0:
        made.append(next(piece, {-1, 4, -1}, Kind::BaseRoof));
        return made;
    case 1:
        piece = next(piece, {-1, 0, -1}, Kind::SecondFloor2);
        made.append(piece);
        piece = next(piece, {-1, 8, -1}, Kind::SecondRoof);
        made.append(piece);
        break;
    default:
        piece = next(piece, {-1, 0, -1}, Kind::SecondFloor2);
        made.append(piece);
        piece = next(piece, {-1, 4, -1}, Kind::ThirdFloor2);
        made.append(piece);
        piece = next(piece, {-1, 8, -1}, Kind::ThirdRoof);
        made.append(piece);
        break;
    }
    if (const std::optional<Pieces> towers = children(Step::Tower, depth() + 1, piece, {}, made)) {
        made.append(*towers);
    }
    return made;
}

std::optional<QcEndCityPlanner::Pieces> QcEndCityPlanner::tower(const QcEndCityPiece &parent)
{
    const int x = 3 + below(2);
    const int z = 3 + below(2);
    QcEndCityPiece piece = next(parent, {x, -3, z}, Kind::TowerBase);
    Pieces made{piece};
    piece = next(piece, {0, 7, 0}, Kind::TowerPiece);
    made.append(piece);
    std::optional<QcEndCityPiece> bridgeStorey;
    if (below(3) == 0) {
        bridgeStorey = piece;
    }
    const int storeys = 1 + below(3);
    for (int storey = 0; storey < storeys; ++storey) {
        piece = next(piece, {0, 4, 0}, Kind::TowerPiece);
        made.append(piece);
        if (storey < storeys - 1 && coin()) {
            bridgeStorey = piece;
        }
    }

    if (bridgeStorey) {
        made.append(bridgesFrom(*bridgeStorey, towerExits(), made));
    } else if (depth() != maxDepth - 1) {
        // Without bridges a fat tower crowns it, unless that would be too deep.
        std::optional<Pieces> fat = children(Step::FatTower, depth() + 1, piece, {}, made);
        if (!fat) {
            return std::nullopt;
        }
        made.append(*fat);
        return made;
    }
    made.append(next(piece, {-1, 4, -1}, Kind::TowerTop));
    return made;
}

std::optional<QcEndCityPlanner::Pieces> QcEndCityPlanner::bridge(const QcEndCityPiece &parent)
{
    const int stretches = below(4) + 1;
    QcEndCityPiece piece = next(parent, {0, 0, -4}, Kind::BridgePiece);
    piece.group = -1;
    Pieces made{piece};
    int rise = 0;
    for (int stretch = 0; stretch < stretches; ++stretch) {
        if (coin()) {
            piece = next(piece, {0, rise, -4}, Kind::BridgePiece);
            rise = 0;
        } else {
            const bool steep = coin();
            piece = next(piece, {0, rise, steep ? -4 : -8}, steep ? Kind::BridgeSteepStairs : Kind::BridgeGentleStairs);
            rise = 4;
        }
        made.append(piece);
    }

    if (!shipMade() && below(10 - depth()) == 0) {
        const int x = -8 + below(8);
        const int z = -70 + below(10);
        made.append(next(piece, {x, rise, z}, Kind::Ship));
        setShipMade(true);
    } else {
        const std::optional<Pieces> house = children(Step::House, depth() + 1, piece, {-3, rise + 1, -11}, made);
        if (!house) {
            return std::nullopt;
        }
        made.append(*house);
    }
    QcEndCityPiece end = next(piece, {4, rise, 0}, Kind::BridgeEnd, 2);
    end.group = -1;
    made.append(end);
    return made;
}

QcEndCityPlanner::Pieces QcEndCityPlanner::fatTower(const QcEndCityPiece &parent)
{
    QcEndCityPiece piece = next(parent, {-3, 4, -3}, Kind::FatTowerBase);
    Pieces made{piece};
    piece = next(piece, {0, 4, 0}, Kind::FatTowerMiddle);
    made.append(piece);
    for (int storey = 0; storey < 2 && below(3) != 0; ++storey) {
        piece = next(piece, {0, 8, 0}, Kind::FatTowerMiddle);
        made.append(piece);
        made.append(bridgesFrom(piece, fatTowerExits(), made));
    }
    made.append(next(piece, {-2, 8, -2}, Kind::FatTowerTop));
    return made;
}

QcEndCityPlanner::Pieces QcEndCityPlanner::bridgesFrom(const QcEndCityPiece &from, const QList<std::pair<int, QcBlockPos>> &exits,
                                                       const Pieces &existing)
{
    Pieces added;
    for (const auto &[turn, offset] : exits) {
        if (!coin()) {
            continue;
        }
        const QcEndCityPiece end = next(from, offset, Kind::BridgeEnd, turn);
        added.append(end);
        if (const std::optional<Pieces> bridge = children(Step::Bridge, depth() + 1, end, {}, existing + added)) {
            added.append(*bridge);
        }
    }
    return added;
}

QcEndCityPiece QcEndCityPlanner::next(const QcEndCityPiece &parent, QcBlockPos offset, QcEndCityPiece::Kind kind, int extraTurns) const
{
    const QcBlockPos step = QcEndCityPiece::turned(offset, parent.turns);
    const QcBlockPos origin{parent.origin.x + step.x, parent.origin.y + step.y, parent.origin.z + step.z};
    return {kind, origin, (parent.turns + extraTurns) & 3, 0, depth()};
}

int QcEndCityPlanner::below(int bound)
{
    return static_cast<int>(qcMixSeed(m_seed, ++m_drawn) % static_cast<quint64>(std::max(bound, 1)));
}

qint32 QcEndCityPlanner::groupNumber()
{
    return static_cast<qint32>(static_cast<quint32>(qcMixSeed(m_seed, ++m_drawn)));
}
