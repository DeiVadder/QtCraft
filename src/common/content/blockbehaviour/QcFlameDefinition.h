// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

#include <algorithm>

/*! \brief A block that burns a small flame in its state \c {lit} (\c {"flame"}, candles and candle
    cakes, decision E-1537).

    It gives its light (\c {"light"}) only while lit, times its state \c {amount} with
    \c {perAmount} (a candle gives 3 per candle). Flint and steel, a fire charge and a burning
    arrow light it, an empty hand puts it out. \c {lights}, \c {perAmount} reach the client; the
    rest is server side only. */
struct QcFlameDefinition
{
    /*! Whether the block has a flame at all (the \c {"flame"} object is there). */
    bool lights = false;
    /*! The light is \c {"light"} times the state \c {amount} (\c {"perAmount"}). */
    bool perAmount = false;
    /*! Candles: the candle cake (qualified) the candle makes on an uneaten cake (\c {"cake"});
        empty for none. */
    QString cake;
    /*! Candle cakes: the cake (qualified) it turns into when a bite is eaten, dropping its drops
        (the candle; \c {"eatsInto"}); empty for none. */
    QString eatsInto;

    /*! Returns the light of a state with the light \a light of its block, lit or not (\a lit),
        with \a amount candles. */
    [[nodiscard]] int lightOf(int light, bool lit, int amount) const
    {
        if (!lights) {
            return light;
        }
        return lit ? std::min(15, light * (perAmount ? std::max(1, amount) : 1)) : 0;
    }
    bool operator==(const QcFlameDefinition &) const = default;
};
