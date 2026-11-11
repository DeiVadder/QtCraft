// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bosses/QcDragonRules.h"

#include "common/content/registry/QcContentRegistry.h"
#include "server/entities/QcCreature.h"

#include <algorithm>

namespace QcDragonRules {

bool bouncesOff(const QcCreature &mob, const QcProjectileDefinition &shot)
{
    return mob.dragon && mob.dragon->perched() && shot.sticks && shot.damage > 0.0;
}

double taken(const QcContentRegistry &content, const QcCreature &mob, const QcMobDefinition &definition, const QcServerCombat::Blow &blow)
{
    if (!definition.dragon || !mob.dragon) {
        return blow.damage;
    }
    if (blow.attacker == 0 && !blow.blast) {
        return 0.0;
    }
    // Perched, arrows bounce off (the role model's sitting phases).
    const QcProjectileDefinition *shot = blow.projectile.isEmpty() ? nullptr : content.projectile(blow.projectile);
    if (shot && bouncesOff(mob, *shot)) {
        return 0.0;
    }
    const bool weak = blow.part >= 0 && blow.part < definition.hitboxes.size() && definition.hitboxes[blow.part].weak;
    if (weak || definition.hitboxes.isEmpty()) {
        return blow.damage;
    }
    return blow.damage * definition.dragon->partShare + std::min(blow.damage, 1.0);
}

} // namespace QcDragonRules
