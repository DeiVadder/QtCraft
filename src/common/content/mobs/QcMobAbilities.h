// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtGlobal>

/*! \brief How a creature finds its way (decision E-423), from its data (\c {abilities}); the path
    rules (QcPathRules::of) follow from it.

    Server side only. */
struct QcMobAbilities
{
    /*! How it climbs (\c {"climbs"}: none, ladders or walls). */
    enum class Climbing : quint8 {
        /*! Does not climb. */
        None,
        /*! Holds on to ladders and goes up and down along them. */
        Ladders,
        /*! Also up walls (spiders, stage 52); on paths like Ladders until then. */
        Walls,
    };

    /*! Opens closed wooden doors and gates on its way (only the villager AI does so far). */
    bool opensDoors = false;
    /*! How it climbs. */
    Climbing climbs = Climbing::None;
    /*! Moves through water on its paths as freely as on land; a walker uses water only without a
        dry way. */
    bool swims = false;
    /*! Drops deeper than the usual limit into deep water (QcPathRules::waterDrop). */
    bool divesIntoWater = true;
    /*! Stays under water (drowned, decision E-838): it sinks and walks on the bottom and swims
        up only towards a target above it or at a wall, instead of keeping its head above the
        surface. */
    bool dives = false;

    bool operator==(const QcMobAbilities &) const = default;
};
