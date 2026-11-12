// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/signal/QcPistonStructure.h"

#include "common/blockrules/QcBlockRules.h"

#include <algorithm>

namespace {

// `pos` moved `steps` cells along `face` (backwards for negative steps).
QcBlockPos along(QcBlockPos pos, QcBlockFace face, int steps)
{
    const QcFaceOffset offset = qcFaceOffset(face);
    return pos.offset(offset.dx * steps, offset.dy * steps, offset.dz * steps);
}

bool sameAxis(QcBlockFace a, QcBlockFace b)
{
    return a == b || a == QcBlockRules::opposite(b);
}

} // namespace

QcPistonStructure::QcPistonStructure(QcSignalPower world, QcBlockPos piston, QcBlockFace facing, bool extend, int limit)
    : m_power(world)
    , m_base(piston)
    , m_facing(facing)
    , m_push(extend ? facing : QcBlockRules::opposite(facing))
    , m_extend(extend)
    , m_limit(limit)
{
}

std::optional<QcPistonStructure::Blocks> QcPistonStructure::resolve(QcSignalPower world, QcBlockPos piston, QcBlockFace facing, bool extend,
                                                                    int limit)
{
    QcPistonStructure structure(world, piston, facing, extend, limit);
    // Extending, the line starts at the head's cell; pulling, at the block in front of the head.
    const QcBlockPos start = along(piston, facing, extend ? 1 : 2);
    const Cell first = structure.cellAt(start);
    if (first == Cell::Empty) {
        return Blocks{};
    }
    if (first != Cell::Moves) {
        // A pushed block that gives way breaks; nothing else lets the piston push or pull.
        if (extend && first == Cell::Breaks) {
            return Blocks{{}, {start}};
        }
        return std::nullopt;
    }

    if (!structure.addLine(start)) {
        return std::nullopt;
    }
    // Every glue block added on the way adds the blocks stuck to it (the list grows meanwhile).
    for (qsizetype i = 0; i < structure.moved().size(); ++i) {
        const QcBlockPos block = structure.moved()[i];
        if (structure.glueAt(block) != 0 && !structure.addBranches(block)) {
            return std::nullopt;
        }
    }
    return Blocks{structure.sortedMoved(), structure.broken()};
}

QcPistonStructure::Cell QcPistonStructure::cellAt(QcBlockPos pos) const
{
    // Pulling, the head's cell counts as empty: the head goes before the blocks come back.
    if (!m_extend && pos == along(base(), m_facing, 1)) {
        return Cell::Empty;
    }
    const std::optional<QcBlockId> block = power().blockAt(pos);
    if (!block || !pos.isInsideWorldHeight()) {
        return Cell::Blocks;
    }
    if (*block == qcAirBlockId) {
        return Cell::Empty;
    }

    const QcSignalState &state = power().table().at(*block);
    if (state.kind == QcSignalKind::Piston && state.on) {
        return Cell::Blocks;
    }
    switch (state.mobility) {
    case QcPistonMobility::Immovable:
        return Cell::Blocks;
    case QcPistonMobility::Breaks:
        return Cell::Breaks;
    default:
        return Cell::Moves;
    }
}

quint8 QcPistonStructure::glueAt(QcBlockPos pos) const
{
    const std::optional<QcBlockId> block = power().blockAt(pos);
    return block ? power().table().at(*block).glue : 0;
}

bool QcPistonStructure::sticks(QcBlockPos a, QcBlockPos b) const
{
    const quint8 first = glueAt(a);
    const quint8 second = glueAt(b);
    if (first != 0 && second != 0 && first != second) {
        return false;
    }
    return first != 0 || second != 0;
}

bool QcPistonStructure::addLine(QcBlockPos pos)
{
    // A block that cannot be taken along (immovable, breaking, the piston, already moving) stays.
    if (cellAt(pos) != Cell::Moves || pos == base() || moved().contains(pos)) {
        return true;
    }

    const std::optional<int> behind = gluedBehind(pos);
    if (!behind) {
        return false;
    }
    for (int k = *behind - 1; k >= 0; --k) {
        addMoved(along(pos, push(), -k));
    }
    return addAhead(pos, *behind);
}

std::optional<int> QcPistonStructure::gluedBehind(QcBlockPos pos) const
{
    int behind = 1;
    if (!fits(behind)) {
        return std::nullopt;
    }
    while (glueAt(along(pos, push(), 1 - behind)) != 0) {
        const QcBlockPos previous = along(pos, push(), 1 - behind);
        const QcBlockPos next = along(pos, push(), -behind);
        if (cellAt(next) != Cell::Moves || next == base() || !sticks(previous, next)) {
            break;
        }
        ++behind;
        if (!fits(behind)) {
            return std::nullopt;
        }
    }
    return behind;
}

bool QcPistonStructure::addAhead(QcBlockPos pos, qsizetype appended)
{
    for (int ahead = 1;; ++ahead) {
        const QcBlockPos next = along(pos, push(), ahead);
        if (const qsizetype index = moved().indexOf(next); index >= 0) {
            return joinAt(appended, index);
        }
        const Cell cell = cellAt(next);
        if (cell == Cell::Empty) {
            return true;
        }
        if (cell == Cell::Blocks || next == base()) {
            return false;
        }
        if (cell == Cell::Breaks) {
            addBroken(next);
            return true;
        }
        if (!fits(1)) {
            return false;
        }
        addMoved(next);
        ++appended;
    }
}

bool QcPistonStructure::joinAt(qsizetype appended, qsizetype index)
{
    reorder(appended, index);
    for (qsizetype n = 0; n <= index + appended && n < moved().size(); ++n) {
        const QcBlockPos block = moved()[n];
        if (glueAt(block) != 0 && !addBranches(block)) {
            return false;
        }
    }
    return true;
}

bool QcPistonStructure::addBranches(QcBlockPos pos)
{
    for (const QcBlockFace face : qcAllBlockFaces) {
        if (sameAxis(face, push())) {
            continue;
        }
        const QcBlockPos next = qcNeighbour(pos, face);
        if (sticks(next, pos) && !addLine(next)) {
            return false;
        }
    }
    return true;
}

void QcPistonStructure::reorder(qsizetype appended, qsizetype index)
{
    const qsizetype tail = moved().size() - appended;
    QList<QcBlockPos> ordered = moved().mid(0, index);
    ordered.append(moved().mid(tail));
    ordered.append(moved().mid(index, tail - index));
    setMoved(ordered);
}

QList<QcBlockPos> QcPistonStructure::sortedMoved() const
{
    // Nearest to the piston along its facing first; each block then lands in a cell already left
    // (QcPistonMover moves from the far end when pushing and from the near end when pulling).
    const QcFaceOffset axis = qcFaceOffset(m_facing);
    const auto distance = [&](QcBlockPos pos) {
        return (pos.x - base().x) * axis.dx + (pos.y - base().y) * axis.dy + (pos.z - base().z) * axis.dz;
    };
    QList<QcBlockPos> sorted = moved();
    std::ranges::stable_sort(sorted, [&](QcBlockPos a, QcBlockPos b) { return distance(a) < distance(b); });
    return sorted;
}
