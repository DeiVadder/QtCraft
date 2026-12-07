// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcVec3.h"

#include <QLatin1StringView>
#include <QList>

/*! \brief The numbers of bees, nests and hives (decisions E-1280 to E-1284), those of the role
    model (Java 1.21) in game ticks and blocks unless named otherwise; the list of old and new
    values with their sources is in docs/Entscheidungen.md (E-1280). */
namespace QcBeeRules {

/*! The tag of the blocks bees pollinate, follow in a hand and breed with (the role model's
    \c {flowers}). */
inline constexpr QLatin1StringView flowerTag("qtcraft:flowers");
/*! The name of a hive's honey property. */
inline constexpr QLatin1StringView honeyProperty("honey_level");
/*! The items a full hive gives: honeycombs to shears, a honey bottle for a glass bottle.
    \qcshared */
inline constexpr QLatin1StringView honeycombItem("qtcraft:honeycomb");
inline constexpr QLatin1StringView honeyBottleItem("qtcraft:honey_bottle");

/*! Ticks a bee with pollen stays in its hive at least (MIN_OCCUPATION_TICKS_NECTAR). */
inline constexpr int minTicksWithPollen = 2400;
/*! Ticks a bee without pollen stays in its hive at least (MIN_OCCUPATION_TICKS_NECTARLESS). */
inline constexpr int minTicksWithoutPollen = 600;
/*! Ticks a bee hovers at a flower before it carries pollen (MIN_POLLINATION_TICKS). */
inline constexpr int pollinateTicks = 400;
/*! Ticks a bee gives a flower at most before it looks for another one. */
inline constexpr int pollinateGiveUpTicks = 600;
/*! A bee looks for flowers within this many blocks of it (BeePollinateGoal). */
inline constexpr int flowerRange = 5;
/*! Least and most ticks until a bee looks again after it found no flower. \qcshared */
inline constexpr int flowerSearchMinTicks = 20;
inline constexpr int flowerSearchMaxTicks = 60;
/*! A bee without a hive looks for one with room within this many blocks (the hive search
    radius) every hiveSearchTicks ticks. \qcshared */
inline constexpr int hiveRange = 20;
inline constexpr int hiveSearchTicks = 200;
/*! A bee this close to the middle of its hive goes in (BeeEnterHiveGoal). */
inline constexpr double enterDistance = 2.0;
/*! A bee that cannot reach its hive in this many ticks forgets it (MAX_TRAVELLING_TICKS). */
inline constexpr int maxTravelTicks = 2400;
/*! A hive farther than this many blocks is too far: the bee forgets it. */
inline constexpr double tooFarAway = 32.0;
/*! A bee without pollen goes home after this many ticks out
    (TICKS_WITHOUT_NECTAR_BEFORE_GOING_HOME). */
inline constexpr int withoutPollenTicks = 3600;
/*! Ticks a bee stays out after a calm emergency release or a full hive (STAY_OUT). */
inline constexpr int stayOutTicks = 400;
/*! A bee wanders within this many blocks of where it is, back towards a hive farther than
    homeRadius (BeeWanderGoal). \qcshared */
inline constexpr double wanderRange = 8.0;
inline constexpr double homeRadius = 22.0;
/*! Least and most seconds an angry bee stays angry (PERSISTENT_ANGER_TIME, 20 to 39 s).
    \qcshared */
inline constexpr int angerMinSeconds = 20;
inline constexpr int angerMaxSeconds = 39;
/*! A bee that stung dies by chance within this many ticks (the chance rises every 5 ticks).
    \qcshared */
inline constexpr int stingDeathTicks = 1200;
inline constexpr int stingDeathCheck = 5;
/*! A bee with pollen grows at most this many crops before it needs a flower again, with a
    chance of 1 in cropGrowOdds per tick over a crop up to cropGrowDepth blocks below it.
    \qcshared */
inline constexpr int maxCropsGrown = 10;
inline constexpr int cropGrowOdds = 30;
inline constexpr int cropGrowDepth = 2;
/*! A player who breaks or harvests a hive without smoke angers the bees around it within this
    many blocks sideways and up or down (angerNearbyBees: inflate(8, 6, 8)). \qcshared */
inline constexpr double swarmReach = 8.0;
inline constexpr double swarmHeight = 6.0;
/*! Bees that come out of a hive in a hurry (broken or harvested without smoke) turn on the player
    who did it when he is within this many blocks of them (emptyAllLivingFromHive). */
inline constexpr double releaseAngerReach = 4.0;
/*! A lit campfire at most this many blocks below a hive calms it (CampfireBlock::isSmokeyPos). */
inline constexpr int smokeReach = 5;
/*! A bee follows a player holding a flower within this many blocks, up to followDistance
    from him (TemptGoal). \qcshared */
inline constexpr double followRange = 10.0;
inline constexpr double followDistance = 2.5;
/*! The honeycombs shears take from a full hive (honey level QcHiveData::maxHoney). */
inline constexpr int combsPerHarvest = 3;
/*! The chance that a bee with pollen raises the honey level by two instead of one. */
inline constexpr double doubleHoneyChance = 0.01;
/*! Least and most bees in a nest the world generator grows (BeehiveDecorator: 2 + 0..1).
    \qcshared */
inline constexpr int wildBeesMin = 2;
inline constexpr int wildBeesMax = 3;

/*! Returns the middle of the cell \a pos: where bees fly to a hive or flower and measure from. */
[[nodiscard]] inline QcVec3 middleOf(QcBlockPos pos)
{
    return {pos.x + 0.5, pos.y + 0.5, pos.z + 0.5};
}

/*! Returns the offsets from -\a horizontal to \a horizontal in x and z and from -\a vertical
    to \a vertical in y, in the order dy, dz, dx (the order bees and growing trees look for
    flowers in). */
[[nodiscard]] inline QList<QcBlockPos> offsetsWithin(int horizontal, int vertical)
{
    QList<QcBlockPos> offsets;
    offsets.reserve(static_cast<qsizetype>(2 * horizontal + 1) * (2 * horizontal + 1) * (2 * vertical + 1));
    for (int dy = -vertical; dy <= vertical; ++dy) {
        for (int dz = -horizontal; dz <= horizontal; ++dz) {
            for (int dx = -horizontal; dx <= horizontal; ++dx) {
                offsets.append({dx, dy, dz});
            }
        }
    }
    return offsets;
}

} // namespace QcBeeRules
