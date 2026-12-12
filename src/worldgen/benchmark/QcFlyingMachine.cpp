// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/benchmark/QcFlyingMachine.h"

namespace QcFlyingMachine {

QList<Part> parts()
{
    return {
        // The front half: honey around a sticky piston facing back and its observer, which
        // watches the honey at (1, 1, 2) and powers the piston from behind.
        {{1, 0, 0}, "honey_block"},
        {{2, 0, 0}, "honey_block"},
        {{2, 0, 1}, "honey_block"},
        {{2, 0, 2}, "honey_block"},
        {{1, 0, 2}, "honey_block"},
        {{1, 1, 2}, "honey_block"},
        {{1, 1, 0}, "sticky_signal_piston[facing=west]"},
        {{1, 1, 1}, "signal_observer[facing=south]"},
        // The rear half: slime around a piston facing forward and its observer, which watches the
        // slime at (0, 0, 2) and powers the piston from behind.
        {{0, 1, 0}, "slime_block"},
        {{0, 1, 1}, "slime_block"},
        {{0, 1, 2}, "slime_block"},
        {{0, 0, 0}, "signal_piston[facing=east]"},
        {{0, 0, 1}, "signal_observer[facing=south]"},
        {{0, 0, 2}, "slime_block"},
    };
}

QList<Part> starter()
{
    return {
        {{-2, -1, 0}, "stone"},
        {{-2, 0, 0}, "daylight_sensor"},
        {{-1, 0, 0}, "signal_observer[facing=west]"},
    };
}

} // namespace QcFlyingMachine
