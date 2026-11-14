// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

/*! \brief A creature that sits in a shell on a block (the shellward, decisions E-1210, E-1211; the
    role model's shulker), from its data (\c {shell}; the shell AI).

    \list
    \li It never walks. While closed it counts \c {closedArmour} armour points and arrows bounce
        off it; open it counts none.
    \li Its lid moves \c {openSpeed} of the way per second. Without a target it peeks now and then:
        by the chance \c {peekChance} per second its lid opens \c {peekShare} of the way for
        \c {minPeekSeconds} to \c {maxPeekSeconds}. With a target it opens fully and shoots its
        \c {archer} projectile at it, \c {archer.cooldownSeconds} plus up to
        \c {shotJitterSeconds} (in half seconds) apart.
    \li Its lid sounds \c {openSound} as it begins to open and \c {closeSound} as it shuts (the
        role model's shulker open and close sounds, decision E-1393); empty names are silent.
    \li Hurt below \c {fleeShare} of its health it teleports away by the chance \c {fleeChance};
        it teleports, too, when the block it sits on is gone.
    \endlist

    Server side only. \qcfields */
struct QcShellDefinition
{
    double closedArmour = 20.0;
    double openSpeed = 1.0;
    double peekChance = 0.5;
    double peekShare = 0.3;
    double minPeekSeconds = 1.0;
    double maxPeekSeconds = 3.0;
    double shotJitterSeconds = 4.5;
    double fleeShare = 0.5;
    double fleeChance = 0.25;
    QString openSound;
    QString closeSound;

    bool operator==(const QcShellDefinition &) const = default;
};
