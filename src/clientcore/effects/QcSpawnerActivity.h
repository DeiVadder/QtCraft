// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcVec3.h"
#include "common/protocol/QcWorldMessages.h"
#include "common/world/QcAtmosphere.h"

#include <QHash>
#include <QList>
#include <QRandomGenerator>

#include <optional>

/*! \brief The monster spawners of the loaded chunks as the client shows them (decisions E-520,
    E-1451 to E-1453): the creature kind in each cage and whether the spawner works.

    A spawner works while the local player is within its range of the block's centre, as the role
    model's client decides by itself. Each client tick a working spawner counts the delay the
    server sent down, turns its creature by spinStep() (the faster the nearer its next cycle is)
    and gives off one smoke and one flame at a random point inside its block; an idle one keeps
    its creature still and gives off nothing. A cycle that brought creatures forth puffs
    puffParticles smoke and flames per creature around the block. GUI-free: the renderer draws
    yawAt() and moves emissions() into its particles. */
class QcSpawnerActivity
{
public:
    /*! \brief One spawner as the client shows it: the kind's index, the ticks until its next
        cycle, its range, the turn of its creature in spin units after the last tick and before
        it (drawn times drawnTurn degrees) and whether it worked in the last tick. \qcfields */
    struct Spawner
    {
        qint32 mob = -1;
        quint32 delay = 0;
        double range = 16.0;
        double spin = 0.0;
        double previousSpin = 0.0;
        bool active = false;
    };

    /*! \brief A particle to spawn: its number in the order given off, the tick of the activity
        it was given off at, its kind and its place. \qcfields */
    struct Emission
    {
        quint64 serial = 0;
        quint64 tick = 0;
        QcParticleKind kind = QcParticleKind::Smoke;
        QcVec3 position;
    };

    /*! The role model's spin per tick is spinDividend / (delay + spinDelayOffset) spin units;
        the creature is drawn turned drawnTurn degrees per spin unit. \qcshared */
    static constexpr double spinDividend = 1000.0;
    static constexpr double spinDelayOffset = 200.0;
    static constexpr double drawnTurn = 10.0;
    /*! Smoke and flames each per creature a cycle brought forth (the role model's level event
        2004), spread up to puffReach blocks from the block's centre on each axis. \qcshared */
    static constexpr int puffParticles = 20;
    static constexpr double puffReach = 1.0;
    /*! Ticks an emission stays in emissions(), for a renderer slower than the ticks. */
    static constexpr quint64 keptTicks = 4;

    /*! An empty list, its random points drawn from \a seed. */
    explicit QcSpawnerActivity(quint32 seed = 20261114u);

    /*! Returns whether a spawner at \a pos with \a range works for a player at \a player. */
    [[nodiscard]] static bool isActive(QcBlockPos pos, double range, const QcVec3 &player);
    /*! Returns the spin units a working spawner turns in a tick \a delay ticks before its next
        cycle. */
    [[nodiscard]] static double spinStep(quint32 delay);
    /*! Returns the turn in degrees of the creature of \a spawner \a alpha (0..1) of the way to
        the next tick. */
    [[nodiscard]] static double yawAt(const Spawner &spawner, double alpha);

    /*! Takes the \a display of a spawner: shows its kind and delay (no kind: forgets it) and
        puffs for the creatures its cycle brought forth. */
    void show(const QcMsg::SpawnerDisplay &display);
    /*! One client tick with the local player at \a player; none while it is a spectator or dead
        (it wakes no spawner, as on the server). */
    void tick(const std::optional<QcVec3> &player);
    /*! Forgets the spawners of the chunk at \a pos. */
    void removeChunk(QcChunkPos pos);

    /*! Returns the spawners shown. */
    const QHash<QcBlockPos, Spawner> &spawners() const { return m_spawners; }
    /*! Returns the particles given off in the last keptTicks ticks, oldest first. */
    const QList<Emission> &emissions() const { return m_emissions; }
    /*! Returns the emissions after the one numbered \a serial; all of them when none is that far
        (the list started anew, e.g. in another dimension). */
    [[nodiscard]] QList<Emission> since(quint64 serial) const;

private:
    void emitAt(QcParticleKind kind, const QcVec3 &position);
    void emitInside(QcBlockPos pos);
    void puff(QcBlockPos pos, int creatures);
    [[nodiscard]] double unit() { return m_random.generateDouble(); }
    quint64 tickCount() const { return m_tick; }
    void setTickCount(quint64 tick) { m_tick = tick; }

    QHash<QcBlockPos, Spawner> m_spawners; // NOLINT(qc-member-access): changed in place by show, tick and removeChunk only
    QList<Emission> m_emissions; // NOLINT(qc-member-access): appended and pruned in place by tick and the emitters only
    quint64 m_tick = 0;
    quint64 m_serial = 0;
    QRandomGenerator m_random;
};
