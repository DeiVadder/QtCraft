// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"

#include <optional>

/*! \brief What a bee keeps with the world (QcEntityCodec::Component::Bee, decision E-1281): its
    hive, whether it carries pollen, whether it stung (and so dies soon), the crops it made grow
    since its last flower (at most QcBeeRules::maxCropsGrown) and the ticks it still stays out of a
    hive. \qcfields */
struct QcBeeRecord
{
    std::optional<QcBlockPos> hive;
    bool pollen = false;
    bool stung = false;
    int cropsGrown = 0;
    int stayOutTicks = 0;

    bool operator==(const QcBeeRecord &) const = default;
};

/*! \brief What a bee (QcMobDefinition::Ai::Bee, decision E-1280) keeps between ticks beyond its
    record: the flower it pollinates and the ticks it spent there, the ticks on its way home and
    since it stung, the ticks without pollen since it left its hive, when it looks for a hive or a
    flower again, the height its brain flies at, and what QcServerBees does for it after the tick:
    take it into its hive (\c {entering}), let it die of its sting (\c {dies}) or grow the crop at
    \c {grows}. Not saved beyond QcBeeRecord. \qcfields */
struct QcBeeState : QcBeeRecord
{
    std::optional<QcBlockPos> flower;
    int pollinateTicks = 0;
    int travelTicks = 0;
    int stingTicks = 0;
    int ticksWithoutPollen = 0;
    int hiveSearchCooldown = 0;
    int flowerSearchCooldown = 0;
    std::optional<double> feetY;
    bool entering = false;
    bool dies = false;
    std::optional<QcBlockPos> grows;

    /*! Returns what of it is saved. */
    QcBeeRecord record() const { return static_cast<const QcBeeRecord &>(*this); }
    /*! Takes \a saved back from a save (a bee loaded again, or one that comes out of its hive). */
    void restore(const QcBeeRecord &saved) { static_cast<QcBeeRecord &>(*this) = saved; }
};
