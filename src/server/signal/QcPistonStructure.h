// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/signal/QcSignalPower.h"

#include <QList>

#include <optional>

/*! \brief The blocks a piston moves (decision E-1303): the line in front of it and, through glue
    blocks (slime, honey), every block stuck to them, worked out like the role model's
    PistonStructureResolver.

    A glue block (QcSignalDefinition::glue) takes along every movable block beside it, except a
    glue block of another glue (slime and honey do not stick to each other). Blocks that break
    instead of moving, immovable ones and the piston itself stay where they are beside a glue
    block; in the line of the move they break or stop the piston as without glue. */
class QcPistonStructure
{
public:
    /*! \brief What moves and what breaks, the moved blocks nearest to the piston first (by their
        distance along its facing). \qcfields */
    struct Blocks
    {
        QList<QcBlockPos> moved;
        QList<QcBlockPos> broken;
    };

    /*! Returns the blocks the piston in the cell \a piston pointing \a facing moves when it extends
        (\a extend) or, sticky, pulls back when it retracts, as \a world shows the blocks; at most
        \a limit blocks move. std::nullopt when more than \a limit would move or the move is
        stopped by an immovable block, the piston itself, an unloaded chunk or the end of the
        world height. */
    [[nodiscard]] static std::optional<Blocks> resolve(QcSignalPower world, QcBlockPos piston, QcBlockFace facing, bool extend, int limit);

private:
    enum class Cell : quint8 { Empty, Moves, Breaks, Blocks };

    QcPistonStructure(QcSignalPower world, QcBlockPos piston, QcBlockFace facing, bool extend, int limit);

    // What the move finds in `pos`: room, a block it moves, one that breaks, one that stops it.
    Cell cellAt(QcBlockPos pos) const;
    // The glue of the block at `pos` (0: none).
    quint8 glueAt(QcBlockPos pos) const;
    // Whether the blocks at `a` and `b` stick together: one is glue, and not two different glues.
    bool sticks(QcBlockPos a, QcBlockPos b) const;
    // Adds the line through `pos` along the move: the glued blocks behind it and the blocks it
    // pushes in front of it. False when the move cannot happen.
    bool addLine(QcBlockPos pos);
    // How many blocks of the line through `pos` move, counting it and the glued blocks behind it
    // (against the move) that it drags along; std::nullopt when they do not fit the limit.
    std::optional<int> gluedBehind(QcBlockPos pos) const;
    // Adds the blocks the line through `pos` pushes in front of it, `appended` blocks of the line
    // being added already: up to room, a block that breaks or one already moving.
    bool addAhead(QcBlockPos pos, qsizetype appended);
    // The line of `appended` blocks just added ran into the moved block at `index`: orders it in
    // front of that block and adds the branches of the glue blocks up to there.
    bool joinAt(qsizetype appended, qsizetype index);
    // Adds the lines of the blocks stuck to the glue block at `pos` across the move.
    bool addBranches(QcBlockPos pos);
    // Moves the `appended` blocks just added in front of the block at `index` that they ran into,
    // as the role model's reorderListAtCollision.
    void reorder(qsizetype appended, qsizetype index);
    // Whether the moved blocks fit the limit after `more` more.
    bool fits(qsizetype more) const { return moved().size() + more <= m_limit; }
    // The moved blocks nearest to the piston first.
    QList<QcBlockPos> sortedMoved() const;

    const QcSignalPower &power() const { return m_power; }
    QcBlockPos base() const { return m_base; }
    QcBlockFace push() const { return m_push; }
    // The blocks that move, in the order they were found.
    const QList<QcBlockPos> &moved() const { return m_moved; }
    void addMoved(QcBlockPos pos) { m_moved.append(pos); }
    void setMoved(const QList<QcBlockPos> &moved) { m_moved = moved; }
    // The blocks that break, each once.
    const QList<QcBlockPos> &broken() const { return m_broken; }
    void addBroken(QcBlockPos pos)
    {
        if (!m_broken.contains(pos)) {
            m_broken.append(pos);
        }
    }

    QcSignalPower m_power;
    QcBlockPos m_base;
    QcBlockFace m_facing;
    // The direction the blocks move.
    QcBlockFace m_push;
    bool m_extend;
    qsizetype m_limit;
    QList<QcBlockPos> m_moved;
    QList<QcBlockPos> m_broken;
};
