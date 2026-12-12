// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/physics/QcPhysics.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/core/QcWorldConstants.h"
#include "common/physics/QcGlideFlight.h"
#include "common/physics/QcSinking.h"
#include "common/physics/QcWallSlide.h"

#include <QVarLengthArray>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace QcPhysics {

QcBlockPos blockContaining(const QcVec3 &point)
{
    return {static_cast<int>(std::floor(point.x)), static_cast<int>(std::floor(point.y)), static_cast<int>(std::floor(point.z))};
}

QcChunkPos chunkContaining(const QcVec3 &point)
{
    return QcBlockPos{static_cast<int>(std::floor(point.x)), 0, static_cast<int>(std::floor(point.z))}.chunk();
}

namespace {

QcAabb cellBox(QcBlockPos pos)
{
    return {{static_cast<double>(pos.x), static_cast<double>(pos.y), static_cast<double>(pos.z)}, {pos.x + 1.0, pos.y + 1.0, pos.z + 1.0}};
}

template<typename Boxes>
void appendCollisionBoxes(const QcBlockAccess &world, QcBlockPos pos, Boxes &boxes)
{
    if (pos.y < 0) {
        return;
    }
    const std::optional<QcBlockId> block = world.blockAt(pos);
    if (!block) {
        boxes.append(cellBox(pos));
        return;
    }
    const QcContentRegistry &content = world.content();
    if (!content.isValidBlock(*block)) {
        return;
    }

    // A body that treads on powder snow stands on the tops below its feet (decision E-1505), as
    // the role model's "above the block" with an epsilon of 1e-5.
    const QList<QcAabb> &collision = content.state(*block).collision;
    if (collision.isEmpty() && content.block(*block).sinking.sinks() && pos.y + 1.0 < world.treadHeight() + 1e-5) {
        boxes.append(cellBox(pos));
        return;
    }
    const QcVec3 origin{static_cast<double>(pos.x), static_cast<double>(pos.y), static_cast<double>(pos.z)};
    for (const QcAabb &box : collision) {
        boxes.append(box.moved(origin));
    }
}

// Collision boxes near a moving entity; enough inline room for the cells around a mob or player.
using ObstacleList = QVarLengthArray<QcAabb, 96>;

ObstacleList solidBoxesIn(const QcAabb &region, const QcBlockAccess &world)
{
    ObstacleList boxes;
    // A small epsilon keeps a box resting exactly on a face from picking up the next block layer.
    constexpr double epsilon = 1e-7;
    const int x0 = static_cast<int>(std::floor(region.min.x + epsilon));
    const int y0 = static_cast<int>(std::floor(region.min.y + epsilon));
    const int z0 = static_cast<int>(std::floor(region.min.z + epsilon));
    const int x1 = static_cast<int>(std::floor(region.max.x - epsilon));
    const int y1 = static_cast<int>(std::floor(region.max.y - epsilon));
    const int z1 = static_cast<int>(std::floor(region.max.z - epsilon));

    // One block of margin: collision boxes reach up to 1.5 m into the cell above (fences).
    for (int x = x0 - 1; x <= x1 + 1; ++x) {
        for (int y = y0 - 1; y <= y1 + 1; ++y) {
            for (int z = z0 - 1; z <= z1 + 1; ++z) {
                appendCollisionBoxes(world, {x, y, z}, boxes);
            }
        }
    }
    return boxes;
}

} // namespace

QcAabb boxAt(const QcVec3 &feet, double width, double height)
{
    const double half = width * 0.5;
    return {{feet.x - half, feet.y, feet.z - half}, {feet.x + half, feet.y + height, feet.z + half}};
}

QcAabb lyingBoxAt(const QcVec3 &feet, float yaw, double width, double height)
{
    // Yaw 0 faces north (-Z), 90 east (+X).
    const double radians = qDegreesToRadians(static_cast<double>(yaw));
    const QcVec3 forward{std::round(std::sin(radians)), 0.0, std::round(-std::cos(radians))};
    const QcVec3 footEnd = feet + forward * lyingPivot;
    const QcVec3 headEnd = feet - forward * (height - lyingPivot);

    const double half = width * 0.5;
    const double acrossX = forward.x == 0.0 ? half : 0.0;
    const double acrossZ = forward.z == 0.0 ? half : 0.0;
    return {{std::min(footEnd.x, headEnd.x) - acrossX, feet.y, std::min(footEnd.z, headEnd.z) - acrossZ},
            {std::max(footEnd.x, headEnd.x) + acrossX, feet.y + half, std::max(footEnd.z, headEnd.z) + acrossZ}};
}

bool isSolidAt(const QcBlockAccess &world, QcBlockPos pos)
{
    if (pos.y < 0) {
        return false;
    }
    const std::optional<QcBlockId> block = world.blockAt(pos);
    if (!block) {
        return true;
    }
    const QcContentRegistry &content = world.content();
    return content.isValidBlock(*block) && content.block(*block).solid;
}

QList<QcAabb> collisionBoxesAt(const QcBlockAccess &world, QcBlockPos pos)
{
    QList<QcAabb> boxes;
    appendCollisionBoxes(world, pos, boxes);
    return boxes;
}

bool overlapsBlocks(const QcBlockAccess &world, const QcAabb &box)
{
    const ObstacleList boxes = solidBoxesIn(box, world);
    return std::ranges::any_of(boxes, [&box](const QcAabb &solid) { return solid.intersects(box); });
}

namespace {

// Whether a cell from `start` to z = `lastZ` holds a climbable block.
bool climbableInRow(const QcBlockAccess &world, const QcContentRegistry &content, QcBlockPos start, int lastZ)
{
    for (int z = start.z; z <= lastZ; ++z) {
        const std::optional<QcBlockId> block = world.blockAt({start.x, start.y, z});
        if (block && content.isValidBlock(*block) && content.block(*block).climbable) {
            return true;
        }
    }
    return false;
}

} // namespace

bool touchesClimbable(const QcBlockAccess &world, const QcAabb &box)
{
    constexpr double inset = 1e-3;
    const QcContentRegistry &content = world.content();
    const int firstZ = static_cast<int>(std::floor(box.min.z + inset));
    const int lastZ = static_cast<int>(std::floor(box.max.z - inset));

    for (int x = static_cast<int>(std::floor(box.min.x + inset)); x <= static_cast<int>(std::floor(box.max.x - inset)); ++x) {
        for (int y = static_cast<int>(std::floor(box.min.y + inset)); y <= static_cast<int>(std::floor(box.max.y - inset)); ++y) {
            if (climbableInRow(world, content, {x, y, firstZ}, lastZ)) {
                return true;
            }
        }
    }
    return false;
}

namespace {

// Whether a collision box of a cell from `start` to z = `lastZ` overlaps `feel`.
bool solidInRow(const QcBlockAccess &world, const QcAabb &feel, QcBlockPos start, int lastZ)
{
    const QcContentRegistry &content = world.content();
    for (int z = start.z; z <= lastZ; ++z) {
        // Most cells around a climber hold nothing to touch (air, plants): no boxes to gather.
        const QcBlockPos pos{start.x, start.y, z};
        const std::optional<QcBlockId> block = pos.y >= 0 ? world.blockAt(pos) : std::nullopt;
        if (block && content.isValidBlock(*block) && content.state(*block).collision.isEmpty()) {
            continue;
        }

        QVarLengthArray<QcAabb, 8> boxes;
        appendCollisionBoxes(world, pos, boxes);
        if (std::ranges::any_of(boxes, [&feel](const QcAabb &solid) { return solid.intersects(feel); })) {
            return true;
        }
    }
    return false;
}

} // namespace

bool clingsToWall(const QcBlockAccess &world, const QcAabb &box)
{
    const double top = box.min.y + std::max(box.max.y - box.min.y, 1.0) + clingAbove;
    // Not the floor it stands on: from a hair above its feet.
    const QcAabb feel{{box.min.x - clingReach, box.min.y + 0.01, box.min.z - clingReach},
                      {box.max.x + clingReach, top, box.max.z + clingReach}};
    const int firstZ = static_cast<int>(std::floor(feel.min.z));
    const int lastZ = static_cast<int>(std::floor(feel.max.z));
    for (int x = static_cast<int>(std::floor(feel.min.x)); x <= static_cast<int>(std::floor(feel.max.x)); ++x) {
        for (int y = static_cast<int>(std::floor(feel.min.y)); y <= static_cast<int>(std::floor(feel.max.y)); ++y) {
            if (solidInRow(world, feel, {x, y, firstZ}, lastZ)) {
                return true;
            }
        }
    }
    return false;
}

namespace {

// Smallest `slowsInside` of the cells from `start` to z = `lastZ`, 1 without any.
double slowdownInRow(const QcBlockAccess &world, const QcContentRegistry &content, QcBlockPos start, int lastZ)
{
    double factor = 1.0;
    for (int z = start.z; z <= lastZ; ++z) {
        const std::optional<QcBlockId> block = world.blockAt({start.x, start.y, z});
        if (block && content.isValidBlock(*block)) {
            factor = std::min(factor, content.block(*block).slowsInside);
        }
    }
    return factor;
}

} // namespace

double slowdownInside(const QcBlockAccess &world, const QcAabb &box)
{
    constexpr double inset = 1e-3;
    const QcContentRegistry &content = world.content();
    const int firstZ = static_cast<int>(std::floor(box.min.z + inset));
    const int lastZ = static_cast<int>(std::floor(box.max.z - inset));

    double factor = 1.0;
    for (int x = static_cast<int>(std::floor(box.min.x + inset)); x <= static_cast<int>(std::floor(box.max.x - inset)); ++x) {
        for (int y = static_cast<int>(std::floor(box.min.y + inset)); y <= static_cast<int>(std::floor(box.max.y - inset)); ++y) {
            factor = std::min(factor, slowdownInRow(world, content, {x, y, firstZ}, lastZ));
        }
    }
    return factor;
}

SurfaceFactors surfaceUnder(const QcBlockAccess &world, const QcVec3 &feet)
{
    const std::optional<QcBlockId> block = world.blockAt(blockContaining(feet - QcVec3{0.0, 0.01, 0.0}));
    const QcContentRegistry &content = world.content();
    if (!block || !content.isValidBlock(*block)) {
        return {};
    }

    const QcBlockDefinition &definition = content.block(*block);
    return {definition.surfaceSpeed, definition.surfaceJump, definition.slipperiness};
}

double slideKeep(double slipperiness, double drag, double dt)
{
    if (slipperiness <= grippingSlipperiness && drag < coastDrag) {
        return 0.0;
    }
    return std::pow(slipperiness * drag, dt * tickRate);
}

bool isLiquidAt(const QcBlockAccess &world, QcBlockPos pos)
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    const QcContentRegistry &content = world.content();
    return block && content.isValidBlock(*block) && content.block(*block).liquid;
}

bool isWaterAt(const QcBlockAccess &world, QcBlockPos pos)
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    const QcContentRegistry &content = world.content();
    return block && content.isValidBlock(*block) && content.block(*block).isWater();
}

bool feetInLiquid(const QcBlockAccess &world, const QcVec3 &feet)
{
    return isLiquidAt(world, blockContaining(feet + QcVec3{0.0, 0.1, 0.0}));
}

double liquidFactorAt(const QcBlockAccess &world, QcBlockPos pos)
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    const QcContentRegistry &content = world.content();
    return block && content.isValidBlock(*block) && content.block(*block).liquid ? content.block(*block).flow.movementFactor : 1.0;
}

MoveResult moveBox(const QcAabb &box, const QcVec3 &delta, const QcBlockAccess &world)
{
    const ObstacleList obstacles = solidBoxesIn(box.expandedTowards(delta), world);
    MoveResult result;
    QcAabb moving = box;

    double dy = delta.y;
    for (const QcAabb &obstacle : obstacles) {
        dy = moving.clipY(obstacle, dy);
    }
    moving = moving.moved({0.0, dy, 0.0});

    double dx = delta.x;
    for (const QcAabb &obstacle : obstacles) {
        dx = moving.clipX(obstacle, dx);
    }
    moving = moving.moved({dx, 0.0, 0.0});

    double dz = delta.z;
    for (const QcAabb &obstacle : obstacles) {
        dz = moving.clipZ(obstacle, dz);
    }

    result.applied = {dx, dy, dz};
    result.blockedX = dx != delta.x;
    result.blockedY = dy != delta.y;
    result.blockedZ = dz != delta.z;
    return result;
}

namespace {

// The vertical velocity in water after one tick: sinking, swimming up with `jump`.
[[nodiscard]] double waterVelocityY(double velocityY, bool jump, double factor, double dt)
{
    velocityY -= waterGravity * dt;
    if (jump) {
        velocityY = std::min(velocityY + swimUpAcceleration * dt, swimUpSpeed * factor);
    }
    return std::max(velocityY, -waterSinkSpeed * factor);
}

// Whether walking in the wished direction runs into a wall right away.
bool pushesIntoWall(const QcEntityMotion &motion, const QcVec3 &wish, BodySize size, const QcBlockAccess &world)
{
    const MoveResult probe = moveBox(boxAt(motion.position, size.width, size.height), {wish.x * 0.05, 0.0, wish.z * 0.05}, world);
    return probe.blockedX || probe.blockedZ;
}

// The vertical velocity of a body inside powder snow `sinking`: it sinks, and one that treads on
// it climbs out when it jumps or walks against a wall (decision E-1505).
double sinkingVelocityY(const QcEntityMotion &motion, const Steering &steering, BodySize size, const QcBlockAccess &world,
                        const QcSinkingDefinition &sinking)
{
    const bool pushing = steering.wish.length() > 0.0 && pushesIntoWall(motion, steering.wish, size, world);
    return QcSinking::verticalSpeed(sinking, motion.velocity.y, steering.treads && (steering.jump || pushing));
}

// Whether a body stands on powder snow: one that treads on it (decision E-1505), unless it sneaks.
bool standsOnSnow(const Steering &steering)
{
    return steering.treads && !steering.keepsToEdges;
}

// Whether `body` climbs: on a ladder or vine, or on any wall for a wall climber.
bool climbsAt(const Steering &steering, const QcBlockAccess &world, const QcAabb &body)
{
    return touchesClimbable(world, body) || (steering.climbsWalls && clingsToWall(world, body));
}

// The speed factor of the surface: a fixed one of the steering (soul speed) or the ground's.
double surfaceFactor(const Steering &steering, const SurfaceFactors &ground)
{
    return steering.surfaceSpeed > 0.0 ? steering.surfaceSpeed : ground.speed;
}

// The fastest a body may sink and still climb out at a bank: a swimmer never sinks faster than
// waterSinkSpeed, a body falling into the liquid does and lands in it instead (decision E-918).
constexpr double exitSinkLimit = 4.0;
// How far above the body the way out must be free, as in the reference game.
constexpr double exitClearance = 0.6;

// Whether a player with its body above a liquid but its feet still in it (bobbing at the surface)
// walks into the bank: then it climbs out (decision E-918). Swimming up alone ends a hand's width
// above the surface, too low for a bank level with the liquid's cell. Not while falling in, and
// not at a bank higher than the lift reaches (the body raised by exitClearance and moved towards
// the wish must be free of blocks), so a swimmer does not bounce at a high wall.
[[nodiscard]] bool wadesAgainstBank(const QcEntityMotion &motion, const QcVec3 &wish, const QcBlockAccess &world)
{
    if (motion.inWater || wish.length() <= 0.0 || motion.velocity.y < -exitSinkLimit) {
        return false;
    }
    if (!feetInLiquid(world, motion.position) || !pushesIntoWall(motion, wish, {playerWidth, playerHeight}, world)) {
        return false;
    }
    const QcAabb raised = boxAt(motion.position + QcVec3{wish.x * 0.05, exitClearance, wish.z * 0.05}, playerWidth, playerHeight);
    return !overlapsBlocks(world, raised);
}

// A low lift for a step under a low ceiling: from a dirt path or farmland (a sixteenth lower) up
// to a full block through a door, whose lintel stops the full step.
constexpr double lowStepHeight = 0.125;

// Walking into something low (a slab, a stair step): the same move lifted by up to stepHeight (or
// lowStepHeight when the full lift gets no further) when it gets further than `move`; none otherwise.
// `across` is the horizontal part of the move that was blocked.
[[nodiscard]] std::optional<MoveResult> steppedUp(const MoveResult &move, const QcEntityMotion &motion, BodySize size, const QcBlockAccess &world,
                                                  const QcVec3 &across)
{
    const QcAabb start = boxAt(motion.position, size.width, size.height);
    const double plain = std::hypot(move.applied.x, move.applied.z);
    for (const double lift : {stepHeight, lowStepHeight}) {
        const MoveResult up = moveBox(start, {0.0, lift, 0.0}, world);
        const QcAabb raised = start.moved(up.applied);
        const MoveResult sideways = moveBox(raised, {across.x, 0.0, across.z}, world);
        const QcAabb moved = raised.moved(sideways.applied);
        const MoveResult down = moveBox(moved, {0.0, -up.applied.y, 0.0}, world);

        const double stepped = std::hypot(sideways.applied.x, sideways.applied.z);
        if (stepped > plain && up.applied.y + down.applied.y > 0.0) {
            MoveResult result = move;
            result.applied = up.applied + sideways.applied + down.applied;
            result.blockedX = sideways.blockedX;
            result.blockedZ = sideways.blockedZ;
            result.blockedY = true;
            return result;
        }
    }
    return std::nullopt;
}

// Whether the body with the box `box`, moved by `dx` and `dz`, would find nothing to stand on
// within sneakEdgeDepth below its feet. The box is a millimetre narrower on each side: a body that
// only touches the edge of a block with its side does not stand on it (it would fall).
[[nodiscard]] bool unsupported(const QcAabb &box, double dx, double dz, const QcBlockAccess &world)
{
    constexpr double overlap = 1e-3;
    const QcAabb inner{{box.min.x + overlap, box.min.y, box.min.z + overlap}, {box.max.x - overlap, box.max.y, box.max.z - overlap}};
    return !overlapsBlocks(world, inner.moved({dx, -sneakEdgeDepth, dz}));
}

// `value` one sneakEdgeStep closer to zero, zero once it is smaller.
[[nodiscard]] double backedOff(double value)
{
    if (std::abs(value) < sneakEdgeStep) {
        return 0.0;
    }
    return value > 0.0 ? value - sneakEdgeStep : value + sneakEdgeStep;
}

// The edge guard of a sneaking player (decision E-961, as in the role model): the horizontal parts
// of `delta` shortened, each on its own and then together, until the moved body still stands on
// something; a move along an edge keeps its other part.
[[nodiscard]] QcVec3 keptOnEdge(const QcAabb &box, QcVec3 delta, const QcBlockAccess &world)
{
    while (delta.x != 0.0 && unsupported(box, delta.x, 0.0, world)) {
        delta.x = backedOff(delta.x);
    }
    while (delta.z != 0.0 && unsupported(box, 0.0, delta.z, world)) {
        delta.z = backedOff(delta.z);
    }
    while (delta.x != 0.0 && delta.z != 0.0 && unsupported(box, delta.x, delta.z, world)) {
        delta.x = backedOff(delta.x);
        delta.z = backedOff(delta.z);
    }
    return delta;
}

// The side of a honey block a falling body beside it slides down (decision E-1301): none in a
// liquid, on the ground or while the body falls slower than QcWallSlide::slidingBelow.
[[nodiscard]] std::optional<QcBlockPos> slidingWall(const QcEntityMotion &motion, BodySize size, const QcBlockAccess &world)
{
    if (!motion.inWater && !motion.onGround && motion.velocity.y < QcWallSlide::slidingBelow) {
        return QcWallSlide::wallBeside(world, motion.position, size.width, size.height);
    }
    return std::nullopt;
}

} // namespace

} // namespace QcPhysics

using namespace QcPhysics;

double QcEntityMotion::airVelocityY(const Steering &steering, BodySize size, const QcBlockAccess &world, double dt) const
{
    double velocityY = velocity.y;
    if (steering.rise > 0.0) {
        // Levitation eases it towards its lift; only out of liquids, as in the role model
        // (decision E-1212).
        return velocityY + (steering.rise - velocityY) * (1.0 - std::pow(1.0 - levitationEase, dt * tickRate));
    }
    if (steering.jump && onGround) {
        // Mud keeps a jump low (decision E-207).
        velocityY = jumpVelocity * surfaceUnder(world, position).jump * steering.jumpFactor;
    }
    const double fastest = steering.maxFallSpeed > 0.0 ? std::min(steering.maxFallSpeed, terminalVelocity) : terminalVelocity;
    velocityY = std::max(velocityY - gravity * dt, -fastest);

    if (climbing) {
        velocityY = std::max(velocityY, steering.hold ? 0.0 : -climbDownSpeed);
        // Jumping or walking into the wall behind the ladder climbs it.
        const bool pushing = steering.wish.length() > 0.0 && pushesIntoWall(*this, steering.wish, size, world);
        if (steering.jump || pushing) {
            velocityY = climbSpeed;
        }
    }
    return velocityY;
}

void QcEntityMotion::applyMove(const MoveResult &move)
{
    position += move.applied;
    onGround = move.blockedY && velocity.y < 0.0;

    // Deep in the void a body stops sinking, without standing on anything (decision E-288).
    if (position.y < QcWorld::voidFloorY) {
        position.y = QcWorld::voidFloorY;
        velocity.y = std::max(0.0, velocity.y);
    }
    keepInsideWorld();

    if (move.blockedY) {
        velocity.y = 0.0;
    }
    if (move.blockedX) {
        velocity.x = 0.0;
    }
    if (move.blockedZ) {
        velocity.z = 0.0;
    }
}

MoveResult QcEntityMotion::step(const Steering &steering, BodySize size, const QcBlockAccess &world, double dt)
{
    // A body that treads on powder snow stands on it unless it sneaks (decision E-1505).
    const QcTreadingWorld treading(world, position.y);
    const QcBlockAccess &blocks = standsOnSnow(steering) ? static_cast<const QcBlockAccess &>(treading) : world;
    const QcAabb body = boxAt(position, size.width, size.height);
    const std::optional<QcSinkingDefinition> sinking = QcSinking::inside(world, body);
    climbing = !inWater && climbsAt(steering, blocks, body);
    const double inside = slowdownInside(blocks, body) * (sinking ? sinking->speed : 1.0);
    slowed = inside < 1.0 || sinking.has_value();
    // Depth strider brings the water's acceleration towards the ground's (decision E-1474).
    const double swimming = waterAcceleration + (groundAcceleration - waterAcceleration) * steering.waterGrip;
    const double acceleration = inWater ? swimming : (onGround ? groundAcceleration : airAcceleration);
    const SurfaceFactors ground = onGround ? surfaceUnder(blocks, position) : SurfaceFactors{};
    // On slippery ground (ice) the body keeps most of its velocity: it gains speed and stops slowly.
    const double keep = inWater ? 0.0 : slideKeep(ground.slipperiness, steering.slideDrag, dt);
    const double blend = std::min(1.0, acceleration * dt) * (1.0 - keep);
    // Thick liquids (lava) slow every movement inside them, cobwebs too, and mud slows walking on it.
    const double liquid = inWater ? liquidFactorAt(blocks, blockContaining(position + QcVec3{0.0, 0.4, 0.0})) : 1.0;
    const double factor = liquid * inside * surfaceFactor(steering, ground);
    velocity.x += (steering.wish.x * steering.speed * factor - velocity.x) * blend;
    velocity.z += (steering.wish.z * steering.speed * factor - velocity.z) * blend;

    velocity.y = inWater ? waterVelocityY(velocity.y, steering.jump, factor, dt) : airVelocityY(steering, size, blocks, dt);
    if (sinking) {
        velocity.y = sinkingVelocityY(*this, steering, size, blocks, *sinking);
    } else if (slowed) {
        // Sinks slowly through a cobweb and hardly jumps in it.
        velocity.y *= inside;
    }
    // Against the side of a honey block a fall slows to a slide (decision E-1301).
    slideWall = slidingWall(*this, size, blocks);
    if (slideWall) {
        velocity = QcWallSlide::slid(velocity);
    }

    QcVec3 delta = (velocity + QcVec3{steering.push.x, 0.0, steering.push.z}) * dt;
    // A sneaking player on the ground stops at an edge, also in shallow water as in the role model;
    // not when jumping, swimming up, floating or climbing.
    if (steering.keepsToEdges && onGround && !climbing && velocity.y <= 0.0) {
        const QcVec3 kept = keptOnEdge(body, delta, blocks);
        velocity.x = kept.x == delta.x ? velocity.x : 0.0;
        velocity.z = kept.z == delta.z ? velocity.z : 0.0;
        delta = kept;
    }
    MoveResult move = moveBox(body, delta, blocks);
    // A body that just jumped keeps its jump instead of stepping up.
    if (onGround && !inWater && velocity.y <= 0.0 && (move.blockedX || move.blockedZ)) {
        if (const std::optional<MoveResult> stepped = steppedUp(move, *this, size, blocks, delta)) {
            move = *stepped;
            velocity.y = std::min(velocity.y, 0.0);
        }
    }
    applyMove(move);
    return move;
}

// One tick of creative flight (decision E-284): the velocity eases towards the wished one in all
// three directions, without gravity, ladders or stepping up; landing ends the flight. Liquids and
// cobwebs slow it like walking.
void QcEntityMotion::stepFlying(const QcPlayerInput &input, const QcVec3 &wish, const QcBlockAccess &world, double dt)
{
    const QcAabb body = boxAt(position, playerWidth, playerHeight);
    const double inside = slowdownInside(world, body);
    climbing = false;
    slowed = inside < 1.0;
    slideWall.reset();

    const double liquid = inWater ? liquidFactorAt(world, blockContaining(position + QcVec3{0.0, 0.4, 0.0})) : 1.0;
    const double factor = liquid * inside;
    const double speed = (input.sprints() ? flySprintSpeed : flySpeed) * factor;
    const double vertical = static_cast<double>(static_cast<int>(input.jump) - static_cast<int>(input.sneak)) * flyVerticalSpeed * factor;
    const double blend = std::min(1.0, flyAcceleration * dt);
    velocity.x += (wish.x * speed - velocity.x) * blend;
    velocity.z += (wish.z * speed - velocity.z) * blend;
    velocity.y += (vertical - velocity.y) * blend;

    // Flying bodies are pushed like walking ones (decision E-882).
    applyMove(moveBox(body, (velocity + QcVec3{input.push.x, 0.0, input.push.z}) * dt, world));
    if (onGround) {
        flying = false;
    }
}

// One tick of a spectator's flight (decision E-730): the velocity eases towards the wished one as
// in creative flight, scaled by the chosen speed, and the body moves through every block. Nothing
// around it counts: no ground, liquid, ladder or cobweb. Only the floor of the void holds.
void QcEntityMotion::stepNoClip(const QcPlayerInput &input, const QcVec3 &wish, double dt)
{
    flying = true;
    onGround = false;
    inWater = false;
    climbing = false;
    slowed = false;
    slideWall.reset();

    const double factor = static_cast<double>(std::clamp(input.flySpeed, QcPlayerInput::minFlySpeed, QcPlayerInput::maxFlySpeed))
                          / static_cast<double>(QcPlayerInput::normalFlySpeed);
    const double speed = (input.sprints() ? flySprintSpeed : flySpeed) * factor;
    const double vertical = static_cast<double>(static_cast<int>(input.jump) - static_cast<int>(input.sneak)) * flyVerticalSpeed * factor;
    const double blend = std::min(1.0, flyAcceleration * dt);
    velocity.x += (wish.x * speed - velocity.x) * blend;
    velocity.z += (wish.z * speed - velocity.z) * blend;
    velocity.y += (vertical - velocity.y) * blend;

    position += velocity * dt;
    if (position.y < QcWorld::voidFloorY) {
        position.y = QcWorld::voidFloorY;
        velocity.y = std::max(0.0, velocity.y);
    }
    keepInsideWorld();
}

void QcEntityMotion::keepInsideWorld()
{
    constexpr double low = QcWorld::lowestBody;
    constexpr double high = QcWorld::highestBody;
    if (position.x < low || position.x > high) {
        position.x = std::clamp(position.x, low, high);
        velocity.x = 0.0;
    }
    if (position.z < low || position.z > high) {
        position.z = std::clamp(position.z, low, high);
        velocity.z = 0.0;
    }
}

namespace {

// The target speed of a player stepping with `input` before his status effects, `inWater` with
// `grip` of depth strider (decision E-1474); swift sneak raises the sneaking speed.
double playerSpeed(const QcPlayerInput &input, bool inWater, double grip)
{
    if (inWater) {
        return swimSpeed + (walkSpeed - swimSpeed) * grip;
    }
    if (input.sneak) {
        return std::min(walkSpeed, sneakSpeed + walkSpeed * QcWornEnchantments::swiftSneakShare * input.worn.swiftSneak);
    }
    return input.sprints() ? sprintSpeed : walkSpeed;
}

// The factor of the walking speed of a player with soul speed (decision E-1474) on soul sand or
// soul soil under `feet`, which no longer slow him; 0 elsewhere and without it.
double soulSurfaceSpeed(const QcPlayerInput &input, const QcBlockAccess &world, const QcVec3 &feet, bool onGround)
{
    if (input.worn.soulSpeed == 0 || !onGround) {
        return 0.0;
    }
    const std::optional<QcBlockId> block = world.blockAt(blockContaining(feet - QcVec3{0.0, 0.01, 0.0}));
    const QcContentRegistry &content = world.content();
    if (!block || !content.isValidBlock(*block)) {
        return 0.0;
    }
    // By the tag of its item: the client knows the items' tags, not the blocks'.
    const std::optional<QcItemId> item = content.itemId(content.block(*block).name);
    const bool soul = item && content.item(*item).tags.contains(QLatin1StringView(QcWornEnchantments::soulSpeedTag));
    return soul ? input.worn.soulSpeedFactor() : 0.0;
}

} // namespace

MoveResult QcEntityMotion::stepPlayer(const QcPlayerInput &input, const QcBlockAccess &world, double dt, QcMovement movement)
{
    const double yaw = qDegreesToRadians(static_cast<double>(input.yaw));
    const QcVec3 forward{std::sin(yaw), 0.0, -std::cos(yaw)};
    const QcVec3 right{std::cos(yaw), 0.0, std::sin(yaw)};
    QcVec3 wish = forward * std::clamp(static_cast<double>(input.forward), -1.0, 1.0) + right * std::clamp(static_cast<double>(input.strafe), -1.0, 1.0);
    if (wish.length() > 1.0) {
        wish = wish.normalized();
    }
    if (input.usingItem) {
        // The role model scales the wish, not one speed: whatever moves the player moves him less.
        wish = wish * usingItemFactor;
    }

    if (movement == QcMovement::NoClip) {
        gliding = false;
        boostTicks = 0;
        stepNoClip(input, wish, dt);
        return {};
    }

    inWater = isLiquidAt(world, blockContaining(position + QcVec3{0.0, 0.4, 0.0}));
    flying = input.flying && movement == QcMovement::MayFly;
    // Wings carry a player who asks for it in the air (decision E-1340).
    gliding = QcGlideFlight::glides(*this, input);
    if (gliding) {
        return stepGliding(input, world, dt);
    }
    boostTicks = 0;
    if (flying) {
        stepFlying(input, wish, world, dt);
        return {};
    }

    // Depth strider grips in water only, not in lava (decision E-1474).
    const bool water = inWater && isWaterAt(world, blockContaining(position + QcVec3{0.0, 0.4, 0.0}));
    const double grip = water ? input.worn.waterGrip(onGround) : 0.0;
    const double speed = playerSpeed(input, inWater, grip) * std::clamp(static_cast<double>(input.effects.speed), 0.0, 4.0);
    if (wadesAgainstBank(*this, wish, world)) {
        velocity.y = std::max(velocity.y, liquidExitSpeed);
    }

    return step({.wish = wish,
                 .speed = speed,
                 .jump = input.jump,
                 .hold = input.sneak,
                 .push = input.push,
                 .keepsToEdges = input.sneak,
                 .jumpFactor = static_cast<double>(input.effects.jump),
                 .maxFallSpeed = static_cast<double>(input.effects.maxFallSpeed),
                 .rise = static_cast<double>(input.effects.rise),
                 .waterGrip = grip,
                 .surfaceSpeed = soulSurfaceSpeed(input, world, position, onGround),
                 .treads = input.worn.treadsPowderSnow},
                {playerWidth, playerHeight}, world, dt);
}
