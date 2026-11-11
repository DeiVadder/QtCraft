// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/mobbrains/QcCreatureBrains.h"

#include "server/core/QcServerWorld.h"
#include "server/gameplay/QcLineOfSight.h"
#include "server/mobbrains/QcMobFear.h"
#include "server/mobbrains/QcMobSteering.h"
#include "server/pathing/QcMobNavigator.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>

namespace {

double horizontalDistance(const QcVec3 &a, const QcVec3 &b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

QcVec3 eyeOf(const QcCreature &mob, const QcMobDefinition &definition)
{
    return mob.motion.position + QcVec3{0.0, definition.height * QcMobSteering::eyeShare, 0.0};
}

} // namespace

QcPassiveBrain::QcPassiveBrain(QRandomGenerator &random, QcPathPlanner &paths)
    : m_random(random)
    , m_paths(paths)
{
}

QcPhysics::Steering QcPassiveBrain::think(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int thinkTicks)
{
    // Every creature looks once in sightCheckTicks, staggered by its id: one thinking every
    // `thinkTicks` (at most sightCheckTicks) looks at its thought in the first `thinkTicks` of them.
    const bool mayPlan = thinkTicks <= 1;
    const bool looks = (context.tick + mob.id) % QcMobSteering::sightCheckTicks < static_cast<quint64>(std::max(1, thinkTicks));
    // A shy creature or one scared of cats runs from what frightens it (decision E-480).
    if (definition.shy || definition.scaredOfCats) {
        if (const std::optional<QcVec3> away = QcMobFear::away(mob, definition, context)) {
            mob.fleeTimer = fleeSeconds;
            mob.wanderDirection = *away;
            mob.chasing = 0;
            const QcPhysics::Steering steering = wander(mob, definition, context, mayPlan);
            mob.lastSpeed = steering.speed;
            return steering;
        }
    }
    // One repelled by blocks looks for them in its turn to look and flees while its fear lasts
    // (decision E-1082).
    if (definition.repellents && (mob.fleeTimer > 0.0 || looks)) {
        if (const std::optional<QcVec3> away = looks ? QcMobFear::repelledFrom(mob, definition, context.world) : std::nullopt) {
            mob.fleeTimer = fleeSeconds;
            mob.wanderDirection = *away;
        }
        if (mob.fleeTimer > 0.0) {
            mob.chasing = 0;
            const QcPhysics::Steering steering = wander(mob, definition, context, mayPlan);
            mob.lastSpeed = steering.speed;
            return steering;
        }
    }
    // An angry creature neutral by day hunts exactly the player that hurt it (decision E-451).
    const QcMobManager::PlayerView *provoker = QcMobSteering::provoker(mob, definition, *context.players);
    const QcMobManager::PlayerView *target = nullptr;
    if (chases() && provoker) {
        target = provoker;
        mob.chasing = provoker->entityId;
    } else if (chases() && !mob.calm) {
        target = QcMobSteering::chooseTarget(mob, definition, *context.players, context.world, looks);
    }
    // A hostile creature that has not looked yet still strikes a player right next to it.
    if (!target) {
        const QcMobSteering::Melee melee = QcMobSteering::strikeAdjacent(mob, definition, *context.players, context.world);
        if (melee.hit) {
            context.hits->append(*melee.hit);
        }
        if (melee.struck) {
            mob.lastSpeed = definition.chaseSpeed;
            return {{}, definition.chaseSpeed};
        }
    }

    const QcPhysics::Steering steering = target ? chase(mob, definition, *target, context, mayPlan) : wander(mob, definition, context, mayPlan);
    mob.lastSpeed = steering.speed;
    return steering;
}

QcMobNavigator::Navigation QcPassiveBrain::navigate(QcCreature &mob, double speed, const Context &context, bool mayPlan)
{
    return mayPlan ? QcMobNavigator::steer(mob, speed, m_paths, context.world, context.rules)
                   : QcMobNavigator::steerAlong(mob, speed, m_paths, context.world, context.rules);
}

QcPhysics::Steering QcPassiveBrain::chase(QcCreature &mob, const QcMobDefinition &definition, const QcMobManager::PlayerView &target,
                                          const Context &context, bool mayPlan)
{
    // In melee it stands and strikes; otherwise it walks its path, within one cell of the target.
    if (QcMobSteering::inMelee(mob, definition, target, context.world)) {
        if (const std::optional<QcMobManager::PlayerHit> hit = QcMobSteering::strike(mob, definition, target)) {
            context.hits->append(*hit);
        }
        return {{}, definition.chaseSpeed};
    }

    // A spider leaps at its target now and then; in the air it keeps the leap.
    if (QcMobSteering::leap(mob, definition, target, m_random)) {
        return {.wish = {}, .speed = definition.chaseSpeed};
    }

    QcMobNavigator::setGoal(mob, QcMobPath::Purpose::Chase, target.position, 1);
    const QcPhysics::Steering steering = navigate(mob, definition.chaseSpeed, context, mayPlan).steering;
    const QcVec3 towards{target.position.x - mob.motion.position.x, 0.0, target.position.z - mob.motion.position.z};
    const QcVec3 facing = steering.wish.length() > 0.0 ? steering.wish : towards;
    if (facing.length() > 0.0) {
        mob.yaw = QcMobSteering::yawTowards(facing);
    }
    return steering;
}

QcPhysics::Steering QcPassiveBrain::wander(QcCreature &mob, const QcMobDefinition &definition, const Context &context, bool mayPlan)
{
    QcMobPath &path = mob.path;
    double speed = definition.walkSpeed;
    mob.wanderTimer -= context.dt;
    if (mob.fleeTimer > 0.0) {
        // Away from the attacker; the search ends at the reachable place closest to the far point.
        if (path.purpose != QcMobPath::Purpose::Flee) {
            path.clear();
            QcMobNavigator::setGoal(mob, QcMobPath::Purpose::Flee, mob.motion.position + mob.wanderDirection * fleeDistance, 0);
        }
        speed = definition.chaseSpeed;
    } else if (path.purpose == QcMobPath::Purpose::Flee || path.purpose == QcMobPath::Purpose::Chase) {
        path.clear();
        mob.wanderTimer = 0.0;
    }

    if (mob.fleeTimer <= 0.0 && mob.wanderTimer <= 0.0) {
        // Half of the time stand still, otherwise walk to a place nearby for a few seconds.
        mob.wanderTimer = 2.0 + m_random.bounded(5.0);
        path.clear();
        if (m_random.bounded(2) == 0) {
            mob.wanderDirection = {};
        } else {
            const double angle = m_random.bounded(2.0 * std::numbers::pi);
            mob.wanderDirection = {std::sin(angle), 0.0, -std::cos(angle)};
            QcMobNavigator::setGoal(mob, QcMobPath::Purpose::Wander, mob.motion.position + mob.wanderDirection * wanderDistance, 0);
        }
    }

    const QcPhysics::Steering steering = navigate(mob, speed, context, mayPlan).steering;
    // A wanderer at the end of its path stands until its time is up.
    if (path.purpose == QcMobPath::Purpose::Wander && path.finished()) {
        path.clear();
    }
    if (steering.wish.length() > 0.0) {
        mob.yaw = QcMobSteering::yawTowards(steering.wish);
    }
    return steering;
}

QcPhysics::Steering QcPassiveBrain::pursue(QcCreature &mob, const QcMobDefinition &definition, const QcVec3 &target, const Context &context,
                                        bool mayPlan)
{
    QcMobNavigator::setGoal(mob, QcMobPath::Purpose::Chase, target, 1);
    const QcPhysics::Steering steering = navigate(mob, definition.chaseSpeed, context, mayPlan).steering;
    const QcVec3 towards{target.x - mob.motion.position.x, 0.0, target.z - mob.motion.position.z};
    const QcVec3 facing = steering.wish.length() > 0.0 ? steering.wish : towards;
    if (facing.length() > 0.0) {
        mob.yaw = QcMobSteering::yawTowards(facing);
    }
    mob.lastSpeed = steering.speed;
    return steering;
}

bool QcPassiveBrain::inReach(const QcCreature &mob, const QcMobDefinition &definition, const QcVec3 &position, QcPhysics::BodySize body,
                           const QcBlockAccess &world)
{
    if (horizontalDistance(position, mob.motion.position) > definition.attackRange + body.width * 0.5
        || std::abs(position.y - mob.motion.position.y) > QcMobSteering::verticalReach) {
        return false;
    }
    return QcLineOfSight::reaches(world, eyeOf(mob, definition), QcPhysics::boxAt(position, body.width, body.height));
}

bool QcPassiveBrain::readyToStrike(QcCreature &mob, const QcMobDefinition &definition, const QcVec3 &target)
{
    const QcVec3 towards{target.x - mob.motion.position.x, 0.0, target.z - mob.motion.position.z};
    if (towards.length() > 0.0) {
        mob.yaw = QcMobSteering::yawTowards(towards);
    }
    mob.path.clear();
    if (mob.attackCooldown > 0.0) {
        return false;
    }
    mob.attackCooldown = definition.attackCooldown;
    mob.attackedThisTick = true;
    return true;
}

const QcCreature *QcPassiveBrain::hunted(QcCreature &mob, const QcMobDefinition &definition, const Context &context, bool looks,
                                         const std::function<bool(const QcCreature &)> &isPrey)
{
    const auto current = std::ranges::find(context.mobs, mob.prey, &QcCreature::id);
    if (mob.prey != 0 && current != context.mobs.end() && isPrey(*current)) {
        return &*current;
    }
    mob.prey = 0;
    if (!looks) {
        return nullptr;
    }

    // The nearest it sees from its eyes (one ray to the middle of the other's body).
    const QcContentRegistry &content = context.world.content();
    const QcCreature *nearest = nullptr;
    double nearestDistance = definition.sightRange;
    for (const QcCreature &other : context.mobs) {
        const double distance = (other.motion.position - mob.motion.position).length();
        if (distance >= nearestDistance || !isPrey(other)) {
            continue;
        }
        const QcVec3 middle = other.motion.position + QcVec3{0.0, content.mobs()[other.type].height * 0.5, 0.0};
        if (QcLineOfSight::seesPoint(context.world, eyeOf(mob, definition), middle)) {
            nearest = &other;
            nearestDistance = distance;
        }
    }
    mob.prey = nearest ? nearest->id : 0;
    return nearest;
}

QcPhysics::Steering QcPassiveBrain::strikeOrPursue(QcCreature &mob, const QcMobDefinition &definition, const QcCreature &hunted,
                                                   const Context &context, bool mayPlan)
{
    const QcMobDefinition &kind = context.world.content().mobs()[hunted.type];
    if (!inReach(mob, definition, hunted.motion.position, {kind.width, kind.height}, context.world)) {
        return pursue(mob, definition, hunted.motion.position, context, mayPlan);
    }
    if (readyToStrike(mob, definition, hunted.motion.position) && context.creatureHits) {
        context.creatureHits->append({.attacker = mob.id, .target = hunted.id, .damage = definition.attackDamage, .from = mob.motion.position,
                                      .lift = definition.golem.lift});
    }
    return {{}, definition.chaseSpeed};
}
