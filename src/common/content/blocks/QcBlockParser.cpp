// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/blocks/QcBlockParser.h"

#include "common/content/blockbehaviour/QcBlastParser.h"
#include "common/content/blockbehaviour/QcCavePlantParser.h"
#include "common/content/blockbehaviour/QcLiquidParser.h"
#include "common/content/blockbehaviour/QcRailParser.h"
#include "common/content/blockbehaviour/QcSignalParser.h"
#include "common/content/blockbehaviour/QcSpawnerParser.h"
#include "common/content/blocks/QcBlockStateTable.h"
#include "common/content/blocks/QcBlockTextureParser.h"
#include "common/content/blocks/QcDropBonusParser.h"
#include "common/content/blocks/QcGatewayDefinition.h"
#include "common/content/blocks/QcShapeParser.h"
#include "common/content/items/QcHoldParser.h"
#include "common/content/recipes/QcCookingParser.h"
#include "common/content/recipes/QcFarmingParser.h"
#include "common/content/registry/QcContentFields.h"
#include "common/content/registry/QcContentNames.h"
#include "common/content/registry/QcJsonFieldReader.h"
#include "common/content/registry/QcSoundKeys.h"
#include "common/content/worldgen/QcAtmosphereParser.h"
#include "common/gameplay/QcHiveBees.h"

#include <QJsonArray>

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

[[nodiscard]] std::optional<QcRenderLayer> renderLayerFromName(const QString &name)
{
    if (name == u"opaque"_s) {
        return QcRenderLayer::Opaque;
    }
    if (name == u"cutout"_s) {
        return QcRenderLayer::Cutout;
    }
    if (name == u"translucent"_s) {
        return QcRenderLayer::Translucent;
    }
    if (name == u"invisible"_s) {
        return QcRenderLayer::Invisible;
    }
    return std::nullopt;
}

bool isCross(const QcBlockDefinition &block)
{
    return block.shapeName == u"qtcraft:cross"_s;
}


// The value `name` stands for in `table`; none when it names none.
template<typename Value, std::size_t count>
[[nodiscard]] std::optional<Value> named(const std::array<std::pair<QStringView, Value>, count> &table, const QString &name)
{
    const auto found = std::ranges::find_if(table, [&name](const auto &entry) { return entry.first == name; });
    return found != table.end() ? std::optional<Value>(found->second) : std::nullopt;
}

// Whether the block has the state property `name` with all of `values`.
bool hasValues(const QcBlockDefinition &block, const QString &name, const QStringList &values)
{
    const auto property = std::ranges::find(block.properties, name, &QcBlockProperty::name);
    return property != block.properties.cend() && std::ranges::all_of(values, [&](const QString &value) { return property->values.contains(value); });
}

// Reads one block definition: owns the definition being built and the reader of the block's JSON
// object. The parts run in a fixed order, later parts check fields that earlier parts read.
class BlockReader
{
public:
    BlockReader(const QJsonObject &json, const QString &packNamespace)
        : m_json(json)
        , m_namespace(packNamespace)
        , m_reader(json, u"block"_s, {})
    {
    }

    [[nodiscard]] QcResult<QcBlockDefinition> read();

private:
    void readNamedObjects();
    void readShapeField();
    void readRenderFields();
    void readStates();
    void readPlacementFields();
    void readConnects(const QJsonObject &connectJson, QcJsonFieldReader &connectReader);
    void readContainer(QcJsonFieldReader &containerReader);
    void readMiningFields();
    void readInfested(QcJsonFieldReader &infestedReader);
    void readAnvilSwap(QcJsonFieldReader &swapReader);
    void readMachine(const QJsonObject &machineJson, QcJsonFieldReader &machineReader);
    void readDrops();
    void readFlow();
    void readBehaviourFields();
    void readFireFields();
    void readMovementFields();
    void readSinking(QcJsonFieldReader &sinkReader);
    void readGround();
    void readGrowth(QcJsonFieldReader &growthReader);
    void readFarming();
    void readSounds(QcJsonFieldReader &soundReader);
    void readTextures();

    const QJsonObject &m_json;
    const QString &m_namespace;
    QcJsonFieldReader m_reader; // NOLINT(qc-member-access): the field reader of this parse; every read step goes through it
    QcBlockDefinition m_block; // NOLINT(qc-member-access): the definition this parse fills field by field and returns
};

// "cube" and "cross" always name the base shapes; other names resolve in the pack's namespace.
void BlockReader::readShapeField()
{
    const QJsonValue shapeValue = m_json.value(u"shape"_s);
    if (shapeValue.isObject()) {
        const QJsonObject inlineShape = shapeValue.toObject();
        QcJsonFieldReader shapeReader{inlineShape, m_reader.context + u" shape"_s, {}};
        m_block.shape = QcShapeParser::parseShapeBody(inlineShape, shapeReader);
        m_reader.adopt(shapeReader);
    } else if (shapeValue.isString()) {
        const QString shapeName = shapeValue.toString();
        if (shapeName == u"cross"_s || shapeName == u"cube"_s) {
            m_block.shapeName = u"qtcraft:"_s + shapeName;
        } else {
            m_block.shapeName = m_reader.name(u"shape"_s, m_namespace);
        }
        if (m_block.shapeName == u"qtcraft:cube"_s) {
            m_block.shapeName.clear();
        }
    } else if (!shapeValue.isUndefined()) {
        m_reader.fail(u"'shape' must be a shape name or an inline shape object"_s);
    }
}

void BlockReader::readRenderFields()
{
    const bool cross = isCross(m_block);
    const QString layerName = m_reader.string(u"render"_s, cross ? u"cutout"_s : u"opaque"_s);
    const std::optional<QcRenderLayer> layer = renderLayerFromName(layerName);
    if (!layer) {
        m_reader.fail(u"'render' must be opaque, cutout, translucent or invisible"_s);
    }

    m_block.renderLayer = layer.value_or(QcRenderLayer::Opaque);
    const bool fullCube = m_block.renderLayer == QcRenderLayer::Opaque && !cross;
    m_block.solid = m_reader.boolean(u"solid"_s, !cross);
    m_block.opaque = m_reader.boolean(u"opaque"_s, fullCube);
    if (cross && (m_block.opaque || m_block.renderLayer == QcRenderLayer::Opaque)) {
        m_reader.fail(u"cross-shaped blocks must use render cutout or translucent and cannot be opaque"_s);
    }

    m_block.liquid = m_reader.boolean(u"liquid"_s, false);
    m_block.replaceable = m_reader.boolean(u"replaceable"_s, false);
}

void BlockReader::readStates()
{
    const QJsonValue states = m_json.value(u"states"_s);
    if (!states.isUndefined() && (!states.isObject() || states.toObject().size() > QcBlockProperty::maxProperties)) {
        m_reader.fail(u"'states' must be an object of at most %1 properties"_s.arg(QcBlockProperty::maxProperties));
    }

    const QJsonObject stateJson = states.toObject();
    for (auto it = stateJson.constBegin(); it != stateJson.constEnd(); ++it) {
        QcBlockProperty property;
        property.name = it.key();
        const QJsonArray values = it.value().toArray();
        for (const auto &value : values) {
            const std::optional<QString> text = QcContentFields::stateValue(value);
            if (!text) {
                m_reader.fail(u"state values must be strings or booleans"_s);
                break;
            }
            property.values.append(*text);
        }
        m_block.properties.append(std::move(property));
    }

    // The first listed value is the default; JSON keeps the order of array entries.
    if (const QString problem = QcBlockStateTable::problem(m_block); m_reader.ok() && !problem.isEmpty()) {
        m_reader.fail(problem);
    }
}

void BlockReader::readPlacementFields()
{
    m_block.lightLevel = m_reader.integer(u"light"_s, 0, 0, QcBlockDefinition::maxLightLevel);
    m_block.climbable = m_reader.boolean(u"climbable"_s, false);
    m_block.toggles = m_reader.boolean(u"toggles"_s, false);
    m_block.hops = m_reader.boolean(u"hops"_s, false);
    m_block.gateway = QcGatewayDefinition::parse(m_reader, m_namespace);
    m_block.door = m_reader.boolean(u"door"_s, false);
    m_block.bed = m_reader.boolean(u"bed"_s, false);
    // A bed is placed as two halves along its facing: without both it could never be placed.
    if (m_block.bed && (!hasValues(m_block, u"part"_s, {u"foot"_s, u"head"_s})
                        || !hasValues(m_block, u"facing"_s, {u"north"_s, u"east"_s, u"south"_s, u"west"_s}))) {
        m_reader.fail(u"a bed needs the states 'part' (foot, head) and 'facing' (north, east, south, west)"_s);
    }

    static constexpr std::array<std::pair<QStringView, QcFacingRule>, 5> facings{
        {{u"away", QcFacingRule::Away}, {u"toward", QcFacingRule::Toward}, {u"into", QcFacingRule::Into}, {u"against", QcFacingRule::Against}, {u"out", QcFacingRule::Out}}};
    const std::optional<QcFacingRule> facing = named(facings, m_reader.string(u"facing"_s, u"away"_s));
    m_block.facingRule = facing.value_or(QcFacingRule::Away);
    if (!facing) {
        m_reader.fail(u"'facing' must be away, toward, into, against or out"_s);
    }

    static constexpr std::array<QStringView, 5> stairShapes{u"straight", u"inner_left", u"inner_right", u"outer_left", u"outer_right"};
    const bool stairShape = std::ranges::all_of(stairShapes, [this](QStringView shape) { return hasValues(m_block, u"shape"_s, {shape.toString()}); });
    m_block.stairs = stairShape && hasValues(m_block, u"half"_s, {u"bottom"_s, u"top"_s})
                     && hasValues(m_block, u"facing"_s, {u"north"_s, u"east"_s, u"south"_s, u"west"_s});

    static constexpr std::array<std::pair<QStringView, QcBlockSupport>, 5> supports{
        {{u"none", QcBlockSupport::None}, {u"below", QcBlockSupport::Below}, {u"above", QcBlockSupport::Above},
         {u"attached", QcBlockSupport::Attached}, {u"portal", QcBlockSupport::Portal}}};
    const std::optional<QcBlockSupport> support = named(supports, m_reader.string(u"support"_s, isCross(m_block) ? u"below"_s : u"none"_s));
    m_block.support = support.value_or(QcBlockSupport::None);
    if (!support) {
        m_reader.fail(u"'support' must be none, below, above, attached or portal"_s);
    }
}

void BlockReader::readConnects(const QJsonObject &connectJson, QcJsonFieldReader &connectReader)
{
    m_block.connectGroup = connectReader.string(u"group"_s);
    m_block.connectsToSolids = connectReader.boolean(u"solids"_s, true);

    const QJsonArray targets = connectJson.value(u"to"_s).toArray();
    for (const auto &target : targets) {
        if (!target.isString() || target.toString().isEmpty() || target.toString().size() > 64 || m_block.connectsTo.size() >= 16) {
            connectReader.fail(u"'to' must list at most 16 group names"_s);
            break;
        }
        m_block.connectsTo.append(target.toString());
    }

    // Without `to` a block connects to its own group; `"to": []` makes it a member only (the
    // tripwire hook, which tripwire connects to).
    if (!connectJson.contains(u"to"_s) && !m_block.connectGroup.isEmpty()) {
        m_block.connectsTo.append(m_block.connectGroup);
    }
    if (m_block.connectGroup.size() > 64) {
        connectReader.fail(u"'group' is too long"_s);
    }
}

void BlockReader::readContainer(QcJsonFieldReader &containerReader)
{
    m_block.containerSlots = containerReader.integer(u"slots"_s, 27, 1, QcBlockDefinition::maxContainerSlots);
    m_block.containerColumns = containerReader.integer(u"columns"_s, 9, 1, 9);
    m_block.portableContainer = containerReader.boolean(u"portable"_s, false);
    m_block.portableFromHand = containerReader.boolean(u"fromHand"_s, true);
    m_block.containerOpenSound = containerReader.name(u"openSound"_s, m_namespace);
    m_block.containerCloseSound = containerReader.name(u"closeSound"_s, m_namespace);
    m_block.personalContainer = containerReader.boolean(u"perPlayer"_s, false);
    if (containerReader.ok() && m_block.personalContainer
        && (m_block.portableContainer || m_block.containerSlots != QcBlockDefinition::personalContainerSlots)) {
        containerReader.fail(u"a container with 'perPlayer' has %1 slots and is not portable"_s.arg(QcBlockDefinition::personalContainerSlots));
    }
    // Hoppers, droppers and dispensers move items in and out of their own slots, which a personal
    // container does not have (decision E-1220).
    const QString signalType = m_json.value(u"signal"_s).toObject().value(u"type"_s).toString();
    if (containerReader.ok() && m_block.personalContainer && (signalType == u"hopper"_s || signalType == u"dispenser"_s)) {
        containerReader.fail(u"a hopper, dropper or dispenser cannot have 'perPlayer'"_s);
    }
    if (containerReader.ok() && (m_block.opensCrafting || m_json.contains(u"machine"_s))) {
        containerReader.fail(u"a block cannot store items and also be a crafting table or machine"_s);
    }
}

void BlockReader::readMiningFields()
{
    m_block.lightOpacity = m_reader.integer(u"lightOpacity"_s, m_block.opaque ? 15 : (m_block.liquid ? 2 : 0), 0, 15);
    m_block.hardness = m_reader.number(u"hardness"_s, 1.0, -1.0, 1000.0);
    m_block.tool = m_reader.string(u"tool"_s);
    m_block.toolLevel = m_reader.integer(u"toolLevel"_s, 0, 0, 100);
    m_block.opensCrafting = m_reader.boolean(u"crafting"_s, false);
    m_block.opensStonecutter = m_reader.boolean(u"stonecutter"_s, false);
    m_block.opensEnchanting = m_reader.boolean(u"enchanting"_s, false);
    m_block.opensAnvil = m_reader.boolean(u"anvil"_s, false);
    m_block.opensSmithing = m_reader.boolean(u"smithing"_s, false);
    m_block.opensGrindstone = m_reader.boolean(u"grindstone"_s, false);
    m_block.opensBeacon = m_reader.boolean(u"beacon"_s, false);
    m_block.beamColour = m_reader.colour(u"beamColour"_s);
    m_block.wearsInto = m_reader.name(u"wearsInto"_s, m_namespace);
    m_block.fuelSeconds = m_reader.number(u"fuelSeconds"_s, 0.0, 0.0, QcContentFields::maxFuelSeconds);
}

// An infested block (decision E-453): the block it stands in for and the creature inside.
void BlockReader::readInfested(QcJsonFieldReader &infestedReader)
{
    m_block.infestsBlock = infestedReader.name(u"block"_s, m_namespace);
    m_block.infestsMob = infestedReader.name(u"mob"_s, m_namespace);
    if (infestedReader.ok() && (m_block.infestsBlock.isEmpty() || m_block.infestsMob.isEmpty())) {
        infestedReader.fail(u"needs 'block' and 'mob'"_s);
    }
}

// An anvil swap (decision E-870): the block it turns into and the item that pays for it.
void BlockReader::readAnvilSwap(QcJsonFieldReader &swapReader)
{
    QcAnvilSwap swap{swapReader.name(u"into"_s, m_namespace), swapReader.name(u"with"_s, m_namespace)};
    if (swapReader.ok() && (swap.into.isEmpty() || swap.with.isEmpty())) {
        swapReader.fail(u"needs 'into' and 'with'"_s);
        return;
    }
    m_block.anvilSwap = std::move(swap);
}

void BlockReader::readMachine(const QJsonObject &machineJson, QcJsonFieldReader &machineReader)
{
    m_block.machine = QcCookingParser::parseMachine(machineJson, machineReader, m_namespace);
    if (machineReader.ok() && m_block.opensCrafting) {
        machineReader.fail(u"a block cannot be a crafting table and a machine"_s);
    }
}

void BlockReader::readDrops()
{
    m_block.silkTouchDrop = QcDropBonusParser::silkTouchDrop(m_reader, m_block.name, m_namespace);
    const QJsonValue drops = m_json.value(u"drops"_s);
    if (drops.isUndefined()) {
        m_block.drops = {{m_block.name, 1}};
        return;
    }

    if (!drops.isArray() || drops.toArray().size() > 64) {
        m_reader.fail(u"'drops' must be an array of at most 64 entries"_s);
        return;
    }

    const QJsonArray dropList = drops.toArray();
    for (const auto &entry : dropList) {
        if (!entry.isObject()) {
            m_reader.fail(u"'drops' entries must be objects"_s);
            break;
        }
        const QJsonObject dropJson = entry.toObject();
        QcJsonFieldReader dropReader{dropJson, m_reader.context, {}};
        const QcItemDrop plain{dropReader.name(u"item"_s, m_namespace), dropReader.integer(u"count"_s, 1, 1, 64),
                               dropReader.number(u"chance"_s, 1.0, 0.0, 1.0), QcShapeParser::parseConditions(dropJson, dropReader),
                               dropReader.integer(u"maxCount"_s, 0, 0, 64)};
        // Fortune and the reference's alternatives (decisions E-1251, E-1252).
        QcItemDrop drop = QcDropBonusParser::withBonus(plain, dropReader, u"fortune"_s);
        drop.otherwise = dropReader.boolean(u"otherwise"_s, false);
        drop.withTool = dropReader.boolean(u"withTool"_s, false);
        if (!dropReader.ok() || drop.item.isEmpty()) {
            // A problem inside the entry comes first; it names the place itself.
            m_reader.adopt(dropReader);
            m_reader.fail(u"drop needs an 'item'"_s);
            break;
        }
        // Conditions name states of the block itself (decision E-289).
        for (const QcShapeCondition &condition : std::as_const(drop.when)) {
            const QcBlockProperty *property = m_block.property(condition.property);
            const bool known = property && std::ranges::all_of(condition.values, [property](const QString &value) {
                                   return property->values.contains(value);
                               });
            if (!known) {
                m_reader.fail(u"drop 'when' names an unknown state '%1'"_s.arg(condition.property));
            }
        }
        m_block.drops.append(drop);
    }
}

void BlockReader::readFlow()
{
    const QJsonValue flow = m_json.value(u"flow"_s);
    if (!flow.isUndefined() && (!flow.isObject() || !m_block.liquid)) {
        m_reader.fail(u"'flow' must be an object and needs 'liquid': true"_s);
        return;
    }
    if (!flow.isObject()) {
        return;
    }

    const QJsonObject flowJson = flow.toObject();
    QcJsonFieldReader flowReader{flowJson, m_reader.context + u" flow"_s, {}};
    m_block.flow = QcLiquidParser::parseFlow(flowJson, flowReader, m_namespace);

    QcLiquidParser::checkStates(m_block, flowReader);
    m_reader.adopt(flowReader);
}

void BlockReader::readBehaviourFields()
{
    m_block.contactDamage = m_reader.number(u"contactDamage"_s, 0.0, 0.0, 100.0);
    m_block.burnsItems = m_reader.boolean(u"burnsItems"_s, true);
    m_block.floats = m_reader.boolean(u"floats"_s, false);
    m_block.washable = m_reader.boolean(u"washable"_s, isCross(m_block));
    m_block.falls = m_reader.boolean(u"falls"_s, false);
    m_block.landingDamage = m_reader.number(u"landingDamage"_s, 0.0, 0.0, QcBlockDefinition::landingDamageLimit);
    m_block.landingDamageMax = m_reader.number(u"landingDamageMax"_s, QcBlockDefinition::landingDamageLimit, 0.0,
                                               QcBlockDefinition::landingDamageLimit);
    if (m_block.falls && (m_block.liquid || !m_block.solid)) {
        m_reader.fail(u"only solid blocks can fall"_s);
    }
    m_block.rail = m_reader.boolean(u"rail"_s, false);
    m_block.railAction = QcRailParser::parseAction(m_block, m_reader);
    m_block.supportsAbove = m_reader.boolean(u"supportsAbove"_s, false);
    if (m_block.rail) {
        QcRailParser::checkStates(m_block, m_reader);
    }
}

// Fire, flammability and eternal fire (decision E-392).
void BlockReader::readFireFields()
{
    QcFireDefinition fire;
    fire.isFire = m_reader.boolean(u"fire"_s, false);
    fire.eternal = m_reader.boolean(u"eternalFire"_s, false);
    fire.fireAbove = m_reader.name(u"fireAbove"_s, m_namespace);
    fire.setsAlightSeconds = m_reader.integer(u"setsAlight"_s, 0, 0, QcFireDefinition::maxAlightSeconds);
    m_block.contactFire = m_reader.boolean(u"contactFire"_s, fire.setsAlightSeconds > 0);
    fire.sparks = m_reader.integer(u"sparks"_s, 0, 0, QcFireDefinition::maxChance);
    m_reader.nestedObject(u"flammable"_s, [&fire](const QJsonObject &, QcJsonFieldReader &nested) {
        fire.ignite = nested.integer(u"ignite"_s, 0, 0, QcFireDefinition::maxChance);
        fire.burn = nested.integer(u"burn"_s, 0, 0, QcFireDefinition::maxChance);
    });
    m_block.fire = fire;

    if (fire.isFire && (m_block.solid || m_block.liquid || fire.isFlammable() || fire.eternal)) {
        m_reader.fail(u"fire must be neither solid nor liquid, flammable or eternal"_s);
    }
    if (fire.isFire && !fire.fireAbove.isEmpty()) {
        m_reader.fail(u"fire cannot have 'fireAbove'"_s);
    }
    if (fire.isFire && m_block.lightOpacity != 0) {
        m_reader.fail(u"fire must have 'lightOpacity' 0"_s);
    }
    if (m_block.liquid && fire.isFlammable()) {
        m_reader.fail(u"a liquid cannot be flammable"_s);
    }
    if (fire.setsAlightSeconds > 0 && m_block.solid) {
        m_reader.fail(u"'setsAlight' needs a block bodies can stand in (not solid)"_s);
    }
}

// Slowing inside (cobweb), the walking surface (mud, ice) and hardening next to another block
// (concrete powder), decisions E-207 and E-208.
void BlockReader::readMovementFields()
{
    m_block.slowsInside = m_reader.number(u"slowsInside"_s, 1.0, 0.01, 1.0);
    if (m_block.slowsInside < 1.0 && (m_block.solid || m_block.liquid)) {
        m_reader.fail(u"only blocks that are neither solid nor liquid can slow bodies inside"_s);
    }

    m_reader.nestedObject(u"sinks"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) { readSinking(nested); });
    m_reader.nestedObject(u"surface"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.surfaceSpeed = nested.number(u"speed"_s, 1.0, 0.1, 2.0);
        m_block.surfaceJump = nested.number(u"jump"_s, 1.0, 0.1, 2.0);
        m_block.slipperiness = nested.number(u"slipperiness"_s, QcBlockDefinition::grippingSlipperiness,
                                             QcBlockDefinition::grippingSlipperiness, QcBlockDefinition::maxSlipperiness);
        m_block.slidesDown = nested.boolean(u"slide"_s, false);
        m_block.fallDamage = nested.number(u"fall"_s, 1.0, 0.0, 1.0);
    });
    m_reader.nestedObject(u"hardens"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.hardensWith = nested.name(u"with"_s, m_namespace);
        m_block.hardensInto = nested.name(u"into"_s, m_namespace);
        if (nested.ok() && (m_block.hardensWith.isEmpty() || m_block.hardensInto.isEmpty())) {
            nested.fail(u"needs 'with' and 'into'"_s);
        }
        if (nested.ok() && (m_block.hardensInto == m_block.name || m_block.hardensWith == m_block.name)) {
            nested.fail(u"a block cannot harden into or next to itself"_s);
        }
    });
}

// A block bodies sink into (powder snow, decision E-1505).
void BlockReader::readSinking(QcJsonFieldReader &sinkReader)
{
    QcSinkingDefinition &sinking = m_block.sinking;
    sinking.speed = sinkReader.number(u"speed"_s, 1.0, 0.05, 1.0);
    sinking.sinkSpeed = sinkReader.number(u"sink"_s, 2.0, 0.1, QcSinkingDefinition::maxSinkSpeed);
    sinking.climbSpeed = sinkReader.number(u"climb"_s, 0.0, 0.0, QcSinkingDefinition::maxClimbSpeed);
    sinking.freezes = sinkReader.boolean(u"freezes"_s, false);
    sinking.bucket = sinkReader.name(u"bucket"_s, m_namespace);
    if (sinkReader.ok() && (m_block.solid || m_block.liquid || m_block.slowsInside < 1.0)) {
        sinkReader.fail(u"only a block that is neither solid nor liquid nor slows bodies like a cobweb lets them sink"_s);
    }
}

void BlockReader::readGround()
{
    const QJsonValue ground = m_json.value(u"ground"_s);
    if (!ground.isUndefined() && (!ground.isArray() || ground.toArray().size() > 64)) {
        m_reader.fail(u"'ground' must be an array of at most 64 block names"_s);
    }

    const QJsonArray groundList = ground.toArray();
    for (const auto &entry : groundList) {
        const QString name = entry.isString() ? QcContentNames::qualify(entry.toString(), m_namespace) : QString();
        if (name.isEmpty()) {
            m_reader.fail(u"invalid 'ground' entry"_s);
            break;
        }
        m_block.groundBlocks.append(name);
    }

    m_block.groundLiquid = m_reader.name(u"groundLiquid"_s, m_namespace);
    // A hanging plant (decision E-1498) names the blocks it also hangs from in "ground".
    const bool hangs = m_block.support == QcBlockSupport::Above && m_block.groundLiquid.isEmpty();
    if ((!m_block.groundBlocks.isEmpty() || !m_block.groundLiquid.isEmpty()) && m_block.support != QcBlockSupport::Below && !hangs
        && !m_block.chorus.isChorus()) {
        m_reader.fail(u"'ground' and 'groundLiquid' need 'support': \"below\" or 'chorus', 'ground' also \"above\""_s);
    }
}

void BlockReader::readGrowth(QcJsonFieldReader &growthReader)
{
    m_block.growth.maxHeight = growthReader.integer(u"maxHeight"_s, 3, 2, 64);
    m_block.growth.averageSeconds = growthReader.number(u"averageSeconds"_s, 600.0, 1.0, 86400.0);
    m_block.growth.boneMeal = growthReader.boolean(u"boneMeal"_s, false);
    m_block.growth.tip = growthReader.name(u"tip"_s, m_namespace);
    m_block.growth.tipVariant = growthReader.name(u"tipVariant"_s, m_namespace);
    m_block.growth.tipVariantChance = growthReader.number(u"tipVariantChance"_s, 0.0, 0.0, 1.0);
    if (growthReader.ok() && m_block.support != QcBlockSupport::Below && m_block.support != QcBlockSupport::Above) {
        growthReader.fail(u"growing blocks need 'support': \"below\" or \"above\""_s);
    }
}

void BlockReader::readFarming()
{
    m_reader.nestedObject(u"crop"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.crop = QcFarmingParser::parseCrop(m_block, nested, m_namespace);
    });
    m_reader.nestedObject(u"soil"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.soil = QcFarmingParser::parseSoil(m_block, nested, m_namespace);
    });
    m_block.tillsInto = m_reader.name(u"tillsInto"_s, m_namespace);
    m_block.flattensInto = m_reader.name(u"flattensInto"_s, m_namespace);
    m_block.growsVegetation = m_reader.boolean(u"growsVegetation"_s, false);
    m_block.vegetationBiome = m_reader.name(u"vegetationBiome"_s, m_namespace);
    m_block.overgrownBy = QcContentFields::parseNames(u"overgrownBy"_s, m_namespace, m_reader);
    m_block.coveredInto = m_reader.name(u"coveredInto"_s, m_namespace);
    m_block.strippedInto = m_reader.name(u"strippedInto"_s, m_namespace);
    m_block.dyeProperty = m_reader.string(u"dyeProperty"_s);
    if (!m_block.dyeProperty.isEmpty() && !m_block.property(m_block.dyeProperty)) {
        m_reader.fail(u"'dyeProperty' names no state property of the block"_s);
    }
    m_reader.nestedObject(u"carving"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.carvesInto = nested.name(u"into"_s, m_namespace);
        m_block.carveDrop = nested.name(u"drop"_s, m_namespace);
        m_block.carveDropCount = nested.integer(u"count"_s, m_block.carveDrop.isEmpty() ? 0 : 1, 0, 64);
        if (m_block.carvesInto.isEmpty()) {
            nested.fail(u"'carving' needs the block it turns 'into'"_s);
        }
    });
    if (m_block.crop.isCrop() && m_block.growth.grows()) {
        m_reader.fail(u"a block grows either upwards ('growth') or in stages ('crop')"_s);
    }
}

void BlockReader::readSounds(QcJsonFieldReader &soundReader)
{
    for (int action = 0; action < qcBlockSoundActionCount; ++action) {
        m_block.soundKeys[static_cast<std::size_t>(action)] = soundReader.name(QcSoundKeys::actionName(static_cast<QcBlockSoundAction>(action)), m_namespace);
    }
}

void BlockReader::readTextures()
{
    if (m_block.renderLayer == QcRenderLayer::Invisible) {
        return;
    }

    const QcBlockTextures textures = QcBlockTextureParser::parseTextures(m_json, m_reader, m_namespace);
    m_block.faceTextures = textures.faces;
    m_block.textureSlots = textures.namedSlots;
}

// The optional nested objects read between the mining fields and the liquid flow.
void BlockReader::readNamedObjects()
{
    m_reader.nestedObject(u"machine"_s, [this](const QJsonObject &json, QcJsonFieldReader &nested) { readMachine(json, nested); });
    readDrops();
    m_block.experience = QcContentFields::parseExperience(u"experience"_s, m_reader);
    m_reader.nestedObject(u"infested"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) { readInfested(nested); });
    m_reader.nestedObject(u"cauldron"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.cauldron = QcCookingParser::parseCauldron(nested, m_namespace);
    });
    m_reader.nestedObject(u"dripstone"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.dripstone = {.block = nested.name(u"block"_s, m_namespace),
                             .water = nested.name(u"water"_s, m_namespace),
                             .lava = nested.name(u"lava"_s, m_namespace),
                             .mud = nested.name(u"mud"_s, m_namespace),
                             .clay = nested.name(u"clay"_s, m_namespace)};
    });
    m_reader.nestedObject(u"anchor"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.anchor.charge = nested.integer(u"charge"_s, 0, 0, QcAnchorDefinition::maxCharge);
        m_block.anchor.charged = nested.name(u"charged"_s, m_namespace);
        m_block.anchor.spent = nested.name(u"spent"_s, m_namespace);
        m_block.anchor.fuel = nested.name(u"fuel"_s, m_namespace);
    });
    m_reader.nestedObject(u"hive"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.hiveBees = nested.integer(u"bees"_s, 3, 1, QcHiveData::maxBees);
    });
    m_reader.nestedObject(u"campfire"_s, [this](const QJsonObject &json, QcJsonFieldReader &nested) {
        m_block.campfire = QcCookingParser::parseCampfire(json, nested, m_namespace);
    });
    m_reader.nestedObject(u"bites"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) { m_block.bites = QcCookingParser::parseBites(m_block, nested); });
    m_reader.nestedObject(u"spawner"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.spawner = QcSpawnerParser::parseSpawner(nested, m_namespace);
    });
    m_reader.nestedObject(u"sapling"_s, [this](const QJsonObject &object, QcJsonFieldReader &nested) { m_block.sapling = QcFarmingParser::parseSapling(m_block, object, nested, m_namespace); });
    m_reader.nestedObject(u"chorus"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.chorus.flower = nested.boolean(u"flower"_s, false);
        m_block.chorus.plant = nested.name(u"plant"_s, m_namespace, m_block.name);
        m_block.chorus.growSound = nested.name(u"growSound"_s, m_namespace);
        m_block.chorus.deathSound = nested.name(u"deathSound"_s, m_namespace);
    });
    // Budding amethyst and its chime (decisions E-1526, E-1527).
    m_reader.nestedObject(u"budding"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.budding = {.stages = QcContentFields::parseNames(u"stages"_s, m_namespace, nested), .chance = nested.number(u"chance"_s, 0.2, 0.0, 1.0)};
    });
    m_block.projectileSound = m_reader.name(u"projectileSound"_s, m_namespace);
    m_reader.nestedObject(u"anvilSwap"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) { readAnvilSwap(nested); });
    m_reader.nestedObject(u"sign"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.sign.lines = nested.integer(u"lines"_s, QcSignDefinition::maxLines, 1, QcSignDefinition::maxLines);
        m_block.sign.lineLength = nested.integer(u"lineLength"_s, 15, 1, QcSignDefinition::maxLineLength);
    });
}

QcResult<QcBlockDefinition> BlockReader::read()
{
    m_block.name = m_reader.name(u"name"_s, m_namespace);
    if (m_block.name.isEmpty()) {
        return qcError(m_reader.ok() ? u"block: 'name' is required"_s : m_reader.error);
    }

    m_reader.context = u"block '%1'"_s.arg(m_block.name);
    m_block.translationKey = m_reader.string(u"translation"_s, QcContentFields::translationKey(u"block"_s, m_block.name));
    m_block.descriptionKey = m_reader.string(u"description"_s, m_block.translationKey + u".description"_s);

    readShapeField();
    readRenderFields();
    readStates();
    readPlacementFields();
    m_reader.nestedObject(u"connects"_s, [this](const QJsonObject &object, QcJsonFieldReader &nested) { readConnects(object, nested); });
    m_reader.nestedObject(u"container"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) { readContainer(nested); });

    readMiningFields();
    readNamedObjects();

    readFlow();
    readBehaviourFields();
    readMovementFields();
    readFireFields();
    m_block.blast = QcBlastParser::parseBlast(m_block, m_reader);
    readGround();
    m_reader.nestedObject(u"growth"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) { readGrowth(nested); });
    m_block.cavePlant = QcCavePlantParser::parse(m_reader, m_namespace);
    readFarming();
    m_reader.nestedObject(u"signal"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) {
        m_block.signal = QcSignalParser::parseSignal(m_block, nested, m_namespace);
    });
    m_block.soundMaterial = m_reader.name(u"sound"_s, m_namespace, QcSoundKeys::defaultMaterialFor(m_block));
    m_reader.nestedObject(u"sounds"_s, [this](const QJsonObject &, QcJsonFieldReader &nested) { readSounds(nested); });
    m_block.particles = QcAtmosphereParser::parseEmitters(m_json.value(u"particles"_s), m_reader);

    readTextures();
    m_block.itemTexture = m_reader.name(u"itemTexture"_s, m_namespace);
    m_block.hold = QcHoldParser::holdOf(m_reader);
    m_block.hasItem = m_reader.boolean(u"item"_s, true);
    m_block.itemTags = QcContentFields::parseTags(m_json.value(u"tags"_s), m_namespace, m_reader);
    QcBlockTextureParser::checkPartTextures(m_block, m_reader);

    if (!m_reader.ok()) {
        return qcError(m_reader.error);
    }
    return std::move(m_block);
}

} // namespace

namespace QcBlockParser {

[[nodiscard]] QcResult<QcBlockDefinition> parseBlock(const QJsonObject &json, const QString &packNamespace)
{
    return BlockReader(json, packNamespace).read();
}

} // namespace QcBlockParser
