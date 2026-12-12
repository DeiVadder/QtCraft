// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcCreatureKindId.h"
#include "common/gameplay/QcHiveBees.h"
#include "server/bees/QcHiveHarvest.h"

#include <optional>

class QcServerBlocks;
class QcServerSounds;
class QcServerState;
class QRandomGenerator;
struct QcCreature;

/*! \brief The bees of the world between their brain (QcBeeBrain) and their nests and hives
    (QcBeehives, decision E-1283), one step each simulated tick.

    A bee that reached its hive goes in when there is room (else it stays out for a while); the
    bees inside count their ticks and come out by day without rain once they stayed long enough,
    out of the hive's front (with the front blocked they stay in): those with pollen raise its
    honey level by one (by two with a small chance). In an emergency (the hive broken, harvested
    without smoke, burnt or blown up) every bee comes out at once, keeps its pollen and brings no
    honey; out of the front, else out of the hive's own cell. A bee whose brain makes a crop grow
    advances it by one stage; one that stung and dies is killed. The players' uses of hives are
    harvest(). */
class QcServerBees
{
public:
    QcServerBees(QcServerState &state, QcServerSounds &sounds, QcServerBlocks &blocks, QcServerInventory &inventory);

    /*! One simulated tick of bees and hives. */
    void tick();
    /*! Returns shears and bottles at hives (QcHiveHarvest). */
    QcHiveHarvest &harvest() { return m_harvest; }
    /*! Lets every bee out of the hive at \a pos at once (an emergency, decision E-1283). Those
        within QcBeeRules::releaseAngerReach of the player \a player (an entity id; 0 for none)
        turn on him, or stay out of hives for QcBeeRules::stayOutTicks when \a calm (smoke below
        the hive). */
    void releaseAll(QcBlockPos pos, quint32 player, bool calm);
    /*! Lets the bees of the hive at \a pos out calm, as after a dispenser's harvest (the role
        model's \c {BEE_RELEASED}): they keep their pollen and bring no honey, and a blocked front
        keeps them in. */
    void releaseCalm(QcBlockPos pos);
    /*! Angers the bees in the swarm box around \a pos (QcBeeRules::swarmReach) at the player
        \a player (an entity id). */
    void angerSwarm(QcBlockPos pos, quint32 player);
    /*! The player \a player (an entity id) breaks the block at \a pos with \a tool: a nest or
        hive he does not take whole with silk touch lets its bees out at him (releaseAll(), calm
        over smoke) and angers the swarm around it, smoke or not (the role model's
        \c {playerDestroy}). Called before the block goes. */
    void brokenBy(QcBlockPos pos, quint32 player, const QcItemStack &tool);
    /*! Returns the bees of a nest the world generator grows (QcBeeRules::wildBeesMin to
        wildBeesMax, each with a random part of its stay done), drawn from \a random. */
    static QList<QcHiveBee> wildBees(QRandomGenerator &random);

private:
    // How a bee leaves its hive: after its stay (its pollen becomes honey), let out calm (it keeps
    // its pollen), both only through a free front; or in an emergency (it keeps its pollen; out of
    // the hive's own cell when the front is blocked or the hive is gone).
    enum class Exit : quint8 { Delivered, Released, Emergency };

    // The bees outside: crops they grow, deaths, bees going in.
    void tickCreatures();
    // Takes the bee `mob` into its hive when there is room; returns whether it went in.
    bool admit(QcCreature &mob);
    // The bees inside: their stay, and those that come out.
    void tickHives();
    // The bees inside the hive at `pos`: their stay, and those that come out.
    void tickHive(QcBlockPos pos);
    // Whether the bees of the hive at `pos` may come out now: by day, without rain.
    bool mayLeave(QcBlockPos pos) const;
    // Lets `bee` out of the hive at `pos` by `exit`; returns its entity id, 0 when it stays in.
    quint32 letOut(QcBlockPos pos, const QcHiveBee &bee, Exit exit);
    // The cell bees come out of the hive at `pos` into by `exit`, none when they stay in.
    std::optional<QcBlockPos> exitOf(QcBlockPos pos, Exit exit) const;
    // Raises the honey level of the hive at `pos` for a bee with pollen.
    void addHoney(QcBlockPos pos);
    // Advances the crop at `pos` by one stage.
    void growCrop(QcBlockPos pos);

    QcServerState &m_state;
    QcServerBlocks &m_blocks;
    // The kind that lives in hives: the first with QcMobDefinition::Ai::Bee.
    std::optional<QcCreatureKindId> m_kind;
    QcHiveHarvest m_harvest;
};
