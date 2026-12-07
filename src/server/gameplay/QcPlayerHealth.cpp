// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameplay/QcPlayerHealth.h"

#include "common/blockrules/QcDripstoneRules.h"
#include "common/content/registry/QcSoundKeys.h"
#include "common/core/QcWorldConstants.h"
#include "common/enchanting/QcArmourEnchanting.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/gameplay/QcEffectRules.h"
#include "common/inventory/QcArmour.h"
#include "common/physics/QcPhysics.h"
#include "common/protocol/QcChatText.h"
#include "server/advancements/QcServerAdvancements.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/dimensions/QcPlayerTravel.h"
#include "server/gameplay/QcSafeSpot.h"
#include "server/gameplay/QcServerCombat.h"
#include "server/gameplay/QcServerEffects.h"
#include "server/gameplay/QcServerInventory.h"
#include "server/gameplay/QcToolWear.h"
#include "server/items/QcServerExperience.h"

#include <QtMath>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// What a landing on the block under the feet does to a fall: honey and hay deal a share of its
// damage (decision E-1302); the tip of a stalagmite adds blocks to it and doubles it, counted
// without rounding the height down (decision E-1517, the role model's
// `causeFallDamage(fallDistance + 2.5F, 2.0F, …)`).
struct Landing
{
    double extra = 0.0;
    double share = 1.0;
    bool exact = false;
};

// The blocks a stalagmite's tip adds to a fall, and the factor of its damage. \qcshared
constexpr double stalagmiteExtra = 2.5;
constexpr double stalagmiteFactor = 2.0;

Landing landingUnder(const QcBlockAccess &world, const QcVec3 &feet)
{
    const std::optional<QcBlockId> block = world.blockAt(QcPhysics::blockContaining(feet - QcVec3{0.0, 0.01, 0.0}));
    const QcContentRegistry &content = world.content();
    if (!block || !content.isValidBlock(*block)) {
        return {};
    }
    if (QcDripstoneRules::isTip(content, *block, QcBlockFace::Up, false)) {
        return {.extra = stalagmiteExtra, .share = stalagmiteFactor, .exact = true};
    }
    return {.share = content.block(*block).fallDamage};
}

// The world yaw in degrees looking along `direction` (yaw 0 along -Z, positive turning right);
// none without a horizontal direction.
std::optional<float> yawTowards(const QcVec3 &direction)
{
    if (std::hypot(direction.x, direction.z) <= 0.0) {
        return std::nullopt;
    }
    return qcWrappedYaw(static_cast<float>(qRadiansToDegrees(std::atan2(direction.x, -direction.z))));
}

// The key of the chat line that tells of a death by `kind` (QcServerMessages).
const char *deathMessage(QcPlayerHealth::DamageKind kind)
{
    switch (kind) {
    case QcPlayerHealth::DamageKind::Void:
        return QT_TRANSLATE_NOOP("QcServerMessages", "%1 fell out of the world");
    case QcPlayerHealth::DamageKind::Effect:
        return QT_TRANSLATE_NOOP("QcServerMessages", "%1 died of a status effect");
    case QcPlayerHealth::DamageKind::Drowning:
        return QT_TRANSLATE_NOOP("QcServerMessages", "%1 drowned");
    case QcPlayerHealth::DamageKind::Kinetic:
        return QT_TRANSLATE_NOOP("QcServerMessages", "%1 experienced kinetic energy");
    case QcPlayerHealth::DamageKind::Freezing:
        return QT_TRANSLATE_NOOP("QcServerMessages", "%1 froze to death");
    case QcPlayerHealth::DamageKind::Unblockable:
    case QcPlayerHealth::DamageKind::Armoured:
    case QcPlayerHealth::DamageKind::Command:
    case QcPlayerHealth::DamageKind::Blow:
    case QcPlayerHealth::DamageKind::Shot:
    case QcPlayerHealth::DamageKind::Fire:
    case QcPlayerHealth::DamageKind::Blast:
        break;
    }
    return QT_TRANSLATE_NOOP("QcServerMessages", "%1 died");
}

// Whether the armour takes part of a hit of `kind`.
bool armoured(QcPlayerHealth::DamageKind kind)
{
    using Kind = QcPlayerHealth::DamageKind;
    return kind == Kind::Armoured || kind == Kind::Blow || kind == Kind::Shot || kind == Kind::Fire || kind == Kind::Blast;
}

// What protection enchantments count against a hit of `kind` (decision E-1472).
QcArmourEnchanting::Cause causeOf(QcPlayerHealth::DamageKind kind)
{
    switch (kind) {
    case QcPlayerHealth::DamageKind::Fire:
        return QcArmourEnchanting::Cause::Fire;
    case QcPlayerHealth::DamageKind::Blast:
        return QcArmourEnchanting::Cause::Blast;
    case QcPlayerHealth::DamageKind::Shot:
        return QcArmourEnchanting::Cause::Projectile;
    case QcPlayerHealth::DamageKind::Unblockable:
    case QcPlayerHealth::DamageKind::Armoured:
    case QcPlayerHealth::DamageKind::Command:
    case QcPlayerHealth::DamageKind::Void:
    case QcPlayerHealth::DamageKind::Effect:
    case QcPlayerHealth::DamageKind::Blow:
    case QcPlayerHealth::DamageKind::Drowning:
    case QcPlayerHealth::DamageKind::Kinetic:
    case QcPlayerHealth::DamageKind::Freezing:
        break;
    }
    return QcArmourEnchanting::Cause::General;
}

} // namespace

QcPlayerHealth::QcPlayerHealth(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory)
    : m_state(state)
    , m_sounds(sounds)
    , m_inventory(inventory)
{
}

void QcPlayerHealth::tick()
{
    for (const auto &client : m_state.clients()) {
        if (client->state == QcServerClient::State::Playing) {
            tickPlayer(*client, QcPhysics::tickDuration);
        }
    }
}

void QcPlayerHealth::tickPlayer(QcServerClient &client, double dt)
{
    // A lowered game rule shortens an open window at once (decision E-429).
    client.hurt.limit(m_state.info().playerInvulnerabilityTicks);
    client.hurt.tick();
    client.attackCooldown = std::max(0.0, client.attackCooldown - dt);

    // Waiting for his way home from the End he is in no place: no hunger, no void (decision E-1265).
    if (client.inCredits) {
        return;
    }
    if (!client.dead) {
        // Regeneration at high food, starvation at none (decision E-039). Starving is a hurt like
        // any other: it respects the invulnerability after a hurt and opens it, as in the reference
        // (decision E-429).
        const double change = client.hunger.tick(dt, client.health, QcServerClient::maxHealth);
        if (change > 0.0) {
            client.health = std::min(client.health + change, QcServerClient::maxHealth);
            sendHealth(client);
        } else if (change < 0.0) {
            damage(client, -change, {}, DamageKind::Unblockable);
        }
    }

    applyVoidDamage(client);
}

void QcPlayerHealth::applyVoidDamage(QcServerClient &client)
{
    // A spectator flies through the void unhurt (decision E-730).
    if (client.dead || !client.rules().tangible || !QcWorld::isInVoid(client.motion.position.y)) {
        client.voidTicks = 0;
        return;
    }

    // The first hit comes at once, then one every interval for as long as the player stays down.
    if (client.voidTicks % voidDamageIntervalTicks == 0) {
        damage(client, voidDamage, {}, DamageKind::Void);
    }
    ++client.voidTicks;
}

QcHurtWindow::Take QcPlayerHealth::damage(QcServerClient &client, double amount, const QcVec3 &knockback, DamageKind kind, quint32 creature)
{
    const bool fromVoid = kind == DamageKind::Void;
    const QcHurtWindow::Take take = fromVoid ? QcHurtWindow::Take::Fresh : client.hurt.wouldTake(amount);
    if (client.dead || take == QcHurtWindow::Take::Ignored || amount <= 0.0) {
        return QcHurtWindow::Take::Ignored;
    }
    if (client.rules().invulnerable && kind != DamageKind::Command && !fromVoid) {
        return QcHurtWindow::Take::Ignored;
    }
    // Nothing reaches a spectator, not even /kill: he would drop his survival inventory unseen
    // (decision E-730).
    // Nor a player waiting for his way home from the End (decision E-1265).
    if (!client.rules().tangible || client.inCredits) {
        return QcHurtWindow::Take::Ignored;
    }

    // During the invulnerability a stronger hit deals the difference to the strongest hit of the
    // window (before armour, as in the reference), without push, hurt sound or flash (decision E-429).
    const int ticks = m_state.info().playerInvulnerabilityTicks;
    amount = fromVoid ? client.hurt.force(amount, ticks) : client.hurt.take(amount, ticks);
    if (armoured(kind)) {
        amount = throughArmour(client, amount, kind);
    }
    if (!fromVoid && kind != DamageKind::Command) {
        amount = throughEffects(client, amount);
    }
    client.health = std::max(0.0, client.health - amount);
    client.hunger.hurt();
    client.hunger.exhaust(QcHunger::damageTaken);

    const bool fresh = take == QcHurtWindow::Take::Fresh;
    client.hurtThisTick = client.hurtThisTick || fresh;
    if (fresh || client.health <= 0.0) {
        m_sounds.play(QString::fromLatin1(client.health <= 0.0 ? QcSoundKeys::playerDeath : QcSoundKeys::playerHurt),
                      client.motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0});
    }

    // Worn armour holds back part of the push (decision E-1116).
    const double held = QcArmour::knockbackResistance(m_state.content(), client.equipment);
    if (fresh && knockback.length() > 0.0 && held < 1.0) {
        knock(client, knockback, 1.0 - held);
    }

    if (client.health <= 0.0) {
        die(client, kind, creature);
    }

    sendHealth(client, fresh, fresh ? yawTowards(QcVec3{} - knockback) : std::nullopt);
    return take;
}

void QcPlayerHealth::answerWithThorns(QcServerClient &client, quint32 creature)
{
    const QcContentRegistry &content = m_state.content();
    QcEquipment worn = client.equipment;
    bool changed = false;
    bool broke = false;
    for (QcItemStack &piece : worn.stacks) {
        const int level = QcEnchanting::levelOf(content, piece, QcEnchantmentEffect::Thorns);
        // Only thorns draw, so that the server's dice stay as they were without it.
        if (level <= 0 || !QcArmourEnchanting::thornsAnswer(level, m_state.random().generateDouble())) {
            continue;
        }
        const double damage = QcArmourEnchanting::thornsDamage(m_state.random().generateDouble());
        QcServerCombat::hurtCreature(m_state, m_sounds, {.creature = creature, .damage = damage, .from = client.motion.position, .attacker = client.id});
        if (!client.rules().infiniteItems) {
            piece = QcToolWear::wornArmour(m_state, piece, QcArmourEnchanting::thornsWear);
            broke = broke || piece.isEmpty();
            changed = true;
        }
    }
    if (changed) {
        m_inventory.equipmentWorn(client, worn, broke);
    }
}

void QcPlayerHealth::wearSoulSpeed(QcServerClient &client)
{
    const QcItemStack &boots = client.equipment.at(QcEquipmentSlot::Feet);
    const QcVec3 step = client.motion.position - client.previousPosition.value_or(client.motion.position);
    const bool walked = client.motion.onGround && std::hypot(step.x, step.z) > 0.0;
    if (!walked || client.rules().infiniteItems || QcEnchanting::levelOf(m_state.content(), boots, QcEnchantmentEffect::SoulSpeed) <= 0) {
        return;
    }
    const std::optional<QcBlockId> below = m_state.world().blockAt(QcPhysics::blockContaining(client.motion.position - QcVec3{0.0, 0.01, 0.0}));
    const bool soul = below && m_state.content().isValidBlock(*below) && m_state.content().block(*below).itemTags.contains(QLatin1StringView(QcWornEnchantments::soulSpeedTag));
    if (!soul || m_state.random().generateDouble() >= QcArmourEnchanting::soulSpeedWearChance) {
        return;
    }
    QcEquipment worn = client.equipment;
    worn.at(QcEquipmentSlot::Feet) = QcToolWear::wornArmour(m_state, boots, 1);
    if (worn != client.equipment) {
        m_inventory.equipmentWorn(client, worn, worn.at(QcEquipmentSlot::Feet).isEmpty());
    }
}

void QcPlayerHealth::knock(QcServerClient &client, const QcVec3 &direction, double strength)
{
    if (direction.length() <= 0.0 || strength <= 0.0) {
        return;
    }
    client.motion.velocity = QcMobManager::knockbackVelocity(direction.normalized(), strength);
    // Off the ground at once: the next step must not stop the push like a walk (decision E-971).
    client.motion.onGround = false;
    client.stateDirty = true;
}

void QcPlayerHealth::die(QcServerClient &client, DamageKind kind, quint32 creature)
{
    client.dead = true;
    // A respawned player starts without a window from the last life (decision E-429).
    client.hurt.clear();
    client.mining.pos.reset();
    client.drawing = false;
    client.effects.clear();
    // Old counts would let inputs move with effects the death took (decision E-992).
    client.movementEpochs.forgetPast();
    m_state.entities().noteDeath(client.id);
    forgetTeleports(client);

    client.connection->send(deathLine(client, kind, creature));

    // Catalogue items never fall into the world by themselves (decision E-283). Drops in the void
    // are removed at once by the item manager (decision E-288).
    if (!m_state.info().keepInventory && !QcGameModes::rules(client.gameMode).itemCatalogue) {
        m_inventory.dropAll(client);
        // Experience by the reference's rule: 7 points per level, at most 100, as orbs; the rest is
        // lost and the player comes back with none (decision E-398).
        QcServerExperience::drop(m_state, client.experience.deathDrop(), client.motion.position + QcVec3{0.0, 0.5, 0.0});
        client.experience = {};
    }
}

QcMsg::ChatMessage QcPlayerHealth::deathLine(const QcServerClient &client, DamageKind kind, quint32 creature) const
{
    // Only the creature of the killing hit itself: not the last that hurt the player
    // (QcServerClient::foes, which may lie before a dispenser's arrow in the same tick).
    const bool byCreature = (kind == DamageKind::Blow || kind == DamageKind::Shot) && creature != 0;
    const QcCreature *killer = byCreature ? m_state.entities().creatures().find(creature) : nullptr;
    if (!killer) {
        return QcChatText::message(deathMessage(kind), {client.name});
    }

    const char *key = kind == DamageKind::Shot ? QT_TRANSLATE_NOOP("QcServerMessages", "%1 was shot by %2")
                                               : QT_TRANSLATE_NOOP("QcServerMessages", "%1 was slain by %2");
    // A named creature by its name, as typed; another by its kind in the player's language.
    if (!killer->name.isEmpty()) {
        return QcChatText::message(key, {client.name, killer->name});
    }
    const QString kindKey = m_state.content().mobs()[killer->type].translationKey;
    return QcChatText::message(key, {client.name, m_state.content().translations().translate(kindKey, u"en"_s)}, {QString(), kindKey});
}

void QcPlayerHealth::forgetTeleports(const QcServerClient &client)
{
    for (QcProjectile &projectile : m_state.entities().projectiles().editableAll()) {
        const QcProjectileDefinition *definition = m_state.content().projectile(projectile.type);
        if (projectile.shooter == client.id && definition && definition->effect(QcHitEffect::teleport)) {
            projectile.shooter = 0;
        }
    }
}

double QcPlayerHealth::throughArmour(QcServerClient &client, double amount, DamageKind kind)
{
    const QcContentRegistry &content = m_state.content();
    const int points = QcArmour::points(content, client.equipment);
    if (points <= 0) {
        return amount;
    }

    // Protection enchantments take their share off what the armour lets through (decisions E-864,
    // E-1472); counted before the hit wears the armour, so a piece that breaks on this hit still
    // protects.
    const int protection = QcArmourEnchanting::protectionPoints(content, client.equipment, causeOf(kind));
    const double toughness = QcArmour::toughness(content, client.equipment);
    QcEquipment worn = client.equipment;
    const bool broke = !worn.wear(content, amount, [this](const QcItemStack &piece) { return QcToolWear::armourKeeps(m_state, piece); }).isEmpty();
    m_inventory.equipmentWorn(client, worn, broke);
    return QcEnchanting::reducedDamage(QcArmour::reducedDamage(amount, points, toughness), protection);
}

double QcPlayerHealth::throughEffects(QcServerClient &client, double amount) const
{
    const double resisted = amount * QcEffectRules::damageShare(m_state.content(), client.effects.all());
    const double absorbed = std::min(client.absorption, resisted);
    client.absorption -= absorbed;
    return resisted - absorbed;
}

bool QcPlayerHealth::fallHeldBack(float maxFallSpeed)
{
    // The speed of a free fall from fallDamageThreshold blocks: a slower limit never hurts.
    static const double hurtingSpeed = std::sqrt(2.0 * QcPhysics::gravity * fallDamageThreshold);
    return maxFallSpeed > 0.0f && maxFallSpeed < hurtingSpeed;
}

void QcPlayerHealth::afterMove(QcServerClient &client, bool wasOnGround, bool wasInWater, double previousY, float maxFallSpeed)
{
    // Falls are measured from their highest point, including the position before the first
    // airborne tick; water (also with only the feet in it, decision E-918), ladders, cobwebs and
    // flying break a fall.
    const bool wading = QcPhysics::feetInLiquid(m_state.world(), client.motion.position);
    // So does a fall that slow falling holds back, by the effects the step ran with (decision E-992).
    const bool floats = fallHeldBack(maxFallSpeed);
    // Sliding down a honey block too (decision E-1301).
    noteSlide(client);
    const bool held = client.motion.climbing || client.motion.slowed || client.motion.slideWall.has_value() || client.motion.flying || floats;
    if (client.motion.inWater || wasInWater || wading || held) {
        client.fallPeak = client.motion.position.y;
    } else if (!client.motion.onGround) {
        client.fallPeak = wasOnGround ? std::max(previousY, client.motion.position.y)
                                      : std::max(client.fallPeak, client.motion.position.y);
    } else if (!wasOnGround) {
        land(client, client.fallPeak - client.motion.position.y);
        client.fallPeak = client.motion.position.y;
    }
    wearSoulSpeed(client);
}

void QcPlayerHealth::land(QcServerClient &client, double height)
{
    // Jump boost lets a player fall further unhurt (decision E-992).
    const double harmless = fallDamageThreshold + QcEffectRules::fallTolerance(m_state.content(), client.effects.all());
    const Landing landing = landingUnder(m_state.world(), client.motion.position);
    const double beyond = height + landing.extra - harmless;
    if (beyond <= 0.0) {
        return;
    }
    // Protection and feather falling soften a fall (decision E-864); honey and hay soften it
    // first, rounded up as in the role model (decision E-1302).
    const int protection = QcArmourEnchanting::protectionPoints(m_state.content(), client.equipment, QcArmourEnchanting::Cause::Fall);
    const double steps = landing.exact ? beyond : std::floor(beyond);
    const double fall = QcEnchanting::reducedDamage(std::ceil(steps * landing.share), protection);
    if (fall > 0.0) {
        damage(client, fall, {});
    }
}

void QcPlayerHealth::noteSlide(QcServerClient &client)
{
    // As often as the role model's trigger: once a second while he slides (decision E-1304).
    const std::optional<QcBlockPos> wall = client.motion.slideWall;
    if (!wall || m_state.clock().tick() % slideReportTicks != 0) {
        return;
    }
    const QcBlockAccess &world = m_state.world();
    if (const std::optional<QcBlockId> block = world.blockAt(*wall)) {
        m_state.advancements().trigger(client, {.trigger = QcAdvancementTrigger::SlideDownBlock, .block = world.content().block(*block).name});
    }
}

void QcPlayerHealth::respawn(QcServerClient &client, const std::optional<QcPortalLinks::Destination> &atAnchor)
{
    if (!client.dead) {
        return;
    }

    client.dead = false;
    client.health = QcServerClient::maxHealth;
    client.hurt.clear();
    client.air.reset();
    client.frost.reset();
    // Frozen hunger keeps the survival values for the return to survival (decision E-282).
    if (!client.hunger.frozen()) {
        client.hunger.reset();
    }
    // At his soul anchor, else at the world spawn, wherever he died (decisions E-1110, E-1112). He
    // leaves from where he fell.
    QcServerDimension &home = atAnchor ? *atAnchor->dimension : m_state.spawnDimension();
    const QcVec3 spawn = atAnchor ? atAnchor->position : m_state.spawnPoint().position();
    QcPlayerTravel::move(m_state, client, home, spawn);
    client.motion = {};
    client.motion.position = spawn;

    sendHealth(client);
}

void QcPlayerHealth::soundHorn(QcServerClient &client, const QcItemDefinition &held)
{
    const QcItemId item = client.inventory.slot(client.inventory.selectedHotbarSlot()).item;
    const quint64 now = m_state.clock().tick();
    if (client.dead || now < client.throwReady.value(item, 0) || !held.horn) {
        return;
    }
    client.throwReady.insert(item, now + static_cast<quint64>(std::lround(held.horn->cooldownSeconds * QcPhysics::tickRate)));
    m_sounds.play(held.horn->sound, client.motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0});
}

void QcPlayerHealth::consume(QcServerClient &client)
{
    const QcItemDefinition *held = m_state.heldItem(client);
    // Armour in the hand is put on (decision E-234).
    if (held && held->armour) {
        m_inventory.equipHeld(client);
        return;
    }

    if (held && held->drink) {
        drink(client, *held);
        return;
    }
    if (held && held->horn) {
        soundHorn(client, *held);
        return;
    }

    // Full players do not eat (decision E-039), nor do players with frozen hunger (creative mode,
    // decision E-282): the survival values stay as they are and the food is not used up. Food that
    // cures (honey, decision E-1284) is taken at full hunger too, as the role model's honey bottle;
    // food that is always edible (chorus fruit, decision E-1361) also with frozen hunger.
    if (client.dead || !held || held->food <= 0 || (client.hunger.frozen() && !held->alwaysEdible)) {
        return;
    }
    const QcItemId item = client.inventory.slot(client.inventory.selectedHotbarSlot()).item;
    if (held->teleports && m_state.clock().tick() < client.throwReady.value(item, 0)) {
        return;
    }
    if (!client.hunger.frozen() && !client.hunger.eat(held->food, held->saturation)) {
        if (held->cures.isEmpty() && !held->alwaysEdible) {
            return;
        }
        client.hunger.feed(0, QcHunger::mealSaturation(held->food, held->saturation));
    }

    // Honey ends poison (decision E-1284); the client hears of it with its health.
    bool cured = false;
    for (const QString &effect : held->cures) {
        cured = client.effects.remove(effect) || cured;
    }
    if (cured) {
        sendHealth(client);
    }
    // Soup leaves its bowl behind (decision E-212). Creative players keep what they eat.
    if (!held->emptiesTo.isEmpty() && m_state.content().itemId(held->emptiesTo)) {
        m_inventory.exchangeHeld(client, held->emptiesTo);
    } else if (!client.rules().infiniteItems) {
        client.inventory.removeFromSlot(client.inventory.selectedHotbarSlot(), 1);
    }
    m_sounds.play(QString::fromLatin1(QcSoundKeys::playerEat), client.motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0});
    if (held->teleports) {
        teleportEater(client, *held->teleports, item);
    }
    sendFood(client);
    m_inventory.send(client);
}

void QcPlayerHealth::teleportEater(QcServerClient &client, const QcEatTeleport &teleport, QcItemId item)
{
    // The cooldown starts whether a place is found or not, as in the role model.
    client.throwReady.insert(item, m_state.clock().tick() + static_cast<quint64>(std::lround(teleport.cooldownSeconds / QcPhysics::tickDuration)));

    QcServerDimension &dimension = m_state.dimensionOf(client);
    const QcSafeSpot::Search search{.range = teleport.range, .attempts = teleport.attempts, .cells = QcSafeSpot::cellsOf(QcPhysics::playerHeight)};
    const std::optional<QcVec3> place = QcSafeSpot::randomAround(dimension.world(), client.motion.position, search, m_state.random());
    if (!place) {
        return;
    }
    if (!teleport.sound.isEmpty()) {
        m_sounds.play(teleport.sound, client.motion.position);
    }
    QcPlayerTravel::move(m_state, client, dimension, *place);
    if (!teleport.sound.isEmpty()) {
        m_sounds.play(teleport.sound, *place);
    }
}

void QcPlayerHealth::drink(QcServerClient &client, const QcItemDefinition &held)
{
    if (client.dead) {
        return;
    }

    // Milk ends every status effect (decision E-500); the client hears of it with its health.
    if (held.drink->clearsEffects && client.effects.clear()) { // NOLINT(bugprone-unchecked-optional-access): consume() checked it
        sendHealth(client);
    }
    // What a potion gives (decision E-1061).
    for (const QcPotionEffect &effect : held.drink->effects) { // NOLINT(bugprone-unchecked-optional-access): consume() checked it
        const int ticks = static_cast<int>(std::lround(effect.seconds / QcPhysics::tickDuration));
        QcServerEffects::givePlayer(m_state, client, {effect.effect, effect.level, ticks});
    }
    // Creative players keep what they drink, like the items they place.
    if (!client.rules().infiniteItems) {
        if (!held.emptiesTo.isEmpty() && m_state.content().itemId(held.emptiesTo)) {
            m_inventory.exchangeHeld(client, held.emptiesTo);
        } else {
            client.inventory.removeFromSlot(client.inventory.selectedHotbarSlot(), 1);
        }
    }
    m_sounds.play(QString::fromLatin1(QcSoundKeys::playerDrink), client.motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0});
    m_inventory.send(client);
}

void QcPlayerHealth::sendHealth(QcServerClient &client, bool hurt, std::optional<float> hurtFrom)
{
    client.sentEffects = client.effects;
    // The count goes with the effects it stands for: the client quotes it once it knows them.
    client.movementEpochs.update(QcEffectRules::movement(m_state.content(), client.effects.all()), m_state.clock().tick());
    client.connection->send(QcMsg::PlayerHealth{client.health, QcServerClient::maxHealth, client.dead, client.burnTicks > 0, client.effects.all(), hurt, hurtFrom,
                                                client.absorption, client.movementEpochs.epoch()});
}

void QcPlayerHealth::sendFood(QcServerClient &client)
{
    client.sentFood = client.hunger.food();
    client.connection->send(QcMsg::PlayerFood{client.hunger.food(), QcHunger::maxFood});
}
