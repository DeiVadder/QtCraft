// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/animals/QcMobFamilies.h"
#include "server/bosses/QcServerDragons.h"
#include "server/bosses/QcServerHydras.h"
#include "server/guardians/QcCrumbling.h"
#include "server/guardians/QcGuardians.h"
#include "server/mobs/QcCreatureTraits.h"
#include "server/mobs/QcInfestation.h"
#include "server/mobs/QcMobDrinking.h"
#include "server/mobs/QcMobManager.h"
#include "server/spawners/QcSpawnerRules.h"
#include "server/villages/QcServerVillagers.h"

class QcPlayerHealth;
class QcServerExplosions;
class QcServerSounds;
struct QcServerClient;
class QcServerState;

/*! \brief The creatures in the server tick (decision E-367): their behaviour and spawning
    (QcMobManager) with what they need to know about the players, the blows they deal to players,
    their ambient sounds and the damage of crammed cells (game rule maxEntityCramming, decision
    E-401), what villagers do to the world (QcServerVillagers, decision E-411), what creatures
    with traits do (QcCreatureTraits, decision E-460: blocks taken and placed, teleports),
    creatures hiding in blocks (QcInfestation, decision E-453), monster spawners (QcSpawnerRules,
    decision E-520), the guardians of structure zones (QcGuardians, decision E-591), creatures
    that crumble at water (QcCrumbling, decision E-593), creatures that drink to heal
    (QcMobDrinking, decision E-623), families of parents and children (QcMobFamilies, decision
    E-839) and the bosses (QcServerHydras, QcServerDragons). */
class QcServerCreatures
{
public:
    /*! A creature with an ambient sound makes it on average this often (seconds). */
    static constexpr double ambientSeconds = 10.0;
    /*! Hurt and death sounds of cramming per tick at most (a farm crams hundreds at once). */
    static constexpr int crammingSoundsPerTick = 8;
    /*! How long what a player fought counts for the player's pets (QcServerClient::Foes), in
        ticks. */
    static constexpr quint64 foeTicks = 100;

    QcServerCreatures(QcServerState &state, QcServerSounds &sounds, QcPlayerHealth &health, QcServerBlocks &blocks, QcServerExplosions &explosions);

    /*! Runs the creatures' tick: their minds, then what they did to the world and the players. */
    void tick();
    /*! Shows the clients the creatures that teleported since the creatures' tick (projectiles
        and burning make them teleport too) at their new place in this tick (QcCreatureTraits). */
    void announceTeleports();
    /*! Returns the guardians of structure zones (decision E-591). */
    const QcGuardians &guardians() const { return m_guardians; }
    /*! Returns the creatures that crumble at water. */
    const QcCrumbling &crumbling() const { return m_crumbling; }
    /*! Returns the creatures that drink to heal. */
    const QcMobDrinking &drinking() const { return m_drinking; }
    /*! Returns the families of parents and children. */
    const QcMobFamilies &families() const { return m_families; }

private:
    // What the creatures know about the players this tick.
    QList<QcMobManager::PlayerView> playerViews() const;
    // The damage of a blow of `damage` by `creature` with its strength or weakness (decision E-992).
    double blowOf(quint32 creature, double damage) const;
    // A creature's blow at a player, with the effects of its kind's blows.
    void strike(QcServerClient &client, const QcMobManager::PlayerHit &hit);
    void playAmbientSounds(double dt);
    // The cries of drifters that began to charge a shot this tick (QcArcherDefinition::warnSound).
    void playWarnings();
    // The lid of a creature in a shell began to open or shut (decision E-1393): its sound.
    void playLid(QcCreature &mob);
    // Plays the sounds of what a goat did in its last thought and drops a horn that broke off
    // (QcRamState::events, decision E-1506).
    void playRam(QcCreature &mob);
    // The blows creatures dealt each other (a golem's, decision E-471; a pet's, decision E-480), with
    // the attacker's sound; those that die leave their loot (no experience).
    void applyCreatureHits();
    // The blows creatures dealt players, a golem's throwing them upwards, with the striker as the
    // player's foe (pets defend, decision E-480).
    void applyPlayerHits(const QList<QcMobManager::PlayerHit> &hits);
    // Crammed creatures get hurt (QcMobCramming) with their sounds; those that die leave their loot
    // (no experience: no player killed them).
    void applyCramming();

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcPlayerHealth &m_health;
    QcServerVillagers m_villagers;
    QcCreatureTraits m_traits;
    QcInfestation m_infestation;
    QcSpawnerRules m_spawners;
    // After m_spawners: it asks them whether a cell fits a body.
    QcGuardians m_guardians;
    QcCrumbling m_crumbling;
    QcMobDrinking m_drinking;
    QcMobFamilies m_families;
    QcServerHydras m_hydras;
    QcServerDragons m_dragons;
};
