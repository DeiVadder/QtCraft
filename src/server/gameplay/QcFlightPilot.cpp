// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameplay/QcFlightPilot.h"

#include "common/physics/QcPhysics.h"
#include "server/chunks/QcChunkLoading.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcServerFlight.h"

#include <algorithm>
#include <cmath>

namespace {

// Asks for the chunks of the player's view around the track's point at `seconds` that are neither
// loaded nor on their way. Returns false when the tickets' limits refused one.
bool preloadRing(QcServerState &state, QcChunkLoading &loading, const QcServerFlight &flight, double seconds, int radius)
{
    const QList<QcChunkPos> ring = flight.path.chunksAround(seconds, radius);
    const quint64 life = QcFlightPilot::ticketTicks(flight.path);
    for (const QcChunkPos &chunk : ring) {
        if (!chunk.isInsideWorld() || state.world().chunk(chunk) || state.world().isRequested(chunk)) {
            continue;
        }
        if (!loading.preload(chunk, life)) {
            return false;
        }
    }
    return true;
}

// Asks for the chunks of the view `radius` ahead of `seconds` up to the track's preload time of
// `flight`, a point every QcFlightPath::preloadStep from where the last tick stopped: in a running
// flight one point every ten ticks, the whole preload time at the start or after the limits held it
// back.
void preloadAhead(QcServerState &state, QcChunkLoading &loading, QcServerFlight &flight, int radius, double seconds)
{
    const double horizon = std::min(seconds + flight.path.preloadSeconds(), flight.path.duration());
    // A point the player has passed needs nothing any more.
    double done = std::max(flight.preloadedTo.value_or(seconds), seconds);
    while (done + QcFlightPath::preloadStep <= horizon + 1e-9) {
        if (!preloadRing(state, loading, flight, done + QcFlightPath::preloadStep, radius)) {
            break;
        }
        done += QcFlightPath::preloadStep;
    }
    flight.preloadedTo = done;
}

} // namespace

namespace QcFlightPilot {

double secondsAt(const QcServerFlight &flight, quint64 tick)
{
    if (flight.holdSeconds) {
        return *flight.holdSeconds;
    }
    return static_cast<double>(tick - std::min(tick, flight.startTick)) * QcPhysics::tickDuration;
}

bool finished(const QcServerFlight &flight, quint64 tick)
{
    return !flight.holdSeconds && secondsAt(flight, tick) >= flight.path.duration();
}

quint64 ticketTicks(const QcFlightPath &path)
{
    return static_cast<quint64>(std::ceil(path.preloadSeconds() / QcPhysics::tickDuration)) + ticketMarginTicks;
}

QcMsg::FlightStatus status(const QcServerClient &player, quint64 tick)
{
    QcMsg::FlightStatus shown{.starts = player.flightStarts, .seconds = std::nullopt};
    if (player.flight) {
        shown.seconds = std::min(secondsAt(*player.flight, tick), player.flight->path.duration());
    }
    return shown;
}

const char *interruption(const QcServerClient &player)
{
    if (player.dead) {
        return "the player died";
    }
    if (!player.rules().mayFly) {
        return "the game mode does not let the player fly";
    }
    if (!player.flight) {
        return "the player has no flight";
    }
    return player.dimension != player.flight->dimension ? "the player left the dimension" : nullptr;
}

void place(QcServerClient &player, const QcFlightSample &sample)
{
    const QcVec3 feet = sample.eye - QcVec3{0.0, QcPhysics::eyeHeight(false), 0.0};
    player.previousPosition = player.motion.position;
    player.motion.position = feet;
    player.motion.velocity = {};
    player.motion.flying = true;
    player.motion.gliding = false;
    player.motion.onGround = false;
    player.fallPeak = feet.y;
    player.yaw = static_cast<float>(sample.look.yaw);
    player.pitch = static_cast<float>(sample.look.pitch);
    player.sneaking = false;
    player.sprinting = false;
    player.stateDirty = true;
}

void fly(QcServerState &state, QcChunkLoading &loading, QcServerClient &player)
{
    if (!player.flight) {
        return;
    }
    QcServerFlight &flight = *player.flight;

    const double seconds = secondsAt(flight, state.clock().tick());
    place(player, flight.path.at(seconds));
    const int radius = player.view.distance > 0 ? player.view.distance : state.config().viewDistance;
    preloadAhead(state, loading, flight, radius, seconds);
}

} // namespace QcFlightPilot
