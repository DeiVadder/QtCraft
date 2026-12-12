// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>
#include <QStringList>

/*! \brief The amethyst geodes of the terrain (\c {"geodes"} in worldgen/terrain.json, decision
    E-1525), from generator version 4 on, as the role model's feature \c {amethyst_geode}: about
    one chunk in \c {rarity} holds a geode between the heights \c {minY} and \c {maxY}, a hollow
    ball of \c {inner} blocks (some of them \c {budding}) in a shell of \c {middle} and \c {outer}
    blocks, with \c {buds} on its budding blocks and mostly a crack through it.

    Without an \c {inner} block there are none. Server side only. \qcfields */
struct QcGeodeSettings
{
    QString outer;
    QString middle;
    QString inner;
    QString budding;
    QStringList buds;
    int rarity = 24;
    int minY = 3;
    int maxY = 46;

    /*! Returns whether the terrain has geodes. */
    bool enabled() const { return !inner.isEmpty(); }
};
