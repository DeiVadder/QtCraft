// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/gameplay/QcServerFlight.h"

#include <QtGlobal>

#include <functional>
#include <optional>

class QcChunkLoading;
class QcServerState;
class QcServerWeather;
struct QcFlightTrack;
struct QcServerClient;

/*! \brief The camera flights of the players (decisions E-1292, E-1296): starts them, flies them
    every tick and ends them.

    A flight holds the track's time of day and weather (the game rules daylightCycle and
    weatherCycle go off, the day count stays). The world as it was before the first running
    flight comes back when the last one ends: at its end, by /flight stop, when the player
    leaves, dies, may no longer fly or changes the dimension, and when the server stops. */
class QcServerFlights
{
public:
    /*! The flights act on \a state; \a weather sets and \a setWorldTime (seconds, sent to the
        clients) puts the time of the tracks and of the world before. */
    QcServerFlights(QcServerState &state, QcServerWeather &weather, std::function<void(double seconds)> setWorldTime);

    /*! Starts \a track for \a player, running or, with \a holdSeconds, held at that moment: holds
        the track's time and weather and brings him to the track's point (QcPlayerTravel::move).
        The caller checked that he may fly and is in the track's dimension. */
    void start(QcServerClient &player, const QcFlightTrack &track, std::optional<double> holdSeconds);
    /*! Ends the flight of \a player (if he has one) where it is, for the log \a why; the last
        flight to end puts the world's rules, time and weather back. */
    void end(QcServerClient &player, const char *why);
    /*! One tick of the flights in the current dimension: moves their players and asks \a loading
        for the chunks ahead; ends those that reached their end or cannot go on. */
    void tick(QcChunkLoading &loading);

private:
    // The world before the flights: that of a running flight, else as it is now.
    [[nodiscard]] QcFlightWorldBefore worldBefore() const;
    // Holds the track's time of day (in the current day) and weather.
    void holdWorld(const QcFlightTrack &track);
    void restoreWorld(const QcFlightWorldBefore &before);

    QcServerState &m_state;
    QcServerWeather &m_weather;
    std::function<void(double seconds)> m_setWorldTime;
};
