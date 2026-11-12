// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/signal/QcSignalPower.h"

#include <QList>

#include <optional>

/*! \brief What a piston would do now (decision E-337), worked out against the world as it is,
    before anything moves: pistons that act in the same step are planned on the same world and
    then checked against each other (QcPistonPlanner::resolveConflicts). */
struct QcPistonPlan
{
    /*! The position of the piston. */
    QcBlockPos base;
    /*! Where it points. */
    QcBlockFace facing = QcBlockFace::North;
    /*! It extends (else it retracts). */
    bool extend = true;
    /*! It is a sticky piston. */
    bool sticky = false;
    /*! Blocks that move one cell along \c {facing} (extending) or back against it (a sticky
        piston pulling), nearest to the piston along \c {facing} first: the line in front of it
        and the blocks stuck to slime and honey (QcPistonStructure, decision E-1303). */
    QList<QcBlockPos> moved;
    /*! Blocks in the way that break with their drops (plants, torches, dust, liquids). */
    QList<QcBlockPos> broken;

    /*! Returns the cell of the piston's head. */
    QcBlockPos head() const { return qcNeighbour(base, facing); }
    /*! Returns every cell the plan reads or writes: the piston, its head, where blocks come from
        and go to. */
    QList<QcBlockPos> touched() const;
};

/*! \brief Plans of pistons (QcPistonPlan) against the world before anything moves (decision
    E-337). */
namespace QcPistonPlanner {

/*! Returns the push of the \a piston of \a definition at \a base, as \a power sees the world: the
    line of blocks in front of it up to air or a block that breaks, with the blocks stuck to glue
    blocks on it (QcPistonStructure). std::nullopt when they are more than the push limit, meet an
    immovable block (bedrock, an extended piston, a piston head) or reach into an unloaded chunk or
    out of the world. */
[[nodiscard]] std::optional<QcPistonPlan> extension(QcSignalPower power, QcBlockPos base, const QcSignalState &piston,
                                      const QcSignalDefinition &definition);
/*! Returns the retraction of the \a piston of \a definition at \a base, as \a power sees the
    world: a sticky piston pulls the block two cells in front of it back into its head's
    cell, with the blocks stuck to it (QcPistonStructure), unless \a letGo (its extension had not
    finished: block spitting) or they cannot move. */
QcPistonPlan retraction(QcSignalPower power, QcBlockPos base, const QcSignalState &piston, const QcSignalDefinition &definition,
                        bool letGo);

/*! Returns \a plans without every plan that touches a cell another plan of the same step touches:
    two pistons that want the same block or cell both stay where they are. The rule looks only at
    cells, never at directions or coordinates, so it gives the same answer in every rotation and
    place. */
QList<QcPistonPlan> resolveConflicts(const QList<QcPistonPlan> &plans);

} // namespace QcPistonPlanner
