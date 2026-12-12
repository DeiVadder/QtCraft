// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/geometry/QcBlockPos.h"


#include <optional>

class QcServerBlocks;
class QcServerState;
class QcServerWeather;

/*! \brief Snow settling on the ground (decision E-396).

    While it snows, every tick looks at a few random columns near each player
    (\c {columnsPerTick} of the content's weather, within \c {reach} blocks) and puts a snow
    layer on top of a column where snow falls on it (QcServerWeather::isSnowingAt: a cold climate
    or high up, the open sky, a loaded column), the cell is air and the block below is opaque
    with a full top face (not on ice, glass, leaves or another layer). Snow on a cauldron fills it
    with powder snow now and then (fillCauldron, decision E-1505). The cost per tick is
    bounded by the players, not by the world; snow piles up over minutes like in the reference
    game and never fills the world: one layer per column, no layer under a roof. Snow does not
    melt (the reference game melts it only by block light, which this game leaves out). */
class QcSnowfall
{
public:
    /*! Columns within this many blocks of a player (each axis) get snow. */
    static constexpr int reach = 48;
    /*! The chance that snow falling on a cauldron that takes powder snow (QcCauldronDefinition)
        adds a level to it (decision E-1505; the role model's 0.1 per precipitation draw). */
    static constexpr double cauldronChance = 0.1;

    QcSnowfall(QcServerState &state, QcServerBlocks &blocks, const QcServerWeather &weather);

    /*! One simulated tick. */
    void tick();
    /*! Returns the snow layers put down since the server started (tests, measurements). */
    quint64 layers() const { return m_layers; }
    /*! Returns the columns looked at since the server started (tests, measurements). */
    quint64 columns() const { return m_columns; }

private:
    // Purpose of the snowfall's draws (QcWeatherCycle::Draws).
    static constexpr quint64 snowRandom = 2;

    // Puts `layer` on the column (x, z) if it may lie there; true when it did.
    bool settle(int x, int z, QcBlockId layer);
    // Adds a level of powder snow to the cauldron `block` at `pos` with cauldronChance; returns
    // whether `block` is a cauldron that takes powder snow.
    bool fillCauldron(QcBlockPos pos, QcBlockId block);

    QcServerState &m_state;
    QcServerBlocks &m_blocks;
    const QcServerWeather &m_weather;
    std::optional<QcBlockId> m_layer;
    quint64 m_layers = 0;
    quint64 m_columns = 0;
};
