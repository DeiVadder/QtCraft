// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The fixed box models of QcEntityMesher: the plain player figure and the minecart.

#include "clientcore/entitymeshes/QcEntityMesher.h"

using namespace Qt::StringLiterals;

namespace QcEntityMesher {

const QList<QcMobPart> &playerParts()
{
    static const QList<QcMobPart> model = {
        {{-0.25, 0.0, -0.125}, {0.0, 0.75, 0.125}, u"qtcraft:zombie_pants"_s},
        {{0.0, 0.0, -0.125}, {0.25, 0.75, 0.125}, u"qtcraft:zombie_pants"_s},
        {{-0.25, 0.75, -0.125}, {0.25, 1.45, 0.125}, u"qtcraft:oak_planks"_s},
        {{-0.45, 0.8, -0.1}, {-0.25, 1.45, 0.1}, u"qtcraft:pig_skin"_s},
        {{0.25, 0.8, -0.1}, {0.45, 1.45, 0.1}, u"qtcraft:pig_skin"_s},
        {{-0.25, 1.45, -0.25}, {0.25, 1.8, 0.25}, u"qtcraft:pig_skin"_s},
    };
    return model;
}

const QList<QcMobPart> &minecartParts()
{
    // An open iron tub on four wheels, as long as a block along its track (z) and as wide as its body.
    static const QString side = u"qtcraft:minecart_side"_s;
    static const QString wheel = u"qtcraft:coal_block"_s;
    static const QList<QcMobPart> model = {
        {{-0.45, 0.1, -0.6}, {0.45, 0.18, 0.6}, side},
        {{-0.49, 0.18, -0.6}, {-0.41, 0.65, 0.6}, side},
        {{0.41, 0.18, -0.6}, {0.49, 0.65, 0.6}, side},
        {{-0.41, 0.18, -0.6}, {0.41, 0.65, -0.52}, side},
        {{-0.41, 0.18, 0.52}, {0.41, 0.65, 0.6}, side},
        {{-0.47, 0.0, -0.45}, {-0.39, 0.16, -0.25}, wheel},
        {{0.39, 0.0, -0.45}, {0.47, 0.16, -0.25}, wheel},
        {{-0.47, 0.0, 0.25}, {-0.39, 0.16, 0.45}, wheel},
        {{0.39, 0.0, 0.25}, {0.47, 0.16, 0.45}, wheel},
    };
    return model;
}

} // namespace QcEntityMesher
