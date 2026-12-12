// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"

class QcServerBlocks;
class QcServerInventory;
class QcServerSounds;
struct QcServerClient;
class QcServerState;

/*! \brief Candles and candle cakes in the server (decisions E-1538, E-1539), a part of
    QcServerKitchen.

    A block whose \c {"flame"} lights (QcFlameDefinition) is lit by flint and steel, a fire charge,
    a dispenser or a burning arrow (light()) and put out by a player's empty hand. A candle used on
    a cake nobody has eaten from yet becomes the candle cake its \c {"flame"} names. Eating a candle
    cake is the kitchen's (QcServerKitchen): it becomes its cake with one bite taken and drops its
    candle. */
class QcServerCandles
{
public:
    QcServerCandles(QcServerState &state, QcServerSounds &sounds, QcServerBlocks &blocks, QcServerInventory &inventory);

    /*! Handles a use of the held item of \a client on \a block at \a pos (not sneaking, within
        reach): an empty hand puts out a lit candle or candle cake, a candle goes onto a whole
        cake. Returns \c false when it is neither, so the use goes on as usual. */
    bool use(QcServerClient &client, QcBlockPos pos, QcBlockId block);
    /*! Lights the unlit candle or candle cake at \a pos. Returns \c false when there is none. */
    bool light(QcBlockPos pos);

private:
    // Puts out the lit `block` at `pos`; false when it is not lit.
    bool putOut(QcBlockPos pos, QcBlockId block);
    // Puts the held candle of `client` on the whole cake `block` at `pos`; false when the held item
    // is no candle or the cake is not whole.
    bool putOnCake(QcServerClient &client, QcBlockPos pos, QcBlockId block);

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerBlocks &m_blocks;
    QcServerInventory &m_inventory;
};
