// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/terrain/QcRiverField.h"
#include "worldgen/terrain/QcTerrainClimate.h"

class QcRiverPieces;

/*! \brief Mountain chains give way to rivers that run along them (decision E-1440): the
    ruggedness of a column falls towards the middle line of a river nearby, fully where the river
    runs within 30 degrees of the chain's axis and not at all from 60 degrees on, so a river along
    a chain runs in a valley and one crossing it keeps its gorge (decision E-840).

    Only where the river is really built: the land is wet enough for it, the fading of small rings
    leaves it and its piece leads on (QcRiverPieces, decision E-851), so no valley stays dry. The
    river pieces must read the land without the valleys (QcTerrainGenerator::baseClimateAt()),
    else valleys and pieces would read each other. On at first (the current generator version);
    the generator's version turns it off up to version 3. Deterministic per seed and thread-safe. */
class QcRiverValleys
{
public:
    /*! Within this many blocks of a river's middle line the chain gives way fully. */
    static constexpr double valleyIn = 16.0;
    /*! From this many blocks on the chain stays as it is. */
    static constexpr double valleyOut = 80.0;

    /*! \a climate, \a rivers and \a pieces must outlive the valleys (the terrain generator owns
        all four). */
    QcRiverValleys(const QcTerrainClimate &climate, const QcRiverField &rivers, const QcRiverPieces &pieces);

    /*! Returns whether chains give way to rivers (generator version 4 on). */
    [[nodiscard]] bool enabled() const { return m_enabled; }
    /*! Sets enabled() to \a enabled; set before the terrain is read, by the generator's version. */
    void setEnabled(bool enabled) { m_enabled = enabled; }

    /*! Returns how much of the ruggedness the valley takes at the column \a x, \a z (0..1; the
        ruggedness becomes \c {climate.ruggedness * (1 - share)}). \a warped is the column bent by
        the terrain's large-scale warp, \a climate its climate point without the valley and
        \a land the terrain's maps without valleys. 0 wherever enabled() is false. */
    [[nodiscard]] double shareAt(int x, int z, QcRiverField::Point warped, const QcTerrainClimate::Point &climate,
                                 const QcRiverField::Land &land) const;

private:
    // How much of the valley the angle between the river at `line` and the chain at the warped
    // point leaves (1 along the chain, 0 across it).
    [[nodiscard]] double alongChain(const QcRiverField::Line &line, QcRiverField::Point warped) const;
    // How strongly the river at `line` is built (0..1): its strength `strength` from the climate
    // times what the rings leave, 0 where its piece is closed or the step missed the line.
    [[nodiscard]] double builtShare(const QcRiverField::Line &line, double strength, const QcRiverField::Land &land) const;

    const QcTerrainClimate &m_climate;
    const QcRiverField &m_rivers;
    const QcRiverPieces &m_pieces;
    bool m_enabled = true;
};
