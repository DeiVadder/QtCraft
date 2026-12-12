// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

/*! \brief A block that bodies sink into (powder snow, decision E-1505; JSON \c {"sinks"} of a
    block that is neither solid nor liquid), as the role model's PowderSnowBlock: a body inside
    moves at \c {speed} of its walking speed and sinks no faster than \c {sinkSpeed}; a body that
    treads on such blocks (QcPhysics::Steering::treads: leather boots, some small creatures)
    stands on their top as on a full block unless it sneaks, and climbs out at \c {climbSpeed}
    when it jumps or walks into a wall inside. A body inside gathers no fall.

    The movement values reach the client (its prediction steps the same physics); \c {freezes}
    and \c {bucket} stay on the server. */
struct QcSinkingDefinition
{
    /*! Highest values of \c {sinkSpeed} and \c {climbSpeed} in m/s. \qcshared */
    static constexpr double maxSinkSpeed = 20.0;
    static constexpr double maxClimbSpeed = 20.0;

    /*! Factor of the walking speed inside (\c {"speed"}, 0.05 to 1). */
    double speed = 1.0;
    /*! Fastest sinking in m/s (\c {"sink"}, 0.1 to maxSinkSpeed); 0 for a block that bodies do
        not sink into. */
    double sinkSpeed = 0.0;
    /*! Upward speed in m/s of a body that treads on the block and climbs out of it (\c {"climb"},
        0 to maxClimbSpeed). */
    double climbSpeed = 0.0;
    /*! Bodies inside freeze (\c {"freezes"}, QcFrost). Server side only. */
    bool freezes = false;
    /*! The item an empty bucket takes the block into (\c {"bucket"}: the powder snow bucket);
        empty for none. Server side only. */
    QString bucket;

    /*! Returns whether bodies sink into the block. */
    [[nodiscard]] bool sinks() const { return sinkSpeed > 0.0; }

    bool operator==(const QcSinkingDefinition &) const = default;
};
