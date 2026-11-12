// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/flight/QcFlightPath.h"
#include "common/world/QcWeather.h"

#include <QString>
#include <QtGlobal>

#include <optional>

/*! \brief The world as it was before a camera flight held its time and weather (decision E-1296):
    the game rules daylightCycle and weatherCycle, the world's time and its weather. The last
    flight to end puts them back. \qcfields */
struct QcFlightWorldBefore
{
    bool daylightCycle = true;
    bool weatherCycle = true;
    double worldTime = 0.0;
    QcWeatherState weather;
};

/*! \brief A player's camera flight on the server (decisions E-1292, E-1296, /flight): the track,
    the tick it began in and, for pictures, the moment it holds at; the dimension it flies in, the
    world before it and how far ahead its chunks were asked for. QcFlightPilot moves the player
    along it. */
struct QcServerFlight
{
    /*! The track. */
    QcFlightPath path;
    /*! The server tick the flight began in; the track's time runs at 20 ticks a second from it. */
    quint64 startTick = 0;
    /*! The moment of the track the flight holds at; none while it runs. */
    std::optional<double> holdSeconds;
    /*! The dimension the flight runs in; it ends when the player leaves it. */
    QString dimension;
    /*! The world's rules, time and weather before the first of the running flights began. */
    QcFlightWorldBefore before;
    /*! The track's seconds whose chunks were asked for (QcFlightPilot::preloadAhead); none before
        the first. */
    std::optional<double> preloadedTo;
};
