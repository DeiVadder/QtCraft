// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/flight/QcFlightTrackParser.h"

#include "common/content/registry/QcJsonFieldReader.h"
#include "common/world/QcGeneratorVersion.h"
#include "common/world/QcViewDistance.h"

#include <QJsonArray>

#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// Beyond the world's bound in blocks nothing is generated (decision E-883).
constexpr double maxCoordinate = 3.0e7;
// The largest seed a JSON number holds exactly.
constexpr double maxSeed = 9.0e15;

// The numbers of the list at `key` (`count` of them), or none when the key is missing; a list of
// another length or with other values fails.
std::optional<QList<double>> numbers(QcJsonFieldReader &reader, const QString &key, qsizetype count)
{
    const QJsonValue value = reader.json.value(key);
    if (value.isUndefined()) {
        return std::nullopt;
    }
    const QJsonArray array = value.toArray();
    QList<double> result;
    for (const auto &entry : array) {
        const double number = entry.toDouble(std::nan(""));
        if (!entry.isDouble() || !std::isfinite(number) || std::abs(number) > maxCoordinate) {
            break;
        }
        result.append(number);
    }
    if (!value.isArray() || array.size() != count || result.size() != count) {
        reader.fail(u"'%1' must be a list of %2 numbers"_s.arg(key).arg(count));
        return std::nullopt;
    }
    return result;
}

std::optional<QcVec3> point(QcJsonFieldReader &reader, const QString &key)
{
    const std::optional<QList<double>> values = numbers(reader, key, 3);
    return values ? std::optional<QcVec3>(QcVec3{(*values)[0], (*values)[1], (*values)[2]}) : std::nullopt;
}

// A [yaw, pitch] list; the pitch from -90 to 90 degrees.
std::optional<QcFlightLook> look(QcJsonFieldReader &reader, const QString &key)
{
    const std::optional<QList<double>> values = numbers(reader, key, 2);
    if (values && std::abs((*values)[1]) > 90.0) {
        reader.fail(u"the pitch of '%1' must be from -90 to 90 degrees"_s.arg(key));
    }
    return values ? std::optional<QcFlightLook>(QcFlightLook{(*values)[0], (*values)[1]}) : std::nullopt;
}

// The time of a waypoint: given, or from the speed along the straight line from the one before.
// The first waypoint is the start at 0 s; a speed there has no line to give a time to.
double waypointTime(QcJsonFieldReader &reader, const QcFlightWaypoint *previous, const QcVec3 &position)
{
    const bool timed = reader.json.contains(u"time"_s);
    if (previous == nullptr) {
        if (reader.json.contains(u"speed"_s)) {
            reader.fail(u"the first waypoint starts at 'time' 0 and takes no 'speed'"_s);
        }
        return reader.number(u"time"_s, 0.0, 0.0, 0.0);
    }
    if (timed) {
        return reader.number(u"time"_s, 0.0, 0.0, QcFlightTrackParser::maxDuration);
    }
    const double speed = reader.number(u"speed"_s, 0.0, 0.01, QcFlightTrackParser::maxSpeed);
    if (speed <= 0.0) {
        reader.fail(u"needs 'time' or 'speed'"_s);
        return 0.0;
    }
    return previous->time + (position - previous->position).length() / speed;
}

QcFlightWaypoint parseWaypoint(const QJsonObject &json, const QString &context, const QcFlightWaypoint *previous, QcJsonFieldReader &track)
{
    QcJsonFieldReader reader{json, context, {}};
    reader.warnUnknownKeys({u"time", u"speed", u"position", u"look", u"lookAt", u"fov", u"distance", u"orbit"});
    QcFlightWaypoint waypoint;
    if (const std::optional<QcVec3> position = point(reader, u"position"_s)) {
        waypoint.position = *position;
    } else {
        reader.fail(u"needs a 'position' [x, y, z]"_s);
    }
    waypoint.time = waypointTime(reader, previous, waypoint.position);
    if (previous && waypoint.time <= previous->time) {
        reader.fail(u"'time' must be later than that of the waypoint before"_s);
    }
    waypoint.look = look(reader, u"look"_s);
    waypoint.lookAt = point(reader, u"lookAt"_s);
    if (waypoint.look && waypoint.lookAt) {
        reader.fail(u"takes 'look' or 'lookAt', not both"_s);
    }
    using namespace QcFlightTrackParser;
    // The values a waypoint leaves out are those of the one before.
    const QcFlightWaypoint inherited = previous ? *previous : QcFlightWaypoint{};
    waypoint.fieldOfView = reader.number(u"fov"_s, inherited.fieldOfView, minFieldOfView, maxFieldOfView);
    waypoint.distance = reader.number(u"distance"_s, inherited.distance, minDistance, maxDistance);
    waypoint.orbit = look(reader, u"orbit"_s).value_or(inherited.orbit);
    track.adopt(reader);
    return waypoint;
}

// The versions of the generators of `dimension` (decision E-979): the nether's and the end's own
// series, the overworld's for every other dimension.
QcGeneratorVersion::Series seriesOf(const QString &dimension)
{
    if (dimension == u"qtcraft:nether"_s) {
        return QcGeneratorVersion::nether;
    }
    return dimension == u"qtcraft:end"_s ? QcGeneratorVersion::end : QcGeneratorVersion::overworld;
}

// The generator version, which a track must name: only a frozen one of the dimension's series gives
// the same world in every later release (decisions E-922, E-1290).
int generatorVersion(QcJsonFieldReader &reader, const QString &dimension)
{
    const QcGeneratorVersion::Series series = seriesOf(dimension);
    if (!reader.json.contains(u"version"_s)) {
        reader.fail(u"needs the generator 'version' of its world"_s);
        return 0;
    }
    if (series.lastFrozen < series.oldest) {
        reader.fail(u"'version': the generator of %1 has no frozen version yet"_s.arg(dimension));
        return 0;
    }
    return reader.integer(u"version"_s, series.lastFrozen, series.oldest, series.lastFrozen);
}

// `world` with what it is made from: generator, prepared world, version and seed; none of them in
// the world the player is in (decision E-1667).
QcFlightWorld parseMaking(QcJsonFieldReader &reader, QcFlightWorld world)
{
    if (world.current) {
        if (reader.json.contains(u"generator"_s) || reader.json.contains(u"prepared"_s) || reader.json.contains(u"version"_s)
            || reader.json.contains(u"seed"_s)) {
            reader.fail(u"a 'current' world has no 'generator', 'prepared', 'version' or 'seed'"_s);
        }
        return world;
    }
    world.generator = reader.string(u"generator"_s, world.generator);
    world.prepared = reader.string(u"prepared"_s);
    world.generatorVersion = generatorVersion(reader, world.dimension);
    const double seed = reader.number(u"seed"_s, 0.0, -maxSeed, maxSeed);
    if (seed != std::floor(seed)) {
        reader.fail(u"'seed' must be a whole number"_s);
    }
    world.seed = static_cast<qint64>(seed);
    if (world.generator.isEmpty() && world.prepared.isEmpty()) {
        reader.fail(u"needs a 'generator' or a 'prepared' world"_s);
    }
    return world;
}

QcFlightWorld parseWorld(QcJsonFieldReader &reader)
{
    reader.warnUnknownKeys({u"current", u"generator", u"version", u"seed", u"prepared", u"dimension", u"timeOfDay", u"weather", u"viewDistance"});
    QcFlightWorld world;
    world.current = reader.boolean(u"current"_s, false);
    world.dimension = reader.name(u"dimension"_s, u"qtcraft"_s, world.dimension);
    world = parseMaking(reader, world);
    world.timeOfDay = reader.number(u"timeOfDay"_s, world.timeOfDay, 0.0, 1.0);
    const std::optional<QcWeatherKind> weather = QcWeather::parse(reader.string(u"weather"_s, u"clear"_s));
    if (!weather) {
        reader.fail(u"'weather' must be clear, rain or thunder"_s);
    }
    world.weather = weather.value_or(QcWeatherKind::Clear);
    // No more than a player can set: the flight shows what the game shows (decision E-1290).
    world.viewDistance = reader.integer(u"viewDistance"_s, world.viewDistance, QcViewDistance::shortest, QcViewDistance::longest);
    return world;
}

// Where the game shows the track `json` as scenery (decision E-1666): the menu needs a world of its
// own, the credits fly where the player waits (decision E-1667).
QList<QcFlightScenery> parseScenery(const QJsonObject &json, const QcFlightWorld &world, QcJsonFieldReader &reader)
{
    QList<QcFlightScenery> scenery;
    const QJsonValue value = json.value(u"scenery"_s);
    if (value.isUndefined()) {
        return scenery;
    }
    const QJsonArray names = value.toArray();
    for (const QJsonValueConstRef entry : names) {
        const QString name = entry.toString();
        if (name == u"menu"_s && !world.current) {
            scenery.append(QcFlightScenery::Menu);
        } else if (name == u"credits"_s && world.current) {
            scenery.append(QcFlightScenery::Credits);
        } else {
            reader.fail(u"'scenery' lists \"menu\" (a world of its own) and \"credits\" (a 'current' world)"_s);
            break;
        }
    }
    if (!value.isArray()) {
        reader.fail(u"'scenery' must be a list"_s);
    }
    return scenery;
}

// The waypoints of the track `json`; the reader fails at the first broken one.
QList<QcFlightWaypoint> parseWaypoints(const QJsonObject &json, QcJsonFieldReader &reader)
{
    const QJsonArray list = json.value(u"waypoints"_s).toArray();
    QList<QcFlightWaypoint> waypoints;
    if (list.size() < 2 || list.size() > QcFlightTrack::maxWaypoints) {
        reader.fail(u"'waypoints' must be a list of 2 to %1 waypoints"_s.arg(QcFlightTrack::maxWaypoints));
        return waypoints;
    }
    for (qsizetype i = 0; i < list.size() && reader.ok(); ++i) {
        if (!list[i].isObject()) {
            reader.fail(u"waypoint %1 must be an object"_s.arg(i));
            break;
        }
        const QcFlightWaypoint *previous = waypoints.isEmpty() ? nullptr : &waypoints.last();
        const QcFlightWaypoint waypoint = parseWaypoint(list[i].toObject(), u"%1 waypoint %2"_s.arg(reader.context).arg(i), previous, reader);
        waypoints.append(waypoint);
    }
    if (reader.ok() && waypoints.last().time > QcFlightTrackParser::maxDuration) {
        reader.fail(u"lasts longer than %1 s"_s.arg(QcFlightTrackParser::maxDuration));
    }
    return waypoints;
}

} // namespace

namespace QcFlightTrackParser {

QcResult<QcFlightTrack> parseFlight(const QJsonObject &json, const QString &packNamespace)
{
    QcJsonFieldReader reader{json, u"flight"_s, {}};
    reader.warnUnknownKeys({u"name", u"world", u"preloadSeconds", u"scenery", u"waypoints"});
    QcFlightTrack track;
    track.name = reader.name(u"name"_s, packNamespace);
    if (track.name.isEmpty()) {
        return qcError(reader.ok() ? u"flight: needs a 'name'"_s : reader.error);
    }

    reader.context = u"flight '%1'"_s.arg(track.name);
    if (!json.value(u"world"_s).isObject()) {
        reader.fail(u"needs a 'world' object"_s);
    }
    reader.nestedObject(u"world"_s, [&track](const QJsonObject &, QcJsonFieldReader &nested) { track.world = parseWorld(nested); });
    track.preloadSeconds = reader.number(u"preloadSeconds"_s, track.preloadSeconds, 0.0, 60.0);
    if (reader.ok()) {
        track.scenery = parseScenery(json, track.world, reader);
    }
    if (reader.ok()) {
        track.waypoints = parseWaypoints(json, reader);
    }
    if (!reader.ok()) {
        return qcError(reader.error);
    }
    return track;
}

} // namespace QcFlightTrackParser
