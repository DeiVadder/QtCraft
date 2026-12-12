// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/geometry/QcBlockPos.h"
#include "server/machines/QcInventoryAccess.h"

#include <QHash>
#include <QList>
#include <QSet>

#include <vector>

class QcSignalTable;
class QcServerState;

/*! \brief The Signal Hoppers of the server (decision E-344), run at the end of the signal phase.

    Only awake hoppers whose cooldown has ended and that no power locks act, in two simultaneous
    steps on the world as it is: first every hopper pushes one item from its first slot that fits
    into the container it faces, then every hopper pulls one item from the container above it or,
    when there is none and the block above does not fill its cell with collision, one item entity
    (as much of its stack as fits) lying in its bowl or the space above. A hopper that moved
    something rests for the cooldown; one that found nothing sleeps until a block next to it
    changes, a container next to it changes its contents or an item moves into its pickup area. */
class QcServerHoppers
{
public:
    /*! The pickup area starts at the bottom of the bowl (in the hopper's cell) and covers the
        cell above. */
    static constexpr double bowlHeight = 10.0 / 16.0;
    /*! A hopper next to an unloaded chunk looks again after this many ticks. */
    static constexpr int unloadedRetryTicks = 20;

    /*! \brief What the hoppers did in the latest tick. */
    struct Stats
    {
        /*! Hoppers woken, acting, searching item entities and moving something in the latest
            tick. \qcshared */
        qsizetype woken = 0;
        qsizetype acting = 0;
        qsizetype searches = 0;
        qsizetype moved = 0;
    };

    QcServerHoppers(QcServerState &state, const QcSignalTable &table);

    /*! Runs the hopper steps of one server tick. */
    void tick();
    /*! Returns what the hoppers did in the latest tick. */
    const Stats &lastTick() const { return m_stats; }
    /*! Returns whether the collision of block state \a block fills its whole cell (then no item
        lies in the space above a hopper under it, and it does not search). */
    bool fillsCell(QcBlockId block) const;

private:
    struct Pull
    {
        QcBlockPos hopper;
        // A container above (slot >= 0) or an item entity (entity != 0).
        QcBlockPos source;
        int slot = -1;
        quint32 entity = 0;
        QcItemStack stack;
        // Where it goes in the hopper: slot and count, decided on the world before the step.
        QList<std::pair<int, int>> places;
    };

    // Wakes the hoppers around changed cells and below moving items.
    void wakeAround();
    // The hopper moved an item: it rests for the cooldown (kept with its container) and looks again then.
    void startCooldown(QcBlockPos hopper);
    // The tick its cooldown ends, 0 when it never moved anything.
    quint64 readyAt(QcBlockPos hopper) const;
    // The awake hoppers that act now, at most QcServerLimits::hopperBudget; the rest waits for the
    // next tick, taken from where this one stopped (only then is a step not simultaneous for all).
    QList<QcBlockPos> actors();
    // Every hopper pushes; the hoppers that moved an item.
    [[nodiscard]] QSet<QcBlockPos> push(const QList<QcBlockPos> &hoppers, QcInventoryAccess &access);
    // Every hopper not resting pulls; the hoppers that moved an item.
    [[nodiscard]] QSet<QcBlockPos> pull(const QList<QcBlockPos> &hoppers, QcInventoryAccess &access);
    // What a hopper takes from above: the pull from a container, or whether it looks for item entities.
    struct Intake
    {
        std::optional<Pull> pull;
        bool searches = false;
    };
    [[nodiscard]] Intake pullFor(QcBlockPos hopper, QcInventoryAccess &access) const;
    std::optional<Pull> pickUp(QcBlockPos hopper, QcInventoryAccess &access);
    // Carries out a pull; false when nothing moved.
    bool apply(const Pull &pull, QcInventoryAccess &access);
    // Awake item entities by cell, only for the cells the searching hoppers look at.
    void buildGrid(const QList<QcBlockPos> &searching);
    [[nodiscard]] std::optional<QcBlockFace> facingOf(QcBlockPos hopper) const;

    QcServerState &m_state;
    const QcSignalTable &m_table;
    std::vector<bool> m_fillsCell;
    QHash<QcBlockPos, QList<qsizetype>> m_grid;
    std::optional<QcBlockPos> m_cursor;
    Stats m_stats;
};
