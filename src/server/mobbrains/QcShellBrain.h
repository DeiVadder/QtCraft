// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/mobbrains/QcMobBrain.h"

class QRandomGenerator;
struct QcShellDefinition;
struct QcShellState;

/*! \brief The brain of creatures in a shell (QcMobDefinition::Ai::Shell, decisions E-1210, E-1211;
    the shellward, the role model's shulker): they never walk. A player they see opens their lid
    fully, they turn to him and shoot their \c {archer} projectile at him, which steers towards
    him as it flies (QcProjectileDefinition::homing); without one they peek now and then
    (QcShellDefinition).

    Hurt below a share of their health they teleport away by a chance, and at once when the block
    under them is gone; the lid is shut after a teleport. */
class QcShellBrain final : public QcMobBrain
{
public:
    /*! A shot starts this far above the top of the shell (metres). */
    static constexpr double muzzleAbove = 0.3;

    /*! Draws its peeks, shots and flights from \a random. */
    explicit QcShellBrain(QRandomGenerator &random);

    QcPhysics::Steering think(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int thinkTicks) override;

    /*! Returns whether a block holds \a mob up in \a world: a cell up to a block under its feet is
        solid or not loaded (it lands on it). */
    static bool sitsOnBlock(const QcCreature &mob, const QcBlockAccess &world);
    /*! Returns the damage \a amount that reaches \a mob of the kind \a definition: less by the
        armour of its shell while it is shut (QcShellDefinition::closedArmour, decision E-1211),
        all of it otherwise. */
    [[nodiscard]] static double armoured(const QcCreature &mob, const QcMobDefinition &definition, double amount);

private:
    // Teleports a hurt or unsupported one away.
    void flee(QcCreature &mob, const QcMobDefinition &definition, const Context &context);
    // Shoots at `target` when its next shot is due after `seconds`.
    void shoot(QcCreature &mob, const QcMobDefinition &definition, const QcMobManager::PlayerView &target, const Context &context,
               double seconds);

    QRandomGenerator &m_random;
};
