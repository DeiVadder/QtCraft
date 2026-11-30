// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/gameplay/QcFrost.h"

#include <algorithm>

void QcFrost::reset()
{
    setTicks(0);
    setFrozenTicks(0);
}

bool QcFrost::tick(bool freezing)
{
    setTicks(freezing ? std::min(fullTicks, ticks() + 1) : std::max(0, ticks() - thawPerTick));
    if (!full()) {
        setFrozenTicks(0);
        return false;
    }

    // The role model hurts on every 40th tick of the body's life; here every 40th tick fully frozen.
    setFrozenTicks(frozenTicks() + 1);
    if (frozenTicks() < damageIntervalTicks) {
        return false;
    }
    setFrozenTicks(0);
    return true;
}
