// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/flight/QcFlightPath.h"
#include "common/protocol/QcPlayerMessages.h"

#include <QtGlobal>

class QcChunkLoading;
class QcServerState;
struct QcServerClient;
struct QcServerFlight;

/*! \brief Moves a player on a camera flight along his track (decisions E-1292, E-1293, E-1296).

    Every tick the figure's eye goes to the track's point of the tick (the inputs of the player do
    not move it meanwhile, QcServer::handleInput) and the chunks ahead on the track get load
    tickets of flights, a ring of the player's view at a time, so they are generated before the
    player arrives. QcServerFlights starts and ends the flights. */
namespace QcFlightPilot {

/*! Loaded ticks a load ticket of a flight lasts beyond the track's preload time, so that a chunk
    asked for at the end of the preload time stays until the player has passed it. */
inline constexpr quint64 ticketMarginTicks = 100;

/*! Returns the track's seconds of \a flight at server tick \a tick: the held moment, or the ticks
    since its start at 20 a second. */
[[nodiscard]] double secondsAt(const QcServerFlight &flight, quint64 tick);
/*! Returns whether the running \a flight has reached the end of its track at \a tick. */
[[nodiscard]] bool finished(const QcServerFlight &flight, quint64 tick);
/*! Returns the loaded ticks a load ticket ahead of \a path lasts: its preload time and the margin,
    so a ticket never runs out before the player reaches its chunk. */
[[nodiscard]] quint64 ticketTicks(const QcFlightPath &path);
/*! Returns the flight of \a player for his PlayerState at server tick \a tick. */
[[nodiscard]] QcMsg::FlightStatus status(const QcServerClient &player, quint64 tick);
/*! Returns why the flight of \a player cannot go on: he died, his game mode no longer lets him fly
    or he left the flight's dimension (or he has none); null while it can. */
[[nodiscard]] const char *interruption(const QcServerClient &player);
/*! Puts \a player at the track's point of \a sample: his feet below the eye, at rest, flying and
    looking along the track; the client hears of it with the next player state. */
void place(QcServerClient &player, const QcFlightSample &sample);
/*! One tick of the flight of \a player in the current dimension of \a state: moves him to the
    track's point and asks \a loading for the chunks ahead; nothing without a flight. */
void fly(QcServerState &state, QcChunkLoading &loading, QcServerClient &player);

} // namespace QcFlightPilot
