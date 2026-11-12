// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/commands/QcFlightCommands.h"

#include "common/content/registry/QcContentNames.h"
#include "common/content/registry/QcContentRegistry.h"
#include "server/core/QcServerClient.h"
#include "server/core/QcServerState.h"
#include "worldgen/generators/QcWorldGenerators.h"

#include <cmath>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

constexpr const char *usage = QT_TRANSLATE_NOOP("QcServerMessages", "Usage: /flight start <track> [<seconds>], /flight stop or /flight");

} // namespace

QcFlightCommands::QcFlightCommands(QcServerState &state, QcServerWeather &weather, std::function<void(double seconds)> setWorldTime)
    : m_state(state)
    , m_flights(state, weather, std::move(setWorldTime))
{
}

void QcFlightCommands::addTo(QcCommandRegistry &registry)
{
    registry.addBuiltIn({.name = u"flight"_s, .category = QcCommandCategory::World, .needsPlayer = true, .usage = usage,
                         .description = QT_TRANSLATE_NOOP("QcServerMessages", "Flies a camera flight of the content along its track, or holds at one moment of it."),
                         .run = [this](const QcCommandContext &context) { flight(context); },
                         .names = [this] { return trackNames(); },
                         .namesLine = QT_TRANSLATE_NOOP("QcServerMessages", "Tracks: %1")});
}

QStringList QcFlightCommands::trackNames() const
{
    QStringList names;
    for (const QcFlightTrack &track : m_state.content().flights()) {
        names.append(track.name);
    }
    return names;
}

void QcFlightCommands::flight(const QcCommandContext &context)
{
    const QString verb = context.args.value(0);
    if (context.args.isEmpty()) {
        const QStringList names = trackNames();
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "Tracks: %1"), {names.isEmpty() ? u"-"_s : names.join(u", "_s)});
    } else if (verb == u"start"_s && context.args.size() >= 2 && context.args.size() <= 3) {
        start(context);
    } else if (verb == u"stop"_s && context.args.size() == 1) {
        stop(context);
    } else {
        context.reply(usage);
    }
}

bool QcFlightCommands::mayStart(const QcCommandContext &context, const QcFlightTrack &track) const
{
    const QcServerClient &player = context.player();
    if (!player.rules().mayFly || player.dead) {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "A camera flight needs a game mode that lets you fly"));
        return false;
    }
    if (player.dimension != track.world.dimension) {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "The camera flight %1 runs in the dimension %2"), {track.name, track.world.dimension});
        return false;
    }
    // A prepared world's track flies only in that world (decision E-1331).
    const bool preparedHere = m_state.config().generator == QLatin1StringView(QcWorldGenerators::benchmark)
                              && m_state.config().generatorOptions == track.world.prepared;
    if (!track.world.prepared.isEmpty() && !preparedHere) {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "The camera flight %1 runs in the prepared world %2"), {track.name, track.world.prepared});
        return false;
    }
    return true;
}

void QcFlightCommands::start(const QcCommandContext &context)
{
    // The client that asked sees the count grow in its player state, with or without a flight.
    QcServerClient &player = context.player();
    ++player.flightStarts;
    player.stateDirty = true;

    const QcFlightTrack *track = m_state.content().flight(QcContentNames::qualify(context.args[1], u"qtcraft"_s));
    if (track == nullptr) {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "There is no camera flight %1"), {context.args[1]});
        return;
    }
    std::optional<double> hold;
    if (context.args.size() == 3) {
        bool ok = false;
        const double seconds = context.args[2].toDouble(&ok);
        if (!ok || !std::isfinite(seconds) || seconds < 0.0 || seconds > track->duration()) {
            context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "The moment must be from 0 to %1 s"), {QString::number(track->duration(), 'f', 1)});
            return;
        }
        hold = seconds;
    }
    if (!mayStart(context, *track)) {
        return;
    }

    m_flights.start(player, *track, hold);
    context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "Flight %1 started (%2 s)"), {track->name, QString::number(track->duration(), 'f', 1)});
}

void QcFlightCommands::stop(const QcCommandContext &context)
{
    QcServerClient &player = context.player();
    if (!player.flight) {
        context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "You are not on a camera flight"));
        return;
    }
    m_flights.end(player, "stopped by /flight stop");
    context.reply(QT_TRANSLATE_NOOP("QcServerMessages", "Flight stopped"));
}
