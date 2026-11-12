// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameplay/QcServerFlights.h"

#include "common/physics/QcPhysics.h"
#include "common/world/QcDayCycle.h"
#include "server/core/QcServerLogging.h"
#include "server/core/QcServerState.h"
#include "server/dimensions/QcPlayerTravel.h"
#include "server/gameplay/QcFlightPilot.h"
#include "server/weather/QcServerWeather.h"

#include <cmath>
#include <utility>

QcServerFlights::QcServerFlights(QcServerState &state, QcServerWeather &weather, std::function<void(double seconds)> setWorldTime)
    : m_state(state)
    , m_weather(weather)
    , m_setWorldTime(std::move(setWorldTime))
{
}

QcFlightWorldBefore QcServerFlights::worldBefore() const
{
    for (const auto &client : m_state.allClients()) {
        if (client->flight) {
            return client->flight->before;
        }
    }
    const QcWorldInfo &info = m_state.info();
    return {.daylightCycle = info.daylightCycle, .weatherCycle = info.weatherCycle, .worldTime = info.worldTime, .weather = info.weather};
}

void QcServerFlights::start(QcServerClient &player, const QcFlightTrack &track, std::optional<double> holdSeconds)
{
    const QcFlightWorldBefore before = worldBefore();
    end(player, "a new flight starts");
    holdWorld(track);
    QcServerFlight flight{.path = QcFlightPath(track), .startTick = m_state.clock().tick(), .holdSeconds = holdSeconds, .dimension = player.dimension, .before = before,
                          .preloadedTo = std::nullopt};
    const QcFlightSample first = flight.path.at(QcFlightPilot::secondsAt(flight, flight.startTick));
    QcPlayerTravel::move(m_state, player, m_state.dimensionOf(player), first.eye - QcVec3{0.0, QcPhysics::eyeHeight(false), 0.0});
    QcFlightPilot::place(player, first);
    player.flight = std::move(flight);
    qCInfo(lcServer).noquote() << "Flight" << track.name << "of" << player.name << "started"
                               << (holdSeconds ? QStringLiteral("held at %1 s").arg(*holdSeconds) : QStringLiteral("running"));
}

void QcServerFlights::end(QcServerClient &player, const char *why)
{
    if (!player.flight) {
        return;
    }
    const QcFlightWorldBefore before = player.flight->before;
    qCInfo(lcServer).noquote() << "Flight" << player.flight->path.name() << "of" << player.name << "ended:" << why;
    player.flight.reset();
    player.stateDirty = true;
    for (const auto &client : m_state.allClients()) {
        if (client->flight) {
            return;
        }
    }
    restoreWorld(before);
}

void QcServerFlights::tick(QcChunkLoading &loading)
{
    const quint64 now = m_state.clock().tick();
    for (QcServerClient *player : m_state.clients()) {
        if (!player->flight) {
            continue;
        }
        if (const char *why = QcFlightPilot::interruption(*player)) {
            end(*player, why);
            continue;
        }
        QcFlightPilot::fly(m_state, loading, *player);
        if (QcFlightPilot::finished(*player->flight, now)) {
            end(*player, "it reached the end of its track");
        }
    }
}

void QcServerFlights::holdWorld(const QcFlightTrack &track)
{
    // The same light and sky in every run: the time and the weather stand still. Only the phase of
    // the day changes, the days counted stay.
    QcWorldInfo &info = m_state.info();
    info.daylightCycle = false;
    info.weatherCycle = false;
    const double day = std::floor(info.worldTime / QcDayCycle::dayLength) * QcDayCycle::dayLength;
    m_setWorldTime(day + track.world.timeOfDay * QcDayCycle::dayLength);
    m_weather.set(track.world.weather, std::nullopt);
}

void QcServerFlights::restoreWorld(const QcFlightWorldBefore &before)
{
    QcWorldInfo &info = m_state.info();
    info.daylightCycle = before.daylightCycle;
    info.weatherCycle = before.weatherCycle;
    info.weather = before.weather;
    // Sends the time with the rule to the clients; the weather follows with the next tick.
    m_setWorldTime(before.worldTime);
}
