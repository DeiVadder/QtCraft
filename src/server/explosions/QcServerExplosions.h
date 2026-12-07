// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcCreatureKindId.h"
#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcVec3.h"
#include "server/explosions/QcBlastBlocks.h"
#include "server/explosions/QcBlastBodies.h"
#include "server/explosions/QcBlastTable.h"

#include <optional>

class QcPlayerHealth;
class QcServerBlocks;
class QcServerFire;
class QcServerSounds;
class QcServerState;

/*! \brief Explosives and explosions in the server tick (decisions E-600 to E-604).

    \list
    \li An explosive block (QcBlastDefinition) is lit by flint and steel, a dispenser with it, fire
        burning it, signal power (QcSignalKind::Igniter) or another explosion: it leaves its cell
        and becomes a lit explosive (QcPrimedExplosive) that falls and counts its fuse down. Beyond
        the limit \c {primedExplosives} nothing is lit and the block stays.
    \li When the fuse runs out it explodes: at most \c {explosionsPerTick} per tick, the others wait
        with their fuse at 0 in the order of the table. A blast hurts and pushes the players and
        creatures that see it (QcBlastBodies) and, while the game rule explosionBlockDamage holds,
        breaks the cells its rays reach (QcExplosionRays, at most \c {explosionBlocks} of them, the
        nearest first), which QcBlastBlocks works through at most \c {explosionBlocksPerTick} per
        tick. Explosives among them are lit with a short fuse of their own (chainFuseMin to
        chainFuseMax ticks, by dice), so a chain of any size spreads over many ticks and no tick
        does more than its budgets allow.
    \li Every explosion is sent to the clients near it (QcMsg::Explosion: flash and smoke) with its
        sound.
    \endlist */
class QcServerExplosions
{
public:
    /*! \brief Counts since the server started (tests, measurements). */
    struct Numbers
    {
        /*! Explosives lit. */
        quint64 lit = 0;
        /*! Explosives that were to be lit but the table was full. */
        quint64 refused = 0;
        /*! Explosions set off. */
        quint64 explosions = 0;
        /*! Explosions that had to wait a tick for a place among the explosions of a tick. */
        quint64 waited = 0;
        /*! Explosives a blast lit. */
        quint64 chained = 0;
        /*! Players and creatures a blast hurt. \qcshared */
        quint64 playersHit = 0;
        quint64 creaturesHit = 0;
    };

    /*! \brief An explosion of \c {power} at \c {centre}; with \c {breaksBlocks} (the game rule,
        and for a creature also mobGriefing) it breaks blocks, with \c {fire} it lights fires
        among them. A breakable block soaks up at most \c {resistanceLimit} of it (below 0: no
        limit; a charged skull, decision E-1128), and creatures of the kind \c {spares} take
        nothing (a hydra's own skulls and blast, decision E-1126). \qcfields */
    struct Blast
    {
        QcVec3 centre;
        double power = 4.0;
        bool breaksBlocks = true;
        bool fire = false;
        double resistanceLimit = -1.0;
        std::optional<QcCreatureKindId> spares{}; // NOLINT(readability-redundant-member-init): callers with designated initialisers leave it out
    };

    /*! Clients hear and see an explosion this far away. */
    static constexpr double viewDistance = 96.0;

    QcServerExplosions(QcServerState &state, QcServerBlocks &blocks, QcServerSounds &sounds, QcServerFire &fire, QcPlayerHealth &health);

    /*! Lights the explosive block at \a pos with its own fuse (or \a fuse ticks). Returns
        \c false when the cell holds no explosive, its chunk is not loaded or the table of lit
        explosives is full. */
    bool light(QcBlockPos pos, std::optional<int> fuse = std::nullopt);
    /*! Shows the flash and smoke of an explosion of \a power at \a centre to the playing clients
        of the current dimension of \a state within viewDistance, without sound or effect (also
        the shade dragon's bursts and broken walls, decisions E-1262, E-1263). */
    static void show(const QcServerState &state, const QcVec3 &centre, float power);
    /*! Sets off \a blast now (tests, commands and later creatures; lit explosives go through
        tick()). */
    void explode(const Blast &blast);
    /*! Counts the fuses down, sets off the due explosives and works through the waiting cells. */
    void tick();

    /*! Returns whether explosions break blocks now: the game rule explosionBlockDamage. */
    bool breaksBlocks() const;
    /*! Returns whether \a block is an explosive. */
    bool isExplosive(QcBlockId block) const { return m_table.of(block).explosive; }
    /*! Returns the blast traits of the block states. */
    const QcBlastTable &table() const { return m_table; }
    /*! Returns the counts since the server started. */
    const Numbers &numbers() const { return m_numbers; }
    /*! Returns the blocks blasts broke since the server started. */
    quint64 blocksBroken() const { return m_blocks.broken(); }
    /*! Returns the cells waiting to be broken. */
    qsizetype waitingCells() const { return m_blocks.waiting(); }

private:
    // Lights `block` that stood at `pos` (already checked) with `fuse` ticks.
    bool lightBlock(QcBlockPos pos, QcBlockId block, int fuse);
    int chainFuse(QcBlockPos pos, QcBlockId block) const;
    void announce(const Blast &blast);

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcBlastTable m_table;
    QcBlastBlocks m_blocks;
    QcBlastBodies m_bodies;
    Numbers m_numbers;
};
