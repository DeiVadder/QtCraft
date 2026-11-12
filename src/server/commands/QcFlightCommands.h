// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/commands/QcCommandRegistry.h"
#include "server/gameplay/QcServerFlights.h"

#include <functional>
#include <optional>

class QcServerState;
class QcServerWeather;
struct QcFlightTrack;

/*! \brief /flight (decisions E-1292, E-1296): an operator flies a camera flight of the content.

    \c {/flight start <track> [<seconds>]} starts the track for the player (QcServerFlights):
    running, or held at that moment of the track (for pictures). It is refused to a player whose
    game mode does not let him fly and outside the track's dimension. \c {/flight stop} ends the
    flight where it is; \c {/flight} lists the tracks. */
class QcFlightCommands
{
public:
    /*! The commands act on \a state; \a weather sets the track's weather, \a setWorldTime its time
        of day (in seconds). */
    QcFlightCommands(QcServerState &state, QcServerWeather &weather, std::function<void(double seconds)> setWorldTime);

    /*! Adds /flight to \a registry. */
    void addTo(QcCommandRegistry &registry);
    /*! Returns the flights of the players. */
    QcServerFlights &flights() { return m_flights; }

private:
    void flight(const QcCommandContext &context);
    void start(const QcCommandContext &context);
    void stop(const QcCommandContext &context);
    // Whether the player of `context` may fly `track` now; replies why not.
    [[nodiscard]] bool mayStart(const QcCommandContext &context, const QcFlightTrack &track) const;
    // The qualified names of the tracks of the content.
    [[nodiscard]] QStringList trackNames() const;

    QcServerState &m_state;
    QcServerFlights m_flights;
};
