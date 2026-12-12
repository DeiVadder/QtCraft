// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

class QRandomGenerator;
struct QcShellDefinition;

/*! \brief What a creature in a shell (QcMobDefinition::Ai::Shell, decision E-1210) keeps between
    ticks: how far its lid is \c {open} (0 closed, 1 fully open) and how far it \c {wants} it open,
    the seconds its peek lasts (\c {peekSeconds}) and until its next shot (\c {shotSeconds}), and
    the hurts that took health since its brain last thought (\c {hurts}, QcCreature::loseHealth),
    each of which may make it teleport, and whether its lid began to open or shut in its last
    thought (\c {lid}, its sound, decision E-1393). Not saved: a loaded one sits closed.
    \qcfields */
struct QcShellState
{
    double open = 0.0;
    double wants = 0.0;
    double peekSeconds = 0.0;
    double shotSeconds = 1.0;
    int hurts = 0;
    /*! How the lid moved in the last thought: \c {1} it began to open, \c {-1} it shut, \c {0}
        neither; QcServerCreatures plays its kind's sound and clears it. */
    int lid = 0;

    /*! Returns whether the lid is shut: it takes its kind's closed armour and arrows bounce off. */
    bool closed() const { return open <= 0.0; }

    /*! Without a target: starts, holds and ends a peek of the kind \a shell over \a seconds,
        drawing its start and length from \a random (QcShellDefinition::peekChance). */
    void peek(const QcShellDefinition &shell, double seconds, QRandomGenerator &random);
};
