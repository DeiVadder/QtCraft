// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"

#include <QtGlobal>

/*! \brief What a rammer (QcMobDefinition::Ai::Rammer, decision E-1506; the goat) keeps between
    ticks: the game ticks until it may ram and leap again (below 0 until its brain first draws
    them), what it does with its ram (\c {phase}) for how many ticks, at whom (\c {target}, an
    entity id, \c {targetIsPlayer}) and along which horizontal unit vector it charges, the
    horizontal velocity of a leap it is in, and what happened in its last thought for the server's
    sounds and drops (\c {events}, QcServerRams). Not saved: a loaded one draws its pauses anew.
    \qcfields */
struct QcRamState
{
    /*! \brief Where a ram stands. */
    enum class Phase : quint8 {
        /*! It wanders and waits for its next ram. */
        Idle,
        /*! It stands facing its target before the charge. */
        Preparing,
        /*! It charges. */
        Charging
    };

    /*! \brief What happened in the brain's last thought, as bits of \c {events}. \qcshared */
    static constexpr quint8 prepared = 1;
    static constexpr quint8 hit = 2;
    static constexpr quint8 hornBroke = 4;
    static constexpr quint8 leapt = 8;

    int ramTicks = -1;
    int leapTicks = -1;
    Phase phase = Phase::Idle;
    int phaseTicks = 0;
    quint32 target = 0;
    bool targetIsPlayer = false;
    QcVec3 direction;
    /*! The horizontal velocity of the leap it is in the air of; zero for none. */
    QcVec3 leap;
    quint8 events = 0;

    /*! Returns whether it rams now (prepares or charges). */
    [[nodiscard]] bool busy() const { return phase != Phase::Idle; }
    /*! Ends the ram and waits \a ticks for the next one. */
    void rest(int ticks)
    {
        phase = Phase::Idle;
        phaseTicks = 0;
        target = 0;
        ramTicks = ticks;
    }
};
