// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtTypes>

/*! \brief What a block needs next to it to stay in place; without it, it breaks and drops. */
enum class QcBlockSupport : quint8 {
    None, // Needs nothing next to it.
    /*! A full solid top face below (plants, floor torches). */
    Below,
    /*! A full solid face on the side its \c {attach} property names (torches, ladders). */
    Attached,
    /*! The frame of a portal it fills, or more of itself, in the plane of the frame
        (QcPortalShapes::isHeld, decision E-1021). */
    Portal,
    /*! A full solid bottom face above, or more of itself (hanging plants, decision E-1044). */
    Above,
    /*! A full solid face beside each of its faces: the boolean states \c {north}, \c {east},
        \c {south}, \c {west}, \c {up} and \c {down} name the sides it covers (glow lichen,
        decision E-1535, QcMultifaceRules). */
    Faces,
};
