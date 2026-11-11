// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/golems/QcGolemBrain.h"

#include "server/core/QcServerWorld.h"
#include "server/mobbrains/QcMobSteering.h"
#include "server/villages/QcVillage.h"

#include <algorithm>
#include <cmath>

namespace {

double horizontalDistance(const QcVec3 &a, const QcVec3 &b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

// Whether `other` is prey for a golem: an awake hostile creature within its sight range.
bool isPrey(const QcCreature &mob, const QcMobDefinition &definition, const QcCreature &other, const QcContentRegistry &content)
{
    return other.id != mob.id && !other.dormant && other.health > 0.0 && content.mobs()[other.type].hostile
           && horizontalDistance(other.motion.position, mob.motion.position) < definition.sightRange
           && std::abs(other.motion.position.y - mob.motion.position.y) <= QcGolemBrain::verticalSight;
}

} // namespace

QcPhysics::Steering QcGolemBrain::think(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int thinkTicks)
{
    const bool mayPlan = thinkTicks <= 1;
    const bool looks = (context.tick + mob.id) % QcMobSteering::sightCheckTicks < static_cast<quint64>(std::max(1, thinkTicks));
    mob.fleeTimer = 0.0;

    // A player it is angry with comes first, then the hostile creature it hunts.
    if (const QcMobManager::PlayerView *player = enemy(mob, definition, context)) {
        const QcPhysics::BodySize body{QcPhysics::playerWidth, QcPhysics::playerHeight};
        if (inReach(mob, definition, player->position, body, context.world)) {
            if (readyToStrike(mob, definition, player->position)) {
                const QcVec3 towards{player->position.x - mob.motion.position.x, 0.0, player->position.z - mob.motion.position.z};
                context.hits->append(
                    {.playerEntityId = player->entityId, .damage = definition.attackDamage, .knockback = towards.normalized(), .lift = definition.golem.lift, .mobType = mob.type, .mob = mob.id});
            }
            return {{}, definition.chaseSpeed};
        }
        return pursue(mob, definition, player->position, context, mayPlan);
    }

    if (const QcCreature *hunted = prey(mob, definition, context, looks)) {
        return strikeOrPursue(mob, definition, *hunted, context, mayPlan);
    }

    keepToVillage(mob, context, definition.walkSpeed);
    const QcPhysics::Steering steering = wander(mob, definition, context, mayPlan);
    mob.lastSpeed = steering.speed;
    return steering;
}

void QcGolemBrain::keepToVillage(QcCreature &mob, const Context &context, double walkSpeed)
{
    // Golems a player built go where they like; so do golems far from every village.
    if (!mob.golem || mob.golem->playerBuilt || mob.fleeTimer > 0.0) {
        return;
    }
    const QcBlockPos at = QcPhysics::blockContaining(mob.motion.position);
    const QcVillage *home = context.world.villages().at(at);
    if (!home) {
        home = context.world.villages().nearest(at, homeReach);
    }
    if (!home) {
        return;
    }

    // A stroll that would lead out of the village (or a golem standing outside it) turns towards
    // its centre instead.
    const QcMobPath &path = mob.path;
    const bool strolling = path.purpose == QcMobPath::Purpose::Wander && !path.finished();
    const bool leaves = strolling && !home->contains(QcPhysics::blockContaining(path.goal));
    const bool outside = !home->contains(at) && !strolling;
    if (leaves || outside) {
        const QcVec3 centre{home->centre.x + 0.5, static_cast<double>(home->centre.y), home->centre.z + 0.5};
        mob.path.clear();
        QcMobNavigator::setGoal(mob, QcMobPath::Purpose::Wander, centre, 0);
        // Long enough to walk there: the next stroll does not cut the way back short.
        mob.wanderTimer = std::max(mob.wanderTimer, 2.0 + (centre - mob.motion.position).length() / std::max(0.1, walkSpeed));
    }
}

const QcMobManager::PlayerView *QcGolemBrain::enemy(const QcCreature &mob, const QcMobDefinition &definition, const Context &context)
{
    if (!mob.golem || mob.golem->playerBuilt || !context.players) {
        return nullptr;
    }

    const QcVillage *village = context.world.villages().at(QcPhysics::blockContaining(mob.motion.position));
    const auto hostileTo = [&](const QcMobManager::PlayerView &player) {
        const bool angry = mob.golem->angryAt == player.entityId && context.worldTime < mob.golem->angryUntil;
        const bool grudge = village && village->grudges.until.value(player.name, -1.0) > context.worldTime;
        return player.alive && player.targetable && (angry || grudge) && (player.position - mob.motion.position).length() < definition.sightRange;
    };

    const QcMobManager::PlayerView *nearest = nullptr;
    double nearestDistance = definition.sightRange;
    for (const QcMobManager::PlayerView &player : *context.players) {
        const double distance = (player.position - mob.motion.position).length();
        if (hostileTo(player) && distance < nearestDistance) {
            nearest = &player;
            nearestDistance = distance;
        }
    }
    return nearest;
}

const QcCreature *QcGolemBrain::prey(QcCreature &mob, const QcMobDefinition &definition, const Context &context, bool looks)
{
    if (!mob.golem) {
        return nullptr;
    }
    const QcContentRegistry &content = context.world.content();
    return hunted(mob, definition, context, looks, [&](const QcCreature &other) { return isPrey(mob, definition, other, content); });
}
