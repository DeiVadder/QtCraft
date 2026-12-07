// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/effects/QcPotionDefinition.h"
#include "common/content/items/QcHitEffect.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <optional>

/*! \brief How a projectile that seeks a structure flies (\c {"seek"} of a projectile, decision
    E-1200; a shade eye, the role model's eye of ender).

    Thrown, it aims at the nearest structure of its kind, or at a point \c {reach} blocks towards
    it and \c {rise} blocks above its start when the structure is further; it flies there through
    blocks and bodies alike (QcSeekFlight) until its flightSeconds end, then plays \c {sound} and
    drops as its item with \c {keepChance}, else breaks with \c {breakSound}. A throw that finds
    no such structure (another dimension) does not leave the hand. */
struct QcSeekDefinition
{
    /*! The word /locate takes for the structure (\c {"structure"}, required). */
    QString structure;
    /*! Horizontal blocks it aims ahead at most (\c {"reach"}, 1 to 64). */
    double reach = 12.0;
    /*! Blocks above its start it aims at when the structure is beyond reach (\c {"rise"}, 0 to
        32). */
    double rise = 8.0;
    /*! The chance it drops as its item at the end of its flight (\c {"keepChance"}, 0 to 1). */
    double keepChance = 0.8;
    /*! Sound keys at the end of the flight, and when it breaks (\c {"sound"},
        \c {"breakSound"}); empty for none. \qcshared */
    QString sound;
    QString breakSound;

    bool operator==(const QcSeekDefinition &) const = default;
};

/*! \brief How a projectile lingers as a cloud where it rests (\c {"linger"} of a projectile,
    decisions E-1233, E-1401; the shade dragon's breath and the lingering potions, the role
    model's area effect cloud).

    It does not move or hit. For \c {waitSeconds} it only shows; then for \c {seconds} its
    radius changes from \c {radius} by \c {growth} metres a second, and every living body (but
    its shooter when it \c {sparesShooter}) whose feet lie within the radius sideways and whose
    box reaches into the \c {height} above its centre gets its \c {effects}, each body at most
    every \c {reapplySeconds}: a lasting effect for its \c {seconds} (at least one tick), an
    instant one at \c {strength}. A look that reached a body changes the radius by
    \c {radiusOnUse}. A glass bottle used near a cloud with a \c {bottle} item becomes that item
    and takes bottleShrink off the radius. Below minRadius the cloud goes. \qcfields */
struct QcLingerDefinition
{
    double radius = 3.0;
    double growth = 0.0;
    double height = 0.5;
    double waitSeconds = 1.0;
    double seconds = 30.0;
    double reapplySeconds = 1.0;
    QList<QcPotionEffect> effects;
    double strength = 1.0;
    double radiusOnUse = 0.0;
    bool sparesShooter = false;
    QString bottle;

    /*! Seconds between two looks for bodies (the role model's 5 ticks). */
    static constexpr double checkSeconds = 0.25;
    /*! The smallest radius a cloud keeps; below it, it goes (the role model's 0.5). */
    static constexpr double minRadius = 0.5;
    /*! Metres of radius a glass bottle takes from a cloud (the role model's 0.5). */
    static constexpr double bottleShrink = 0.5;
    /*! Metres a player's box grows by to reach a cloud with a glass bottle (the role model's 2). */
    static constexpr double bottleReach = 2.0;

    /*! Returns its radius when it is \a age seconds old and lost \a shrunk metres to bodies and
        bottles (QcProjectile::shrunk). */
    [[nodiscard]] double radiusAt(double age, double shrunk = 0.0) const
    {
        return std::max(0.0, radius + growth * std::max(0.0, age - waitSeconds) - shrunk);
    }
    /*! Returns whether a cloud \a age seconds old that lost \a shrunk metres is still there. */
    [[nodiscard]] bool lasts(double age, double shrunk) const { return age < waitSeconds + seconds && radiusAt(age, shrunk) >= minRadius; }

    bool operator==(const QcLingerDefinition &) const = default;
};

/*! \brief A kind of projectile (decision E-425), from projectiles/<name>.json; server side only.

    Its flight is ballistic: gravity pulls it down and drag takes a share of its speed every
    second (more in water). A hit on a body does the effects of \c {onHit} (decision E-427; the
    arrow: damage per 20 m/s of speed, the reference's one block per tick, rounded up, and
    knockback); a hit on a block sticks it there when \c {sticks} and it does not break, where a
    player can pick it up again as its \c {item} until it despawns. */
struct QcProjectileDefinition
{
    /*! Fastest launch any launcher may give (m/s); the flight's sub-steps are sized for it. */
    static constexpr double maxSpeed = 200.0;
    /*! The speed a hit of \c {damage} is measured at. */
    static constexpr double damageSpeed = 20.0;

    /*! Qualified name (\c {"name"}, required). */
    QString name;
    /*! The item it is shot from (ammunition), drawn as and given back when picked up; also the
        look the client draws (QcMsg::EntitySpawn::item). */
    QString item;
    /*! m/s² downwards. */
    double gravity = 20.0;
    /*! Share of the speed lost per second in air, as the rate of an exponential decay (0.2: about
        1 % per tick like the reference's arrows; \c {"drag"}, 0 to 50). */
    double drag = 0.2;
    /*! The same as \c {drag} while it is in a liquid (\c {"waterDrag"}, 0 to 50). */
    double waterDrag = 10.0;
    /*! Health points per damageSpeed of speed: the sum of the damage effects of onHit (0 without
        one). */
    double damage = 2.0;
    /*! What a hit does, in order (decision E-427). Without "onHit" in the file: damage
        (\c {damage}) and knockback, the arrow's. */
    QList<QcHitEffect> onHit;
    /*! Edge of the box that hits bodies (m); blocks stop its centre. */
    double size = 0.5;
    /*! Seconds it stays stuck in a block before it goes (\c {"despawnSeconds"}, 0 to 3600). */
    double despawnSeconds = 60.0;
    /*! Seconds it may fly at most before it goes (\c {"flightSeconds"}, 1 to 3600). */
    double flightSeconds = 60.0;
    /*! Whether a hit on a block sticks it there (\c {"sticks"}). */
    bool sticks = true;
    /*! Sound key played when it hits a body (\c {"hitSound"}); empty for none. */
    QString hitSound;
    /*! Sound key played when it sticks in a block (\c {"stickSound"}); empty for none. */
    QString stickSound;
    /*! Rises to the surface of a liquid and rests there instead of sinking (a fishing rod's
        bobber, decision E-503; QcProjectileFlight::floatHeight). */
    bool floats = false;
    /*! A player can strike it out of the air and send it where he looks (\c {"deflectable"},
        decision E-1053); it is then his shot. */
    bool deflectable = false;
    /*! Sound key played when a creature shoots it (\c {"launchSound"}); empty for none. */
    QString launchSound;
    /*! The most any breakable block soaks up of the explosion of its \c {explode} effect
        (\c {"blastResistanceLimit"}, 0 to 100; below 0, the default, no limit): a charged skull
        breaks obsidian (decision E-1128). */
    double blastResistanceLimit = -1.0;
    /*! How it seeks a structure instead of flying ballistically (\c {"seek"}); none for a
        ballistic flight. */
    std::optional<QcSeekDefinition> seek;
    /*! The share of the gap between its velocity and one of the same speed towards the middle of
        its target that it closes per 1/20 s (\c {"homing"}, 0 to 1; the shellward's spark: 0.2
        like the reference's bullet, decision E-1212); 0 flies on without a target. */
    double homing = 0.0;
    /*! How it lingers as a cloud (\c {"linger"}, decision E-1233); none for a flying one. */
    std::optional<QcLingerDefinition> linger;
    /*! The lingering projectile it leaves where it breaks (\c {"leaves"}, decision E-1233; the
        dragon's fireball leaves its breath); empty for none. */
    QString leaves;

    /*! Returns the first effect of \a type in onHit, if any. */
    const QcHitEffect *effect(const char *type) const
    {
        const auto it = std::ranges::find_if(onHit, [type](const QcHitEffect &effect) { return effect.is(type); });
        return it == onHit.end() ? nullptr : &*it;
    }
    /*! Returns whether it goes at a hit instead of bouncing off a body or sticking in a block;
        one that teleports its thrower (decision E-460) or splashes (decision E-624) always goes
        where it lands, and so does one that leaves a cloud (decision E-1233). */
    bool breaks() const
    {
        return effect(QcHitEffect::breaks) != nullptr || effect(QcHitEffect::teleport) != nullptr
            || effect(QcHitEffect::splash) != nullptr || effect(QcHitEffect::explode) != nullptr || !leaves.isEmpty();
    }
};

/*! \brief What an item that shoots projectiles does (a bow, decision E-425): held with the use
    button down, it draws for up to drawSeconds; released, it shoots the first ammunition of the
    inventory it takes (decision E-427) at \c {speed} times the power of the draw, if the power
    reached minPower. */
struct QcLauncherDefinition
{
    /*! Seconds of drawing to full power (\c {"drawSeconds"}, 0.05 to 10). */
    double drawSeconds = 1.0;
    /*! Launch speed at full power, in m/s (\c {"speed"}, 1 to
        QcProjectileDefinition::maxSpeed). */
    double speed = 60.0;
    /*! Least power a draw needs to shoot (\c {"minPower"}, 0 to 1). */
    double minPower = 0.1;
    /*! What it shoots (decision E-427): item names and item tags as "#tag" (the bow:
        "#qtcraft:arrows"); empty for every ammunition item that is not throwable
        (QcThrowableDefinition). */
    QStringList ammunition;
    /*! The file wrote an empty list ("ammunition": []), which means the same as none; the
        content's finish warns and clears it (QcItemDefinition::settleProjectileUses()). */
    bool emptyAmmunitionList = false;

    /*! Returns whether the launcher takes the item \a name with \a tags as ammunition, by its
        list; an empty list takes everything (the caller leaves out throwable items). */
    bool takes(const QString &name, const QStringList &tags) const
    {
        return ammunition.isEmpty() || std::ranges::any_of(ammunition, [&](const QString &entry) {
                   return entry.startsWith(u'#') ? tags.contains(entry.mid(1)) : entry == name;
               });
    }

    /*! Returns the power (0..1) of a draw of \a seconds: the reference's curve (f² + 2f) / 3 of
        the share f of drawSeconds. Server and client (the animation) use the same. */
    double powerAfter(double seconds) const
    {
        const double share = std::clamp(seconds / drawSeconds, 0.0, 1.0);
        return std::min(1.0, (share * share + 2.0 * share) / 3.0);
    }
    /*! Returns the share of drawSeconds (0..1) after which a draw reaches \a power: the inverse
        of powerAfter's curve, for the view's zoom while drawing (decision E-984). */
    static double shareOf(double power)
    {
        return std::sqrt(1.0 + 3.0 * std::clamp(power, 0.0, 1.0)) - 1.0;
    }

    bool operator==(const QcLauncherDefinition &) const = default;
};

/*! \brief An item thrown by hand as its own projectile (a snowball, decision E-427): the use button
    throws one at once at \c {speed}, randomly turned by up to inaccuracyDegrees; the thrower waits
    cooldownSeconds before the next throw of that item.

    Reaches the client (arm swing, cooldown). */
struct QcThrowableDefinition
{
    /*! Throw speed in m/s (\c {"speed"}, 1 to QcProjectileDefinition::maxSpeed). */
    double speed = 30.0;
    /*! Seconds before the next throw of the item (\c {"cooldownSeconds"}, 0 to 60). */
    double cooldownSeconds = 0.25;
    /*! Largest random turn of the throw, in degrees (\c {"inaccuracyDegrees"}, 0 to 45). */
    double inaccuracyDegrees = 1.0;

    bool operator==(const QcThrowableDefinition &) const = default;
};

/*! \brief One entry of a fishing rod's loot table (decision E-503): \c {count} of \c {item},
    or one draw of the loot table \c {table} (decision E-1255), drawn with \c {weight} against the
    weights of the other entries.

    Read from the keys of the same names: \c {"item"} or \c {"table"} (qualified, one of them
    required), \c {"weight"} (1 to 10000), \c {"count"} (1 to 64, items only) and
    \c {"quality"} (-100 to 100): as in the reference, the catch's luck (luck of the sea) changes
    the weight to weight + quality × luck, at least 0, so treasure gains and junk loses.
    \qcfields */
struct QcFishingLoot
{
    QString item;
    int weight = 1;
    int count = 1;
    QString table;
    int quality = 0;

    /*! Returns the weight at \a luck: weight + quality × luck, at least 0. */
    int weightAt(int luck) const { return std::max(0, weight + quality * luck); }

    bool operator==(const QcFishingLoot &) const = default;
};

/*! \brief What a fishing rod does (decision E-503; "fishing" in the item's file): the use button
    casts \c {bobber}, a projectile kind, at \c {speed} and reels it in again.

    While it floats on water a fish bites after a wait between minSeconds and maxSeconds (times
    rainFactor in rain) for biteSeconds; reeling in then catches one entry of \c {loot}. The
    bobber goes beyond maxDistance from the player. The loot table is part of the rod, so another
    rod (or a pack) can fish other things. Only that the item fishes reaches the client, which
    sends the use as QcMsg::ThrowItem. */
struct QcFishingDefinition
{
    /*! The projectile kind it casts (\c {"bobber"}, required). */
    QString bobber;
    /*! Cast speed in m/s (\c {"speed"}, 1 to QcProjectileDefinition::maxSpeed). */
    double speed = 15.0;
    /*! Shortest wait for a bite, in seconds (\c {"minSeconds"}, 0.05 to 3600). */
    double minSeconds = 5.0;
    /*! Longest wait for a bite, in seconds (\c {"maxSeconds"}, \c {minSeconds} to 3600). */
    double maxSeconds = 30.0;
    /*! Factor on the wait in rain (\c {"rainFactor"}, 0.01 to 10). */
    double rainFactor = 0.75;
    /*! Seconds a fish stays on the hook (\c {"biteSeconds"}, 0.05 to 60). */
    double biteSeconds = 1.0;
    /*! Distance from the player in metres beyond which the bobber goes (\c {"maxDistance"}, 1 to
        128). */
    double maxDistance = 32.0;
    /*! Sound key played when it casts (\c {"castSound"}); empty for none. */
    QString castSound;
    /*! Sound key played when a fish bites (\c {"biteSound"}); empty for none. */
    QString biteSound;
    /*! What reeling in a bite catches, one entry drawn by weight (\c {"loot"}, 1 to 64
        entries). */
    QList<QcFishingLoot> loot;

    bool operator==(const QcFishingDefinition &) const = default;
};
