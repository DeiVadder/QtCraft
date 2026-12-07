// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcAdvancementNames.h"

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QtGlobal>

#include <algorithm>
#include <optional>

/*! \brief How an advancement is framed in the tree and its toast (decision E-923): an ordinary
    step, a goal that takes longer, or a challenge. */
enum class QcAdvancementFrame : quint8 {
    Task, // An ordinary step ("task", the default).
    Goal, // A step that takes longer ("goal").
    Challenge // A challenge ("challenge").
};

/*! \brief The game events an advancement criterion waits for (decision E-923).

    The server's gameplay reports them (QcServerAdvancements::trigger); a mod picks one by name
    and narrows it with conditions, but cannot add new kinds of events. */
enum class QcAdvancementTrigger : quint8 {
    /*! Never fires; only /advancement grant gives the criterion. */
    Impossible,
    /*! The inventory holds \c {count} items matching \c {item} (checked whenever the inventory
        changes). */
    ItemObtained,
    BlockPlaced, // The player placed a block matching \c {block}.
    BlockBroken, // The player broke a block matching \c {block}.
    ItemCrafted, // The player crafted an item matching \c {item}.
    /*! An item taken out of a furnace-like machine. */
    ItemSmelted,
    /*! The player killed a creature of kind \c {entity}, with the projectile \c {projectile} when
        it asks for one (decision E-1162), at least \c {minDistance} blocks away (decision
        E-1477). */
    EntityKilled,
    EntityBred, // Two animals bred by the player got a young of kind \c {entity}.
    EntityTamed, // The player tamed a creature of kind \c {entity}.
    /*! The player stands in a dimension, a biome, a structure or a height range of his own
        dimension (checked about once a second while the player moves, decision E-1160). */
    Location,
    ItemUsedOnBlock, // The player used an item matching \c {item} on a block matching \c {block}.
    ItemUsedOnEntity, // The player used an item matching \c {item} on a creature of kind \c {entity}.
    RideVehicle, // The player got into a \c {vehicle} ("minecart" or "boat").
    VillagerTrade, // The player bought an item matching \c {item} from a villager.
    ItemEnchanted, // The player enchanted an item matching \c {item}.
    EffectGained, // The player got the status effect \c {effect}.
    LevelReached, // The player reached at least experience level \c {level}.
    PotionBrewed, // The player took a potion matching \c {item} out of a brewing stand (decision E-1107).
    EntitySummoned, // A creature of kind \c {entity} was summoned near the player (decision E-1125).
    /*! A beacon near the player began to shine or rose to at least \c {level} (decision
        E-1144). */
    BeaconConstructed,
    /*! The player arrived in the dimension \c {dimension} from another one (decision E-1161). */
    ChangedDimension,
    /*! A creature of kind \c {entity} bartered an item matching \c {item} that the player gave
        it from his hand (decision E-1163). */
    Bartered,
    /*! The player slides down the side of a block matching \c {block} (every 20 ticks while he
        slides, decision E-1304). */
    SlideDownBlock,
    /*! The player harvested a full hive matching \c {block} with an item matching \c {item} over
        smoke, so the bees stay calm (decision E-1304). */
    SafelyHarvestHoney,
    /*! The player entered a block matching \c {block}: went through an end gateway (the role
        model's enter_block, decision E-1383). */
    EnteredBlock,
    /*! The player hurt a creature of kind \c {entity}, with the projectile \c {projectile} when
        it asks for one (the role model's player_hurt_entity, decision E-1477). */
    PlayerHurtEntity,
};

/*! \brief What an event must show for a criterion to be met; empty fields accept anything.

    \c {item} and \c {block} are content names or, with a leading '#', item tags (blocks are
    matched by their item). */
struct QcAdvancementConditions
{
    /*! An item name or '#' item tag (JSON \c {"item"}). */
    QString item = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! A block name or '#' item tag (JSON \c {"block"}). */
    QString block = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! A creature kind (mob name). */
    QString entity = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! A biome name (Location). */
    QString biome = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! "village", "fortress", "bastion", "stronghold" or "end_city": inside the area of such a
        structure (Location, decisions E-1160, E-1173, E-1374). */
    QString structure = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! "minecart" or "boat". */
    QString vehicle = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! A status effect name (EffectGained). */
    QString effect = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! A dimension name (Location, ChangedDimension; decisions E-1160, E-1161). */
    QString dimension = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! A projectile name (EntityKilled, decision E-1162). */
    QString projectile = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! The lowest block height the player may stand at (Location); none for no limit. */
    std::optional<int> minY = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! The highest block height the player may stand at (Location); none for no limit. */
    std::optional<int> maxY = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! Items the inventory must hold (ItemObtained). */
    int count = 1;
    /*! The experience level reached at least (LevelReached), the beacon's level at least
        (BeaconConstructed). */
    int level = 0;
    /*! The distance across (blocks, height left out) from the player to the creature killed at
        least (EntityKilled, decision E-1477; the role model's sniper duel); 0 for any. */
    int minDistance = 0;
};

/*! \brief One criterion of an advancement: its name inside the advancement, the event and its
    conditions. */
struct QcAdvancementCriterion
{
    /*! The key of the criterion in \c {"criteria"}, used in \c {requirements}. */
    QString name;
    /*! The event it waits for (JSON \c {"trigger"}). */
    QcAdvancementTrigger trigger = QcAdvancementTrigger::Impossible;
    /*! What the event must show (JSON \c {"conditions"}). */
    QcAdvancementConditions conditions;
};

/*! \brief An advancement of the adventure guide (advancements/<name>.json, decision E-923): its
    place in the tree (\c {parent}, empty for a root), how it shows (icon item, title and
    description keys, frame, hidden until reached, announced in the chat), the handbook entry it
    leads to ("chapter:<name>", "item:<name>", "block:<name>", "mob:<name>", "biome:<name>"), its
    criteria and which of them it needs: \c {requirements} holds groups, every group must have one
    met criterion.

    A mod replaces an advancement by name or switches it off with \c {"disabled": true}. The
    content sync sends everything but the triggers and conditions of the criteria (the client
    never matches events). */
struct QcAdvancementDefinition
{
    /*! The most criteria, and requirement groups, an advancement may have. */
    static constexpr int maxCriteria = 32;
    /*! The longest qualified name of an advancement, its parent and its icon. */
    static constexpr int maxNameLength = qcAdvancementNameLength;

    /*! The qualified name (JSON \c {"name"}). */
    QString name;
    /*! The qualified name of the parent advancement; empty for a root. */
    QString parent;
    /*! The qualified name of the item shown as its icon. */
    QString icon;
    /*! The qualified name of its tab in the tree view (JSON \c {"tab"}, decision E-1585): empty
        in the file takes the parent's; QcAdvancementCatalog::resolve() fills in the tab it shows
        in, QcAdvancementTab::defaultTab() for a root without one or an unknown tab. */
    QString tab;
    /*! The translation key of the title (JSON \c {"title"}, by default
        QcContentFields::translationKey() with the prefix \c {advancement}). */
    QString titleKey;
    /*! The translation key of the description (JSON \c {"description"}, by default the title key
        with \c {.description} appended). */
    QString descriptionKey;
    /*! The handbook entry it leads to, \c {<kind>:<qualified name>}; empty for none. */
    QString handbook;
    /*! How it is framed (JSON \c {"frame"}). */
    QcAdvancementFrame frame = QcAdvancementFrame::Task;
    /*! Whether it stays hidden until reached (JSON \c {"hidden"}). */
    bool hidden = false;
    /*! Whether the other players read in the chat that someone reached it (decision E-924; the
        server's game rule announceAdvancements must allow it too). Only the server uses it. */
    bool announce = true;
    /*! Whether a pack switches it off (JSON \c {"disabled"}); QcAdvancementCatalog::resolve()
        removes it. */
    bool disabled = false;
    /*! Its criteria in the order of the JSON object. */
    QList<QcAdvancementCriterion> criteria;
    /*! Groups of criterion names, each met by one of its criteria (JSON \c {"requirements"}:
        \c {"all"}, the default, gives one group per criterion, \c {"any"} a single group). */
    QList<QStringList> requirements;

    /*! Returns whether the met criteria \a done fulfil every requirement group. */
    [[nodiscard]] bool isDone(const QSet<QString> &done) const
    {
        for (const QStringList &group : requirements) {
            const bool met = std::ranges::any_of(group, [&done](const QString &criterion) { return done.contains(criterion); });
            if (!met) {
                return false;
            }
        }
        return !requirements.isEmpty();
    }

    /*! Returns the criterion named \a criterionName, or null if it has none. */
    [[nodiscard]] const QcAdvancementCriterion *criterion(const QString &criterionName) const
    {
        for (const QcAdvancementCriterion &entry : criteria) {
            if (entry.name == criterionName) {
                return &entry;
            }
        }
        return nullptr;
    }
};
