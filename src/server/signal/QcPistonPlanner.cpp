// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/signal/QcPistonPlanner.h"

#include "common/blockrules/QcBlockRules.h"
#include "server/signal/QcPistonStructure.h"

#include <QHash>
#include <QSet>

#include <algorithm>
#include <utility>

QList<QcBlockPos> QcPistonPlan::touched() const
{
    QList<QcBlockPos> cells{base, head()};
    const QcBlockFace towards = extend ? facing : QcBlockRules::opposite(facing);
    for (const QcBlockPos &pos : moved) {
        cells.append(pos);
        cells.append(qcNeighbour(pos, towards));
    }
    cells.append(broken);
    return cells;
}

namespace QcPistonPlanner {

[[nodiscard]] std::optional<QcPistonPlan> extension(QcSignalPower power, QcBlockPos base, const QcSignalState &piston,
                                      const QcSignalDefinition &definition)
{
    if (!piston.facing) {
        return std::nullopt;
    }

    // The line in front of it and every block stuck to slime or honey on it (decision E-1303).
    std::optional<QcPistonStructure::Blocks> blocks = QcPistonStructure::resolve(power, base, *piston.facing, true, definition.pushLimit);
    if (!blocks) {
        return std::nullopt;
    }
    return QcPistonPlan{base, *piston.facing, true, definition.sticky, std::move(blocks->moved), std::move(blocks->broken)};
}

QcPistonPlan retraction(QcSignalPower power, QcBlockPos base, const QcSignalState &piston, const QcSignalDefinition &definition,
                        bool letGo)
{
    QcPistonPlan plan{base, piston.facing.value_or(QcBlockFace::North), false, definition.sticky, {}, {}};
    if (!definition.sticky || letGo || !piston.facing) {
        return plan;
    }

    // The block in front of the head comes back, with every block stuck to it (decision E-1303);
    // a block that cannot move, or a group that cannot, stays.
    if (std::optional<QcPistonStructure::Blocks> blocks = QcPistonStructure::resolve(power, base, plan.facing, false, definition.pushLimit)) {
        plan.moved = std::move(blocks->moved);
        plan.broken = std::move(blocks->broken);
    }
    return plan;
}

QList<QcPistonPlan> resolveConflicts(const QList<QcPistonPlan> &plans)
{
    QHash<QcBlockPos, int> users;
    for (const QcPistonPlan &plan : plans) {
        // A plan counts once per cell, even if it names a cell twice.
        const QList<QcBlockPos> cells = plan.touched();
        const QSet<QcBlockPos> unique(cells.begin(), cells.end());
        for (const QcBlockPos &cell : unique) {
            ++users[cell];
        }
    }

    QList<QcPistonPlan> kept;
    for (const QcPistonPlan &plan : plans) {
        const QList<QcBlockPos> cells = plan.touched();
        const bool alone = std::ranges::all_of(cells, [&users](QcBlockPos cell) { return users.value(cell) == 1; });
        if (alone) {
            kept.append(plan);
        }
    }
    return kept;
}

} // namespace QcPistonPlanner
