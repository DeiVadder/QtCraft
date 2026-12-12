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
    } else if (definition.ai == Ai::Bee) {
        bee.emplace();
    } else if (definition.ai == Ai::Rammer) {
        ram.emplace();
    }
    // The shade dragon and its crystals stay with the world (decision E-1231), so do bees, which
    // never despawn in the role model (decision E-1281).
    if (definition.ai == Ai::Dragon || definition.ai == Ai::Crystal || definition.ai == Ai::Bee) {
        persistent = true;
    }
}

void QcCreature::restoreBrainState(const QcMobDefinition &definition, bool playerBuilt, qint32 hydraCharge, const std::optional<QcBeeRecord> &record)
{
    addBrainState(definition);
    if (bee && record) {
        bee->restore(*record);
    }
    if (golem) {
        golem->playerBuilt = playerBuilt;
    }
    if (hydra && definition.hydra) {
        // A damaged save cannot make it charge, and so stay unhurt, longer than a summoning does.
        const auto charge = static_cast<qint32>(std::lround(definition.hydra->chargeSeconds / QcPhysics::tickDuration));
        hydra->chargeTicks = std::clamp(hydraCharge, 0, charge);
    }
}
