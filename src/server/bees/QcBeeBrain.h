// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/mobbrains/QcMobBrain.h"
#include "server/mobbrains/QcMobHover.h"

#include <functional>
#include <optional>
#include <vector>

class QcContentRegistry;
class QRandomGenerator;

/*! \brief The brain of bees (QcMobDefinition::Ai::Bee, decision E-1280): creatures that hover
    (QcMobHover) and find no paths, flying straight at where they go and over what is in their way.

    A bee looks for a nest or hive with room near it and remembers it; by day and without rain it
    flies to flowers near it and hovers at one until it carries pollen, follows a player who holds
    a flower and, in love, its partner, else wanders near its hive. With pollen, at night, in the
    rain or after a long time out it flies home and goes in (QcServerBees takes it in after the
    tick); with pollen it now and then makes a crop below it grow. Struck by a player it gets angry
    at him for 20 to 39 seconds, chases him and stings him once (its kind's blow effects poison
    him); then it is calm, and dies by chance within a minute. Its timers run by the ticks it
    thinks for, so bees in a crowd that think in turns (QcMobCrowd::Tier) keep their pace; they
    think in the densest crowd too, so a bee that stung dies there as well. */
class QcBeeBrain final : public QcMobBrain
{
public:
    /*! Bees of the blocks of \a content draw their chances from \a random; \a rains tells
        whether it rains on the column of a block. */
    QcBeeBrain(const QcContentRegistry &content, QRandomGenerator &random, std::function<bool(QcBlockPos)> rains);

    QcPhysics::Steering think(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int thinkTicks) override;
    bool thinksInIdleCrowd() const override { return true; }

    /*! Returns whether \a block is a flower bees pollinate (QcBeeRules::flowerTag). */
    bool isFlower(QcBlockId block) const
    {
        return static_cast<std::size_t>(block) < m_flower.size() && m_flower[static_cast<std::size_t>(block)];
    }
    /*! Returns whether a bee at \a pos wants to be in its hive now: at night (by \a worldTime) or
        in the rain. */
    bool keepsIn(QcBlockPos pos, double worldTime) const;

private:
    // How a bee flies this tick: its steering sideways and the height its feet keep (none: the
    // hover height of its kind).
    using Flight = QcMobHover::Course;

    // The flight of `mob` of the kind `definition` with its middle towards `point` at `speed`.
    static Flight flyTo(const QcCreature &mob, const QcMobDefinition &definition, const QcVec3 &point, double speed);
    // What the bee `mob` of the kind `definition` does this tick, thinking for `ticks` ticks.
    Flight decide(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int ticks);
    // The timers of `ticks` ticks and the death of a bee that stung.
    void count(QcCreature &mob, int ticks);
    // The player an angry bee chases, or null (also when the anger ended).
    const QcMobManager::PlayerView *anger(QcCreature &mob, const Context &context);
    Flight sting(QcCreature &mob, const QcMobDefinition &definition, const QcMobManager::PlayerView &target, const Context &context);
    // Whether the bee `mob` wants to go home now (pollen, night, rain, long out) and may.
    bool wantsHome(const QcCreature &mob, const Context &context) const;
    Flight goHome(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int ticks);
    void findHive(QcCreature &mob, const Context &context);
    // A player within followRange that holds a flower and may be followed, or null.
    const QcMobManager::PlayerView *tempter(const QcCreature &mob, const Context &context) const;
    // The nearest other bee in love within its kind's partner distance, or null.
    const QcCreature *partner(const QcCreature &mob, const QcMobDefinition &definition, const Context &context) const;
    Flight pollinate(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int ticks);
    std::optional<QcBlockPos> findFlower(const QcCreature &mob, const Context &context) const;
    Flight wander(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int ticks);
    // A crop below a bee with pollen that it makes grow in these `ticks`, if any.
    void growCrops(QcCreature &mob, const Context &context, int ticks);

    const QcContentRegistry &m_content;
    QRandomGenerator &m_random;
    std::function<bool(QcBlockPos)> m_rains;
    // isFlower() per block state id.
    std::vector<bool> m_flower;
};
