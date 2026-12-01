// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/weather/QcServerWeather.h"

#include "common/content/worldgen/QcWorldgenDefinitions.h"
#include "common/physics/QcPhysics.h"
#include "server/core/QcServerClient.h"
#include "server/core/QcServerState.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace {

quint64 columnKey(int x, int z)
{
    return (static_cast<quint64>(static_cast<quint32>(x)) << 32) | static_cast<quint32>(z);
}

QcBlockPos feetOf(const QcServerClient &client)
{
    const QcVec3 &position = client.motion.position;
    return {static_cast<int>(std::floor(position.x)), static_cast<int>(std::floor(position.y)), static_cast<int>(std::floor(position.z))};
}

} // namespace

QcServerWeather::QcServerWeather(QcServerState &state)
    : m_state(state)
    , m_table(state.content())
    , m_meanStrikeTicks(std::max(1, static_cast<int>(std::lround(state.content().weather().lightning.meanSeconds / QcPhysics::tickDuration))))
{
}

QcServerWeather::Climates &QcServerWeather::here() const
{
    return m_perDimension.of(m_state.current());
}

const QcWeatherState &QcServerWeather::state() const
{
    // A dimension without weather is always calm; the world's spell goes on for the others.
    static const QcWeatherState calm;
    return m_state.current().definition().weather ? m_state.info().weather : calm;
}

void QcServerWeather::advance()
{
    QcWorldInfo &info = m_state.info();
    info.weather = QcWeatherCycle::next(info.weather, info.seed, info.weatherCycle);
}

void QcServerWeather::tick()
{
    strikeNearPlayers();
    syncClients();
}

void QcServerWeather::set(QcWeatherKind kind, std::optional<qint64> ticks)
{
    QcWorldInfo &info = m_state.info();
    info.weather = QcWeatherCycle::begun(info.weather, info.seed, kind, ticks);
}

QcWeather::Climate QcServerWeather::climateAt(int x, int z) const
{
    return QcWeather::climateOf(biomeAt(x, z));
}

const QcBiomeDefinition *QcServerWeather::biomeAt(int x, int z) const
{
    const quint64 key = columnKey(x, z);
    if (const auto it = here().biomes.constFind(key); it != here().biomes.constEnd()) {
        return *it;
    }

    // The cache only spares the generator's climate noise; it stays small around the players.
    if (here().biomes.size() >= climateGeneration) {
        here().olderBiomes = std::exchange(here().biomes, {});
    }
    if (const auto it = here().olderBiomes.constFind(key); it != here().olderBiomes.constEnd()) {
        here().biomes.insert(key, *it);
        return *it;
    }
    const QString name = m_state.world().generator().biomeAt(x, z);
    const QcBiomeDefinition *biome = name.isEmpty() ? nullptr : m_state.content().worldgen().biome(name);
    here().biomes.insert(key, biome);
    return biome;
}

int QcServerWeather::columnTop(int x, int z) const
{
    const QcBlockPos column{x, 0, z};
    const std::shared_ptr<const QcChunk> chunk = m_state.world().chunk(column.chunk());
    return chunk ? m_table.top(*chunk, column.localX(), column.localZ()) : QcWorld::worldHeight;
}

QcPrecipitation QcServerWeather::precipitationAt(QcBlockPos pos) const
{
    if (state().rain < rainThreshold || !openToSky(pos)) {
        return QcPrecipitation::None;
    }
    return QcWeather::precipitationAt(climateAt(pos.x, pos.z), pos.y);
}

void QcServerWeather::strike(QcBlockPos pos)
{
    ++m_strikes;
    const QcVec3 at{pos.x + 0.5, static_cast<double>(pos.y), pos.z + 0.5};
    for (const auto &client : m_state.clients()) {
        const QcVec3 &position = client->motion.position;
        if (client->state == QcServerClient::State::Playing && std::hypot(position.x - at.x, position.z - at.z) <= strikeHearing) {
            client->connection->send(QcMsg::Lightning{at});
        }
    }

    if (m_strikeHook) {
        m_strikeHook(pos);
    }
}

void QcServerWeather::strikeNearPlayers()
{
    if (state().thunder < thunderThreshold) {
        return;
    }
    // Places of the strikes, drawn from the seed and the weather's tick.
    QcWeatherCycle::Draws draws(m_state.info().seed, state(), strikeRandom);

    QList<QcBlockPos> places;
    for (const auto &client : m_state.clients()) {
        // Lightning strikes around bodies only, not around spectators (decision E-730). The draw
        // comes first so the strikes around the others stay the same.
        if (client->state != QcServerClient::State::Playing || draws.bounded(m_meanStrikeTicks) != 0 || !client->rules().tangible) {
            continue;
        }

        const QcBlockPos feet = feetOf(*client);
        const int x = feet.x + draws.bounded(-strikeReach, strikeReach + 1);
        const int z = feet.z + draws.bounded(-strikeReach, strikeReach + 1);
        // A lightning rod near the place draws the strike (decision E-1543).
        const QcBlockPos top = redirected({x, columnTop(x, z) + 1, z});
        // Only into rain: not into snow, a dry biome or a column that is not loaded.
        if (top.isInsideWorldHeight() && precipitationAt(top) == QcPrecipitation::Rain) {
            places.append(top);
        }
    }

    // Struck after the loop: the hook may change the players.
    for (const QcBlockPos &place : places) {
        strike(place);
    }
}

QcBlockPos QcServerWeather::redirected(QcBlockPos pos) const
{
    // The nearest rod, ties broken by position so that every run strikes the same one.
    std::optional<std::tuple<qint64, int, int, int>> nearest;
    for (const QcBlockPos &rod : m_state.world().lightningRods().positions()) {
        const qint64 dx = rod.x - pos.x;
        const qint64 dy = rod.y - pos.y;
        const qint64 dz = rod.z - pos.z;
        const std::tuple<qint64, int, int, int> key{dx * dx + dy * dy + dz * dz, rod.x, rod.y, rod.z};
        if (std::get<0>(key) <= qint64{rodReach} * rodReach && (!nearest || key < *nearest) && columnTop(rod.x, rod.z) == rod.y) {
            nearest = key;
        }
    }
    return nearest ? QcBlockPos{std::get<1>(*nearest), std::get<2>(*nearest) + 1, std::get<3>(*nearest)} : pos;
}

QcMsg::Weather QcServerWeather::messageFor(const QcServerClient &client) const
{
    const QcBlockPos feet = feetOf(client);
    return {state().rain, state().thunder, climateAt(feet.x, feet.z)};
}

bool QcServerWeather::worthSending(const std::optional<QcMsg::Weather> &sent, QcMsg::Weather next)
{
    if (!sent) {
        return true;
    }

    const auto moved = [](float before, float now) {
        return std::abs(now - before) >= sendStep || (now != before && (now == 0.0f || now == 1.0f));
    };
    return sent->climate != next.climate || moved(sent->rain, next.rain) || moved(sent->thunder, next.thunder);
}

void QcServerWeather::sendTo(QcServerClient &client)
{
    const QcMsg::Weather message = messageFor(client);
    client.connection->send(message);
    client.sentWeather = message;
}

void QcServerWeather::syncClients()
{
    for (const auto &client : m_state.clients()) {
        if (client->state != QcServerClient::State::Playing) {
            continue;
        }

        const QcMsg::Weather next = messageFor(*client);
        if (worthSending(client->sentWeather, next)) {
            client->connection->send(next);
            client->sentWeather = next;
        }
    }
}

void QcServerWeather::syncAtmospheres()
{
    for (const auto &client : m_state.clients()) {
        if (client->state == QcServerClient::State::Playing) {
            syncAtmosphere(*client);
        }
    }
}

void QcServerWeather::syncAtmosphere(QcServerClient &client) const
{
    const QcBlockPos feet = feetOf(client);
    const QcBiomeDefinition *biome = biomeAt(feet.x, feet.z);
    QcMsg::Atmosphere next{biome ? biome->atmosphere : QcBiomeAtmosphere{}};
    if (client.sentAtmosphere != next) {
        client.connection->send(next);
        client.sentAtmosphere = std::move(next);
    }
}
