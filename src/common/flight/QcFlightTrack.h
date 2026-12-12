// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"
#include "common/world/QcWeather.h"

#include <QList>
#include <QString>

#include <functional>
#include <optional>
#include <ranges>

/*! \brief A view direction in degrees (decision E-1290): \c {yaw} about the vertical (0 looks
    north along -z, 90 east) and \c {pitch} up (positive) or down. \qcfields */
struct QcFlightLook // NOLINT(qc-duplicate-struct): a view direction in the world, not the head angles against the body of QcPreviewPose::Gaze
{
    double yaw = 0.0;
    double pitch = 0.0;
};

/*! \brief One waypoint of a camera flight (flights/<name>.json "waypoints", decision E-1290).

    The flight passes the waypoint's \c {position} at its \c {time}; between waypoints every value
    is smoothed as a spline over time (QcFlightSpline). */
struct QcFlightWaypoint
{
    /*! Seconds since the start of the flight; strictly increasing from 0 along the track. */
    double time = 0.0;
    /*! Where the eye of the figure is, in blocks. */
    QcVec3 position;
    /*! The view direction (JSON \c {"look": [yaw, pitch]}); with neither \c {look} nor
        \c {lookAt} the view follows the track. */
    std::optional<QcFlightLook> look;
    /*! A point to look at (JSON \c {"lookAt": [x, y, z]}), instead of \c {look}. */
    std::optional<QcVec3> lookAt;
    /*! The field of view in degrees (JSON \c {"fov"}). */
    double fieldOfView = 70.0;
    /*! Metres between the figure's eye and the camera of the third person (JSON
        \c {"distance"}). */
    double distance = 4.0;
    /*! The third person's camera against the view (JSON \c {"orbit": [yaw, pitch]}): turned by
        \c {yaw} to the right and raised by \c {pitch} above the figure, looking at it. */
    QcFlightLook orbit{0.0, 15.0};
};

/*! \brief Where the game shows a camera flight as scenery besides the benchmark (decision
    E-1666): behind the main menu or behind the credits. */
enum class QcFlightScenery : quint8 {
    /*! Behind the main menu, in an unsaved world of its own (\c {"menu"}). */
    Menu,
    /*! Behind the credits, in the world the player waits in (\c {"credits"}). */
    Credits,
};

/*! \brief The world a camera flight runs in (flights/<name>.json "world", decision E-1290). */
struct QcFlightWorld
{
    /*! The flight runs in the world the player is in (\c {"current"}, decision E-1667): no world
        is made for it, generator, version and seed are not used. The credits fly such a track
        where the player waits; the benchmark and --flight refuse it. */
    bool current = false;
    /*! The world generator (QcWorldGenerators: "terrain", "flat", "void", "showcase"). */
    QString generator = QStringLiteral("terrain");
    /*! The frozen generator version of the dimension's series (QcGeneratorVersion: overworld,
        nether, end; required in the JSON, decisions E-922, E-1296), so the world stays the same
        over releases. */
    int generatorVersion = 1;
    /*! The world's seed. */
    qint64 seed = 0;
    /*! The prepared world built at the start instead of a generated one ("horde", "machines":
        generator "benchmark" of QcWorldGenerators, decision E-1331); empty for a generated world.
        A prepared world is built by the current code, its version and seed are not used. */
    QString prepared;
    /*! The dimension the flight runs in. */
    QString dimension = QStringLiteral("qtcraft:overworld");
    /*! The time of day as the phase of QcDayCycle (0 sunrise, 0.25 noon, 0.5 sunset); it stands
        still during the flight. */
    double timeOfDay = 0.15;
    /*! The weather; it stays during the flight. */
    QcWeatherKind weather = QcWeatherKind::Clear;
    /*! The view distance in chunks, at most what a player can set (QcViewDistance). */
    int viewDistance = 8;
};

/*! \brief A camera flight (flights/<name>.json, decision E-1290): the world, the waypoints and how
    far ahead the server loads chunks along the track.

    The game reads the tracks of its own content (they are not synchronised with a server's): the
    world spec decides the world before one runs. */
struct QcFlightTrack
{
    /*! The most waypoints of a track. */
    static constexpr qsizetype maxWaypoints = 256;

    /*! The qualified name ("qtcraft:overworld_tour"). */
    QString name;
    /*! The world the flight runs in. */
    QcFlightWorld world;
    /*! The waypoints, at least two, by increasing time. */
    QList<QcFlightWaypoint> waypoints;
    /*! Seconds of the track ahead of the figure whose chunks the server loads (decision E-1293). */
    double preloadSeconds = 6.0;
    /*! Where the game shows the track as scenery (\c {"scenery"}, decision E-1666); none for a
        track of the benchmark only. */
    QList<QcFlightScenery> scenery;

    /*! Returns the seconds of the whole flight: the time of the last waypoint. */
    [[nodiscard]] double duration() const { return waypoints.isEmpty() ? 0.0 : waypoints.last().time; }
};

/*! Returns the track of \a flights the game shows as \a scenery: the last one that names it and
    that \a usable accepts (all without it), so that a mod's track takes the place of the base
    game's and one the game cannot fly is passed over (decision E-1666); null when none does. */
[[nodiscard]] inline const QcFlightTrack *qcSceneryTrack(const QList<QcFlightTrack> &flights, QcFlightScenery scenery,
                                                         const std::function<bool(const QcFlightTrack &)> &usable = {})
{
    for (const QcFlightTrack &track : std::views::reverse(flights)) {
        if (track.scenery.contains(scenery) && (!usable || usable(track))) {
            return &track;
        }
    }
    return nullptr;
}
