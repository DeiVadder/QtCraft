// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/bosses/QcDragonFlight.h"
#include "server/bosses/QcDragonState.h"
#include "server/mobbrains/QcMobBrain.h"

#include <optional>

class QcBlockAccess;
class QRandomGenerator;
struct QcDragonDefinition;

/*! \brief The brain of the shade dragon (QcMobDefinition::Ai::Dragon, decision E-1231; the role
    model's ender dragon) and of its crystals (QcMobDefinition::Ai::Crystal, which float where they
    are).

    The dragon flies through blocks (QcDragonFlight) and moves itself; QcMobBehaviour runs no
    physics for it. Its phases (QcDragonPhase) follow the role model:
    \list
    \li Circling: from node to node of the outer ring, turning back by the chance 1/8. At each
        node it lands by the chance 1/(crystals + 3), else strafes the player nearest to the exit
        portal, however far, by the chance 1/(d²/512 + 2) or 1/(crystals + 2).
    \li Strafing: over the nodes to the node nearest the player, then at him, and round a ring
        (the middle one without crystals) when it got there; once it has seen him within
        fireballRange for fireballTicks and faces him within fireballAim degrees, a fireball, then
        it circles again.
    \li Approaching and Landing: over the rings to the node on the far side from the nearest
        player, then down onto the top of the exit portal.
    \li Perched (Scanning, Roaring, Breathing): a player within scanRange (scanHeight up or down)
        seen for scanTicks makes it roar for roarTicks and breathe a cloud for breathTicks; after
        QcDragonDefinition::flames breaths or more than QcDragonDefinition::perchedShare of its
        health in damage it takes off; seeing nobody for scanGiveUpTicks it charges the nearest
        player within chargeRange or takes off.
    \li TakingOff: up to the first node ahead until it is takeoffReach from the portal. Charging:
        straight at where the player was, circling again chargeEndTicks after it got there.
    \li Dying (decision E-1262): held at 1 health it flies over the top of the exit portal; its
        death (QcCreature::deathRuns, run by QcServerDragonFight) begins within deathNear of it,
        beyond deathFar or in a wall. It neither fights nor heals.
    \endlist
    Every tick it is not hurt anew (QcHurtWindow::active) its head and neck bite and its wings
    buffet what they touch (QcMobHitbox::touch). Its parts that break blocks (QcMobHitbox::breaks:
    head, neck, body) in blocks they did not break keep wallShare of its movement. The nearest
    crystal within QcDragonDefinition::crystalReach, looked for by the chance 1/crystalLookChance
    a tick, heals it. A confined dragon (a showcase's pen) neither flies nor fights. */
class QcDragonBrain final : public QcMobBrain
{
public:
    /*! It is at the point it flies to within arrivalReach metres, and gives it up beyond
        lostReach. \qcshared */
    static constexpr double arrivalReach = 10.0;
    static constexpr double lostReach = 150.0;
    /*! How far from the exit portal it finds a player to land away from. */
    static constexpr double foeRange = 128.0;
    /*! Perched, how far it sees a player (sideways and up or down) and how long it looks before
        it roars or gives up. \qcshared */
    static constexpr double scanRange = 20.0;
    static constexpr double scanHeight = 10.0;
    static constexpr int scanTicks = 25;
    static constexpr int scanGiveUpTicks = 100;
    /*! Ticks of its roar and of one breath, and the tick of the breath its cloud comes.
        \qcshared */
    static constexpr int roarTicks = 40;
    static constexpr int breathTicks = 200;
    static constexpr int breathCloudTick = 10;
    /*! How far it charges a player, and the ticks it flies on after it got there. \qcshared */
    static constexpr double chargeRange = 150.0;
    static constexpr int chargeEndTicks = 10;
    /*! Ticks it must see its foe and degrees it may face away from him for a fireball.
        \qcshared */
    static constexpr int fireballTicks = 5;
    static constexpr double fireballAim = 10.0;
    /*! A dying dragon's death begins within deathNear metres of the top of the exit portal or
        beyond deathFar (the role model's 10 and 150). \qcshared */
    static constexpr double deathNear = 10.0;
    static constexpr double deathFar = 150.0;
    /*! How far from the exit portal it must be to circle again after its takeoff. */
    static constexpr double takeoffReach = 10.0;
    /*! The share of its movement it keeps while its head, neck or body is in blocks (the role
        model's 0.8 in a wall). */
    static constexpr double wallShare = 0.8;
    /*! How far ahead of its head the breath of a perched dragon comes down. */
    static constexpr double breathAhead = 2.5;
    /*! How near the top of the exit portal it perches. */
    static constexpr double perchReach = 1.0;
    /*! Ticks between two heals of a crystal and the chance 1/crystalLookChance a tick that it
        looks for the nearest one. \qcshared */
    static constexpr int healTicks = 10;
    static constexpr int crystalLookChance = 10;
    /*! How far beyond a biting or buffeting part a living body is touched (the role model's 1 and
        4/2/4, the wings' reach moved down by 2). \qcshared */
    static constexpr double biteReach = 1.0;
    static constexpr double buffetReach = 4.0;
    static constexpr double buffetHeight = 2.0;

    /*! Draws its random choices from \a random. */
    explicit QcDragonBrain(QRandomGenerator &random);

    QcPhysics::Steering think(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int thinkTicks) override;
    /*! Returns true: a boss thinks in any crowd. */
    bool thinksInIdleCrowd() const override { return true; }

    /*! Returns the middle of the weak part (the head) of \a mob of the kind \a definition; its
        middle when it has no weak part. */
    [[nodiscard]] static QcVec3 headOf(const QcCreature &mob, const QcMobDefinition &definition);
    /*! Returns the number of crystals (creatures with QcMobDefinition::crystal) in \a context. */
    [[nodiscard]] static int crystalsIn(const Context &context);

    /*! \brief The arena of a dragon as measured: its 24 \c {nodes}, the top of the exit portal it
        perches on (\c {perch}), the nodes whose columns were not loaded (\c {unmeasured}, guessed
        above the perch) and whether the perch's column was not (\c {perchUnmeasured}, then it
        is guessed at QcDragonFlight::lowestNode). \qcfields */
    struct Arena
    {
        QList<QcVec3> nodes;
        QcVec3 perch;
        QList<int> unmeasured;
        bool perchUnmeasured = false;
    };
    /*! Returns the arena of \a known measured in \a world: all of it the first time, else the
        nodes and the perch still unmeasured. The exit portal stands at the origin (QcEndPodium),
        each node lies above the highest block of its column. */
    [[nodiscard]] static Arena learnArena(const QcBlockAccess &world, const QcDragonState &known);

private:
    // Measures the arena while it is not known, every QcDragonState::surveyRetryTicks.
    static void survey(QcCreature &mob, const Context &context);
    // The phases: each picks the point it flies to or changes the phase.
    void circle(QcCreature &mob, const Context &context);
    void strafing(QcCreature &mob, const QcDragonDefinition &dragon, const Context &context);
    void approach(QcCreature &mob, const Context &context);
    void land(QcCreature &mob);
    void scan(QcCreature &mob, const Context &context);
    void roar(QcCreature &mob);
    void breathe(QcCreature &mob, const QcMobDefinition &definition, const Context &context);
    void takeOff(QcCreature &mob, const Context &context);
    void charge(QcCreature &mob);
    // A dying one held at 1 health flies over the exit portal until its death begins.
    void flyToDeath(QcCreature &mob, const QcMobDefinition &definition, const Context &context) const;
    // One tick of the phase, then the flight towards its point.
    void runPhase(QcCreature &mob, const QcMobDefinition &definition, const Context &context);
    // Returns whether its parts that break blocks were in a wall.
    bool fly(QcCreature &mob, const QcMobDefinition &definition, const Context &context) const;
    // The way to the next node of a ring from `feet` and the way round it goes, turning back by
    // the chance 1/8: the outer ring, or the middle one when `toMiddle` (strafing without
    // crystals); without crystals it starts from the nearest node off the outer ring.
    struct Ring
    {
        QList<int> path;
        bool clockwise = true;
    };
    Ring planRing(const QcDragonState &state, const QcVec3 &feet, int crystals, bool toMiddle);
    // The point it flies to over the next node of its way, up to nodeSpread above it; none at
    // the end of its way.
    std::optional<QcVec3> nextNode(const QcDragonState &state);
    // A fireball at `foe` from the head.
    void fireball(const QcCreature &mob, const QcMobDefinition &definition, const Context &context, const QcVec3 &aim) const;
    // The nearest crystal's heal and the bites and buffets of its parts.
    void heal(QcCreature &mob, const QcMobDefinition &definition, const Context &context);
    void touch(const QcCreature &mob, const QcMobDefinition &definition, const Context &context) const;
    // The nearest living player to `point` within `reach` (and `height` up or down; none: any).
    [[nodiscard]] static std::optional<QcMobManager::PlayerView> playerNear(const Context &context, const QcVec3 &point, double reach,
                                                                          std::optional<double> height = std::nullopt);
    [[nodiscard]] static std::optional<QcMobManager::PlayerView> playerById(const Context &context, quint32 id);

    QRandomGenerator &m_random;
};
