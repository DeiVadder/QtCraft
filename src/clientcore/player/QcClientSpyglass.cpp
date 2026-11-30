// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/player/QcClientSpyglass.h"

#include "common/physics/QcPhysics.h"

#include <cmath>

bool QcClientSpyglass::raise(const QcItemDefinition &held, int slot)
{
    if (raised() || !held.spyglass) {
        return false;
    }
    setState(Raised{.glass = *held.spyglass, .slot = slot, .ticks = 0});
    return true;
}

std::optional<QcSpyglassDefinition> QcClientSpyglass::lower()
{
    if (!state()) {
        return std::nullopt;
    }
    const QcSpyglassDefinition glass = state()->glass;
    setState(std::nullopt);
    return glass;
}

std::optional<QcSpyglassDefinition> QcClientSpyglass::tick(const QcItemDefinition *held, int slot)
{
    if (!state()) {
        return std::nullopt;
    }
    Raised next = *state();
    ++next.ticks;
    // The role model's use duration: 1200 ticks of 60 s.
    const int longest = static_cast<int>(std::lround(next.glass.seconds / QcPhysics::tickDuration));
    if (!held || !held->spyglass || slot != next.slot || next.ticks >= longest) {
        return lower();
    }
    setState(next);
    return std::nullopt;
}
