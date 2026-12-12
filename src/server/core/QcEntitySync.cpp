// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/core/QcEntitySync.h"

#include "common/enchanting/QcGlintRule.h"
#include "common/gameplay/QcEffectRules.h"
#include "server/bosses/QcHydraRules.h"
#include "server/core/QcServerState.h"
#include "server/villages/QcVillagerLooks.h"

#include <algorithm>
#include <cmath>

namespace {

quint16 flagsOf(const QcEntity &entity, bool swung, bool sneaking, bool sprinting)
{
    const QcEntityMotion &motion = entity.motion;
    // Sneaking in flight is descending: the figure does not crouch (decision E-284).
    const bool crouching = sneaking && !motion.flying && !motion.gliding;
    return static_cast<quint16>((swung ? QcMsg::Swing : 0) | (motion.onGround ? QcMsg::OnGround : 0) | (motion.inWater ? QcMsg::InWater : 0)
                   | (crouching ? QcMsg::Sneaking : 0) | (sprinting ? QcMsg::Sprinting : 0) | (entity.burnTicks > 0 ? QcMsg::Burning : 0));
}

// One of `item`; empty for no item.
QcItemStack oneOf(QcItemId item)
{
    return item == qcNoItem ? QcItemStack() : QcItemStack{item, 1, 0};
}

// What a creature holds: the potion it drinks (decisions E-623, E-1105), else what one that
// barters looks at (E-1081, the whole stack), else the block a shadewalker carries (decision
// E-460), else its kind's item (an archer's bow, decision E-426).
QcItemStack heldBy(const QcCreature &creature, const QcMobDefinition &kind)
{
    if (kind.drinks && creature.archer.has() && creature.archer->drinking()) {
        return oneOf(creature.archer->drinkItem);
    }
    if (creature.barter && creature.barter->admires()) {
        return creature.barter->admiring;
    }
    return oneOf(creature.carriedItem != qcNoItem ? creature.carriedItem : kind.heldItemId);
}

// `now` holding `stack`: its item and whether it glints (decision E-1275, QcGlintRule::shows).
QcMsg::EntityMove holding(QcMsg::EntityMove now, const QcItemStack &stack, const QcContentRegistry &content)
{
    now.held = stack.isEmpty() ? qcNoItem : stack.item;
    now.heldGlints = QcGlintRule::shows(content, stack);
    return now;
}

// The move of a creature: `now` with its turn, health, flags and what it holds.
QcMsg::EntityMove creatureMove(QcMsg::EntityMove now, const QcCreature &creature, const QcContentRegistry &content)
{
    const QcMobDefinition &kind = content.mobs()[creature.type];
    const quint16 breeding = static_cast<quint16>((creature.isYoung() ? QcMsg::Young : 0) | (creature.love > 0.0 ? QcMsg::InLove : 0)
                                     | QcMsg::poseFlags(creature.pose));
    now.yaw = creature.yaw;
    // A creature that swims in pulses tilts along its way (decision E-974); a shellward sends how
    // far its shell is open (decision E-1211), a shade dragon how far it has settled on its perch
    // (decision E-1237); others send no pitch.
    now.pitch = creature.shell ? static_cast<float>(creature.shell->open) * QcMsg::shellPitch : creature.tilt;
    if (creature.dragon) {
        now.pitch = static_cast<float>(creature.dragon->settled) * QcMsg::shellPitch;
    }
    now.health = creature.health;
    now.hurt = creature.hurtUnsent;
    now.struck = creature.struckUnsent;
    // A drifter that flares shows the flames of a burning body (decision E-1056).
    const quint16 flare = creature.drifter && creature.drifter->flares ? QcMsg::Burning : 0;
    now.flags = static_cast<quint16>(flagsOf(creature, creature.attackedThisTick, false, false) | breeding | flare);
    now = holding(now, heldBy(creature, kind), content);
    if (creature.archer.has() && creature.archer->drawing()) {
        now.flags = static_cast<quint16>(now.flags | QcMsg::Drawing);
    }
    if (creature.dragon && creature.dragon->gaping()) {
        now.flags = static_cast<quint16>(now.flags | QcMsg::Gaping);
    }
    return now;
}

// The look a creature is drawn with: a villager's clothes (decision E-411) and the collar colour in
// the shirt colour (QcTint::Collar, decision E-480): a tame creature's own, a wild one of a kind with
// a collar (a summoned dog) its kind's default.
QcAppearance creatureLook(const QcCreature &creature, const QcContentRegistry &content)
{
    QcAppearance look;
    if (creature.isVillager()) {
        look = QcVillagerLooks::appearanceOf(content, creature.type, *creature.villager);
    }
    if (creature.isTame()) {
        look.shirtColor = creature.tame->collar;
    } else if (const auto &tameable = content.mobs()[creature.type].tameable; tameable && tameable->hasCollar()) {
        look.shirtColor = tameable->collarColor(tameable->collarDefault).value_or(0);
    }
    return look;
}

// The move of a player: `now` with the view, health and flags (`riding` a minecart).
QcMsg::EntityMove playerMove(QcMsg::EntityMove now, const QcServerClient &player, bool riding)
{
    now.yaw = player.yaw;
    now.health = player.health;
    now.hurt = player.hurtThisTick;
    now.pitch = player.pitch;
    now.flags = flagsOf(player, player.swung, player.sneaking, player.sprinting);
    if (riding) {
        now.flags = static_cast<quint16>((now.flags & ~QcMsg::Sneaking) | QcMsg::Riding);
    }
    if (player.drawing) {
        now.flags = static_cast<quint16>(now.flags | QcMsg::Drawing);
    }
    // Others see the glide (decision E-1340): the figure lies along its flight, the wings spread.
    if (player.motion.gliding && !riding) {
        now.flags = static_cast<quint16>(now.flags | QcMsg::Gliding);
    }
    return now;
}

// One of the item that placed a cart or boat; empty for an item the content does not know.
QcItemStack vehicleItem(const QcContentRegistry &content, const QString &name)
{
    const std::optional<QcItemId> item = content.itemId(name);
    return item ? QcItemStack{*item, 1, 0} : QcItemStack();
}

// Whether the boat's driver paddles (decision E-920).
bool paddled(const QcBoat &boat)
{
    return boat.driver != 0 && boat.rowing;
}

// What stands in the count of a boat: its yaw in tenths of a degree and whether its driver paddles,
// so a turn on the spot and the paddles starting or stopping each send a move.
int boatCount(const QcBoat &boat)
{
    return static_cast<int>(std::lround(boat.yaw * 10.0f)) * 2 + (paddled(boat) ? 1 : 0);
}

// The count a client knows a projectile by: whether it sticks and burns (decision E-1475), and a
// cloud's `radius` in half metres (decision E-1233), so that a growing cloud is sent anew.
int projectileCount(const QcProjectile &projectile, double radius)
{
    return (projectile.stuck ? 1 : 0) + (projectile.burnTicks > 0 ? 2 : 0) + 4 * static_cast<int>(std::lround(radius * 2.0));
}

// What a client needs to know of a projectile: stuck in something, or open to a blow (decision
// E-1053).
quint16 flagsOf(const QcProjectile &projectile, const QcContentRegistry &content)
{
    // A burning shot shows its flames (decision E-1475).
    const quint16 burning = projectile.burnTicks > 0 ? QcMsg::Burning : quint16{0};
    if (projectile.stuck) {
        return static_cast<quint16>(QcMsg::Stuck | burning);
    }
    const QcProjectileDefinition *kind = content.projectile(projectile.type);
    return static_cast<quint16>((kind && kind->deflectable ? QcMsg::Deflectable : quint16{0}) | burning);
}

// What a client sees of `projectile`: turned along its flight, a stuck one where it points
// (decision E-425), and a cloud's radius (decision E-1233), by which the client draws its breath.
QcMsg::EntityMove projectileMove(QcMsg::EntityMove now, const QcProjectile &projectile, const QcContentRegistry &content)
{
    now.yaw = projectile.yaw;
    now.pitch = projectile.pitch;
    now.flags = flagsOf(projectile, content);
    const QcProjectileDefinition *definition = content.projectile(projectile.type);
    now.health = definition && definition->linger ? definition->linger->radiusAt(projectile.age, projectile.shrunk) : 0.0;
    return now;
}

// The spawn of `entity` with what every kind sends: what `now` says of it; the rest per kind.
QcMsg::EntitySpawn spawnFrom(const QcEntity &entity, const QcMsg::EntityMove &now)
{
    return {.id = entity.id,
            .kind = entity.kind,
            .name = QString(),
            .position = now.position,
            .yaw = now.yaw,
            .health = now.health,
            .item = {},
            .appearance = {},
            .pitch = now.pitch,
            .flags = now.flags,
            .held = now.held,
            .heldGlints = now.heldGlints};
}

} // namespace

QcEntitySync::QcEntitySync(QcServerState &state)
    : m_state(state)
    , m_bossBars(state)
{
}

void QcEntitySync::sync(QcServerClient &client)
{
    Pass pass{*this, client, {}, {}};
    std::as_const(m_state.entities()).forEach([&pass](const QcEntity &entity) { pass.consider(entity); });
    pass.removeUnseen();

    if (!pass.moves.moves.isEmpty()) {
        pass.moves.timeMs = m_state.clock().playerTimeNs() / 1'000'000;
        client.connection->send(pass.moves);
    }
    m_bossBars.update(client);
}

QcMsg::EntityMove QcEntitySync::seen(const QcEntity &entity) const
{
    QcMsg::EntityMove now{.id = entity.id, .position = entity.motion.position};
    switch (entity.kind) {
    case QcEntityKind::Creature: {
        const auto &creature = entity.as<QcCreature>();
        now = creatureMove(now, creature, m_state.content());
        if (creature.saddled) {
            now.flags = static_cast<quint16>(now.flags | QcMsg::Saddled);
        }
        if (creature.bee && creature.bee->pollen) {
            now.flags = static_cast<quint16>(now.flags | QcMsg::Pollen);
        }
        if (creature.hydra && QcHydraRules::showsArmour(creature, m_state.content().mobs()[creature.type])) {
            now.flags = static_cast<quint16>(now.flags | QcMsg::Armoured);
        }
        if (creature.effects && QcEffectRules::invisible(m_state.content(), creature.effects->all())) {
            now.flags = static_cast<quint16>(now.flags | QcMsg::Invisible);
        }
        break;
    }
    case QcEntityKind::Player: {
        const auto &player = entity.as<QcServerClient>();
        now = playerMove(now, player, m_state.entities().minecarts().ridden(player.id) || m_state.entities().boats().drivenBy(player.id)
                                     || m_state.entities().creatures().riddenBy(player.id));
        now = holding(now, player.inventory.selectedStack(), m_state.content());
        if (QcEffectRules::invisible(m_state.content(), player.effects.all())) {
            now.flags = static_cast<quint16>(now.flags | QcMsg::Invisible);
        }
        break;
    }
    case QcEntityKind::Minecart:
        now.yaw = entity.yaw;
        break;
    case QcEntityKind::Boat:
        // Floating it bobs on the client (decision E-920).
        now.yaw = entity.yaw;
        now.flags = static_cast<quint16>((entity.motion.inWater ? QcMsg::InWater : 0) | (paddled(entity.as<QcBoat>()) ? QcMsg::Rowing : 0));
        break;
    case QcEntityKind::MovingBlock:
        now.position = QcMovingBlocks::positionAt(entity.as<QcMovingBlock>(), m_state.clock().tick());
        break;
    case QcEntityKind::ArmourStand: {
        const auto &stand = entity.as<QcArmourStand>();
        now.yaw = stand.yaw;
        now = holding(now, stand.held, m_state.content());
        break;
    }
    case QcEntityKind::ExperienceOrb:
        // The client draws an orb by its value (decision E-398).
        now.health = entity.as<QcExperienceOrb>().value;
        break;
    case QcEntityKind::Projectile:
        now = projectileMove(now, entity.as<QcProjectile>(), m_state.content());
        break;
    case QcEntityKind::PrimedExplosive:
        // The client flashes it by the ticks left (decision E-604).
        now.health = entity.as<QcPrimedExplosive>().fuse;
        break;
    case QcEntityKind::Item:
    case QcEntityKind::FallingBlock:
    case QcEntityKind::Hanging:
        break;
    }
    return now;
}

QcMsg::EntitySpawn QcEntitySync::spawnOf(const QcEntity &entity, const QcMsg::EntityMove &now) const
{
    QcMsg::EntitySpawn spawn = spawnFrom(entity, now);
    switch (entity.kind) {
    case QcEntityKind::Player: {
        const auto &player = entity.as<QcServerClient>();
        spawn.name = player.name;
        spawn.appearance = player.appearance;
        spawn.equipment = player.equipment;
        break;
    }
    case QcEntityKind::Item:
        // Only what draws it: a dropped backpack keeps its contents to the server (decision E-832).
        spawn.item = entity.as<QcItemEntity>().stack.forDisplay();
        break;
    case QcEntityKind::FallingBlock:
        spawn.block = entity.as<QcFallingBlock>().block;
        break;
    case QcEntityKind::MovingBlock:
        spawn.block = entity.as<QcMovingBlock>().block;
        break;
    case QcEntityKind::PrimedExplosive:
        spawn.block = entity.as<QcPrimedExplosive>().block;
        break;
    case QcEntityKind::ArmourStand: {
        const auto &stand = entity.as<QcArmourStand>();
        spawn.name = stand.name;
        spawn.equipment = stand.equipment;
        spawn.stand = stand.pose;
        spawn.appearance.cape = stand.cape;
        break;
    }
    case QcEntityKind::Creature:
        spawn.creatureType = entity.as<QcCreature>().type;
        spawn.name = entity.as<QcCreature>().name;
        spawn.appearance = creatureLook(entity.as<QcCreature>(), m_state.content());
        spawn.beamTarget = entity.as<QcCreature>().beamTarget;
        break;
    case QcEntityKind::ExperienceOrb:
        break;
    case QcEntityKind::Projectile: {
        // The client draws it as its item (an arrow).
        const QcProjectileDefinition *definition = m_state.content().projectile(entity.as<QcProjectile>().type);
        if (const std::optional<QcItemId> item = definition ? m_state.content().itemId(definition->item) : std::nullopt) {
            spawn.item = {*item, 1, 0};
        }
        break;
    }
    case QcEntityKind::Hanging: {
        // Its own item names its motifs (decision E-790); a frame shows the stack it holds.
        const auto &hanging = entity.as<QcHangingEntity>();
        spawn.hanging = hanging.hanging;
        spawn.item = hanging.held.forDisplay();
        spawn.held = m_state.content().itemId(hanging.item).value_or(qcNoItem);
        break;
    }
    case QcEntityKind::Minecart:
        // The cart's item tells what it carries (QcItemDefinition::cartBlock).
        spawn.item = vehicleItem(m_state.content(), entity.as<QcMinecart>().item);
        break;
    case QcEntityKind::Boat:
        // The boat's item tells what it is built of (QcItemDefinition::boatBlock).
        spawn.item = vehicleItem(m_state.content(), entity.as<QcBoat>().item);
        break;
    }
    return spawn;
}

void QcEntitySync::Pass::consider(const QcEntity &entity)
{
    // Items and orbs: small, many, seen from closer and sent again when their count or value changed.
    const bool orb = entity.kind == QcEntityKind::ExperienceOrb;
    const bool item = entity.kind == QcEntityKind::Item || orb;
    if (&entity == &client || entity.dormant || (item && !orb && entity.as<QcItemEntity>().surplus)) {
        return;
    }

    const QcVec3 position = entity.kind == QcEntityKind::MovingBlock
                                ? QcMovingBlocks::positionAt(entity.as<QcMovingBlock>(), sync.m_state.clock().tick())
                                : entity.motion.position;
    if ((position - client.motion.position).length() > (item ? itemViewDistance : entityViewDistance)) {
        return;
    }

    const QcMsg::EntityMove now = sync.seen(entity);

    visible.insert(entity.id);
    // Projectiles count whether they stick and burn, so sticking, falling again and burning out send
    // them anew.
    const bool projectile = entity.kind == QcEntityKind::Projectile;
    const int count = orb ? entity.as<QcExperienceOrb>().value
                      : item ? entity.as<QcItemEntity>().stack.count
                      : entity.kind == QcEntityKind::Boat ? boatCount(entity.as<QcBoat>())
                             : projectile ? projectileCount(entity.as<QcProjectile>(), now.health) : 0;
    const auto known = client.view.known.find(entity.id);
    if (known == client.view.known.end()) {
        client.view.known.insert(entity.id, {count, now.position});
        client.connection->send(sync.spawnOf(entity, now));
        return;
    }

    update(entity, now, {known, count});
}

void QcEntitySync::Pass::update(const QcEntity &entity, const QcMsg::EntityMove &now, const Known &known)
{
    const int count = known.count;
    const bool projectile = entity.kind == QcEntityKind::Projectile;

    switch (entity.kind) {
    case QcEntityKind::Item:
    case QcEntityKind::ExperienceOrb:
    case QcEntityKind::Projectile:
        // Sent again when the count (a projectile: whether it sticks) changed, moved only when the
        // position did.
        if (known.entry->count != count && projectile) {
            // Stuck or falling again: the new state, a move to where it is and a stop sample after it.
            *known.entry = {count, now.position, true};
            client.connection->send(sync.spawnOf(entity, now));
            moves.moves.append(now);
        } else if (known.entry->count != count) {
            *known.entry = {count, now.position, false};
            client.connection->send(sync.spawnOf(entity, now));
        } else if (const std::optional<QcServerClient::SentEntity> moved = QcEntitySync::changedMove(*known.entry, now, itemMoveThreshold)) {
            *known.entry = *moved;
            moves.moves.append(now);
        }
        break;
    case QcEntityKind::Minecart:
        // A cart standing still sends nothing.
        if (const std::optional<QcServerClient::SentEntity> moved = QcEntitySync::changedMove(*known.entry, now, cartMoveThreshold)) {
            *known.entry = *moved;
            moves.moves.append(now);
        }
        break;
    case QcEntityKind::Boat:
        // A boat lying still sends nothing; one that turns on the spot sends its turn (its yaw in
        // tenths of a degree stands in the count).
        if (const std::optional<QcServerClient::SentEntity> moved = QcEntitySync::changedMove(*known.entry, now, cartMoveThreshold)) {
            *known.entry = *moved;
            known.entry->count = count;
            moves.moves.append(now);
        } else if (known.entry->count != count) {
            known.entry->count = count;
            known.entry->moving = true;
            moves.moves.append(now);
        }
        break;
    case QcEntityKind::ArmourStand:
    case QcEntityKind::Hanging:
        // Stands, frames and paintings send no moves: a spawn when they changed or were pushed.
        if (client.view.stale.remove(entity.id)) {
            client.connection->send(sync.spawnOf(entity, now));
        }
        break;
    default:
        // A known entity sent again (new look) still moves, swings and flashes in this tick.
        if (client.view.stale.remove(entity.id)) {
            client.connection->send(sync.spawnOf(entity, now));
        }
        moves.moves.append(now);
        break;
    }
}

std::optional<QcServerClient::SentEntity> QcEntitySync::changedMove(const QcServerClient::SentEntity &known, const QcMsg::EntityMove &now,
                                                                      double threshold)
{
    if ((known.position - now.position).length() > threshold) {
        return QcServerClient::SentEntity{known.count, now.position, true};
    }

    // Came to rest: one more move where it stays (a stop sample), so the client ends its motion
    // there instead of continuing the last step past the newest snapshot (QcSnapshotBuffer).
    if (known.moving) {
        return QcServerClient::SentEntity{known.count, now.position, false};
    }
    return std::nullopt;
}

void QcEntitySync::Pass::removeUnseen()
{
    QList<quint32> gone;
    for (auto it = client.view.known.begin(); it != client.view.known.end();) {
        if (!visible.contains(it.key())) {
            gone.append(it.key());
            client.view.stale.remove(it.key());
            it = client.view.known.erase(it);
        } else {
            ++it;
        }
    }

    // In the order of the ids, so the removals of a tick reach the client in the same order every time.
    std::ranges::sort(gone);
    for (const quint32 id : std::as_const(gone)) {
        client.connection->send(QcMsg::EntityRemove{id, sync.m_state.entities().diedThisTick(id)});
    }
}
