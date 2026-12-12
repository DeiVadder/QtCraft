// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/content/items/QcItemDefinition.h"
#include "common/core/QcCreatureKindId.h"
#include "common/gameplay/QcAirSupply.h"
#include "common/gameplay/QcFrost.h"
#include "common/gameplay/QcStatusEffects.h"
#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcVec3.h"
#include "common/physics/QcPose.h"
#include "server/animals/QcBarterState.h"
#include "server/animals/QcRamState.h"
#include "server/bees/QcBeeState.h"
#include "server/bosses/QcDragonState.h"
#include "server/bosses/QcHydraState.h"
#include "server/entities/QcComponent.h"
#include "server/entities/QcEntity.h"
#include "server/entities/QcHurtWindow.h"
#include "server/golems/QcGolemState.h"
#include "server/guardians/QcGuardPost.h"
#include "server/mobbrains/QcArcherState.h"
#include "server/mobbrains/QcDrifterState.h"
#include "server/mobbrains/QcShellState.h"
#include "server/mobbrains/QcTameState.h"
#include "server/pathing/QcMobPath.h"
#include "server/villages/QcVillager.h"

#include <optional>

struct QcMobDefinition;

/*! \brief A creature (decision E-364): a mob of the content's definitions (\c {type} indexes them)
    with its health, behaviour timers and breeding state.

    QcMobManager moves and spawns them. */
struct QcCreature : QcEntity
{
    /*! The kind of every entity of this type (QcEntity::as). */
    static constexpr QcEntityKind entityKind = QcEntityKind::Creature;

    QcCreature()
        : QcEntity(QcEntityKind::Creature)
    {
    }

    /*! Index of its definition among the content's mobs. */
    QcCreatureKindId type;
    /*! Health points left. */
    double health = 0.0;
    /*! Seconds until it may attack again. */
    double attackCooldown = 0.0;
    /*! The short invulnerability after a hurt (game rule mobInvulnerabilityTicks, decision
        E-429). */
    QcHurtWindow hurt;
    /*! Air under water (QcDrowning, decision E-955); not saved, a creature loaded again has a
        full breath. */
    QcAirSupply air;
    /*! Frost in powder snow (QcFreezing, decision E-1505); not saved. */
    QcFrost frost;
    /*! Horns a rammer broke off (QcMobDefinition::ram, decision E-1506: a goat has two); saved
        with it (QcEntityCodec::Component::Horns). */
    quint8 hornsLost = 0;
    /*! The pauses, aim and charge of a rammer (QcMobDefinition::Ai::Rammer, decision E-1506). */
    QcComponent<QcRamState> ram;
    /*! Seconds it goes on with its wandering (walking or standing) before it chooses anew. */
    double wanderTimer = 0.0;
    /*! The direction it wanders or flees in; zero while it stands. */
    QcVec3 wanderDirection;
    /*! Seconds it still flees. */
    double fleeTimer = 0.0;
    /*! Hurt this tick by a fresh hit (QcHurtWindow::Take::Fresh; hurt animation). */
    bool hurtThisTick = false;
    /*! Hurt by a fresh hit the clients were not told of yet (EntityMove::hurt); unlike
        hurtThisTick it lives until the next world sync (decision E-971). */
    bool hurtUnsent = false;
    /*! Struck by a fresh blow (an attack, a projectile, an explosion, not burning or drowning)
        the clients were not told of yet (EntityMove::struck, decision E-974). */
    bool struckUnsent = false;
    /*! Struck at a player this tick (animation). */
    bool attackedThisTick = false;
    /*! A wall stopped its steering in the last tick. */
    bool blockedLastTick = false;
    /*! Spawned on a cave floor: night creatures there stay in daylight. */
    bool underground = false;
    /*! Never despawns and is saved with the world (peaceful animals, named creatures). */
    bool persistent = false;
    /*! The name a name tag gave it (decision E-866); empty for none. */
    QString name;
    /*! The persistent id of a creature that is saved (decision E-420; 0 for the others): unique
        in its world and kept across saving, loading and unloading, unlike the entity id
        (QcEntity::id), which only holds while the world is open. Villages claim beds and
        workstations under it; other saved data refers to a creature by it (QcMobManager::nextUid
        gives them out). */
    quint64 uid = 0;
    /*! Spawned by a rule for the night only: leaves by day like night creatures. */
    bool nightRule = false;
    /*! Ticks since a player was last within QcMobUpkeep::idleDistance or a blow struck it
        (decision E-836); beyond QcMobUpkeep::idleTicks a creature that is not kept may vanish by
        chance. */
    int idleTicks = 0;
    /*! Entity id of the player it chases; 0 for none. It chases a player it sees and keeps
        chasing for \c {targetMemory} seconds after it lost sight of them (decision E-401).
        \qcshared */
    quint32 chasing = 0;
    double targetMemory = 0.0;
    /*! A creature neutral by day (QcMobDefinition::neutralByDay, decision E-451) leaves players
        alone in this tick (set by QcMobBehaviour before it thinks; not while a player it was
        struck by makes it angry, provokedBy and angerTimer). Not saved. */
    bool calm = false;
    /*! The speed it decided on when it last thought: a throttled creature in a crowd coasts
        along its path at it between its thoughts (decisions E-401, E-402). */
    double lastSpeed = 0.0;
    /*! Its goal and the path there (decision E-400); not saved, a loaded creature finds a new
        one. */
    QcMobPath path;
    /*! Breeding (decision E-293): seconds left in love, until it may breed again and until a
        young one grows up (> 0: young). \qcshared */
    double love = 0.0;
    double breedCooldown = 0.0;
    double growUp = 0.0;
    /*! Born from breeding (counted against QcMobBreeding::maxBredPerKind). */
    bool bred = false;
    /*! Seconds until it lays next (QcMobDefinition::laying, decision E-452); below 0 until
        QcMobLaying first chooses a time. Saved with persistent creatures while it runs
        (QcEntityCodec::Component::Laying). */
    double layTimer = -1.0;
    /*! How it holds itself (decision E-423): a villager lies in its bed, where the physics
        leaves it (decision E-411). Its box (QcEntities::boxOf), its eyes and its animation
        follow from it; not saved, a loaded creature stands. */
    QcPose pose = QcPose::Standing;
    /*! Takes no hurt at all: a crystal of a pillar rebuilt by the dragon's revival (decision
        E-1380), set again by the revival every tick; not saved. */
    bool invulnerable = false;
    /*! Where a crystal's beam points (the role model's EndCrystal.setBeamTarget): set by the
        dragon's revival every tick (decision E-1380), sent to the clients with the spawn
        (QcMsg::EntitySpawn::beamTarget); none for no beam; not saved. */
    std::optional<QcBlockPos> beamTarget;
    /*! Came by /summon (counted against QcServerLimits::summonLimit); not saved. */
    bool summoned = false;
    /*! The monster spawner it came from (decision E-520): counted against that spawner's
        \c {maxNearby} and QcServerLimits::spawnerCreatures, not against the natural caps. Not
        saved (spawned creatures are not persistent). */
    std::optional<QcBlockPos> spawner;
    /*! The zone it guards (decision E-594; a sand golem in its temple's cellar): it came there
        by the zone's rule (QcGuardians, decision E-591), counts against the zone's \c {max} and
        QcServerLimits::guardians, not against the natural caps. Not saved (guardians are not
        persistent). */
    std::optional<QcGuardPost> guards;
    /*! Home, work and routine of a villager (QcMobDefinition::villager, decision E-411): a
        component only creatures of a villager kind have (decision E-423). */
    QcComponent<QcVillager> villager;
    /*! The draw and aim of an archer (QcMobDefinition::Ai::Archer, decision E-426): a component
        only creatures with the archer AI have. */
    QcComponent<QcArcherState> archer;
    /*! The block a creature that carries blocks holds (QcMobDefinition::carries, decision
        E-460): its state (qcAirBlockId: none) and the item of the block, shown in its hand.
        Saved with it. \qcshared */
    QcBlockId carried = qcAirBlockId;
    QcItemId carriedItem = qcNoItem;
    /*! Kept with the world only for the block it carries (QcCreatureTraits made it persistent
        when it took the block): it is let go again when it puts the block down. A creature that
        was kept before keeps that. Saved with it. */
    bool keptForBlock = false;
    /*! Stays where a structure put it (QcStructureDefinition::Mob::confined, decision E-460): it
        neither teleports nor changes the world (mayGrief, decision E-510). Saved with it. */
    bool confined = false;
    /*! Without a mind, like the reference game's NoAI (decision E-510): it neither thinks nor
        steers, walks, jumps, swims, attacks, teleports nor changes the world, but it still
        falls, is pushed and knocked back and takes damage. Set by structure data
        (\c {"noAi": true}), /summon … noai and /mob … noai; saved with it
        (QcEntityCodec::Component::NoAi). */
    bool noAi = false;
    /*! The boat it sits in (decision E-920; entity id, 0 for none): it neither thinks nor moves,
        the boat puts it on its seat every tick. Not saved: a creature saved on its seat gets in
        again. */
    quint32 vehicle = 0;
    /*! The heading and charge of a drifter (QcMobDefinition::Ai::Drifter, decision E-1053). */
    QcComponent<QcDrifterState> drifter;
    /*! The lid, peeks and shots of a creature in a shell (QcMobDefinition::Ai::Shell, decision
        E-1210). */
    QcComponent<QcShellState> shell;
    /*! The creature it hunts (QcMobDefinition::hunts, a shadewalker's mite, decision E-1213);
        0 for none. Not saved. */
    quint32 prey = 0;
    /*! Seconds it has lived since it came (QcMobDefinition::lifeSeconds, decision E-1213). Not
        saved: only kept creatures (persistent or named) are saved, and those never reach their
        end, as the role model's endermite ages only while it is not kept. */
    double lived = 0.0;
    /*! The charge, heads and targets of a charred hydra (QcMobDefinition::Ai::Hydra, decision
        E-1126). */
    QcComponent<QcHydraState> hydra;
    /*! The phase and flight of a shade dragon (QcMobDefinition::Ai::Dragon, decision E-1231). */
    QcComponent<QcDragonState> dragon;
    /*! What a creature that barters holds and looks at (QcMobDefinition::barter, decision
        E-1081): a component only creatures of such a kind have. */
    QcComponent<QcBarterState> barter;
    /*! The player (entity id) riding it, 0 for none (decision E-1054); not saved. */
    quint32 rider = 0;
    /*! Wears a saddle (decision E-1054), saved with it. */
    bool saddled = false;
    /*! Game ticks until it may teleport again (QcTeleportDefinition::cooldownSeconds); not
        saved. */
    int teleportCooldown = 0;
    /*! Where it teleported from since the creatures' last tick: QcCreatureTraits plays the
        sounds and shows the clients the new place at once (not slid there); not saved. */
    std::optional<QcVec3> teleportedFrom;
    /*! A neutral creature (QcMobDefinition::Ai::Neutral) chases the player that provoked it for
        \c {angerTimer} seconds more (renewed while it sees them); 0 for none. A creature neutral
        by day (a spider) hunts the player whose blow or shot hurt it for
        QcMobSteering::provokedSeconds, only that one (decision E-451). Not saved. \qcshared */
    quint32 provokedBy = 0;
    double angerTimer = 0.0;
    /*! The player whose blow or shot hurt it last (QcMobManager::damage; 0: none, or damage
        without a player such as lightning, fire or water): a neutral creature turns on that
        player when it next thinks, a creature neutral by day before it thinks
        (QcMobSteering::provoke); both clear it (other brains leave it). Not saved. */
    quint32 struckBy = 0;
    /*! Owner, sitting and collar of a creature of a tameable kind (QcMobDefinition::tameable,
        decision E-480): a component only tamed creatures have. Saved with it. */
    QcComponent<QcTameState> tame;
    /*! Whether a player built it and its anger (QcMobDefinition::Ai::Golem, decision
        E-471): a component only creatures with the golem AI have. */
    QcComponent<QcGolemState> golem;
    /*! Status effects (decision E-450): a component only creatures that have any carry
        (QcServerEffects gives and drops it); saved with persistent creatures. */
    QcComponent<QcStatusEffects> effects;
    /*! Ticks a water creature (QcMobDefinition::aquatic, decision E-502) has been out of water;
        it suffocates after QcAquaticDefinition::airSeconds (QcBodyBurning). Not saved: a loaded
        fish on land has its full air again. */
    int dryTicks = 0;
    /*! A creature that swims in pulses (QcMobDefinition::pulse, decision E-974): seconds into
        its pulse, and the tilt of its body in degrees (0 upright, 90 lying along its yaw, 180
        upside down) that the clients get as its pitch. Not saved. \qcshared */
    double pulseClock = 0.0;
    float tilt = 0.0f;
    /*! The parent of a child of a family (QcMobDefinition::family, decision E-839): its entity
        id while both are in the world (0: none, or a kept parent whose chunk is not loaded), and
        its persistent id when the family is kept with the world (QcCreature::uid; 0 otherwise),
        saved with the child (QcEntityCodec::Component::Family). QcMobFamilies keeps the two in
        step. \qcshared */
    quint32 parent = 0;
    quint64 parentUid = 0;
    /*! The chunk the parent of a kept family was in when the child last saw it (QcMobFamilies
        keeps it in step; saved with the child): a child waiting for its parent is released once
        that chunk is loaded without the parent (it died while the child was unloaded). Unset
        when unknown. */
    std::optional<QcChunkPos> parentChunk;
    /*! Children a parent of a family split off in its life (QcFamilyDefinition::maxSplits); not
        saved. */
    int splits = 0;
    /*! Hurt this tick by a fresh hit that took health (a fresh hit without damage only sets
        hurtThisTick, a stronger hit during the invulnerability neither); families split on it
        (decision E-839). */
    bool woundedThisTick = false;
    /*! Game ticks a hovering creature (QcMobDefinition::hover) still rises after a wall stopped
        it (QcMobHover); not saved. */
    int climbTicks = 0;
    /*! The hive, pollen, flower and sting of a bee (QcMobDefinition::Ai::Bee, decision E-1280): a
        component only bees have; its QcBeeRecord is saved with it. */
    QcComponent<QcBeeState> bee;

    /*! Returns whether it is young (still growing up). */
    bool isYoung() const { return growUp > 0.0; }
    /*! Returns whether it is a villager: it has the villager component (QcMobManager::spawn and
        restore give it to every creature of a villager kind). */
    bool isVillager() const { return villager.has(); }
    /*! Returns whether a player tamed it (it has an owner). */
    bool isTame() const { return tame.has() && !tame->owner.isEmpty(); }
    /*! Returns whether it sits for its owner. */
    bool sits() const { return isTame() && tame->sitting; }
    /*! Returns whether it may change the world under the game rule mobGriefing \a rule (decision
        E-510): the one check of every griefing path (a shadewalker taking and placing blocks, a
        silverfish hiding in a block and breaking blocks when it wakes its kind, a farmer
        harvesting, a villager picking up food). A confined creature and one without a mind
        change nothing. */
    bool mayGrief(bool rule) const { return rule && !confined && !noAi; }
    /*! Returns how a hit of \a amount would take now (QcHurtWindow::wouldTake); a charging hydra
        takes none (decision E-1126), nor does a dragon a hit that deals nothing (decision
        E-1234: an arrow on a perched one, a blow of a creature) or any hit while it dies
        (decision E-1262), nor an invulnerable creature. */
    [[nodiscard]] QcHurtWindow::Take wouldTake(double amount) const
    {
        const bool shielded = invulnerable || (hydra && hydra->charging()) || (dragon && (amount <= 0.0 || dragon->dying()));
        return shielded ? QcHurtWindow::Take::Ignored : hurt.wouldTake(amount);
    }
    /*! Returns whether it stays in the world at no health to die slowly: a shade dragon begins
        its death (QcDragonPhase::Dying, decision E-1262). Like the role model's it first flies
        over the exit portal held at 1 health (QcDragonBrain), unless it is perched, confined or
        without a mind: then its death runs at once where it is (deathRuns(); QcServerDragonFight
        ends it). */
    [[nodiscard]] bool beginDeath()
    {
        if (!dragon) {
            return false;
        }
        if (!dragon->dying()) {
            const bool inPlace = dragon->perched() || confined || noAi;
            dragon->enter(QcDragonPhase::Dying);
            health = inPlace ? 0.0 : 1.0;
        }
        return true;
    }
    /*! Returns whether the death of a shade dragon runs: dying at no health it rises and dies,
        breaks nothing and touches nobody (decision E-1262). */
    [[nodiscard]] bool deathRuns() const { return dragon && dragon->dying() && health <= 0.0; }
    /*! A shade dragon saved while it died dies on: its death had run for \a ticks (decision
        E-1262). */
    void resumeDeath(qint32 ticks)
    {
        if (dragon) {
            dragon->enter(QcDragonPhase::Dying);
            dragon->phaseTicks = std::max(0, ticks);
        }
    }
    /*! Takes \a amount from its health; a creature in a shell counts the hurt
        (QcShellState::hurts, decision E-1210), a perched dragon the damage towards its takeoff
        (QcDragonState::perchedDamage, decision E-1231). */
    void loseHealth(double amount)
    {
        health -= amount;
        if (shell && amount > 0.0) {
            ++shell->hurts;
        }
        if (dragon && dragon->perched()) {
            dragon->perchedDamage += std::max(0.0, amount);
        }
    }
    /*! A fresh hurt took: it shows (hurtThisTick, hurtUnsent), and a hydra notes it
        (QcHydraState::noteHurt). */
    void noteFreshHurt()
    {
        hurtThisTick = true;
        hurtUnsent = true;
        if (hydra) {
            hydra->noteHurt();
        }
    }
    /*! Gives it the state the brain of the kind \a definition keeps (archers, drifters, hydras,
        dragons, golems, shells, bees, rammers); a shade dragon, its crystals and bees become
        persistent. */
    void addBrainState(const QcMobDefinition &definition);
    /*! Gives it the state of the brain of its kind \a definition (addBrainState) with what a save
        kept of it: whether a player built a golem (\a playerBuilt), the ticks a summoned hydra
        still charges (\a hydraCharge) and a bee's \a record; its other state starts afresh. */
    void restoreBrainState(const QcMobDefinition &definition, bool playerBuilt, qint32 hydraCharge, const std::optional<QcBeeRecord> &record);
};
