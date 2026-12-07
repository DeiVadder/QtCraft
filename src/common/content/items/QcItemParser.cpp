// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/items/QcItemParser.h"

#include "common/content/blockbehaviour/QcHangingParser.h"
#include "common/content/effects/QcPotionParser.h"
#include "common/content/items/QcArmourParser.h"
#include "common/content/items/QcHoldParser.h"
#include "common/content/registry/QcContentFields.h"
#include "common/content/registry/QcJsonFieldReader.h"
#include "common/core/QcLogging.h"
#include "common/physics/QcGlideFlight.h"

#include <QJsonArray>

#include <algorithm>
#include <array>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// Reads one item definition: owns the definition being built and the reader of the item's JSON object.
// The parts run in a fixed order, later parts check fields that earlier parts read.
class ItemReader
{
public:
    ItemReader(const QJsonObject &json, const QString &packNamespace)
        : m_json(json)
        , m_namespace(packNamespace)
        , m_reader(json, u"item"_s, {})
    {
    }

    [[nodiscard]] QcResult<QcItemDefinition> read();

private:
    void parseBaseFields();
    void parseBlockUses();
    void parseProjectileUses();
    void parseDispense();
    void parseContainerUses();
    void parseFishing();
    void parseFlight();
    void applyStackRules();

    const QJsonObject &m_json;
    const QString &m_namespace;
    QcJsonFieldReader m_reader; // NOLINT(qc-member-access): the field reader of this parse; every read step goes through it
    QcItemDefinition m_item; // NOLINT(qc-member-access): the definition this parse fills field by field and returns
};

// What it does used on a block besides placing one: hoe, shovel, flint and steel, bone meal.
void ItemReader::parseBlockUses()
{
    m_item.tills = m_reader.boolean(u"tills"_s, false);
    m_item.flattens = m_reader.boolean(u"flattens"_s, false);
    m_item.carves = m_reader.boolean(u"carves"_s, false);
    m_item.strips = m_reader.boolean(u"strips"_s, false);
    m_item.dye = m_reader.string(u"dye"_s);
    m_item.signInk = m_reader.string(u"signInk"_s);
    if (!m_item.signInk.isEmpty() && m_item.signInk != u"glow"_s && m_item.signInk != u"plain"_s) {
        m_reader.fail(u"'signInk' must be glow or plain"_s);
    }
    const QString dial = m_reader.string(u"dial"_s);
    if (dial == u"compass"_s) {
        m_item.dial = QcItemDial::Compass;
    } else if (dial == u"clock"_s) {
        m_item.dial = QcItemDial::Clock;
    } else if (!dial.isEmpty()) {
        m_reader.fail(u"'dial' must be \"compass\" or \"clock\""_s);
    }
    const QString map = m_reader.string(u"map"_s);
    if (map == u"empty"_s) {
        m_item.map = QcMapItem::Empty;
    } else if (map == u"filled"_s) {
        m_item.map = QcMapItem::Filled;
    } else if (!map.isEmpty()) {
        m_reader.fail(u"'map' must be \"empty\" or \"filled\""_s);
    }
    if (m_item.map != QcMapItem::None && (!m_item.placesBlock.isEmpty() || m_item.durability > 0)) {
        m_reader.fail(u"a map neither places a block nor wears"_s);
    }
    m_item.zoomsWith = m_reader.name(u"zoomsWith"_s, m_namespace);
    if (!m_item.zoomsWith.isEmpty() && m_item.map != QcMapItem::Filled) {
        m_reader.fail(u"only a filled map has 'zoomsWith'"_s);
    }
    m_item.filledMap = m_reader.name(u"filledMap"_s, m_namespace);
    if ((m_item.map == QcMapItem::Empty) != !m_item.filledMap.isEmpty()) {
        m_reader.fail(u"an empty map, and only an empty map, names its 'filledMap'"_s);
    }
    m_item.ignites = m_reader.boolean(u"ignites"_s, false);
    if (m_item.ignites && (!m_item.placesBlock.isEmpty() || m_item.tills || m_item.flattens || m_item.scoops || m_item.bottles)) {
        m_reader.fail(u"an item that 'ignites' neither places, tills, flattens, scoops nor bottles"_s);
    }
    m_item.fertilizes = m_reader.boolean(u"fertilizes"_s, false);
    if (m_item.fertilizes && (!m_item.placesBlock.isEmpty() || m_item.ignites)) {
        m_reader.fail(u"an item that 'fertilizes' neither places nor ignites"_s);
    }
}

// "ammunition" of a launcher: item names and "#tag"s (decision E-427).
QStringList parseAmmunition(const QString &packNamespace, QcJsonFieldReader &reader)
{
    const QJsonValue value = reader.json.value(u"ammunition"_s);
    const QJsonArray list = value.toArray();
    if (!value.isUndefined() && (!value.isArray() || list.size() > 64)) {
        reader.fail(u"'ammunition' must be an array of at most 64 item names or tags"_s);
        return {};
    }
    QStringList names;
    for (const auto &entry : list) {
        const QString name = entry.isString() ? QcContentFields::qualifyIngredient(entry.toString(), packNamespace) : QString();
        if (name.isEmpty()) {
            reader.fail(u"invalid 'ammunition' entry"_s);
            return {};
        }
        names.append(name);
    }
    return names;
}

// What the item does with projectiles: a launcher, ammunition, thrown by hand (decisions E-425, E-427).
void ItemReader::parseProjectileUses()
{
    m_reader.nestedObject(u"launcher"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) {
        QcLauncherDefinition launcher;
        launcher.drawSeconds = nested.number(u"drawSeconds"_s, launcher.drawSeconds, 0.05, 10.0);
        launcher.speed = nested.number(u"speed"_s, launcher.speed, 1.0, QcProjectileDefinition::maxSpeed);
        launcher.minPower = nested.number(u"minPower"_s, launcher.minPower, 0.0, 1.0);
        launcher.ammunition = parseAmmunition(m_namespace, nested);
        const QJsonValue listed = nested.json.value(u"ammunition"_s);
        launcher.emptyAmmunitionList = listed.isArray() && listed.toArray().isEmpty();
        m_item.launcher = launcher;
    });
    m_item.projectile = m_reader.name(u"projectile"_s, m_namespace);
    m_reader.nestedObject(u"throwable"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) {
        QcThrowableDefinition throwable;
        throwable.speed = nested.number(u"speed"_s, throwable.speed, 1.0, QcProjectileDefinition::maxSpeed);
        throwable.cooldownSeconds = nested.number(u"cooldownSeconds"_s, throwable.cooldownSeconds, 0.0, 60.0);
        throwable.inaccuracyDegrees = nested.number(u"inaccuracyDegrees"_s, throwable.inaccuracyDegrees, 0.0, 45.0);
        m_item.throwable = throwable;
    });
    if (m_item.throwable && (m_item.launcher || !m_item.placesBlock.isEmpty() || m_item.food > 0 || m_item.armour)) {
        m_reader.fail(u"a 'throwable' item neither launches, places, is eaten nor worn"_s);
    }
    if (m_item.launcher && (!m_item.placesBlock.isEmpty() || m_item.food > 0 || m_item.armour)) {
        m_reader.fail(u"a 'launcher' neither places, is eaten nor worn"_s);
    }
}

// "dispense": throw (default), place_liquid, scoop, equip, ignite or shoot, checked against what the item is.
void ItemReader::parseDispense()
{
    // Each action but throw, and what the item needs for it.
    struct Action
    {
        const char16_t *name;
        QcDispenseAction action;
        bool (*fits)(const QcItemDefinition &item);
        const char16_t *needs;
    };
    static constexpr std::array<Action, 5> actions{{
        {u"place_liquid", QcDispenseAction::PlaceLiquid,
         [](const QcItemDefinition &item) { return !item.placesBlock.isEmpty() && !item.emptiesTo.isEmpty(); }, u"'places' and 'emptiesTo'"},
        {u"scoop", QcDispenseAction::Scoop, [](const QcItemDefinition &item) { return item.scoops; }, u"'scoops'"},
        {u"equip", QcDispenseAction::Equip, [](const QcItemDefinition &item) { return item.armour.has_value(); }, u"'armour'"},
        {u"ignite", QcDispenseAction::Ignite, [](const QcItemDefinition &item) { return item.ignites; }, u"'ignites'"},
        {u"shoot", QcDispenseAction::Shoot, [](const QcItemDefinition &item) { return !item.projectile.isEmpty(); }, u"'projectile'"},
    }};

    const QString action = m_reader.string(u"dispense"_s, u"throw"_s);
    const auto found = std::ranges::find_if(actions, [&action](const Action &candidate) { return action == QStringView(candidate.name); });
    if (found != actions.end()) {
        m_item.dispense = found->action;
        if (!found->fits(m_item)) {
            m_reader.fail(u"'dispense': %1 needs %2"_s.arg(action, QStringView(found->needs)));
        }
    } else if (action != u"throw"_s) {
        m_reader.fail(u"'dispense' must be throw, place_liquid, scoop, equip, ignite or shoot"_s);
    }
}

// Drinks and fish buckets (decisions E-500, E-501): "drink": {"clearsEffects": true} and "releases".
void ItemReader::parseContainerUses()
{
    m_reader.nestedObject(u"drink"_s, [&](const QJsonObject &json, QcJsonFieldReader &nested) {
        QcDrinkDefinition drink;
        drink.clearsEffects = nested.boolean(u"clearsEffects"_s, false);
        drink.effects = QcPotionParser::parseEffects(json, nested, m_namespace);
        m_item.drink = drink;
    });
    if (m_item.drink && (m_item.food > 0 || m_item.armour || !m_item.placesBlock.isEmpty() || m_item.throwable || m_item.launcher)) {
        m_reader.fail(u"a 'drink' is neither eaten, worn, placed, thrown nor launches"_s);
    }
    m_item.releasesMob = m_reader.name(u"releases"_s, m_namespace);
    if (!m_item.releasesMob.isEmpty() && m_item.placesBlock.isEmpty()) {
        m_reader.fail(u"'releases' needs 'places' (the liquid the creature comes out in)"_s);
    }
}

// The loot table of a fishing rod: [{"item" | "table", "weight", "count", "quality"}, ...]
// (decisions E-503, E-1255).
QList<QcFishingLoot> parseFishingLoot(const QString &packNamespace, QcJsonFieldReader &reader)
{
    const QJsonValue value = reader.json.value(u"loot"_s);
    const QJsonArray list = value.toArray();
    if (!value.isArray() || list.isEmpty() || list.size() > 64) {
        reader.fail(u"'loot' must be an array of 1 to 64 entries"_s);
        return {};
    }

    QList<QcFishingLoot> loot;
    for (const auto &entry : list) {
        QcJsonFieldReader nested{entry.toObject(), reader.context + u" loot"_s, {}};
        QcFishingLoot one;
        one.item = nested.name(u"item"_s, packNamespace);
        one.table = nested.name(u"table"_s, packNamespace);
        if (!entry.isObject() || one.item.isEmpty() == one.table.isEmpty()) {
            nested.fail(u"every entry needs an 'item' or a 'table'"_s);
        }
        // A table draws its own counts (decision E-1255).
        if (!one.table.isEmpty() && entry.toObject().contains(u"count"_s)) {
            nested.fail(u"an entry with a 'table' takes no 'count'"_s);
        }
        one.weight = nested.integer(u"weight"_s, one.weight, 1, 10000);
        one.count = nested.integer(u"count"_s, one.count, 1, 64);
        one.quality = nested.integer(u"quality"_s, 0, -100, 100);
        reader.adopt(nested);
        loot.append(one);
    }
    return loot;
}

// "fishing": a fishing rod's bobber, wait, bite and loot (decision E-503).
void ItemReader::parseFishing()
{
    m_reader.nestedObject(u"fishing"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) {
        QcFishingDefinition fishing;
        fishing.bobber = nested.name(u"bobber"_s, m_namespace);
        if (fishing.bobber.isEmpty()) {
            nested.fail(u"'bobber' (a projectile kind) is required"_s);
        }
        fishing.speed = nested.number(u"speed"_s, fishing.speed, 1.0, QcProjectileDefinition::maxSpeed);
        fishing.minSeconds = nested.number(u"minSeconds"_s, fishing.minSeconds, 0.05, 3600.0);
        fishing.maxSeconds = nested.number(u"maxSeconds"_s, fishing.maxSeconds, fishing.minSeconds, 3600.0);
        fishing.rainFactor = nested.number(u"rainFactor"_s, fishing.rainFactor, 0.01, 10.0);
        fishing.biteSeconds = nested.number(u"biteSeconds"_s, fishing.biteSeconds, 0.05, 60.0);
        fishing.maxDistance = nested.number(u"maxDistance"_s, fishing.maxDistance, 1.0, 128.0);
        fishing.castSound = nested.name(u"castSound"_s, m_namespace);
        fishing.biteSound = nested.name(u"biteSound"_s, m_namespace);
        fishing.loot = parseFishingLoot(m_namespace, nested);
        m_item.fishing = fishing;
    });
    if (m_item.fishing && (m_item.throwable || m_item.launcher || !m_item.placesBlock.isEmpty() || m_item.food > 0 || m_item.armour || m_item.drink)) {
        m_reader.fail(u"a 'fishing' rod neither throws, launches, places, is eaten, drunk nor worn"_s);
    }
}

// Wings worn in the chest slot (decision E-1340) and a firework rocket that pushes the glide
// (decision E-1342).
void ItemReader::parseFlight()
{
    m_item.glider = m_reader.name(u"glider"_s, m_namespace);
    if (m_item.glides() && (!m_item.armour || m_item.armour->slot != QcEquipmentSlot::Chest)) {
        m_reader.fail(u"wings ('glider') are worn in the chest slot: they need 'armour' with the slot 'chest'"_s);
    }
    m_reader.nestedObject(u"rocket"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_item.rocketFlight = nested.integer(u"flight"_s, 1, 1, QcGlideFlight::maxRocketFlight);
    });
    // The trail of a projectile that looks like it (decision E-1392).
    m_reader.nestedObject(u"trail"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        const std::optional<QcParticleKind> kind = QcAtmosphere::particleKind(nested.string(u"particle"_s));
        if (!kind) {
            nested.fail(u"'trail' needs a known 'particle'"_s);
            return;
        }
        m_item.trail = QcParticleChance{*kind, nested.number(u"perTick"_s, 1.0, 0.0, QcItemDefinition::maxTrailPerTick)};
    });
    // The spyglass (decision E-1529).
    m_reader.nestedObject(u"spyglass"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_item.spyglass = QcSpyglassDefinition{.zoom = nested.number(u"zoom"_s, 0.1, 0.01, 1.0),
                                               .seconds = nested.number(u"seconds"_s, 60.0, 1.0, 3600.0),
                                               .useSound = nested.name(u"useSound"_s, m_namespace),
                                               .stopSound = nested.name(u"stopSound"_s, m_namespace)};
    });
}

void ItemReader::parseBaseFields()
{
    m_item.texture = m_reader.name(u"texture"_s, m_namespace, m_item.name);
    m_item.maxStack = m_reader.integer(u"maxStack"_s, 64, 1, QcItemDefinition::maxStackLimit);
    m_item.placesBlock = m_reader.name(u"places"_s, m_namespace);
    m_item.tool = m_reader.string(u"tool"_s);
    m_item.toolLevel = m_reader.integer(u"toolLevel"_s, 0, 0, 100);
    m_item.toolSpeed = m_reader.number(u"toolSpeed"_s, 1.0, 0.1, 100.0);
    m_item.durability = m_reader.integer(u"durability"_s, 0, 0, 100000);
    m_item.enchantability = m_reader.integer(u"enchantability"_s, 0, 0, 100);
    m_item.enchantsInto = m_reader.name(u"enchantsInto"_s, m_namespace);
    m_item.storesEnchantments = m_reader.boolean(u"storesEnchantments"_s, false);
    m_item.glint = m_reader.boolean(u"glint"_s, false);
    m_item.liquidColour = m_reader.colour(u"liquidColour"_s);
    m_item.repairWith = m_reader.string(u"repairWith"_s);
    m_item.namesCreatures = m_reader.boolean(u"nameTag"_s, false);
    m_item.attackDamage = m_reader.number(u"attackDamage"_s, 1.0, 0.0, 1000.0);
    // Whole food points; larger values (older content) fill the bar completely.
    m_item.food = static_cast<int>(std::lround(std::min(m_reader.number(u"food"_s, 0.0, 0.0, 100.0), static_cast<double>(QcItemDefinition::maxFood))));
    m_item.saturation = m_reader.number(u"saturation"_s, QcItemDefinition::defaultSaturationModifier, 0.0, QcItemDefinition::maxSaturationModifier);
    m_item.cures = QcContentFields::parseNames(u"cures"_s, m_namespace, m_reader);
    m_item.alwaysEdible = m_reader.boolean(u"alwaysEdible"_s, false);
    m_reader.nestedObject(u"teleports"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_item.teleports = QcEatTeleport{.range = nested.number(u"range"_s, 8.0, 1.0, 64.0),
                                         .attempts = nested.integer(u"attempts"_s, 16, 1, 64),
                                         .cooldownSeconds = nested.number(u"cooldownSeconds"_s, 1.0, 0.0, 60.0),
                                         .sound = nested.name(u"sound"_s, m_namespace)};
    });
    m_reader.nestedObject(u"horn"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_item.horn = QcHornDefinition{.sound = nested.name(u"sound"_s, m_namespace),
                                       .cooldownSeconds = nested.number(u"cooldownSeconds"_s, 7.0, 0.0, 60.0)};
    });
    if (m_item.horn && (m_item.horn->sound.isEmpty() || m_item.food > 0)) {
        m_reader.fail(u"'horn' needs a 'sound' and no 'food'"_s);
    }
    if (m_item.teleports && m_item.food <= 0) {
        m_reader.fail(u"'teleports' needs 'food'"_s);
    }
    m_item.fuelSeconds = m_reader.number(u"fuelSeconds"_s, 0.0, 0.0, QcContentFields::maxFuelSeconds);
    m_item.tags = QcContentFields::parseTags(m_json.value(u"tags"_s), m_namespace, m_reader);
    m_item.scoops = m_reader.boolean(u"scoops"_s, false);
    m_item.bottles = m_reader.boolean(u"bottles"_s, false);
    m_item.emptiesTo = m_reader.name(u"emptiesTo"_s, m_namespace);
    m_item.placesStand = m_reader.boolean(u"placesStand"_s, false);
    m_item.placesCart = m_reader.boolean(u"placesCart"_s, false);
    m_item.placesCreature = m_reader.name(u"placesCreature"_s, m_namespace);
    m_item.placesOn = QcContentFields::parseNames(u"placesOn"_s, m_namespace, m_reader);
    if (m_item.placesCreature.isEmpty() != m_item.placesOn.isEmpty()) {
        m_reader.fail(u"'placesCreature' and 'placesOn' come together"_s);
    }
    if (m_item.placesStand && m_item.placesCart) {
        m_reader.fail(u"an item places either an armour stand or a minecart"_s);
    }
    m_item.cartBlock = m_reader.name(u"cartBlock"_s, m_namespace);
    if (!m_item.cartBlock.isEmpty() && !m_item.placesCart) {
        m_reader.fail(u"only an item that places a minecart has a 'cartBlock'"_s);
    }
    m_item.boatBlock = m_reader.name(u"boatBlock"_s, m_namespace);
    if (m_item.placesBoat() && (m_item.placesStand || m_item.placesCart)) {
        m_reader.fail(u"an item places either a boat, an armour stand or a minecart"_s);
    }
}

void ItemReader::applyStackRules()
{
    if (!m_item.tool.isEmpty() && m_item.maxStack != 1 && !m_json.contains(u"maxStack"_s)) {
        m_item.maxStack = 1;
    }
    // Items that wear out stack to one, so stacks of equal damage (QcItemStack::stacksWith) are
    // never worn tools (decision E-798); a larger maxStack given in the file is overridden.
    if (m_item.durability > 0 && m_item.maxStack != 1 && m_json.contains(u"maxStack"_s)) {
        qCWarning(lcRegistry) << "item" << m_item.name << "has a durability: 'maxStack'" << m_item.maxStack << "overridden to 1";
    }
    // An equipment slot holds one item.
    if (m_item.armour || m_item.durability > 0) {
        m_item.maxStack = 1;
    }
    // Burnt fuel leaves its container in the fuel slot, which has room for it only after the last item.
    if (m_item.fuelSeconds > 0.0 && !m_item.emptiesTo.isEmpty() && m_item.maxStack != 1) {
        m_reader.fail(u"fuel with 'emptiesTo' (a container) needs 'maxStack' 1"_s);
    }

    // One click either takes the liquid (bucket) or fills from it (bottle); never both.
    if (m_item.scoops && m_item.bottles) {
        m_reader.fail(u"'scoops' and 'bottles' exclude each other"_s);
    }
}

QcResult<QcItemDefinition> ItemReader::read()
{
    m_item.name = m_reader.name(u"name"_s, m_namespace);
    if (m_item.name.isEmpty()) {
        return qcError(m_reader.ok() ? u"item: 'name' is required"_s : m_reader.error);
    }

    m_reader.context = u"item '%1'"_s.arg(m_item.name);
    m_item.translationKey = m_reader.string(u"translation"_s, QcContentFields::translationKey(u"item"_s, m_item.name));
    m_item.descriptionKey = m_reader.string(u"description"_s, m_item.translationKey + u".description"_s);

    parseBaseFields();
    parseBlockUses();
    m_reader.nestedObject(u"armour"_s, [this](const QJsonObject &object, QcJsonFieldReader &nested) {
        m_item.armour = QcArmourParser::parseArmour(object, m_namespace, m_item.name, nested);
    });
    m_reader.nestedObject(u"hangs"_s, [this](const QJsonObject &object, QcJsonFieldReader &nested) {
        m_item.hangs = QcHangingParser::parseHanging(object, m_namespace, nested);
    });
    m_item.hold = QcHoldParser::holdOf(m_reader);
    if (m_item.hangs && (m_item.placesStand || m_item.placesCart || m_item.placesBoat() || !m_item.placesBlock.isEmpty())) {
        m_reader.fail(u"an item that hangs places no block, stand, minecart or boat"_s);
    }

    parseProjectileUses();
    parseDispense();
    parseContainerUses();
    parseFishing();
    parseFlight();
    applyStackRules();

    if (!m_reader.ok()) {
        return qcError(m_reader.error);
    }
    return std::move(m_item);
}

} // namespace

namespace QcItemParser {

[[nodiscard]] QcResult<QcItemDefinition> parseItem(const QJsonObject &json, const QString &packNamespace)
{
    return ItemReader(json, packNamespace).read();
}

} // namespace QcItemParser
