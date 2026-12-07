// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/structures/QcStructureDefinition.h"
#include "common/geometry/QcXzRect.h"
#include "worldgen/endcity/QcEndCityPiece.h"
#include "worldgen/generators/QcChunkFurnishing.h"
#include "worldgen/structures/QcStructurePlacement.h"

#include <QList>

#include <algorithm>
#include <optional>

/*! \brief One end city as the chunks write it (decision E-1371): its pieces in the order they are
    built, their templates in the world, the chests, the shellwards (the role model's shulkers) on
    guard in them and what its ship holds (decision E-1376: the potions of its brewing stand, the
    wings in their frame), all from the seed and the islands alone.

    As in the role model, only chunks within reachChunks of the chunk of its first house get its
    blocks; what lies beyond is left out. */
struct QcEndCityPlan
{
    /*! The chunks from the first house's chunk that a city's blocks reach at most (the role
        model's 8, the reach of structure references). */
    static constexpr int reachChunks = 8;

    /*! The cell of the first house's template corner: the role model's start, 7 blocks into its
        chunk, on the lowest top of the four corners of a square of 5 blocks. \qcshared */
    QcBlockPos start;
    /*! Quarter turns of the first house. */
    int turns = 0;
    /*! The pieces, the ship's too. */
    QList<QcEndCityPiece> pieces;
    /*! The templates of the pieces that have one, in the order of the pieces. */
    QList<QcStructurePlacement> placements;
    /*! The columns of the chunks within reachChunks of the start's chunk. */
    QcXzRect reach;
    /*! The columns its pieces cover inside reach. */
    QcXzRect bounds;
    /*! The chests of its templates, in world cells, inside reach. */
    QList<QcStructureDefinition::Loot> chests;
    /*! The shellwards on guard, inside reach. */
    QList<QcChunkFurnishing::Resident> sentries;
    /*! The fixed contents of the templates' machines, in world cells, inside reach. */
    QList<QcStructureDefinition::Contents> contents;
    /*! The item frames of the templates in the world, inside reach. */
    QList<QcStructureDefinition::Hanging> frames;
    /*! The cells of end stone a demonstration world's city stands on; none in other worlds. */
    std::optional<QcBlockBox> deck;

    /*! Returns whether the city has a column in \a area. */
    [[nodiscard]] bool touches(QcXzRect area) const { return bounds.intersects(area); }
    /*! Returns the place /locate names: the start. */
    [[nodiscard]] QcBlockPos middle() const { return start; }
    /*! Returns whether a piece of the city holds the cell \a at (the ship's box too, also where
        its template leaves air). */
    [[nodiscard]] bool holds(QcBlockPos at) const
    {
        return reach.contains(at.x, at.z) && std::ranges::any_of(pieces, [at](const QcEndCityPiece &piece) { return piece.box().contains(at); });
    }
};
