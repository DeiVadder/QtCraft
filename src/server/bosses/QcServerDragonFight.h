// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcCreatureKindId.h"
#include "common/geometry/QcChunkPos.h"
#include "worldgen/generators/QcBossArena.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QtGlobal>

#include <optional>

class QcServerBlocks;
class QcServerSounds;
class QcServerState;
struct QcCreature;
struct QcDragonDefinition;
struct QcMobDefinition;

/*! \brief The fight with the shade dragon in the server tick (decisions E-1260 to E-1263; the
    role model's dragon fight), part of QcServerDragons, in the current dimension.

    \list
    \li Arena: while players are in such a dimension its chunks round the origin stay loaded
        (arenaChunks(), QcChunkLoading); start and search wait until they all are, the saved
        creatures in them included (the role model's isArenaLoaded).
    \li Start: when the first player is in a dimension whose definition names a \c {boss} and
        whose fight has not begun (QcDragonFight), the crystals of the boss come onto the
        pillars the generator names (QcWorldGenerator::bossArena), unless crystals are there
        already, and the dragon spawnHeight over the origin, unless one of its kind is there
        already; that one is the fight's dragon (QcDragonFight::State::dragon).
    \li Its dragon: while players are there and it is not beaten, a fight whose dragon went
        unseen among the loaded creatures for QcDragonFight::unseenTicks (or that knows none)
        adopts one of its kind, else brings a new one (the role model's findOrCreateDragon).
        Only its own dragon gives the first victory's experience; others give
        \c {laterExperience}.
    \li Death: a dragon whose death runs (QcCreature::deathRuns) rises; its death sounds for
        every player in every dimension, it flashes every flashTicks and bursts from blastsFrom
        of its death on. From experienceFrom on it drops experienceShare of its experience every
        experienceEvery ticks and lastShare at the end: \c {experience} for the first victory of
        the fight, \c {laterExperience} after it and where no fight is. Then it is gone; only the
        fight's own dragon wins it: the exit portal opens and the first victory leaves the egg
        on top of the portal's column; each victory opens the next of the arena's end gateways
        (decision E-1381), at most QcEndGateways::count.
    \li Griefing (breakWalls(), before the creatures move): under the game rule mobGriefing a
        dragon's parts that break blocks (QcMobHitbox::breaks: head, neck, body) remove the
        blocks they reach without drops, except those in \c {spares}, with a burst shown where
        they broke; confined, without a mind or once its death runs it breaks none.
    \endlist */
class QcServerDragonFight
{
public:
    /*! Height over the origin where the dragon comes (the role model's 128). */
    static constexpr double spawnHeight = 128.0;
    /*! Shares of its death: experience from experienceFrom on, bursts from blastsFrom on (the
        role model's ticks 150 and 180 of 200). \qcshared */
    static constexpr double experienceFrom = 0.75;
    static constexpr double blastsFrom = 0.9;
    /*! Ticks between two drops of experience, the share of each and the share at the end (the
        role model's 5, 0.08 and 0.2: all of it). \qcshared */
    static constexpr int experienceEvery = 5;
    static constexpr double experienceShare = 0.08;
    static constexpr double lastShare = 0.2;
    /*! Ticks between two flashes of a dying dragon. */
    static constexpr int flashTicks = 10;
    /*! Power of the bursts shown around a dying dragon (shown only), and how far around it they
        come. \qcshared */
    static constexpr float blastPower = 2.0f;
    static constexpr double blastSpread = 4.0;
    /*! Power of the burst shown where a dragon broke blocks (the role model's level event 2008). */
    static constexpr float wallBurstPower = 1.0f;

    QcServerDragonFight(QcServerState &state, QcServerSounds &sounds, QcServerBlocks &blocks);

    /*! Begins the fight when due, keeps track of its dragon and lets the dragons whose death runs
        die. */
    void tick();
    /*! Lets the dragons of the current dimension break what their bodies reach. */
    void breakWalls();
    /*! Returns the ticks a dragon of \a definition takes to die. */
    [[nodiscard]] static int deathTicks(const QcMobDefinition &definition);
    /*! Returns whether the exit portal of the current dimension of \a state stands open: every
        block of its arena's open portal (QcBossArena::openPortal) is there, their chunks loaded
        for it (a damaged fight.json, decision E-1261: the role model's state scanning). False
        without a boss or an arena. */
    [[nodiscard]] static bool portalOpen(QcServerState &state);
    /*! Chunks round the origin the fight keeps loaded, its creatures with them (the role model's
        arena of 17 by 17 chunks: the pillars, the dragon's circles of radius 60 and its sight
        of 64). */
    static constexpr int arenaChunkRadius = 8;
    /*! Returns the chunks of the arena the current dimension of \a state keeps loaded while
        players are there: the square of arenaChunkRadius round the origin chunk. None without a
        player, a boss or an arena. */
    [[nodiscard]] static QList<QcChunkPos> arenaChunks(const QcServerState &state);
    /*! Returns the arena of the current dimension, worked out once per dimension; none without
        one. */
    const std::optional<QcBossArena> &arena();
    /*! Returns whether players are there and every chunk of the arena is loaded, its creatures
        with it. */
    [[nodiscard]] bool arenaLoaded();
    /*! Brings a new dragon of \a kind over the origin; returns its persistent id. */
    quint64 bringDragon(QcCreatureKindId kind);

private:
    // The square of arenaChunkRadius round the origin chunk.
    [[nodiscard]] static QList<QcChunkPos> squareOfArena();
    // Whether `chunk` lies in that square.
    [[nodiscard]] static bool inArena(QcChunkPos chunk);
    // The crystals and the dragon of the current dimension's boss, once.
    void beginIfDue();
    // Looks for the fight's dragon; adopts another or brings a new one when it went unseen.
    void track();
    // One tick of the death of the dragon `id`; at its end the victory.
    void die(quint32 id);
    // The experience the dragon of `definition` gives here; the first victory's only for the
    // fight's `own` dragon (the role model's dragon without a fight gives 500).
    [[nodiscard]] int experienceOf(const QcMobDefinition &definition, bool own) const;
    // Whether the current dimension's fight is that of `definition`.
    [[nodiscard]] bool fightsHere(const QcMobDefinition &definition) const;
    // The open exit portal, the next end gateway and, the first time, the egg.
    void win(const QcMobDefinition &definition);
    // Opens the next of the arena's end gateways with the block of `dragon`, if one is left.
    void openGateway(const QcBossArena &arena, const QcDragonDefinition &dragon);
    // The blocks the body of `mob` breaks this tick.
    void grief(const QcCreature &mob, const QcMobDefinition &definition);
    // A burst shown (not set off) near `mob` for the players who see it.
    void showBurst(const QcCreature &mob);
    // Whether a dragon of `definition` spares each block state, by id, worked out once.
    const QList<bool> &sparedBy(const QcMobDefinition &definition);
    // The arenas worked out so far, by dimension name.
    const QHash<QString, std::optional<QcBossArena>> &arenas() const { return m_arenas; }
    // Keeps `arena` as that of the dimension `name`; returns it as kept.
    const std::optional<QcBossArena> &keepArena(const QString &name, const std::optional<QcBossArena> &arena)
    {
        return *m_arenas.insert(name, arena);
    }
    // The spared block states worked out so far, by dragon name.
    const QHash<QString, QList<bool>> &spared() const { return m_spared; }
    // Keeps `states` as the spared block states of the dragon `name`; returns them as kept.
    const QList<bool> &keepSpared(const QString &name, const QList<bool> &states) { return *m_spared.insert(name, states); }

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerBlocks &m_blocks;
    QHash<QString, QList<bool>> m_spared;
    QHash<QString, std::optional<QcBossArena>> m_arenas;
};
