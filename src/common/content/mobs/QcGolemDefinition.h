// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

/*! \brief How a creature with the golem AI fights, is repaired and built (decision E-471), from its
    data (\c {golem}).

    Server side only. */
struct QcGolemDefinition
{
    /*! Share of a blow's push it shrugs off (1: it stands firm). */
    double knockbackResistance = 0.0;
    /*! Its blows throw what they strike upwards this many times a blow's usual lift. */
    double lift = 1.0;
    /*! Played where a blow of it lands; empty for none. */
    QString attackSound;
    /*! Used on it (one of the held stack), \c {repairItem} heals \c {repairHealth} with
        \c {repairSound}; an empty \c {repairItem}: it is not repaired. \qcshared */
    QString repairItem;
    double repairHealth = 25.0;
    QString repairSound;
    /*! Players build it from four blocks of \c {buildBody} in a T standing upright with
        \c {buildHead} placed on the T's middle last (\c {"build": {"body", "head"}}); empty:
        it is not built. \qcshared */
    QString buildBody;
    QString buildHead;

    bool operator==(const QcGolemDefinition &) const = default;
};
