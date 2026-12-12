// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bosses/QcDragonBrain.h"

#include "common/content/mobs/QcMobHitbox.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/core/QcWorldConstants.h"
#include "server/core/QcServerWorld.h"
#include "server/gameplay/QcLineOfSight.h"

#include <QRandomGenerator>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

// The top of the highest block of the column at x and z, 0 when it has none; none while the
// column is not loaded.
std::optional<double> groundAt(const QcBlockAccess &world, int x, int z)
{
    if (!world.blockAt({x, QcWorld::worldHeight - 1, z})) {
        return std::nullopt;
    }
    for (int y = QcWorld::worldHeight - 1; y >= 0; --y) {
        const std::optional<QcBlockId> block = world.blockAt({x, y, z});
        if (block && *block != qcAirBlockId) {
            return y + 1.0;
        }
    }
    return 0.0;
}

// Where the node `node` lies above the ground at `ground`, never below the lowest node.
QcVec3 nodeAbove(int node, double ground)
{
    const QcVec3 offset = QcDragonFlight::nodeOffset(node);
    return {offset.x, std::max(QcDragonFlight::lowestNode, ground + offset.y), offset.z};
}

// Whether the block at `pos` is loaded and solid.
bool solidAt(const QcBlockAccess &world, QcBlockPos pos)
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    return block && world.content().isValidBlock(*block) && world.content().block(*block).solid;
}

// Whether a block from `start` along z up to `lastZ` is solid.
bool rowInWall(const QcBlockAccess &world, QcBlockPos start, int lastZ)
{
    for (int z = start.z; z <= lastZ; ++z) {
        if (solidAt(world, {start.x, start.y, z})) {
            return true;
        }
    }
    return false;
}

// Whether `box` overlaps a solid block.
bool boxInWall(const QcBlockAccess &world, const QcAabb &box)
{
    const QcBlockPos low = QcPhysics::blockContaining(box.min);
    const QcBlockPos high = QcPhysics::blockContaining(box.max);
    for (int x = low.x; x <= high.x; ++x) {
        for (int y = low.y; y <= high.y; ++y) {
            if (rowInWall(world, {x, y, low.z}, high.z)) {
                return true;
            }
        }
    }
    return false;
}

// Whether one of `boxes` of the parts of `hitboxes` that break blocks overlaps a solid block: one
// they did not break (QcServerDragons::breakWalls runs before it moves).
bool inWall(const QcBlockAccess &world, const QList<QcMobHitbox> &hitboxes, const QList<QcAabb> &boxes)
{
    for (qsizetype i = 0; i < boxes.size(); ++i) {
        if (hitboxes[i].breaks && boxInWall(world, boxes[i])) {
            return true;
        }
    }
    return false;
}

// Whether it is at `target`, or so far that it gives it up.
bool reached(const QcVec3 &feet, const QcVec3 &target)
{
    const double distance = (target - feet).length();
    return distance < QcDragonBrain::arrivalReach || distance > QcDragonBrain::lostReach;
}

} // namespace

QcDragonBrain::QcDragonBrain(QRandomGenerator &random)
    : m_random(random)
{
}

QcPhysics::Steering QcDragonBrain::think(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int /*thinkTicks*/)
{
    // A crystal floats where it is; a dragon without its data (never: the reader ties them) too.
    if (!mob.dragon || !definition.dragon) {
        return {{}, 0.0};
    }
    QcDragonState &state = *mob.dragon;
    // A dying one neither fights nor heals; once its death runs QcServerDragonFight moves it
    // (decision E-1262).
    if (state.dying()) {
        mob.chasing = 0;
        if (!mob.deathRuns()) {
            survey(mob, context);
            flyToDeath(mob, definition, context);
        }
        return {{}, 0.0};
    }
    survey(mob, context);
    heal(mob, definition, context);
    // A confined one (a showcase's pen) neither flies nor fights.
    if (mob.confined) {
        return {{}, 0.0};
    }
    // Hurt enough while perched, it takes off.
    if (state.perched() && state.perchedDamage > definition.maxHealth * definition.dragon->perchedShare) {
        state.perchedDamage = 0.0;
        state.enter(QcDragonPhase::TakingOff);
    }
    runPhase(mob, definition, context);
    if (!state.perched()) {
        fly(mob, definition, context);
    }
    // The role model bites and buffets only while it is not hurt anew.
    if (!mob.hurt.active()) {
        touch(mob, definition, context);
    }
    ++state.phaseTicks;
    state.settle();
    mob.chasing = state.foe;
    mob.lastSpeed = state.velocity.length() / QcPhysics::tickDuration;
    return {{}, 0.0};
}

void QcDragonBrain::runPhase(QcCreature &mob, const QcMobDefinition &definition, const Context &context)
{
    switch (mob.dragon->phase) {
    case QcDragonPhase::Circling:
        circle(mob, context);
        break;
    case QcDragonPhase::Strafing:
        strafing(mob, *definition.dragon, context); // NOLINT(bugprone-unchecked-optional-access): think() checked it
        break;
    case QcDragonPhase::Approaching:
        approach(mob, context);
        break;
    case QcDragonPhase::Landing:
        land(mob);
        break;
    case QcDragonPhase::Scanning:
        scan(mob, context);
        break;
    case QcDragonPhase::Roaring:
        roar(mob);
        break;
    case QcDragonPhase::Breathing:
        breathe(mob, definition, context);
        break;
    case QcDragonPhase::TakingOff:
        takeOff(mob, context);
        break;
    case QcDragonPhase::Charging:
        charge(mob);
        break;
    case QcDragonPhase::Dying:
        // think() leaves a dying one to QcServerDragonFight.
        break;
    }
}

void QcDragonBrain::flyToDeath(QcCreature &mob, const QcMobDefinition &definition, const Context &context) const
{
    QcDragonState &state = *mob.dragon;
    state.target = state.perch;
    const bool walled = fly(mob, definition, context);
    const double distance = (state.perch - mob.motion.position).length();
    // The role model holds it at 1 health until then; its death counts from there.
    mob.health = distance < deathNear || distance > deathFar || walled ? 0.0 : 1.0;
    state.phaseTicks = 0;
    mob.lastSpeed = state.velocity.length() / QcPhysics::tickDuration;
}

bool QcDragonBrain::fly(QcCreature &mob, const QcMobDefinition &definition, const Context &context) const
{
    QcDragonState &state = *mob.dragon;
    if (!state.target) {
        return false;
    }
    const bool landing = state.phase == QcDragonPhase::Landing;
    const double rise = landing ? QcDragonFlight::landingRise
                        : state.phase == QcDragonPhase::Charging ? QcDragonFlight::chargeRise : QcDragonFlight::cruiseRise;
    const QcDragonFlight::Motion next = QcDragonFlight::step({mob.motion.position, mob.yaw, state.velocity, state.yawSpeed}, *state.target, rise,
                                                             landing ? QcDragonFlight::Turning::Landing : QcDragonFlight::Turning::Cruising);
    // In blocks it keeps a share of its movement, not of its speed (the role model's wall).
    const QcVec3 moved = next.feet - mob.motion.position;
    const bool walled = inWall(context.world, definition.hitboxes, QcMobHitboxes::boxes(definition.hitboxes, mob.motion.position, mob.yaw));
    mob.motion.position = mob.motion.position + (walled ? moved * wallShare : moved);
    mob.yaw = static_cast<float>(next.yaw);
    state.velocity = next.velocity;
    state.yawSpeed = next.yawSpeed;
    mob.motion.velocity = {};
    return walled;
}

QcDragonBrain::Arena QcDragonBrain::learnArena(const QcBlockAccess &world, const QcDragonState &known)
{
    // It perches on the middle of the exit portal at the origin (QcEndPodium), on its column.
    const bool first = known.nodes.size() != QcDragonFlight::nodeCount;
    Arena arena{.nodes = known.nodes, .perch = known.perch, .unmeasured = {}, .perchUnmeasured = false};
    if (first || known.perchUnmeasured) {
        const std::optional<double> top = groundAt(world, 0, 0);
        arena.perch = {0.5, top.value_or(QcDragonFlight::lowestNode), 0.5};
        arena.perchUnmeasured = !top;
    }

    // A node whose column is not loaded is guessed above the perch until it is measured.
    if (first) {
        arena.nodes.clear();
    }
    for (int node = 0; node < QcDragonFlight::nodeCount; ++node) {
        if (!first && !known.unmeasured.contains(node)) {
            continue;
        }
        const QcVec3 offset = QcDragonFlight::nodeOffset(node);
        const std::optional<double> ground = groundAt(world, static_cast<int>(offset.x), static_cast<int>(offset.z));
        const QcVec3 at = nodeAbove(node, ground.value_or(arena.perch.y));
        if (first) {
            arena.nodes.append(at);
        } else {
            arena.nodes[node] = at;
        }
        if (!ground) {
            arena.unmeasured.append(node);
        }
    }
    return arena;
}

void QcDragonBrain::survey(QcCreature &mob, const Context &context)
{
    QcDragonState &state = *mob.dragon;
    // Not every tick: a column that is not loaded may stay so for long.
    if (!state.surveying() || --state.surveyTicks > 0) {
        return;
    }
    const Arena arena = learnArena(context.world, state);
    state.nodes = arena.nodes;
    state.perch = arena.perch;
    state.unmeasured = arena.unmeasured;
    state.perchUnmeasured = arena.perchUnmeasured;
    state.surveyTicks = QcDragonState::surveyRetryTicks;
}

QcDragonBrain::Ring QcDragonBrain::planRing(const QcDragonState &state, const QcVec3 &feet, int crystals, bool toMiddle)
{
    Ring ring{.path = {}, .clockwise = state.clockwise};
    if (state.nodes.size() < QcDragonFlight::nodeCount) {
        return ring;
    }
    // The role model leaves out the outer ring for the nearest node once no crystal is left.
    const int from = QcDragonFlight::closestNode(state.nodes, feet, crystals == 0 ? QcDragonFlight::outerNodes : 0);
    int to = from;
    if (m_random.bounded(8) == 0) {
        ring.clockwise = !ring.clockwise;
        to += QcDragonFlight::outerNodes / 2;
    }
    to += ring.clockwise ? 1 : -1;
    if (toMiddle) {
        // The role model's (to - 12) & 7 + 12: the same way round on the middle ring.
        to = ((to - QcDragonFlight::outerNodes) & (QcDragonFlight::middleNodes - 1)) + QcDragonFlight::outerNodes;
    } else {
        to = ((to % QcDragonFlight::outerNodes) + QcDragonFlight::outerNodes) % QcDragonFlight::outerNodes;
    }
    ring.path = QcDragonFlight::pathBetween(state.nodes, from, to);
    return ring;
}

std::optional<QcVec3> QcDragonBrain::nextNode(const QcDragonState &state)
{
    if (state.path.isEmpty() || state.path.first() >= state.nodes.size()) {
        return std::nullopt;
    }
    const QcVec3 node = state.nodes[state.path.first()];
    return node + QcVec3{0.0, m_random.bounded(QcDragonFlight::nodeSpread), 0.0};
}

void QcDragonBrain::circle(QcCreature &mob, const Context &context)
{
    QcDragonState &state = *mob.dragon;
    if (state.target && !reached(mob.motion.position, *state.target)) {
        return;
    }
    // At the end of a way it may land or strafe the player nearest to the portal, wherever he is
    // (the role model's new target has no range).
    const int crystals = crystalsIn(context);
    if (state.target && state.path.isEmpty()) {
        if (m_random.bounded(crystals + 3) == 0) {
            state.enter(QcDragonPhase::Approaching);
            return;
        }
        const std::optional<QcMobManager::PlayerView> foe = playerNear(context, state.perch, std::numeric_limits<double>::max());
        const double spread = foe ? (foe->position - state.perch).dot(foe->position - state.perch) / 512.0 : 64.0;
        if (foe && (m_random.bounded(static_cast<int>(std::min(spread, 1e9)) + 2) == 0 || m_random.bounded(crystals + 2) == 0)) {
            state.strafe(foe->entityId);
            return;
        }
    }
    // The role model circles on the outer ring with or without crystals.
    if (state.path.isEmpty()) {
        const Ring ring = planRing(state, mob.motion.position, crystals, false);
        state.path = ring.path;
        state.clockwise = ring.clockwise;
    }
    if (const std::optional<QcVec3> next = nextNode(state)) {
        state.flyToNode(*next);
    }
}

void QcDragonBrain::strafing(QcCreature &mob, const QcDragonDefinition &dragon, const Context &context)
{
    QcDragonState &state = *mob.dragon;
    const std::optional<QcMobManager::PlayerView> foe = playerById(context, state.foe);
    if (!foe) {
        state.foe = 0;
        state.enter(QcDragonPhase::Circling);
        return;
    }
    // First over the nodes to the node nearest the player (the role model's setTarget), then at
    // him, a little above him when far; once there, round a ring and at him again.
    const QcVec3 feet = mob.motion.position;
    const int crystals = crystalsIn(context);
    if (!state.target && state.nodes.size() == QcDragonFlight::nodeCount) {
        const int first = crystals == 0 ? QcDragonFlight::outerNodes : 0;
        const int from = QcDragonFlight::closestNode(state.nodes, feet, first);
        state.path = QcDragonFlight::pathBetween(state.nodes, from, QcDragonFlight::closestNode(state.nodes, foe->position, first));
    } else if (state.target && reached(feet, *state.target) && state.path.isEmpty()) {
        // Without crystals the role model strafes on the middle ring.
        const Ring ring = planRing(state, feet, crystals, crystals == 0);
        state.path = ring.path;
        state.clockwise = ring.clockwise;
    }
    if (!state.target || reached(feet, *state.target)) {
        if (const std::optional<QcVec3> next = nextNode(state)) {
            state.flyToNode(*next);
        }
    }
    if (state.path.isEmpty()) {
        const double sideways = std::hypot(foe->position.x - feet.x, foe->position.z - feet.z);
        state.target = foe->position + QcVec3{0.0, std::min(0.4 + sideways / 80.0 - 1.0, 10.0), 0.0};
    }

    const QcVec3 aim = foe->position + QcVec3{0.0, QcPhysics::playerHeight * 0.5, 0.0};
    const QcVec3 head = headOf(mob, context.world.content().mobs()[mob.type]);
    if ((foe->position - feet).length() >= dragon.fireballRange || !QcLineOfSight::seesPoint(context.world, head, aim)) {
        state.fireballCharge = std::max(0, state.fireballCharge - 1);
        return;
    }
    ++state.fireballCharge;
    const QcVec3 flat = QcVec3{foe->position.x - feet.x, 0.0, foe->position.z - feet.z}.normalized();
    const double away = qRadiansToDegrees(std::acos(std::clamp(QcDragonFlight::facing(mob.yaw).dot(flat), -1.0, 1.0))) + 0.5;
    if (state.fireballCharge >= fireballTicks && away < fireballAim) {
        fireball(mob, context.world.content().mobs()[mob.type], context, aim);
        state.foe = 0;
        state.enter(QcDragonPhase::Circling);
    }
}

void QcDragonBrain::fireball(const QcCreature &mob, const QcMobDefinition &definition, const Context &context, const QcVec3 &aim) const
{
    const QcDragonDefinition &dragon = *definition.dragon; // NOLINT(bugprone-unchecked-optional-access): think() checked it
    // From a step ahead of the head and half a block up (the role model's).
    const QcVec3 from = headOf(mob, definition) + QcDragonFlight::facing(mob.yaw) + QcVec3{0.0, 0.5, 0.0};
    const QcVec3 towards = aim - from;
    if (!context.launches || towards.length() < 1e-6) {
        return;
    }
    context.launches->append({mob.id, dragon.fireball, from, towards.normalized() * dragon.fireballSpeed, QcProjectilePickup::Never, 1.0});
}

void QcDragonBrain::approach(QcCreature &mob, const Context &context)
{
    QcDragonState &state = *mob.dragon;
    if (state.target && !reached(mob.motion.position, *state.target)) {
        return;
    }
    if (!state.target && state.nodes.size() == QcDragonFlight::nodeCount) {
        // Over the rings to the node on the far side from the nearest player.
        const int from = QcDragonFlight::closestNode(state.nodes, mob.motion.position);
        const std::optional<QcMobManager::PlayerView> foe = playerNear(context, state.perch, foeRange);
        const QcVec3 away = foe ? QcVec3{foe->position.x, 0.0, foe->position.z}.normalized() * -40.0 : QcVec3{40.0, 0.0, 0.0};
        const int to = QcDragonFlight::closestNode(state.nodes, {away.x, foe ? 105.0 : state.perch.y, away.z});
        state.path = QcDragonFlight::pathBetween(state.nodes, from, to);
    } else if (state.path.isEmpty()) {
        state.enter(QcDragonPhase::Landing);
        state.target = state.perch;
        return;
    }
    if (const std::optional<QcVec3> next = nextNode(state)) {
        state.flyToNode(*next);
    }
}

void QcDragonBrain::land(QcCreature &mob)
{
    QcDragonState &state = *mob.dragon;
    state.target = state.perch;
    if ((state.perch - mob.motion.position).length() < perchReach) {
        state.enter(QcDragonPhase::Scanning);
        state.flames = 0;
        state.perchedDamage = 0.0;
        state.velocity = {};
        state.yawSpeed = 0.0;
    }
}

void QcDragonBrain::takeOff(QcCreature &mob, const Context &context)
{
    QcDragonState &state = *mob.dragon;
    if (!state.target && state.nodes.size() == QcDragonFlight::nodeCount) {
        // Up to the node ahead of it; without crystals one of the middle ring.
        const QcVec3 ahead = QcDragonFlight::facing(mob.yaw) * 40.0;
        const int from = QcDragonFlight::closestNode(state.nodes, mob.motion.position);
        int to = QcDragonFlight::closestNode(state.nodes, {ahead.x, 105.0, ahead.z});
        to = crystalsIn(context) <= 0 ? ((to - QcDragonFlight::outerNodes) & 7) + QcDragonFlight::outerNodes : to % QcDragonFlight::outerNodes;
        state.path = QcDragonFlight::pathBetween(state.nodes, from, to);
        if (const std::optional<QcVec3> next = nextNode(state)) {
            state.flyToNode(*next);
        }
    }
    if ((mob.motion.position - state.perch).length() >= takeoffReach) {
        state.enter(QcDragonPhase::Circling);
    }
}

void QcDragonBrain::charge(QcCreature &mob)
{
    QcDragonState &state = *mob.dragon;
    if (!state.target) {
        state.enter(QcDragonPhase::Circling);
        return;
    }
    // Once there (or lost), it flies on for a moment before it circles again.
    if (state.fireballCharge > 0 || reached(mob.motion.position, *state.target)) {
        if (++state.fireballCharge > chargeEndTicks) {
            state.foe = 0;
            state.enter(QcDragonPhase::Circling);
        }
    }
}

QcVec3 QcDragonBrain::headOf(const QcCreature &mob, const QcMobDefinition &definition)
{
    const QList<QcAabb> boxes = QcMobHitboxes::boxes(definition.hitboxes, mob.motion.position, mob.yaw);
    for (qsizetype i = 0; i < boxes.size(); ++i) {
        if (definition.hitboxes[i].weak) {
            return (boxes[i].min + boxes[i].max) * 0.5;
        }
    }
    return mob.motion.position + QcVec3{0.0, definition.height * 0.5, 0.0};
}

int QcDragonBrain::crystalsIn(const Context &context)
{
    const auto &kinds = context.world.content().mobs();
    return static_cast<int>(std::ranges::count_if(context.mobs, [&](const QcCreature &other) { return kinds[other.type].crystal.has_value(); }));
}

std::optional<QcMobManager::PlayerView> QcDragonBrain::playerNear(const Context &context, const QcVec3 &point, double reach, std::optional<double> height)
{
    std::optional<QcMobManager::PlayerView> nearest;
    double best = reach;
    for (const QcMobManager::PlayerView &player : *context.players) {
        const double distance = (player.position - point).length();
        const bool level = !height || std::abs(player.position.y - point.y) <= *height;
        if (player.alive && player.targetable && level && distance <= best) {
            nearest = player;
            best = distance;
        }
    }
    return nearest;
}

std::optional<QcMobManager::PlayerView> QcDragonBrain::playerById(const Context &context, quint32 id)
{
    const auto it = std::ranges::find(*context.players, id, &QcMobManager::PlayerView::entityId);
    if (id == 0 || it == context.players->end() || !it->alive || !it->targetable) {
        return std::nullopt;
    }
    return *it;
}
