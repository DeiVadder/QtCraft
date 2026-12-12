// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/physics/QcGlideFlight.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/inventory/QcItemStack.h"
#include "common/physics/QcPhysics.h"

#include <QtMath>

#include <algorithm>
#include <cmath>

namespace QcGlideFlight {

namespace {

// Metres per second of one block per tick.
constexpr double perTick = QcPhysics::tickRate;

[[nodiscard]] double horizontal(const QcVec3 &v)
{
    return std::hypot(v.x, v.z);
}

} // namespace

QcVec3 lookOf(float yaw, float pitch)
{
    const double y = qDegreesToRadians(static_cast<double>(yaw));
    const double p = qDegreesToRadians(static_cast<double>(pitch));
    return {std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p)};
}

QcVec3 glided(const QcVec3 &velocity, float yaw, float pitch, bool slowFalling)
{
    // The role model's update in blocks per tick; its pitch counts downwards.
    QcVec3 v = velocity * (1.0 / perTick);
    const QcVec3 look = lookOf(yaw, pitch);
    const double lookAcross = horizontal(look);
    const double speed = horizontal(v);
    const double down = slowFalling && v.y <= 0.0 ? slowGravity : gravity;
    const double level = std::pow(std::cos(qDegreesToRadians(static_cast<double>(pitch))), 2.0);
    v.y += down * (-1.0 + level * lift);

    if (lookAcross > 0.0 && v.y < 0.0) {
        // A fall becomes forward speed along the view.
        const double gain = v.y * -fallToSpeed * level;
        v += QcVec3{look.x * gain / lookAcross, gain, look.z * gain / lookAcross};
    }
    if (lookAcross > 0.0 && pitch > 0.0f) {
        // Looking up turns speed into climb.
        const double gain = speed * std::sin(qDegreesToRadians(static_cast<double>(pitch))) * climbShare;
        v += QcVec3{-look.x * gain / lookAcross, gain * climbGain, -look.z * gain / lookAcross};
    }
    if (lookAcross > 0.0) {
        v.x += (look.x / lookAcross * speed - v.x) * steer;
        v.z += (look.z / lookAcross * speed - v.z) * steer;
    }
    return QcVec3{v.x * keepAcross, v.y * keepVertical, v.z * keepAcross} * perTick;
}

QcVec3 boosted(const QcVec3 &velocity, float yaw, float pitch)
{
    const QcVec3 v = velocity * (1.0 / perTick);
    const QcVec3 look = lookOf(yaw, pitch);
    const QcVec3 pushed = v + look * rocketPush + (look * rocketSpeed - v) * rocketCatchUp;
    return pushed * perTick;
}

int boostTicks(int flight)
{
    // The role model draws 0..5 + 0..6 more ticks; the mean keeps it the same on both sides.
    constexpr int meanSpread = 5;
    return 10 * (std::clamp(flight, 1, maxRocketFlight) + 1) + meanSpread;
}

double wallDamage(double before, double after)
{
    const double loss = (before - after) / perTick;
    return std::max(0.0, (loss - harmlessLoss) * damagePerLoss);
}

bool glides(const QcEntityMotion &motion, const QcPlayerInput &input)
{
    if (!input.wings || motion.flying || motion.inWater || motion.onGround || motion.climbing || input.effects.rise > 0.0f) {
        return false;
    }
    return motion.gliding || (input.glide && motion.velocity.y < 0.0);
}

bool usableWings(const QcContentRegistry &content, const QcItemStack &stack)
{
    if (stack.isEmpty() || !content.isValidItem(stack.item)) {
        return false;
    }
    const QcItemDefinition &item = content.item(stack.item);
    return item.glides() && (item.durability <= 0 || stack.damage < item.durability - 1);
}

} // namespace QcGlideFlight

QcPhysics::MoveResult QcEntityMotion::stepGliding(const QcPlayerInput &input, const QcBlockAccess &world, double dt)
{
    climbing = false;
    slowed = false;
    slideWall.reset();
    if (input.rocket > 0) {
        boostTicks = static_cast<quint8>(QcGlideFlight::boostTicks(input.rocket));
    }
    if (boostTicks > 0) {
        velocity = QcGlideFlight::boosted(velocity, input.yaw, input.pitch);
        --boostTicks;
    }
    velocity = QcGlideFlight::glided(velocity, input.yaw, input.pitch, input.effects.maxFallSpeed > 0.0f);

    // A cobweb and other slowing blocks brake a glide like any other movement.
    const QcAabb body = QcPhysics::boxAt(position, QcPhysics::playerWidth, QcPhysics::playerHeight);
    const double inside = QcPhysics::slowdownInside(world, body);
    if (inside < 1.0) {
        slowed = true;
        velocity = velocity * inside;
    }

    // Bodies push a glider like a walker (decision E-882).
    QcPhysics::MoveResult move = QcPhysics::moveBox(body, (velocity + QcVec3{input.push.x, 0.0, input.push.z}) * dt, world);
    move.glided = true;
    applyMove(move);
    if (onGround) {
        gliding = false;
        boostTicks = 0;
    }
    return move;
}
