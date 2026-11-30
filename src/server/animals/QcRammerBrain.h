// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/mobbrains/QcCreatureBrains.h"

struct QcRamDefinition;
struct QcRamState;

/*! \brief The brain of rammers (QcMobDefinition::Ai::Rammer, decision E-1506; the goat): a
    passive creature that now and then rams the nearest player or creature of another breed
    (QcRamDefinition) and leaps far (QcLeapDefinition, QcGoatLeap).

    Between rams and leaps it thinks like a passive creature (it wanders, flees when hurt, follows
    food and breeds). What happened in a thought (a charge began, a hit, a horn broke off, a
    leap) stays in QcRamState::events for the server's sounds and drops (QcServerRams). */
class QcRammerBrain : public QcPassiveBrain
{
public:
    /*! A target that the rammer does not reach within this many seconds of looking is given up
        and it waits this long before it looks again. */
    static constexpr double retrySeconds = 1.0;

    using QcPassiveBrain::QcPassiveBrain;

    QcPhysics::Steering think(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int thinkTicks) override;

private:
    // Draws the ticks until the next ram of `ram`.
    int ramPause(const QcRamDefinition &ram);
    // The steering of one tick of the ram of `mob`, which prepares or charges.
    QcPhysics::Steering ram(QcCreature &mob, const QcMobDefinition &definition, const Context &context);
    // Looks for a target and starts preparing; returns whether it found one.
    bool startRam(QcCreature &mob, const QcMobDefinition &definition, const Context &context);
    // Returns whether the charging `mob` meets its target and deals the blow then.
    bool meetTarget(QcCreature &mob, const QcMobDefinition &definition, const Context &context);
    // Breaks a horn off when the charging `mob` runs into a block that snaps horns.
    void runIntoWall(QcCreature &mob, const QcMobDefinition &definition, const Context &context);
};
