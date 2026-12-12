// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/mobs/QcMobDamageRules.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/gameplay/QcEffectRules.h"
#include "server/bosses/QcDragonRules.h"
#include "server/entities/QcCreature.h"
#include "server/mobbrains/QcShellBrain.h"

namespace QcMobDamageRules {

double resisted(const QcContentRegistry &content, const QcCreature &mob, double amount)
{
    if (!mob.effects) {
        return amount;
    }
    return amount * QcEffectRules::damageShare(content, mob.effects->all());
}

double ofBlow(const QcContentRegistry &content, const QcCreature &mob, const QcServerCombat::Blow &blow)
{
    const QcMobDefinition &definition = content.mobs()[mob.type];
    // A shade dragon takes from players and explosions only, less on its parts (decision E-1234).
    const double dealt = QcDragonRules::taken(content, mob, definition, blow);
    // A shut shell's armour takes from blows only, as armour does (decision E-1211).
    const double armoured = QcShellBrain::armoured(mob, definition, dealt);
    return resisted(content, mob, armoured);
}

double ofWound(const QcContentRegistry &content, const QcCreature &mob, double amount)
{
    const QcMobDefinition &definition = content.mobs()[mob.type];
    // No player and no explosion: nothing to a shade dragon (decision E-1234).
    const double dealt = QcDragonRules::taken(content, mob, definition, {.creature = mob.id, .damage = amount, .from = mob.motion.position});
    return resisted(content, mob, dealt);
}

} // namespace QcMobDamageRules
