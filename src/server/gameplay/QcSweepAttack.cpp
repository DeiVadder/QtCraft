// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameplay/QcSweepAttack.h"

#include "common/enchanting/QcCombatEnchanting.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/physics/QcPhysics.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcServerCombat.h"

namespace QcSweepAttack {

bool sweeps(const QcServerState &state, const QcServerClient &client)
{
    const QcItemDefinition *held = state.heldItem(client);
    return held && QcEnchanting::kindsOf(*held).contains(QStringLiteral("weapon")) && client.motion.onGround && !client.sprinting;
}

QList<quint32> targets(const QcServerState &state, const QcServerClient &client, quint32 target)
{
    const QcCreature *struck = state.entities().creatures().find(target);
    if (!struck) {
        return {};
    }
    const QcContentRegistry &content = state.content();
    const QcMobDefinition &struckKind = content.mobs()[struck->type];
    const QcAabb struckBox = QcPhysics::boxAt(struck->motion.position, struckKind.width, struckKind.height);
    const QcVec3 reach{sideReach, heightReach, sideReach};
    const QcAabb around{struckBox.min - reach, struckBox.max + reach};

    QList<quint32> swept;
    for (const QcCreature &mob : state.entities().creatures().mobs()) {
        const QcMobDefinition &kind = content.mobs()[mob.type];
        const bool near = (mob.motion.position - client.motion.position).length() < playerReach;
        if (mob.id != target && !mob.isTame() && near && around.intersects(QcPhysics::boxAt(mob.motion.position, kind.width, kind.height))) {
            swept.append(mob.id);
        }
    }
    return swept;
}

int hit(QcServerState &state, QcServerSounds &sounds, const QcServerClient &client, const QList<quint32> &swept, double baseDamage)
{
    const QcContentRegistry &content = state.content();
    const QcItemStack &weapon = client.inventory.selectedStack();
    const double share = QcCombatEnchanting::sweepShare(QcEnchanting::levelOf(content, weapon, QcEnchantmentEffect::SweepingEdge));
    int hurt = 0;
    for (const quint32 id : swept) {
        const QcCreature *mob = state.entities().creatures().find(id);
        if (!mob) {
            continue;
        }
        const double damage = 1.0 + share * baseDamage + QcCombatEnchanting::damageBonus(content, weapon, content.mobs()[mob->type]);
        if (QcServerCombat::hurtCreature(state, sounds, {.creature = id, .damage = damage, .from = client.motion.position, .attacker = client.id})) {
            ++hurt;
        }
    }
    return hurt;
}

} // namespace QcSweepAttack
