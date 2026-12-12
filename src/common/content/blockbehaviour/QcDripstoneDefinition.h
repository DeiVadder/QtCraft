// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

/*! \brief Pointed dripstone (decision E-1516, JSON \c {"dripstone"} of a block), as in the role
    model: a spike that hangs from a ceiling (a stalactite, state \c {tip_direction} \c {down}) or
    stands on a floor (a stalagmite, \c {up}), its state \c {thickness} following the spike it
    belongs to (QcDripstoneRules). A stalactite under \c {block} with a source of \c {water} above
    that grows by random ticks; one with a source of \c {water} or \c {lava} above the block it
    hangs from drips it into a cauldron below, and one under \c {mud} dries it into \c {clay}. A
    stalactite that loses its hold falls, a stalagmite breaks; landing on the tip of a stalagmite
    hurts more than a fall. Only \c {block} reaches the client. */
struct QcDripstoneDefinition
{
    /*! The block of dripstone (\c {"block"}) a stalactite grows under; empty for a block that is
        no pointed dripstone. */
    QString block;
    /*! The liquids it carries down (\c {"water"}, \c {"lava"}); empty names: none. \qcshared */
    QString water;
    QString lava;
    /*! The block water soaks out of through a stalactite (\c {"mud"}) and the block it dries into
        (\c {"clay"}); empty names: none. \qcshared */
    QString mud;
    QString clay;

    /*! Returns whether the block is pointed dripstone. */
    bool isSpike() const { return !block.isEmpty(); }
};
