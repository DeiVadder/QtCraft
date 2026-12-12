// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"

#include <QList>

/*! \brief A slime and honey flying machine heading east, and the starter that sets it off
    (decision E-1330).

    Two halves that do not stick to each other (slime and honey): the rear slime half holds a
    piston facing east, the front honey half a sticky piston facing west, and each half an observer
    that watches a block of its own half and powers that half's piston from behind. The rear piston
    pushes the front half one block on; its observer sees its block arrive and fires the sticky
    piston, which reaches into the gap and pulls the rear half after it; the rear observer sees its
    block arrive and fires the rear piston again. That takes 6 ticks per block (observer 2 ticks
    late for 2 ticks, a piston moving for 2), as the two-piston machines of the role model do. The
    machine stops at a block it cannot push. Offsets are from the rear piston, x east, z south. */
namespace QcFlyingMachine {

/*! \brief A block of the machine or its starter: its offset and its state as content text
    (\c {"signal_piston[facing=east]"}, without the namespace). \qcfields */
struct Part
{
    QcBlockPos offset;
    const char *state = "";
};

/*! The ticks the machine takes for each block it travels. */
inline constexpr int ticksPerBlock = 6;

/*! Returns the blocks of the machine: the front half first, the rear half after it and last the
    slime the rear observer watches, whose placing sets a machine built block by block off. */
[[nodiscard]] QList<Part> parts();

/*! Returns the starter behind the rear piston: a daylight sensor on a stone and an observer
    watching the sensor, which powers the rear piston from behind once when the sensor's strength
    changes (a world that turns from night to day). Neither sticks to the machine, so both stay
    when it leaves. */
[[nodiscard]] QList<Part> starter();

} // namespace QcFlyingMachine
