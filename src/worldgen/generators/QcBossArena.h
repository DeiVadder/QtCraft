// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcPlacedBlock.h"
#include "common/geometry/QcBlockPos.h"

#include <QList>

/*! \brief The arena of a dimension's boss fight as its generator plans it (decisions E-1260,
    E-1380, E-1381): the feet of the crystals on the pillars (one per pillar, in the order of
    QcWorldGenerator::bossPillar()), every block of the open exit portal and of the closed one
    (while the dragon lives or comes again), the cell on the portal's column where the egg of the
    first victory lies, the spots of the end gateways in the order victories open them and the
    four cells beside the portal crystals must touch to revive the boss. \qcfields */
struct QcBossArena
{
    QList<QcBlockPos> crystals;
    QList<QcPlacedBlock> openPortal;
    QList<QcPlacedBlock> closedPortal;
    QcBlockPos egg;
    QList<QcBlockPos> gateways;
    QList<QcBlockPos> revivalCells;
};
