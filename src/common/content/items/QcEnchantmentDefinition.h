// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>
#include <QStringList>
#include <QtGlobal>

/*! \brief What an enchantment does (decision E-864): the game knows these effects; an
    enchantment's data names one of them (\c {"effect": "efficiency"}), so a mod can add an
    enchantment with its own name, levels and items for a known effect, but no new kind of
    effect. */
enum class QcEnchantmentEffect : quint8 {
    /*! Mining speed: the tool's speed gains level² + 1 on blocks of its category (QcMining). */
    Efficiency,
    /*! Durability: each use wears the item only with chance 1 / (level + 1); armour with
        0.6 + 0.4 / (level + 1) (QcEnchanting::keepsDurability). */
    Unbreaking,
    /*! Melee damage: + 0.5 × level + 0.5 health points per hit. */
    Sharpness,
    /*! Protection points against every damage the armour takes off, and falls: level per piece. */
    Protection,
    /*! Protection points against falls only: 3 × level per piece. */
    FeatherFalling,
    /*! Curse of binding (decision E-1242): a piece of armour that carries it stays in its armour
        slot until it breaks, except in creative mode. */
    Binding,
    /*! Curse of vanishing (decision E-1242): the item is gone when the player dies instead of
        dropping. */
    Vanishing,
    /*! Silk touch (decision E-1250): a mined block drops itself (QcBlockDefinition::silkTouchDrop)
        instead of its drops, without experience. */
    SilkTouch,
    /*! Fortune (decision E-1251): more block drops by the drop's bonus (QcDropBonus). */
    Fortune,
    /*! Looting (decision E-1253): more creature drops by the drop's bonus, for blows by hand. */
    Looting,
    /*! Mending (decision E-1254): collected experience repairs the item, 2 durability per point
        (QcMending). */
    Mending,
    /*! Luck of the sea (decision E-1255): the catch's luck, 1 per level, shifts the rod's loot
        towards treasure (QcFishingLoot::quality). */
    LuckOfTheSea,
    /*! Lure (decision E-1255): a fish bites QcEnchanting::lureSeconds sooner per level. */
    Lure,
    /*! Smite (decision E-1471): + 2.5 × level melee damage against the undead
        (QcMobDefinition::undead). */
    Smite,
    /*! Bane of arthropods (decision E-1471): + 2.5 × level melee damage against arthropods
        (QcMobDefinition::arthropod), which it also slows (slowness IV). */
    BaneOfArthropods,
    /*! Knockback (decision E-1471): a blow pushes as if by one more sprint per level. */
    Knockback,
    /*! Fire aspect (decision E-1471): a blow sets the creature alight for 4 s per level. */
    FireAspect,
    /*! Sweeping edge (decision E-1471): a sweep hits the creatures around the target with
        level / (level + 1) of the blow (QcSweepAttack). */
    SweepingEdge,
    /*! Fire protection (decision E-1472): 2 protection points per level against fire and
        burning, and 15 % shorter burning per level. */
    FireProtection,
    /*! Blast protection (decision E-1472): 2 protection points per level against explosions,
        and 15 % less of their push per level. */
    BlastProtection,
    /*! Projectile protection (decision E-1472): 2 protection points per level against shots. */
    ProjectileProtection,
    /*! Thorns (decision E-1472): a creature's blow is answered with 1–4 damage with chance
        15 % per level, at 2 more durability of the piece. */
    Thorns,
    /*! Respiration (decision E-1473): a tick under water keeps the air with chance
        level / (level + 1). */
    Respiration,
    /*! Aqua affinity (decision E-1473): mining with the eyes under water is not 5 times slower. */
    AquaAffinity,
    /*! Depth strider (decision E-1473): a third of the way per level from swimming to walking
        speed in water (half of it off the ground). */
    DepthStrider,
    /*! Frost walker (decision E-1474): magma blocks do not hurt the feet. */
    FrostWalker,
    /*! Soul speed (decision E-1474): faster on soul sand and soul soil, which no longer slow,
        at wear of the boots. */
    SoulSpeed,
    /*! Swift sneak (decision E-1474): sneaking at 0.3 + 0.15 × level of the walking speed. */
    SwiftSneak,
    /*! Power (decision E-1475): an arrow from the bow deals 25 % × (level + 1) more damage
        (QcBowEnchanting::damageFactor). */
    Power,
    /*! Punch (decision E-1475): an arrow from the bow pushes what it hits further, by
        QcBowEnchanting::punchKnockback per level. */
    Punch,
    /*! Flame (decision E-1475): arrows from the bow fly burning and set what they hit alight,
        light campfires and prime explosives. */
    Flame,
    /*! Infinity (decision E-1475): a shot uses no arrow of QcBowEnchanting::infiniteTag (one must
        be in the inventory), and the arrow cannot be picked up. */
    Infinity,
};

/*! The last effect (QcEnchantmentEffect), for checks of a number read from a stream. */
inline constexpr QcEnchantmentEffect qcLastEnchantmentEffect = QcEnchantmentEffect::Infinity;

/*! \brief An enchantment (enchantments/<name>.json, decision E-864), as in the reference game.

    It names the items it applies to, how often the enchanting table picks it, the enchantments it
    excludes, its effect and the enchanting power each level needs: from \c {minPower} +
    \c {powerPerLevel} × (level - 1) up to that plus \c {powerSpread}.

    The content sync sends all of it: the client needs the effect (mining speed it predicts) and
    the name for the tooltip. */
struct QcEnchantmentDefinition
{
    /*! The highest level an enchantment may have in its data and on an item. */
    static constexpr int maxLevelLimit = 10;
    /*! The most item kinds (\c {items}) and conflicting enchantments (\c {conflicts}).
        \qcshared */
    static constexpr qsizetype maxItemKinds = 16;
    static constexpr qsizetype maxConflicts = 64;

    /*! Qualified name (\c {"name"}, required, at most QcItemData::maxEnchantmentName
        characters). */
    QString name;
    /*! Translation key of its display name (\c {"translation"}); defaults to
        \c {enchantment.<namespace>.<name>}. */
    QString translationKey;
    /*! The effect it has (\c {"effect"}, required, a name known to
        QcEnchantmentParser::effectOf()). */
    QcEnchantmentEffect effect = QcEnchantmentEffect::Unbreaking;
    /*! Highest level it can have (\c {"maxLevel"}, 1 to maxLevelLimit, default 1). */
    int maxLevel = 1;
    /*! Relative chance against the other candidates of an offer (1–1000). */
    int weight = 10;
    /*! Item kinds it applies to at the anvil and on loot (QcEnchanting::kindsOf), 1 to
        maxItemKinds of: a tool category ("pickaxe", "axe", "shovel", "hoe", "shears"), "digger"
        (pickaxe, axe, shovel, hoe), "weapon", "armour", "armour_head" … "armour_feet",
        "launcher" (a bow), "durable", "fishing_rod" (decision E-1255), "wings" (decision
        E-1341), or an item tag as \c {"#<tag>"}, qualified with the pack's namespace when it
        names none (decision E-1240). */
    QStringList items;
    /*! The kinds the enchanting table offers it for (\c {"tableItems"}, the reference's primary
        items; same entries as items, at most maxItemKinds); empty: the same as items. */
    QStringList tableItems;
    /*! Never offered by the enchanting table (\c {"treasure"}, default false): it comes only from
        loot, trades and books (decision E-1240). */
    bool treasure = false;
    /*! A curse (\c {"curse"}, default false, decision E-1242); QcEnchanting::isCursed reports an
        item that carries one, stored on a book included. */
    bool curse = false;
    /*! Drawn for random loot (\c {"randomLoot"}, default true; decision E-1470): false leaves it
        out of \c {"enchant": "random"} and of loot with levels, as soul speed and swift sneak,
        which come only from the loot that names them (\c {"enchant": {"options": [...]}}). */
    bool randomLoot = true;
    /*! Librarians sell it on enchanted books (\c {"tradeable"}, default true, decision E-1466):
        the reference's \c {#tradeable} holds every enchantment but soul speed, swift sneak and
        wind burst, curses and treasures included (QcTradeBooks). */
    bool tradeable = true;
    /*! Enchantments that never come together with it (both ways); at most maxConflicts names of
        at most QcItemData::maxEnchantmentName characters. */
    QStringList conflicts;
    /*! Enchanting power level 1 needs at least (\c {"minPower"}, 1 to 100). */
    int minPower = 1;
    /*! Power each further level adds to the lowest power (\c {"powerPerLevel"}, 0 to 100). */
    int powerPerLevel = 10;
    /*! Width of each level's power range above its lowest power (\c {"powerSpread"}, 0 to
        100). */
    int powerSpread = 50;

    /*! Returns the lowest enchanting power at which \a level is offered. */
    int lowestPower(int level) const { return minPower + powerPerLevel * (level - 1); }
    /*! Returns the highest enchanting power at which \a level is offered: lowestPower() plus
        \c {powerSpread}. */
    int highestPower(int level) const { return lowestPower(level) + powerSpread; }
    bool operator==(const QcEnchantmentDefinition &) const = default;
};
