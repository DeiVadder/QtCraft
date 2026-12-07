// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/mobbrains/QcShellBrain.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/inventory/QcArmour.h"
#include "common/physics/QcPhysics.h"
#include "server/core/QcServerWorld.h"
#include "server/entities/QcCreature.h"
#include "server/mobbrains/QcMobSteering.h"
#include "server/mobbrains/QcMobTeleport.h"

#include <QRandomGenerator>

#include <algorithm>
#include <cmath>
#include <utility>

QcShellBrain::QcShellBrain(QRandomGenerator &random)
    : m_random(random)
{
}

QcPhysics::Steering QcShellBrain::think(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int thinkTicks)
{
    const double seconds = context.dt * thinkTicks;
    const bool looks = (context.tick + mob.id) % QcMobSteering::sightCheckTicks < static_cast<quint64>(std::max(1, thinkTicks));
    QcShellState &state = *mob.shell;
    const QcShellDefinition &shell = *definition.shell; // NOLINT(bugprone-unchecked-optional-access): the shell AI comes with it (QcMobReader)
    flee(mob, definition, context);

    // chooseTarget keeps the target it picks in `chasing`: the one before tells a new target.
    const quint32 before = mob.chasing;
    const QcMobManager::PlayerView *target =
        context.players ? QcMobSteering::chooseTarget(mob, definition, *context.players, context.world, looks) : nullptr;
    if (target && before != target->entityId) {
        // A new target waits a full cooldown for the first shot, as the role model's attack
        // goal starts its time at 20 ticks.
        state.shotSeconds = definition.archer.cooldownSeconds;
    }
    mob.chasing = target ? target->entityId : 0;
    if (target) {
        // A target opens the lid fully, as in the role model.
        state.wants = 1.0;
        state.peekSeconds = 0.0;
        const QcVec3 towards{target->position.x - mob.motion.position.x, 0.0, target->position.z - mob.motion.position.z};
        if (towards.length() > 0.0) {
            mob.yaw = QcMobSteering::yawTowards(towards);
        }
        shoot(mob, definition, *target, context, seconds);
    } else {
        state.peek(shell, seconds, m_random);
    }

    const double step = shell.openSpeed * seconds;
    const bool wasClosed = state.closed();
    state.open = state.open < state.wants ? std::min(state.wants, state.open + step) : std::max(state.wants, state.open - step);
    // The lid sounds as it begins to open and as it shuts (decision E-1393).
    if (wasClosed != state.closed()) {
        state.lid = wasClosed ? 1 : -1;
    }
    mob.path.clear();
    mob.lastSpeed = 0.0;
    return {{}, 0.0};
}

double QcShellBrain::armoured(const QcCreature &mob, const QcMobDefinition &definition, double amount)
{
    if (!definition.shell || !mob.shell || !mob.shell->closed()) {
        return amount;
    }
    return QcArmour::reducedDamage(amount, static_cast<int>(std::lround(definition.shell->closedArmour)), 0.0);
}

bool QcShellBrain::sitsOnBlock(const QcCreature &mob, const QcBlockAccess &world)
{
    // Up to a block over its floor it still lands on it (a summoned one appears half a block up).
    for (const double depth : {0.05, 1.05}) {
        const std::optional<QcBlockId> block = world.blockAt(QcPhysics::blockContaining(mob.motion.position - QcVec3{0.0, depth, 0.0}));
        if (!block || (world.content().isValidBlock(*block) && world.content().block(*block).solid)) {
            return true;
        }
    }
    return false;
}

void QcShellBrain::flee(QcCreature &mob, const QcMobDefinition &definition, const Context &context)
{
    QcShellState &state = *mob.shell;
    const QcShellDefinition &shell = *definition.shell; // NOLINT(bugprone-unchecked-optional-access): see think
    // Every hurt since it last thought rolls once while it is weak, as the role model rolls on
    // every hurt that takes health.
    const int hurts = std::exchange(state.hurts, 0);
    const bool weak = mob.health < definition.maxHealth * shell.fleeShare;
    bool flees = false;
    for (int hurt = 0; weak && hurt < hurts && !flees; ++hurt) {
        flees = m_random.generateDouble() < shell.fleeChance;
    }
    if ((flees || !sitsOnBlock(mob, context.world)) && QcMobTeleport::teleport(mob, definition, context.world, m_random)) {
        state.open = 0.0;
        state.wants = 0.0;
        state.peekSeconds = 0.0;
    }
}

void QcShellBrain::shoot(QcCreature &mob, const QcMobDefinition &definition, const QcMobManager::PlayerView &target, const Context &context,
                         double seconds)
{
    QcShellState &state = *mob.shell;
    state.shotSeconds -= seconds;
    if (state.shotSeconds > 0.0 || !context.launches) {
        return;
    }

    // The reference waits 20 ticks and 10 ticks times a draw of 0 to 9 before the next shot.
    const QcArcherDefinition &archer = definition.archer;
    const double jitter = definition.shell->shotJitterSeconds; // NOLINT(bugprone-unchecked-optional-access): see think
    state.shotSeconds = archer.cooldownSeconds + 0.5 * m_random.bounded(static_cast<int>(std::lround(jitter * 2.0)) + 1);

    // It rises out of the shell and turns towards its target as it flies; its damage is that of the
    // projectile's data at its speed.
    const QcVec3 from = mob.motion.position + QcVec3{0.0, definition.height + muzzleAbove, 0.0};
    context.launches->append({.shooter = mob.id,
                              .type = archer.projectile,
                              .position = from,
                              .velocity = {0.0, archer.speed, 0.0},
                              .pickup = QcProjectilePickup::Never,
                              .damageFactor = QcProjectileDefinition::damageSpeed / archer.speed,
                              .transient = false,
                              .homingTarget = target.entityId});
}
