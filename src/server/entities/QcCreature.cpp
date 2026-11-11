// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/entities/QcCreature.h"

#include "common/content/mobs/QcMobDefinition.h"
#include "common/physics/QcPhysics.h"

#include <algorithm>
#include <cmath>

void QcCreature::addBrainState(const QcMobDefinition &definition)
{
    using Ai = QcMobDefinition::Ai;
    if (definition.ai == Ai::Archer) {
        archer.emplace();
    } else if (definition.ai == Ai::Drifter) {
        drifter.emplace();
    } else if (definition.ai == Ai::Hydra) {
        hydra.emplace();
    } else if (definition.ai == Ai::Dragon) {
        dragon.emplace();
    } else if (definition.ai == Ai::Golem) {
        golem.emplace();
    } else if (definition.ai == Ai::Shell) {
        shell.emplace();
    }
    // The shade dragon and its crystals stay with the world (decision E-1231).
    if (definition.ai == Ai::Dragon || definition.ai == Ai::Crystal) {
        persistent = true;
    }
}

void QcCreature::restoreBrainState(const QcMobDefinition &definition, bool playerBuilt, qint32 hydraCharge)
{
    addBrainState(definition);
    if (golem) {
        golem->playerBuilt = playerBuilt;
    }
    if (hydra && definition.hydra) {
        // A damaged save cannot make it charge, and so stay unhurt, longer than a summoning does.
        const auto charge = static_cast<qint32>(std::lround(definition.hydra->chargeSeconds / QcPhysics::tickDuration));
        hydra->chargeTicks = std::clamp(hydraCharge, 0, charge);
    }
}
