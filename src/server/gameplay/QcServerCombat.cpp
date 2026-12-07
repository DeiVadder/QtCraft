// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameplay/QcServerCombat.h"

#include "common/content/mobs/QcMobHitbox.h"
#include "common/content/registry/QcContentLoot.h"
#include "common/enchanting/QcCombatEnchanting.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/gameplay/QcDropRolls.h"
#include "common/gameplay/QcEffectRules.h"
#include "common/physics/QcPhysics.h"
#include "common/protocol/QcChatText.h"
#include "server/animals/QcPetOwners.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcLineOfSight.h"
#include "server/gameplay/QcServerEffects.h"
#include "server/gameplay/QcServerInventory.h"
#include "server/gameplay/QcSweepAttack.h"
#include "server/gameplay/QcToolWear.h"
#include "server/golems/QcGolemGrudges.h"
#include "server/items/QcServerExperience.h"
#include "server/mobs/QcMobDamageRules.h"
#include "server/projectiles/QcProjectileFlight.h"

#include <algorithm>
#include <cmath>

namespace {

// The box of `mob` that `client` aims at and its part: of a creature with a hitbox of parts the
// part he looks at, else the nearest one (decision E-1230); of any other its body (part -1).
struct Aim
{
    QcAabb box;
    qsizetype part = -1;
};

Aim aimAt(const QcServerClient &client, const QcCreature &mob, const QcMobDefinition &definition)
{
    if (definition.hitboxes.isEmpty()) {
        return {QcPhysics::boxAt(mob.motion.position, definition.width, definition.height)};
    }
    const QList<QcAabb> boxes = QcMobHitboxes::boxes(definition.hitboxes, mob.motion.position, mob.yaw);
    const QcVec3 eye = client.motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0};
    const QcVec3 look = QcProjectileFlight::direction(client.yaw, client.pitch);
    const std::optional<QcMobHitboxes::Hit> hit = QcMobHitboxes::along(boxes, eye, look, QcServerCombat::attackReach + 1.0);
    const qsizetype part = hit ? hit->part : QcMobHitboxes::nearest(boxes, eye);
    return {boxes[part], part};
}

// Whether `aim` at `mob` is within reach of `eye`, with generous slack for its size and its
// movement since the client aimed.
bool inReach(const Aim &aim, const QcCreature &mob, const QcMobDefinition &definition, const QcVec3 &eye)
{
    if (aim.part < 0) {
        const QcVec3 centre = QcServerCombat::creatureCentre(mob, definition);
        return (centre - eye).length() <= QcServerCombat::creatureReach(definition);
    }
    const QcVec3 nearest = aim.box.nearestTo(eye);
    return (nearest - eye).length() <= QcServerCombat::attackReach + 1.0;
}

// The level of looting on the stack in the hand of the player with entity id `attacker`; 0 for
// no player.
int lootingOf(const QcServerState &state, quint32 attacker)
{
    if (attacker == 0) {
        return 0;
    }
    for (const auto &client : state.clients()) {
        if (client->id == attacker) {
            return QcEnchanting::levelOf(state.content(), client->inventory.selectedStack(), QcEnchantmentEffect::Looting);
        }
    }
    return 0;
}

// The adventure guide hears of a player's hit on a creature of kind `entity` at `at` and, when it
// `killed` it, of the kill with its distance across (decisions E-1162, E-1477).
void tellGuide(QcServerState &state, const QcServerCombat::Blow &blow, const QString &entity, bool killed, const QcVec3 &at)
{
    const auto client = std::ranges::find_if(state.clients(), [&](const auto &one) { return blow.attacker != 0 && one->id == blow.attacker; });
    if (client == state.clients().end()) {
        return;
    }
    state.advancements().trigger(**client, {.trigger = QcAdvancementTrigger::PlayerHurtEntity, .entity = entity, .projectile = blow.projectile});
    if (killed) {
        const QcVec3 &from = (*client)->motion.position;
        state.advancements().trigger(**client, {.trigger = QcAdvancementTrigger::EntityKilled,
                                                .entity = entity,
                                                .projectile = blow.projectile,
                                                .distance = std::hypot(at.x - from.x, at.z - from.z)});
    }
}

} // namespace

QcVec3 QcServerCombat::creatureCentre(const QcCreature &mob, const QcMobDefinition &definition)
{
    return mob.motion.position + QcVec3{0.0, definition.height * 0.5, 0.0};
}

double QcServerCombat::creatureReach(const QcMobDefinition &definition)
{
    return attackReach + definition.width + 1.0;
}

QcServerCombat::QcServerCombat(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory)
    : m_state(state)
    , m_sounds(sounds)
    , m_inventory(inventory)
{
}

void QcServerCombat::swingIntoAir(QcServerClient &client)
{
    if (client.dead) {
        return;
    }

    // A swing that hits nothing starts the cooldown again, as in the role model (decision E-1449).
    client.attackCooldown = playerAttackCooldown;
    client.swung = true;
}

void QcServerCombat::attack(QcServerClient &client, quint32 entityId)
{
    if (client.dead || client.attackCooldown > 0.0) {
        return;
    }

    // The pets of other players are spared (decision E-480).
    const QcCreature *mob = m_state.entities().creatures().find(entityId);
    if (!mob || QcPetOwners::isOthersPet(m_state, *mob, client.id)) {
        return;
    }

    const QcMobDefinition &definition = m_state.content().mobs()[mob->type];
    const QcVec3 eye = client.motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0};
    const Aim aim = aimAt(client, *mob, definition);
    // No hits through walls.
    if (!inReach(aim, *mob, definition, eye) || !QcLineOfSight::canSee(m_state.world(), client, aim.box)) {
        return;
    }

    client.attackCooldown = playerAttackCooldown;
    client.swung = true;
    // The player's pets attack it too (decision E-480).
    client.foes.struck = entityId;
    client.foes.struckTick = m_state.clock().tick();
    client.hunger.exhaust(QcHunger::attack);

    const QcItemDefinition *held = m_state.heldItem(client);
    const QcItemStack weapon = client.inventory.selectedStack();
    // Strength and weakness change the blow (decision E-992).
    const double base = std::max(0.0, (held ? held->attackDamage : 1.0) + QcEffectRules::attackBonus(m_state.content(), client.effects.all()));
    // Sharpness, smite and bane of arthropods add to it (decisions E-864, E-1471).
    const double damage = base + QcCombatEnchanting::damageBonus(m_state.content(), weapon, definition);
    // A sprint attack pushes harder, as in the reference (decision E-971), and so does each level
    // of knockback (decision E-1471).
    const double knockback = (client.sprinting ? sprintKnockback : 1.0) + QcEnchanting::levelOf(m_state.content(), weapon, QcEnchantmentEffect::Knockback);
    // A sword sweeps around a blow that lands (decision E-1471); taken before the blow, which may
    // remove the creature.
    const QList<quint32> swept = QcSweepAttack::sweeps(m_state, client) ? QcSweepAttack::targets(m_state, client, entityId) : QList<quint32>{};
    if (hurtCreature(m_state, m_sounds,
                     {.creature = entityId, .damage = damage, .from = client.motion.position, .attacker = client.id, .knockback = knockback, .part = aim.part})) {
        afterBlow(client, entityId, weapon);
        QcSweepAttack::hit(m_state, m_sounds, client, swept, base);
    }

    // Weapons wear like tools, except in creative mode (decision E-282).
    if (held && held->durability > 0 && !client.rules().infiniteItems) {
        const int slot = client.inventory.selectedHotbarSlot();
        client.inventory.setSlot(slot, QcToolWear::worn(m_state, client.inventory.slot(slot)));
        m_inventory.send(client);
    }
}

void QcServerCombat::afterBlow(const QcServerClient &client, quint32 entityId, const QcItemStack &weapon)
{
    QcCreature *mob = m_state.entities().creatures().find(entityId);
    if (!mob || client.dead) {
        return;
    }
    const QcContentRegistry &content = m_state.content();
    const QcMobDefinition &definition = content.mobs()[mob->type];
    // Fire aspect sets it alight, unless fire does it no harm (decision E-1471).
    const int fire = QcEnchanting::levelOf(content, weapon, QcEnchantmentEffect::FireAspect);
    if (fire > 0 && !definition.fireImmune) {
        mob->burnTicks = std::max(mob->burnTicks, QcCombatEnchanting::fireTicks(fire));
    }
    // Bane of arthropods slows the arthropods it hurts.
    const int bane = definition.arthropod ? QcEnchanting::levelOf(content, weapon, QcEnchantmentEffect::BaneOfArthropods) : 0;
    if (bane > 0) {
        const int ticks = QcCombatEnchanting::baneSlownessTicks(bane, m_state.random().generateDouble());
        const QcStatusEffect slowness{.name = QStringLiteral("qtcraft:slowness"), .level = QcCombatEnchanting::baneSlownessLevel, .ticksLeft = ticks,
                                      .strength = 1.0, .giver = client.id};
        QcServerEffects::giveCreature(content, m_state.entities().creatures(), entityId, slowness);
    }
}

bool QcServerCombat::hurtCreature(QcServerState &state, QcServerSounds &sounds, const Blow &blow)
{
    QcCreature *mob = state.entities().creatures().find(blow.creature);
    if (!mob || QcPetOwners::isOthersPet(state, *mob, blow.attacker)) {
        return false;
    }

    const QcMobDefinition &definition = state.content().mobs()[mob->type];
    const QcVec3 lootPosition = mob->motion.position + QcVec3{0.0, definition.height * 0.5, 0.0};
    // Young animals give neither loot nor experience (like the reference); read before the hit
    // removes a dead creature.
    const bool young = mob->isYoung();
    const QString named = mob->name;

    // Hits during the short invulnerability after a hit do nothing and make no sound, unless they
    // are stronger: those deal the difference, silently (decision E-429).
    const QcHurtWindow::Take take = mob->wouldTake(QcMobDamageRules::ofBlow(state.content(), *mob, blow));
    if (take != QcHurtWindow::Take::Ignored) {
        const auto attacker = std::ranges::find_if(state.clients(), [&](const auto &client) { return client->id == blow.attacker; });
        const QString name = attacker != state.clients().end() ? (*attacker)->name : QString();
        QcGolemGrudges::noteBlow(state.world(), *mob, blow.attacker, name, state.info().worldTime);
    }
    const std::optional<QList<QcItemDrop>> drops = state.entities().creatures().damage(blow);
    if (drops) {
        state.entities().noteDeath(blow.creature);
        sounds.play(definition.deathSound, lootPosition);
        tellNamedDeath(state, named);
    } else if (take == QcHurtWindow::Take::Fresh) {
        sounds.play(definition.hurtSound, lootPosition);
    }

    if (drops) {
        // Like block drops (decision E-028) the loot falls where the mob died; only a grown
        // creature a player killed gives experience (decisions E-398, E-399).
        // Looting on the weapon of a blow by hand (decision E-1253); a shot has none, as in the
        // reference, where it counts the bow.
        const int looting = blow.projectile.isEmpty() ? lootingOf(state, blow.attacker) : 0;
        dropLoot(state, *drops, lootPosition, blow.attacker != 0, looting);
        if (!young && blow.attacker != 0) {
            QcServerExperience::drop(state, QcServerExperience::roll(state, definition.experience), lootPosition);
        }
    }
    if (take != QcHurtWindow::Take::Ignored) {
        tellGuide(state, blow, definition.name, drops.has_value(), lootPosition);
    }
    return take != QcHurtWindow::Take::Ignored;
}

void QcServerCombat::tellNamedDeath(QcServerState &state, const QString &name)
{
    if (name.isEmpty()) {
        return;
    }
    for (const auto &client : state.clients()) {
        if (client->state == QcServerClient::State::Playing) {
            client->connection->send(QcChatText::message(QT_TRANSLATE_NOOP("QcServerMessages", "%1 died"), {name}));
        }
    }
}

void QcServerCombat::woundCreature(QcServerState &state, QcServerSounds &sounds, quint32 id, double amount)
{
    const QcCreature *mob = state.entities().creatures().find(id);
    if (!mob) {
        return;
    }
    // Like a hit: the hurt sound when the damage takes as a fresh hit (not while the creature is
    // still invulnerable from the last, decision E-429), the death sound and the loot when it dies.
    const QcMobDefinition &definition = state.content().mobs()[mob->type];
    const QcVec3 centre = mob->motion.position + QcVec3{0.0, definition.height * 0.5, 0.0};
    const bool fresh = mob->wouldTake(QcMobDamageRules::ofWound(state.content(), *mob, amount)) == QcHurtWindow::Take::Fresh;
    if (const std::optional<QList<QcItemDrop>> drops = state.entities().creatures().wound(id, amount)) {
        sounds.play(definition.deathSound, centre);
        state.entities().noteDeath(id);
        dropLoot(state, *drops, centre);
    } else if (fresh) {
        sounds.play(definition.hurtSound, centre);
    }
}

void QcServerCombat::dropLoot(QcServerState &state, const QList<QcItemDrop> &drops, const QcVec3 &position, bool byPlayer, int looting)
{
    for (const QcItemDrop &drop : drops) {
        if ((drop.byPlayer && !byPlayer) || !QcDropRolls::drops(drop, looting, state.random())) {
            continue;
        }
        // A drop with a table gives one draw of the loot table (decision E-1106).
        if (!drop.table.isEmpty()) {
            const QList<QcItemStack> loot = QcContentLoot::draw(state.content(), drop.table, state.random().generate64());
            for (const QcItemStack &stack : loot) {
                state.entities().items().spawnScattered(stack, position, state.entities().newId());
            }
            continue;
        }
        // A drop with a maxCount gives between count and maxCount items, chosen evenly, and
        // looting adds its bonus (decision E-1253).
        const std::optional<QcItemId> item = state.content().itemId(drop.item);
        if (!item) {
            continue;
        }
        const int count = QcDropRolls::count(drop, looting, state.random());
        if (count > 0) {
            state.entities().items().spawnScattered({*item, count, 0}, position, state.entities().newId());
        }
    }
}
