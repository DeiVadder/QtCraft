// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blockbehaviour/QcHangingDefinition.h"
#include "common/content/effects/QcPotionDefinition.h"
#include "common/content/items/QcAnvilSwap.h"
#include "common/content/items/QcArmourDefinition.h"
#include "common/content/items/QcHoldDisplay.h"
#include "common/content/items/QcHornDefinition.h"
#include "common/content/items/QcProjectileDefinition.h"
#include "common/content/items/QcSpyglassDefinition.h"
#include "common/world/QcAtmosphere.h"

#include <QString>
#include <QStringList>

#include <algorithm>
#include <optional>

/*! Runtime item id: index into the registry's item table. 0 is "no item" (empty slot). */
using QcItemId = quint32;

/*! The item id of an empty slot. */
inline constexpr QcItemId qcNoItem = 0;

/*! \brief What a Signal Dispenser does with the item (decision E-345).

    Anything else is thrown out like a dropper does; seeds are thrown and plant themselves on
    farmland (decision E-294), never planted. */
enum class QcDispenseAction : quint8 {
    Throw, // Thrown out like a dropper does (data name "throw", the default).
    /*! A filled bucket pours its liquid (\c {places}) into the cell in front and becomes
        \c {emptiesTo}. */
    PlaceLiquid,
    /*! An empty bucket (\c {scoops}) takes a liquid source in front. */
    Scoop,
    /*! Armour goes onto a player or armour stand in front with that slot free. */
    Equip,
    /*! Flint and steel (\c {ignites}) lights fire in the cell in front and wears by one
        (decision E-393). */
    Ignite,
    /*! Ammunition (\c {projectile}) flies out of the front as that projectile (an arrow trap,
        decision E-621). */
    Shoot,
};

/*! \brief A dial the item shows while it is held (decision E-769): a compass needle pointing to
    the world spawn, a clock face with the time of day. */
enum class QcItemDial : quint8 {
    None, // No dial.
    Compass, // A needle pointing to the world spawn (\c {"dial": "compass"}).
    Clock, // A face with the time of day (\c {"dial": "clock"}).
};
/*! Number of values of QcItemDial. */
inline constexpr int qcItemDialCount = 3;

/*! \brief A map (decision E-804): an empty map becomes its filled map (\c {filledMap}) of the
    land around the player when used; a filled map shows the land of its map id, which its stacks
    carry in \c {QcItemStack::damage} (decision E-798). */
enum class QcMapItem : quint8 {
    None, // Not a map.
    Empty, // An empty map (\c {"map": "empty"}).
    Filled, // A filled map (\c {"map": "filled"}).
};
/*! Number of values of QcMapItem. */
inline constexpr int qcMapItemCount = 3;

/*! \brief Drunk with the use button like food is eaten (milk, decision E-500); it becomes
    \c {emptiesTo}. */
struct QcDrinkDefinition
{
    /*! Drinking it ends all status effects of the player (QcStatusEffects::clear). */
    bool clearsEffects = false;
    /*! The status effects drinking it gives (a potion, decision E-1061). Server side only. */
    QList<QcPotionEffect> effects = {}; // NOLINT(readability-redundant-member-init): keeps aggregate initialisations warning-free

    bool operator==(const QcDrinkDefinition &) const = default;
};

/*! \brief Eating the item teleports the eater (chorus fruit, decision E-1361; \c {"teleports"}):
    to a random place within \c {range} blocks where he can stand (QcSafeSpot::randomAround), at
    most \c {attempts} tries, after which the item waits \c {cooldownSeconds} before it can be
    eaten again, whether he went or not; \c {sound} plays where he leaves and where he arrives.
    Server side only. \qcfields */
struct QcEatTeleport
{
    double range = 8.0;
    int attempts = 16;
    double cooldownSeconds = 1.0;
    QString sound;

    bool operator==(const QcEatTeleport &) const = default;
};

/*! \brief An item kind of a content pack (items/<name>.json, QcItemParser): its stack size, tool,
    food and fuel values and all the ways it can be used.

    Fields marked "Server side only" are left out of the content sync (QcItemSerializer). */
struct QcItemDefinition
{
    /*! Largest allowed maxStack. */
    static constexpr int maxStackLimit = 999;
    /*! The tag of items that fire and lava do not burn when they lie in the world (netherite,
        decision E-1118); a pack writes it as \c {"qtcraft:fire_resistant"} or, in the base
        pack, \c {"fire_resistant"}. */
    static constexpr auto fireResistantTag = "qtcraft:fire_resistant";
    /*! Food points of a full player. */
    static constexpr int maxFood = 20;
    /*! Saturation of a new and of a respawned player (the reference's 5, decision E-1001). */
    static constexpr double spawnSaturation = 5.0;
    /*! Saturation modifier of food that names none (the reference's most common one). */
    static constexpr double defaultSaturationModifier = 0.6;
    /*! The largest saturation modifier of food. */
    static constexpr double maxSaturationModifier = 2.0;

    /*! Qualified name (\c {"name"}, required). */
    QString name;
    /*! Translation key of its display name (\c {"translation"}); defaults to
        \c {item.<namespace>.<name>}. */
    QString translationKey;
    /*! Translation key of the handbook's text about it ("<translation>.description" unless set);
        a missing text leaves only the facts. Server side only. */
    QString descriptionKey;
    /*! Icon texture; block items use the block's top texture unless set. */
    QString texture;
    /*! Most items in a stack (\c {"maxStack"}, 1 to maxStackLimit, default 64); 1 for armour
        and items with a durability, and for tools that do not set it. */
    int maxStack = 64;
    /*! Block placed when the item is used on a block face; empty for non-placeable items. */
    QString placesBlock;
    /*! Tool category (e.g. "pickaxe"); empty for non-tools. */
    QString tool;
    /*! Tier of the tool (\c {"toolLevel"}, 0 to 100, default 0). */
    int toolLevel = 0;
    /*! Mining speed multiplier for blocks of this tool category. */
    double toolSpeed = 1.0;
    /*! Uses until a tool breaks; 0 for items without durability. */
    int durability = 0;
    /*! How well the enchanting table enchants it (the reference's enchantability, decision
        E-864): 0 for items the table does not take. Server side only. */
    int enchantability = 0;
    /*! The item the enchanting table makes of it (decision E-873; a book becomes an enchanted
        book); empty: it stays itself. Server side only. */
    QString enchantsInto;
    /*! It stores its enchantments instead of using them (an enchanted book, decision E-873):
        every enchantment fits it, none works while it is held or worn, and the anvil passes them
        on to the item in its left slot. Sent to the client with the content (its mining
        prediction). */
    bool storesEnchantments = false;
    /*! It always shimmers like an enchanted item, without enchantments (the nether star, decision
        E-1273). Sent to the client with the content (it draws the glint). */
    bool glint = false;
    /*! Wings (\c {"glider"}, decision E-1340): the texture of the wings it spreads; worn in the
        chest slot (its \c {armour} slot must be chest), it lets the wearer glide while it has more
        than one use left, and the figure wears the wings instead of a cape. Empty for items that
        do not glide. Reaches the client (prediction and figure). */
    QString glider;
    /*! Returns whether it lets its wearer glide (\c {glider} is set). */
    bool glides() const { return !glider.isEmpty(); }
    /*! A firework rocket (\c {"rocket": {"flight": n}}, decision E-1342): fired with the use
        button while gliding, it pushes the glide for QcGlideFlight::boostTicks of its flight
        duration (1 to 3); 0 for items that are no rocket. Reaches the client (prediction). */
    int rocketFlight = 0;
    /*! The trail it leaves while it flies as a projectile's look (\c {"trail": {"particle",
        "perTick"}}, decision E-1392): \c {perTick} particles a tick on average; none for no trail.
        Reaches the client (it draws the trail). The shade flame leaves dragon's breath, the
        shellward's spark end rod sparks, as in the role model. */
    std::optional<QcParticleChance> trail;
    /*! The most trail particles a tick (content and wire). */
    static constexpr double maxTrailPerTick = 8.0;
    /*! The colour of the liquid it holds as 0xRRGGBB (\c {"liquidColour": "#rrggbb"}, decision
        E-1407); none for items without one. QcPotionGenerator sets it on every potion and tipped
        arrow. Reaches the client: the cloud of a lingering potion shows its particles in it. */
    std::optional<quint32> liquidColour;
    /*! What repairs it at the anvil (decision E-866): an item name or "#tag"; empty for none.
        Each item restores a quarter of the durability. Server side only. */
    QString repairWith;
    /*! The item the anvil swaps it for and with what (decision E-870), set by QcAnvilSwaps on
        both items of a block's \c {anvilSwap}. Server side only. */
    std::optional<QcAnvilSwap> anvilSwap;
    /*! A name tag (decision E-866): with a custom name, used on a creature it names it. Server
        side only. */
    bool namesCreatures = false;
    /*! Damage dealt when hitting with this item, in health points. */
    double attackDamage = 1.0;
    /*! Food points restored when eaten (a full player has 20); 0 for items that are not food. */
    int food = 0;
    /*! Saturation modifier when eaten (decision E-1001, \c {"saturation"}, 0 to
        maxSaturationModifier, default 0.6): eating gives food × saturation × 2 hidden saturation,
        like the reference (bread 0.6, cooked beef 0.8, raw cod 0.1). Server side only. */
    double saturation = defaultSaturationModifier;
    /*! Status effects eating it ends (\c {"cures"}, effect names; a honey bottle's poison,
        decision E-1284). Server side only. */
    QStringList cures;
    /*! Eaten even by a player whose food bar is full (\c {"alwaysEdible"}, chorus fruit). Server
        side only. */
    bool alwaysEdible = false;
    /*! Where eating it sends the eater (decision E-1361); none for other items. Server side
        only. */
    std::optional<QcEatTeleport> teleports;
    /*! Sounds when used (the goat horn, decision E-1506); none for other items. Only that it is a
        horn reaches the client. */
    std::optional<QcHornDefinition> horn;
    /*! Looked through while used (the spyglass, decision E-1529); none for other items. */
    std::optional<QcSpyglassDefinition> spyglass;
    /*! Seconds the item burns as fuel in a machine; 0 for items that are no fuel. */
    double fuelSeconds = 0.0;
    /*! Groups the item belongs to ("qtcraft:planks"); recipes accept any member of "#group". */
    QStringList tags;
    /*! Used on a liquid source, takes it and becomes the liquid's bucket item (empty bucket). */
    bool scoops = false;
    /*! Used on a liquid, fills from it and becomes the liquid's bottle item, leaving the liquid
        (glass bottle, decision E-211). */
    bool bottles = false;
    /*! What the item turns into once it placed its block (a filled bucket becomes empty) or was
        eaten (soup leaves its bowl). */
    QString emptiesTo;
    /*! Worn in an equipment slot (decision E-234); items with armour stack to 1. */
    std::optional<QcArmourDefinition> armour;
    /*! Used on the top of a block, places an armour stand that drops this item again (decision
        E-238). */
    bool placesStand = false;
    /*! Used on the top of one of the blocks \c {placesOn}, places a creature of this kind there
        (\c {"placesCreature"}; the shade crystal, decision E-1380): the cell above and the one
        over it must be free of blocks and bodies. Server side only. \qcshared */
    QString placesCreature;
    QStringList placesOn;
    /*! Used on a block face, hangs an item frame or a painting there that drops this item again
        (decision E-790). */
    std::optional<QcHangingDefinition> hangs;
    /*! How a hand holds it (decision E-831); unset fields come from the block it places, then
        from its category's defaults. */
    QcHoldDisplay hold;
    /*! Used on a rail, places a minecart that drops this item again (decision E-382). Server
        side only. */
    bool placesCart = false;
    /*! The block the placed cart carries (decision E-386): a container block (a chest) makes a
        container cart with the block's slots, a Signal Hopper a hopper cart; empty for a plain
        cart. Reaches the client, which draws the block in the cart and names the cart's screen. */
    QString cartBlock;
    /*! Used on water or on the top of a block, places a boat built of this block (its planks,
        decision E-920) that drops this item again; empty for items that place no boat. Reaches
        the client, which aims the item at water and draws the boat with the block's side
        texture. */
    QString boatBlock;
    /*! Returns whether it places a boat (\c {boatBlock} is set). */
    bool placesBoat() const { return !boatBlock.isEmpty(); }
    /*! Returns whether fire and lava leave it alone where it lies (the tag \c fireResistantTag,
        decision E-1118); compares without building a string. */
    bool isFireResistant() const { return tags.contains(QLatin1StringView(fireResistantTag)); }
    /*! Used on a block with \c {tillsInto} (grass, dirt), turns it into that block (a hoe making
        farmland, decision E-290). Server side only. */
    bool tills = false;
    /*! Used on the top of a block with \c {flattensInto} (grass, dirt), turns it into that block
        (a shovel making a dirt path, decision E-406). Server side only. */
    bool flattens = false;
    /*! Used on a block with \c {carvesInto} (a pumpkin), carves it facing the clicked side and
        wears by one (shears, decision E-472). Server side only. */
    bool carves = false;
    /*! Used on a block with \c {strippedInto} (a log), turns it into that block and wears by one
        (axes, decision E-753). Server side only. */
    bool strips = false;
    /*! The colour a dye gives (\c {"dye": "red"}): used on a block with \c {dyeProperty} that
        has this value, sets it and takes one item (the signal indicator light, decision E-765);
        empty for none. Server side only. */
    QString dye;
    /*! Used on a written sign (\c {"signInk"}, decision E-1541): \c {"glow"} makes its text glow
        (the glow ink sac), \c {"plain"} stops it glowing (the ink sac); empty for neither. Takes
        one item. Server side only. */
    QString signInk;
    /*! Used on a block face, lights fire in the cell in front of it and wears by one (flint and
        steel, decision E-393). Also reaches the client (the creative inventory files it under
        tools). */
    bool ignites = false;
    /*! Used on a crop, makes it grow by a few stages; on a sapling, lets it grow into its tree
        soon with fertilizeSaplingChance (bone meal, decision E-426). Server side only. */
    bool fertilizes = false;
    /*! Chance that a fertilizing item lets a sapling grow into its tree. */
    static constexpr double fertilizeSaplingChance = 0.45;
    /*! What a Signal Dispenser does with it (\c {"dispense"}, default \c {"throw"}). Server side
        only. */
    QcDispenseAction dispense = QcDispenseAction::Throw;
    /*! Drawn with the use button and shooting ammunition (a bow, decision E-425); reaches the
        client, which draws it while the button is held. */
    std::optional<QcLauncherDefinition> launcher;
    /*! Ammunition: the projectile (QcProjectileDefinition) it becomes when a launcher shoots it;
        empty when its kind is unknown (QcContentRegistry::finish). The name reaches the client,
        which draws a launcher only with ammunition. */
    QString projectile;
    /*! Thrown by hand with the use button as its projectile (a snowball, decision E-427); needs
        \c {projectile}. Reaches the client (arm swing and cooldown); launchers without an
        ammunition list do not shoot it. */
    std::optional<QcThrowableDefinition> throwable;
    /*! Drunk with the use button (milk, decision E-500); reaches the client, which sends the use
        as QcMsg::ConsumeItem. */
    std::optional<QcDrinkDefinition> drink;
    /*! The dial the client shows while the item is held (\c {"dial": "compass"} or \c {"clock"},
        decision E-769); reaches the client. */
    QcItemDial dial = QcItemDial::None;
    /*! An empty or filled map (\c {"map": "empty"} or \c {"filled"}, decision E-804); reaches
        the client. */
    QcMapItem map = QcMapItem::None;
    /*! The item a filled map is zoomed out with in the crafting grid (\c {"zoomsWith"}, eight
        around the map, decision E-804); empty for none. Server side only. */
    QString zoomsWith;
    /*! The filled map an empty map becomes when used (\c {"filledMap"}, decision E-804). Server
        side only. */
    QString filledMap;
    /*! A creature that comes out where the item places its liquid (a fish bucket, decision
        E-501): kept with the world like a bred animal. Server side only. */
    QString releasesMob;
    /*! A fishing rod (decision E-503): the use button casts and reels in its bobber. Only that
        it fishes reaches the client, which sends the use as QcMsg::ThrowItem. */
    std::optional<QcFishingDefinition> fishing;
    /*! Places a portable container (a backpack, decision E-832; the block's
        \c {container.portable}): the item carries the block's contents, stacks to one, opens
        from the hand and never goes into a portable container. Reaches the client. */
    bool portableContainer = false;
    /*! A portable container that opens from the hand (the block's \c {container.fromHand}: a
        backpack, not a shell box, decision E-1215). Reaches the client. */
    bool opensFromHand = false;

    /*! Returns the \a damage a stack of this item may carry (decision E-798): worn uses below
        the durability, else 0 (the map id of a filled map is item data, decision E-823). */
    [[nodiscard]] int keptDamage(int damage) const { return std::clamp(damage, 0, std::max(0, durability - 1)); }

    /*! Leaves out what does not go together with the projectile uses (when the content is
        finished): the use button throws a throwable item (QcClientLauncher::uses), so its other
        uses would never happen (decision E-427), and an empty ammunition list is dropped (the
        launcher then takes all ammunition that is not thrown). Returns the warnings, one per
        change. */
    [[nodiscard]] QStringList settleProjectileUses();
};
