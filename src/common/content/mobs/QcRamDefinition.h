// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcCreatureKindId.h"

#include <QString>

#include <optional>

/*! \brief A creature that rams (the goat, decision E-1506; QcMobDefinition::Ai::Rammer), from its
    data (\c {"ram"}), as the role model's goat (GoatAi: PrepareRamNearestTarget, RamTarget).

    After a pause drawn evenly between \c {minSeconds} and \c {maxSeconds} it picks the nearest
    player or creature of another kind it sees between \c {minDistance} and \c {maxDistance},
    stands facing it for \c {prepareSeconds} and then charges straight at where it stood at
    \c {speed} for at most \c {chargeSeconds}. A charge that meets the target deals the kind's
    attack damage (half from a young one) and pushes it away with \c {knockback} times a blow's
    push (\c {youngKnockback} from a young one); one that runs into a block whose item carries
    \c {hornTag} breaks off one of its two horns as \c {horn}. Server side only. */
struct QcRamDefinition
{
    /*! Seconds between two rams (\c {"minSeconds"}, \c {"maxSeconds"}, 0.5 to 3600). \qcshared */
    double minSeconds = 30.0;
    double maxSeconds = 300.0;
    /*! Distances of a target in metres (\c {"minDistance"}, \c {"maxDistance"}, 0.5 to 32).
        \qcshared */
    double minDistance = 4.0;
    double maxDistance = 7.0;
    /*! Seconds it stands facing its target before the charge (\c {"prepareSeconds"}, 0 to 10). */
    double prepareSeconds = 1.0;
    /*! Speed of the charge in m/s (\c {"speed"}, 0.5 to 30). */
    double speed = 6.0;
    /*! Longest charge in seconds (\c {"chargeSeconds"}, 0.1 to 10). */
    double chargeSeconds = 2.0;
    /*! Times a blow's push of a hit from a grown one and from a young one (\c {"knockback"},
        \c {"youngKnockback"}, 0 to 10). \qcshared */
    double knockback = 2.5;
    double youngKnockback = 1.0;
    /*! The item a horn breaks off as (\c {"horn"}); empty for none. */
    QString horn;
    /*! The item tag of the blocks a horn breaks on (\c {"hornTag"}). */
    QString hornTag;
    /*! Sounds of the start of a charge, of a hit and of a horn breaking off (\c {"prepareSound"},
        \c {"impactSound"}, \c {"hornSound"}); empty names are silent. \qcshared */
    QString prepareSound;
    QString impactSound;
    QString hornSound;

    bool operator==(const QcRamDefinition &) const = default;
};

/*! \brief A creature that leaps far now and then (the goat, decision E-1506), from its data
    (\c {"leap"}), as the role model's LongJumpToRandomPos: after a pause drawn evenly between
    \c {minSeconds} and \c {maxSeconds} it jumps from the ground to a place where it can stand
    within \c {width} blocks across and \c {height} blocks up or down, along a free arc. Server
    side only. */
struct QcLeapDefinition
{
    /*! Seconds between two leaps (\c {"minSeconds"}, \c {"maxSeconds"}, 0.5 to 3600). \qcshared */
    double minSeconds = 30.0;
    double maxSeconds = 60.0;
    /*! Reach of a leap in blocks across and up or down (\c {"width"}, \c {"height"}, 1 to 8).
        \qcshared */
    int width = 5;
    int height = 5;
    /*! The sound of the leap (\c {"sound"}); empty for none. */
    QString sound;

    bool operator==(const QcLeapDefinition &) const = default;
};

/*! \brief A variant of another creature kind (the screaming goat of the goat, decision E-1507),
    from its data (\c {"variantOf": {"kind", "chance"}}): a creature of the kind \c {of} that comes
    by itself or is born becomes one of this kind with \c {chance}; both kinds breed with each
    other, and their young ones are of the kind \c {of}. Server side only. */
struct QcMobVariant
{
    /*! The qualified name of the kind it is a variant of (\c {"kind"}); empty for none. */
    QString of;
    /*! The kind of \c {of}, resolved when the content is finished (QcContentRegistry::finish). */
    std::optional<QcCreatureKindId> ofKind;
    /*! The share of the creatures of \c {of} that come as this kind (\c {"chance"}, 0 to 1). */
    double chance = 0.0;

    bool operator==(const QcMobVariant &) const = default;
};
