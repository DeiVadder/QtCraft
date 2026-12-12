// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/weather/QcPrecipitationField.h"

#include "clientcore/session/QcClientWorld.h"
#include "clientcore/weather/QcClientWeather.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

quint64 columnKey(int x, int z)
{
    return (static_cast<quint64>(static_cast<quint32>(x)) << 32) | static_cast<quint32>(z);
}

// Columns tried for one new particle before giving up (a field under a roof stays empty quickly).
constexpr int spawnAttempts = 4;

// Half the width of the box a particle may roam sideways before it wraps; a little wider than
// the spawn area (radius around the eye's cell) so that a particle drifting out of a resting box
// wraps into it, not beyond it.
constexpr double roam = QcPrecipitationField::radius + 1.0;

// Returns `offset` moved by whole `span`s into [low, low + span).
double wrapped(double offset, double low, double span)
{
    return offset - span * std::floor((offset - low) / span);
}

// Returns `particle` moved by `dt` at `time`: rain falls and drifts in the wind, snow falls slowly
// and sways.
QcPrecipitationField::Particle fallen(QcPrecipitationField::Particle particle, double time, double dt)
{
    using Field = QcPrecipitationField;
    if (particle.snow) {
        particle.position.y -= Field::snowSpeed * dt;
        particle.position.x += 0.35 * std::sin(time * 1.3 + particle.phase) * dt;
        particle.position.z += 0.35 * std::cos(time * 1.1 + particle.phase) * dt;
    } else {
        particle.position.y -= Field::rainSpeed * dt;
        particle.position.x += Field::rainDrift * dt;
    }
    return particle;
}

} // namespace

QcPrecipitationField::QcPrecipitationField(int budget)
    : m_budget(std::clamp(budget, 0, maxBudget))
{
}

int QcPrecipitationField::selectedBudget()
{
    bool ok = false;
    const int wanted = qEnvironmentVariableIntValue("QTCRAFT_WEATHER_PARTICLES", &ok);
    return ok ? std::clamp(wanted, 0, maxBudget) : defaultBudget;
}

void QcPrecipitationField::ensureTable(const QcClientWorld &world)
{
    if (m_tableContent != &world.content()) {
        m_table = std::make_shared<const QcPrecipitationTable>(world.content());
        m_tableContent = &world.content();
        setColumnTops({});
    }
}

int QcPrecipitationField::columnTop(const QcClientWorld &world, int x, int z)
{
    ensureTable(world);
    const quint64 key = columnKey(x, z);
    if (const auto it = columnTops().constFind(key); it != columnTops().constEnd()) {
        return *it;
    }

    const QcBlockPos column{x, 0, z};
    const std::shared_ptr<const QcChunk> chunk = world.chunk(column.chunk());
    const int top = chunk ? m_table->top(*chunk, column.localX(), column.localZ()) : QcWorld::worldHeight;
    // Taken out and put back, so the cache is not shared and grows in place.
    QHash<quint64, int> tops = columnTops();
    setColumnTops({});
    tops.insert(key, top);
    setColumnTops(std::move(tops));
    return top;
}

std::optional<QcPrecipitationField::Particle> QcPrecipitationField::spawn(const QcClientWorld &world, const QcClientWeather &weather,
                                                                          const QcVec3 &eye, bool anywhere)
{
    const double ceiling = eye.y + reachUp;
    for (int attempt = 0; attempt < spawnAttempts; ++attempt) {
        const int x = static_cast<int>(std::floor(eye.x)) + random().bounded(-radius, radius + 1);
        const int z = static_cast<int>(std::floor(eye.z)) + random().bounded(-radius, radius + 1);
        const double floor = std::max(static_cast<double>(columnTop(world, x, z) + 1), eye.y - reachDown);
        if (floor >= ceiling) {
            continue;
        }

        const double y = anywhere ? floor + random().generateDouble() * (ceiling - floor) : ceiling - random().generateDouble();
        const QcPrecipitation falling = weather.precipitationAt(static_cast<int>(std::floor(y)));
        if (falling == QcPrecipitation::None) {
            return std::nullopt;
        }
        const QcVec3 position{x + random().generateDouble(), std::max(y, floor), z + random().generateDouble()};
        return Particle{position, falling == QcPrecipitation::Snow, static_cast<float>(random().generateDouble() * 2.0 * std::numbers::pi)};
    }
    return std::nullopt;
}

bool QcPrecipitationField::belowTop(const QcClientWorld &world, const QcVec3 &position)
{
    return position.y < columnTop(world, static_cast<int>(std::floor(position.x)), static_cast<int>(std::floor(position.z))) + 1;
}

QcPrecipitationField::Carried QcPrecipitationField::carried(const QcClientWorld &world, const QcClientWeather &weather, Particle particle,
                                                            const QcVec3 &eye)
{
    // Sideways it keeps its height, up or down its column; either way it lands on the far side of
    // the box, where the moving eye has left a gap (decision E-1445).
    QcVec3 offset = particle.position - eye;
    const bool across = std::abs(offset.x) > roam || std::abs(offset.z) > roam;
    const bool along = offset.y < -reachDown || offset.y > reachUp;
    if (!across && !along) {
        return {particle, belowTop(world, particle.position) ? Fate::Landed : Fate::Falls};
    }

    offset.x = wrapped(offset.x, -roam, 2.0 * roam);
    offset.z = wrapped(offset.z, -roam, 2.0 * roam);
    offset.y = wrapped(offset.y, -reachDown, reachDown + reachUp);
    particle.position = eye + offset;
    const QcPrecipitation falling = along ? weather.precipitationAt(static_cast<int>(std::floor(particle.position.y)))
                                          : (particle.snow ? QcPrecipitation::Snow : QcPrecipitation::Rain);
    particle.snow = falling == QcPrecipitation::Snow;
    const bool open = falling != QcPrecipitation::None && !belowTop(world, particle.position);
    return {particle, open ? Fate::Falls : Fate::Covered};
}

void QcPrecipitationField::update(const QcClientWorld &world, const QcClientWeather &weather, const QcVec3 &eye, double seconds)
{
    const double dt = std::clamp(seconds, 0.0, 0.1);
    m_time += dt;
    setSinceRefresh(sinceRefresh() + dt);
    if (sinceRefresh() >= columnRefreshSeconds) {
        setColumnTops({});
        setSinceRefresh(0.0);
    }

    // Particles that landed start again at the top, those that wrapped into a covered column
    // anywhere; new ones (a shower beginning, the strength growing) anywhere in the box, so slow
    // snow does not begin as one falling layer.
    const auto wanted = static_cast<qsizetype>(std::lround(static_cast<double>(m_budget) * std::clamp(static_cast<double>(weather.rain()), 0.0, 1.0)));
    // Taken out and put back, so the list is not shared: moved and compacted in place.
    QList<Particle> falling = particles();
    setParticles({});
    for (qsizetype i = 0; i < falling.size();) {
        Particle &particle = falling[i];
        const Carried next = carried(world, weather, fallen(particle, m_time, dt), eye);
        if (next.fate == Fate::Falls) {
            particle = next.particle;
            ++i;
            continue;
        }

        const bool anywhere = next.fate == Fate::Covered;
        if (const std::optional<Particle> fresh = falling.size() <= wanted ? spawn(world, weather, eye, anywhere) : std::nullopt) {
            particle = *fresh;
            ++i;
        } else {
            // The last particle takes this place (not yet moved this frame), so removing costs O(1).
            particle = falling.constLast();
            falling.removeLast();
        }
    }

    for (qsizetype added = 0; falling.size() < wanted && added < m_budget / 8 + 1; ++added) {
        if (const std::optional<Particle> next = spawn(world, weather, eye, true)) {
            falling.append(*next);
        }
    }
    setParticles(std::move(falling));
}

QcPrecipitationDrop QcPrecipitationField::dropOf(const Particle &particle, float strength, const QcVec3 &origin)
{
    const float shown = std::clamp(strength, 0.0f, 1.0f);
    const QcVec3 p = particle.position - origin;
    const auto alpha = static_cast<quint8>(particle.snow ? shown * 190.0f + 40.0f : shown * 150.0f + 40.0f);
    return {static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z), static_cast<quint8>(particle.snow ? 1 : 0), alpha, 0, 0};
}
