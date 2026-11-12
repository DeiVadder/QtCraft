// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcPlacedBlock.h"
#include "common/core/QcBlockPos.h"

#include <QList>

/*! \brief The arena of a dimension's boss fight as its generator plans it (decision E-1260): the
    feet of the crystals on the pillars, every block of the open exit portal and the cell on the
    portal's column where the egg of the first victory lies. \qcfields */
struct QcBossArena
{
    QList<QcBlockPos> crystals;
    QList<QcPlacedBlock> openPortal;
    QcBlockPos egg;
};
