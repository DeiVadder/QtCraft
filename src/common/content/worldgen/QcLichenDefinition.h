// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>
#include <QStringList>

/*! \brief The glow lichen of the caves (\c {"lichen"} in worldgen/terrain.json, decision E-1536),
    from generator version 4 on, as the role model's multiface growth feature.

    Each chunk tries \c {minTries} to \c {maxTries} times at a cell drawn evenly between
    \c {minY} and \c {maxY} that lies at least \c {depth} blocks below its column's surface and
    is air. From there it looks along the allowed sides in a drawn order, at most \c {range}
    cells, for a cell beside a block of \c {on}, puts \c {block} on that side and grows it once
    more with the chance \c {spread}. \c {ceilings} and \c {walls} allow those sides; the floor is
    never covered. An empty \c {block} places none. \qcfields */
struct QcLichenSettings
{
    QString block;
    QStringList on;
    int minTries = 0;
    int maxTries = 0;
    int minY = 0;
    int maxY = 0;
    int depth = 0;
    int range = 0;
    double spread = 0.0;
    bool ceilings = true;
    bool walls = true;

    /*! Most tries per chunk and longest search range accepted. \qcshared */
    static constexpr int maxTriesLimit = 1024;
    static constexpr int maxRange = 64;
};
