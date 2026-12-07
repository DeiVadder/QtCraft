// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcPlacedBlock.h"
#include "common/geometry/QcBlockPos.h"

#include <QList>

/*! \brief The end gateways round the main island (decision E-1381; the role model's end
    gateways): twenty spots on a circle of radius 96 at height 75 round the exit portal, one
    opened by each victory over the dragon in an order the seed shuffles, each a gateway block in
    the frame of bedrock the role model's gateway feature builds, and the small island of end
    stone a gateway's far end makes where it finds no land. Pure functions, thread-safe. */
class QcEndGateways
{
public:
    /*! The number of spots, the radius of their circle and their height. \qcshared */
    static constexpr int count = 20;
    static constexpr int radius = 96;
    static constexpr int height = 75;

    /*! Returns the spot \a index (0 to count - 1, taken modulo count): the role model's
        \c {floor(96 · cos(2 · (−π + 0.157 · index)))} and the same with \c {sin}, from its
        table of sines, written out. */
    [[nodiscard]] static QcBlockPos spot(int index);
    /*! Returns the spots in the order victories open them, shuffled by \a seed (the end's own
        seed). */
    [[nodiscard]] static QList<QcBlockPos> order(quint64 seed);
    /*! Returns a gateway of \a gateway at \a at in its frame of \a bedrock, in world coordinates:
        the role model's three by five by three blocks, the gateway in the middle with air round
        it, bedrock above and below it and on the four sides of those, one more block of bedrock
        at the top and at the bottom, air in the other cells. */
    [[nodiscard]] static QList<QcPlacedBlock> frame(QcBlockPos at, QcBlockId gateway, QcBlockId bedrock);
    /*! Returns the small island of \a stone the far end of a gateway makes where it finds no
        land, its top layer at \a top: the role model's end island feature, a radius of 4 to 6
        drawn from \a seed and the cell that shrinks by 0.5 or 1.5 a layer down to 0.5; a layer
        holds the cells with \c {dx² + dz² ≤ (r + 1)²}. */
    [[nodiscard]] static QList<QcPlacedBlock> island(QcBlockPos top, quint64 seed, QcBlockId stone);
};
