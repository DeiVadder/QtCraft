// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/animals/QcRammerBrain.h"

#include "common/content/mobs/QcMobDefinition.h"
#include "common/content/mobs/QcMobVariants.h"
#include "common/content/registry/QcContentRegistry.h"
#include "server/animals/QcGoatLeap.h"
#include "server/animals/QcRamState.h"
#include "server/core/QcServerWorld.h"
#include "server/entities/QcCreature.h"
#include "server/mobbrains/QcMobSteering.h"

#include <cmath>

namespace {

// Where a target is and how big it is.
struct TargetBody
{
    QcVec3 feet;
    QcPhysics::BodySize size;
};

// Returns the body of the target of `state` in the tick of `context`; nothing when it is gone.
std::optional<TargetBody> targetBody(const QcRamState &state, const QcMobBrain::Context &context)
{
    if (state.targetIsPlayer) {
        for (const QcMobManager::PlayerView &player : *context.players) {
            if (player.entityId == state.target && player.alive && player.targetable) {
                return TargetBody{.feet = player.position, .size = {}};
            }
        }
        return std::nullopt;
    }
    for (const QcCreature &other : context.mobs) {
        if (other.id == state.target && other.health > 0.0) {
            const QcMobDefinition &kind = context.world.content().mobs()[other.type];
            return TargetBody{.feet = other.motion.position, .size = {.width = kind.width, .height = kind.height}};
        }
    }
    return std::nullopt;
}

// The horizontal unit vector from `from` to `to`.
QcVec3 flatTowards(const QcVec3 &from, const QcVec3 &to)
{
    return QcVec3{to.x - from.x, 0.0, to.z - from.z}.normalized();
}

double flatDistance(const QcVec3 &a, const QcVec3 &b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

int secondsToTicks(double seconds)
{
    return static_cast<int>(std::lround(seconds * QcPhysics::tickRate));
}

} // namespace

QcPhysics::Steering QcRammerBrain::think(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int thinkTicks)
{
    QcRamState &state = *mob.ram; // NOLINT(bugprone-unchecked-optional-access): every rammer has one (QcCreature::addBrainState)
    state.events = 0;
    const int ticks = std::max(1, thinkTicks);
    if (definition.ram && state.ramTicks < 0) {
        state.ramTicks = ramPause(*definition.ram);
    }
    if (definition.leap && state.leapTicks < 0) {
        state.leapTicks = secondsToTicks(definition.leap->minSeconds + random().bounded(definition.leap->maxSeconds - definition.leap->minSeconds));
    }

    // In the air of a leap it holds its course until it lands.
    if (state.leap.length() > 0.0) {
        if (!mob.motion.onGround || mob.motion.velocity.y > 0.0) {
            return {.wish = state.leap.normalized(), .speed = state.leap.length()};
        }
        state.leap = {};
    }

    // A hurt one flees instead of ramming.
    if (state.busy() && mob.fleeTimer > 0.0 && definition.ram) {
        state.rest(ramPause(*definition.ram));
    }
    if (state.busy()) {
        return ram(mob, definition, context);
    }

    if (definition.ram) {
        state.ramTicks -= ticks;
        if (state.ramTicks <= 0 && mob.fleeTimer <= 0.0) {
            if (startRam(mob, definition, context)) {
                return ram(mob, definition, context);
            }
            state.ramTicks = secondsToTicks(retrySeconds);
        }
    }

    if (definition.leap) {
        state.leapTicks -= ticks;
        if (state.leapTicks <= 0 && mob.motion.onGround && !mob.motion.inWater) {
            const QcPhysics::BodySize size{.width = definition.width, .height = definition.height};
            state.leapTicks = secondsToTicks(retrySeconds);
            if (const std::optional<QcVec3> velocity = QcGoatLeap::find(context.world, mob.motion.position, size, *definition.leap, random())) {
                mob.motion.velocity = *velocity;
                mob.motion.onGround = false;
                state.leap = {velocity->x, 0.0, velocity->z};
                state.leapTicks = secondsToTicks(definition.leap->minSeconds + random().bounded(definition.leap->maxSeconds - definition.leap->minSeconds));
                state.events |= QcRamState::leapt;
                mob.yaw = QcMobSteering::yawTowards(state.leap);
                mob.path.clear();
                return {.wish = state.leap.normalized(), .speed = state.leap.length()};
            }
        }
    }
    return QcPassiveBrain::think(mob, definition, context, thinkTicks);
}

int QcRammerBrain::ramPause(const QcRamDefinition &ram)
{
    return secondsToTicks(ram.minSeconds + random().bounded(ram.maxSeconds - ram.minSeconds));
}

bool QcRammerBrain::startRam(QcCreature &mob, const QcMobDefinition &definition, const Context &context)
{
    const QcRamDefinition &ramming = *definition.ram; // NOLINT(bugprone-unchecked-optional-access): the caller checks
    QcRamState &state = *mob.ram;                     // NOLINT(bugprone-unchecked-optional-access): see think
    const QcVec3 &at = mob.motion.position;
    double best = ramming.maxDistance;
    bool found = false;
    const auto consider = [&](quint32 id, bool player, const QcVec3 &feet) {
        const double distance = flatDistance(at, feet);
        if (distance >= ramming.minDistance && distance <= best && std::abs(feet.y - at.y) < ramming.maxDistance) {
            best = distance;
            state.target = id;
            state.targetIsPlayer = player;
            state.direction = flatTowards(at, feet);
            found = true;
        }
    };

    // The nearest player or creature of another breed between the ram's distances.
    for (const QcMobManager::PlayerView &player : *context.players) {
        if (player.alive && player.targetable && !player.seated) {
            consider(player.entityId, true, player.position);
        }
    }
    const QcCreatureKindId breed = QcMobVariants::breedOf(context.world.content(), mob.type);
    for (const QcCreature &other : context.mobs) {
        if (other.id != mob.id && other.health > 0.0 && QcMobVariants::breedOf(context.world.content(), other.type) != breed) {
            consider(other.id, false, other.motion.position);
        }
    }
    if (!found) {
        return false;
    }

    state.phase = QcRamState::Phase::Preparing;
    state.phaseTicks = secondsToTicks(ramming.prepareSeconds);
    state.events |= QcRamState::prepared;
    mob.path.clear();
    return true;
}

QcPhysics::Steering QcRammerBrain::ram(QcCreature &mob, const QcMobDefinition &definition, const Context &context)
{
    const QcRamDefinition &ramming = *definition.ram; // NOLINT(bugprone-unchecked-optional-access): only rammers with a ram get busy
    QcRamState &state = *mob.ram;                     // NOLINT(bugprone-unchecked-optional-access): see think
    const std::optional<TargetBody> target = targetBody(state, context);
    if (!target) {
        state.rest(ramPause(ramming));
        return {};
    }

    if (state.phase == QcRamState::Phase::Preparing) {
        // It stands and faces where the target is; the charge goes there.
        state.direction = flatTowards(mob.motion.position, target->feet);
        mob.yaw = QcMobSteering::yawTowards(state.direction);
        if (--state.phaseTicks <= 0) {
            state.phase = QcRamState::Phase::Charging;
            state.phaseTicks = secondsToTicks(ramming.chargeSeconds);
        }
        return {};
    }

    // Charging: straight on until it meets the target, a wall or runs out of time.
    if (meetTarget(mob, definition, context)) {
        state.rest(ramPause(ramming));
        return {};
    }
    const int charged = secondsToTicks(ramming.chargeSeconds) - state.phaseTicks;
    const double flat = std::hypot(mob.motion.velocity.x, mob.motion.velocity.z);
    if (charged > 2 && flat < ramming.speed * 0.25) {
        runIntoWall(mob, definition, context);
        state.rest(ramPause(ramming));
        return {};
    }
    if (--state.phaseTicks <= 0) {
        state.rest(ramPause(ramming));
        return {};
    }
    mob.yaw = QcMobSteering::yawTowards(state.direction);
    return {.wish = state.direction, .speed = ramming.speed};
}

bool QcRammerBrain::meetTarget(QcCreature &mob, const QcMobDefinition &definition, const Context &context)
{
    const QcRamDefinition &ramming = *definition.ram; // NOLINT(bugprone-unchecked-optional-access): see ram
    QcRamState &state = *mob.ram;                     // NOLINT(bugprone-unchecked-optional-access): see think
    const std::optional<TargetBody> target = targetBody(state, context);
    if (!target) {
        return false;
    }
    const double reach = (definition.width + target->size.width) * 0.5 + 0.25;
    const bool overlapsY = target->feet.y < mob.motion.position.y + definition.height && mob.motion.position.y < target->feet.y + target->size.height;
    if (flatDistance(mob.motion.position, target->feet) > reach || !overlapsY) {
        return false;
    }

    // A young one hits with half the damage and its own push (the role model's baby goat).
    const bool young = mob.growUp > 0.0;
    const double damage = young ? definition.attackDamage * 0.5 : definition.attackDamage;
    const double push = young ? ramming.youngKnockback : ramming.knockback;
    if (state.targetIsPlayer && context.hits) {
        context.hits->append({.playerEntityId = state.target, .damage = damage, .knockback = state.direction, .mobType = mob.type, .mob = mob.id, .push = push});
    } else if (!state.targetIsPlayer && context.creatureHits) {
        context.creatureHits->append({.attacker = mob.id, .target = state.target, .damage = damage, .from = mob.motion.position, .knockback = push});
    }
    state.events |= QcRamState::hit;
    return true;
}

void QcRammerBrain::runIntoWall(QcCreature &mob, const QcMobDefinition &definition, const Context &context)
{
    const QcRamDefinition &ramming = *definition.ram; // NOLINT(bugprone-unchecked-optional-access): see ram
    QcRamState &state = *mob.ram;                     // NOLINT(bugprone-unchecked-optional-access): see think
    if (ramming.horn.isEmpty() || mob.hornsLost >= 2) {
        return;
    }

    // The block in front of its head at the height of its body's middle.
    const QcVec3 ahead = mob.motion.position + state.direction * (definition.width * 0.5 + 0.3) + QcVec3{0.0, definition.height * 0.5, 0.0};
    const QcBlockPos cell{static_cast<int>(std::floor(ahead.x)), static_cast<int>(std::floor(ahead.y)), static_cast<int>(std::floor(ahead.z))};
    const std::optional<QcBlockId> block = context.world.blockAt(cell);
    if (!block) {
        return;
    }
    const QcContentRegistry &content = context.world.content();
    const std::optional<QcItemId> item = content.itemId(content.block(*block).name);
    if (item && content.item(*item).tags.contains(ramming.hornTag)) {
        ++mob.hornsLost;
        state.events |= QcRamState::hornBroke;
    }
}
