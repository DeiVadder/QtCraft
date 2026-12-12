// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// Protocol messages of the grindstone (decision E-1244). Part of the QcMessage variant
// (QcMessages.h).

#include "common/geometry/QcBlockPos.h"
#include "common/inventory/QcItemStack.h"

namespace QcMsg {

/*! \brief Server -> client: the player opened the grindstone at \c {pos} (decision E-1244);
    GrindstoneState follows.

    Its top and bottom slots are machineInputSlot and machineFuelSlot of MoveInventoryItem and
    QuickMoveItem while no machine or chest is open. */
struct OpenGrindstone
{
    /*! The grindstone's block. */
    QcBlockPos pos;
};

/*! \brief Server -> client: the open grindstone's slots and what they make
    (QcGrindstone::output; empty for nothing). \qcfields */
struct GrindstoneState
{
    QcItemStack top;
    QcItemStack bottom;
    QcItemStack output;
};

/*! \brief Client -> server: take the output \c {output} the last GrindstoneState showed; refused
    when it changed since. */
struct GrindItem
{
    /*! The output the last GrindstoneState showed. */
    QcItemStack output;
};

/*! \brief Client -> server: the grindstone screen closed.

    Server -> client: the grindstone closed (broken, out of reach). */
struct CloseGrindstone
{
};

} // namespace QcMsg
