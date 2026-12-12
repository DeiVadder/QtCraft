// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/blocks/QcBlockSerializer.h"

#include "common/content/blocks/QcBlockStateTable.h"
#include "common/content/items/QcHoldSerializer.h"
#include "common/content/items/QcItemDefinition.h"
#include "common/protocol/QcStreamLimits.h"
#include "common/world/QcAtmosphere.h"

#include <cmath>

namespace {

void writeAabbs(QDataStream &stream, const QList<QcAabb> &boxes)
{
    stream << static_cast<quint32>(boxes.size());
    for (const QcAabb &box : boxes) {
        stream << box.min.x << box.min.y << box.min.z << box.max.x << box.max.y << box.max.z;
    }
}

// Boxes up to `maxY` high; with `planes` an entry may also be a single plane (QcShapePart::isPlane,
// the planes among a part's crosses).
[[nodiscard]] std::optional<QList<QcAabb>> readAabbs(QDataStream &stream, double maxY, bool planes = false)
{
    const std::optional<quint32> countRead = QcStreamLimits::readCount(stream, QcShapeDefinition::maxBoxesPerPart);
    if (!countRead) {
        return std::nullopt;
    }
    const quint32 count = *countRead;

    QList<QcAabb> boxes;
    boxes.reserve(count);
    for (quint32 i = 0; i < count; ++i) {
        QcAabb box;
        stream >> box.min.x >> box.min.y >> box.min.z >> box.max.x >> box.max.y >> box.max.z;
        // Boxes feed collision, raycasts and the mesher: they must lie within their cell.
        const bool inside = box.min.x >= 0.0 && box.max.x <= 1.0 && box.min.z >= 0.0 && box.max.z <= 1.0
                            && box.min.y >= 0.0 && box.max.y <= maxY;
        const bool solid = box.min.x < box.max.x && box.min.y < box.max.y && box.min.z < box.max.z;
        if (stream.status() != QDataStream::Ok || !inside || !(solid || (planes && QcShapePart::isPlane(box)))) {
            stream.setStatus(QDataStream::ReadCorruptData);
            return std::nullopt;
        }
        boxes.append(box);
    }

    return boxes;
}

void writeShape(QDataStream &stream, const QcShapeDefinition &shape)
{
    stream << shape.name << shape.rotate << shape.flip << shape.spin << shape.lockTextures << static_cast<quint32>(shape.parts.size());
    for (const QcShapePart &part : shape.parts) {
        stream << static_cast<quint32>(part.when.size());
        for (const QcShapeCondition &condition : part.when) {
            stream << condition.property << static_cast<quint32>(condition.values.size());
            for (const QString &value : condition.values) {
                stream << value;
            }
        }

        writeAabbs(stream, part.boxes);
        writeAabbs(stream, part.crosses);
        stream << part.customCollision;
        writeAabbs(stream, part.collision);
        writeAabbs(stream, part.target);
        stream << part.texture << part.stretch << part.textureFaces;
    }
}

[[nodiscard]] std::optional<QcShapeCondition> readCondition(QDataStream &stream)
{
    QcShapeCondition condition;
    stream >> condition.property;
    const std::optional<quint32> valueCountRead = QcStreamLimits::readCount(stream, QcBlockProperty::maxValues);
    if (!valueCountRead) {
        return std::nullopt;
    }

    for (quint32 v = 0; v < *valueCountRead; ++v) {
        QString value;
        stream >> value;
        condition.values.append(value);
    }
    return condition;
}

[[nodiscard]] std::optional<QcShapePart> readShapePart(QDataStream &stream)
{
    QcShapePart part;
    const std::optional<quint32> conditionCountRead = QcStreamLimits::readCount(stream, QcShapeDefinition::maxConditions);
    if (!conditionCountRead) {
        return std::nullopt;
    }
    for (quint32 c = 0; c < *conditionCountRead; ++c) {
        std::optional<QcShapeCondition> condition = readCondition(stream);
        if (!condition) {
            return std::nullopt;
        }
        part.when.append(std::move(*condition));
    }

    std::optional<QList<QcAabb>> boxes = readAabbs(stream, 1.0);
    std::optional<QList<QcAabb>> crosses = boxes ? readAabbs(stream, 1.0, true) : std::nullopt;
    if (!crosses) {
        return std::nullopt;
    }
    stream >> part.customCollision;
    std::optional<QList<QcAabb>> collision = readAabbs(stream, QcShapeDefinition::maxCollisionHeight);
    std::optional<QList<QcAabb>> target = collision ? readAabbs(stream, 1.0) : std::nullopt;
    if (!target) {
        return std::nullopt;
    }

    part.boxes = std::move(*boxes);
    part.crosses = std::move(*crosses);
    part.collision = std::move(*collision);
    part.target = std::move(*target);
    stream >> part.texture >> part.stretch >> part.textureFaces;
    if ((part.textureFaces & ~QcShapePart::allFaces) != 0) {
        return std::nullopt;
    }
    return part;
}

[[nodiscard]] std::optional<QcShapeDefinition> readShape(QDataStream &stream)
{
    QcShapeDefinition shape;
    stream >> shape.name >> shape.rotate >> shape.flip >> shape.spin >> shape.lockTextures;
    const std::optional<quint32> partCountRead = QcStreamLimits::readCount(stream, QcShapeDefinition::maxParts);
    if (!partCountRead) {
        return std::nullopt;
    }

    for (quint32 p = 0; p < *partCountRead; ++p) {
        std::optional<QcShapePart> part = readShapePart(stream);
        if (!part) {
            return std::nullopt;
        }
        shape.parts.append(std::move(*part));
    }

    if (stream.status() != QDataStream::Ok || shape.boxCount() > QcShapeDefinition::maxBoxes) {
        return std::nullopt;
    }
    return shape;
}

// Reads the fixed leading fields and checks the ones that drive server-side timers and rendering.
[[nodiscard]] std::optional<QcBlockDefinition> readBlockCore(QDataStream &stream)
{
    QcBlockDefinition block;
    quint8 renderLayer = 0;
    qint32 lightOpacity = 0;
    qint32 toolLevel = 0;
    stream >> block.name >> block.translationKey >> renderLayer >> block.solid >> block.opaque >> block.liquid
        >> block.replaceable >> lightOpacity >> block.hardness >> block.tool >> toolLevel >> block.opensCrafting >> block.opensStonecutter >> block.opensEnchanting
        >> block.opensAnvil >> block.opensSmithing >> block.opensGrindstone >> block.opensBeacon
        >> block.machine.category >> block.machine.speed >> block.fuelSeconds >> block.machine.sound >> block.machine.kinds
        >> block.soundMaterial;
    for (QString &key : block.soundKeys) {
        stream >> key;
    }

    // Machine speed and fuel time drive server-side timers; they must stay within the parser's ranges.
    const bool machineOk = block.machine.category.size() <= 64 && std::isfinite(block.machine.speed)
                           && block.machine.speed > 0.0 && block.machine.speed <= 100.0 && block.machine.kinds.size() <= 16;
    if (renderLayer > static_cast<quint8>(QcRenderLayer::Translucent) || lightOpacity < 0 || lightOpacity > 15
        || !machineOk || !QcBlockSerializer::plausibleFuel(block.fuelSeconds)) {
        stream.setStatus(QDataStream::ReadCorruptData);
        return std::nullopt;
    }

    block.renderLayer = static_cast<QcRenderLayer>(renderLayer);
    block.lightOpacity = lightOpacity;
    block.toolLevel = toolLevel;
    return block;
}

[[nodiscard]] std::optional<QList<QcItemDrop>> readDrops(QDataStream &stream)
{
    const std::optional<quint32> dropCountRead = QcStreamLimits::readCount(stream, QcStreamLimits::maxDefinitions);
    if (!dropCountRead) {
        return std::nullopt;
    }
    const quint32 dropCount = *dropCountRead;

    QList<QcItemDrop> drops;
    for (quint32 i = 0; i < dropCount; ++i) {
        QcItemDrop drop;
        qint32 count = 0;
        qint32 maxCount = 0;
        stream >> drop.item >> count >> drop.chance >> maxCount;
        drop.count = count;
        drop.maxCount = maxCount;
        drops.append(drop);
    }

    return drops;
}

[[nodiscard]] std::optional<QcSaplingDefinition> readSapling(QDataStream &stream)
{
    QcSaplingDefinition sapling;
    stream >> sapling.feature >> sapling.minSeconds >> sapling.maxSeconds >> sapling.plantChance;
    const std::optional<quint32> groundCountRead = QcStreamLimits::readCount(stream, QcStreamLimits::maxDefinitions);
    if (!groundCountRead) {
        return std::nullopt;
    }
    const quint32 groundCount = *groundCountRead;

    for (quint32 i = 0; i < groundCount; ++i) {
        QString ground;
        stream >> ground;
        sapling.plantOn.append(ground);
    }

    if (!std::isfinite(sapling.minSeconds) || !std::isfinite(sapling.maxSeconds) || !std::isfinite(sapling.plantChance)) {
        stream.setStatus(QDataStream::ReadCorruptData);
        return std::nullopt;
    }
    return sapling;
}

[[nodiscard]] std::optional<QList<QcBlockProperty>> readProperties(QDataStream &stream)
{
    const std::optional<quint32> propertyCountRead = QcStreamLimits::readCount(stream, QcBlockProperty::maxProperties);
    if (!propertyCountRead) {
        return std::nullopt;
    }
    const quint32 propertyCount = *propertyCountRead;

    QList<QcBlockProperty> properties;
    for (quint32 i = 0; i < propertyCount; ++i) {
        QcBlockProperty property;
        stream >> property.name;
        const std::optional<quint32> valueCountRead = QcStreamLimits::readCount(stream, QcBlockProperty::maxValues);
        if (!valueCountRead) {
            return std::nullopt;
        }
        const quint32 valueCount = *valueCountRead;

        for (quint32 v = 0; v < valueCount; ++v) {
            QString value;
            stream >> value;
            property.values.append(value);
        }
        properties.append(std::move(property));
    }

    return properties;
}

[[nodiscard]] std::optional<QList<std::pair<QString, QString>>> readTextureSlots(QDataStream &stream)
{
    const std::optional<quint32> slotCountRead = QcStreamLimits::readCount(stream, 16);
    if (!slotCountRead) {
        return std::nullopt;
    }
    const quint32 slotCount = *slotCountRead;

    QList<std::pair<QString, QString>> textureSlots;
    for (quint32 i = 0; i < slotCount; ++i) {
        QString slot;
        QString texture;
        stream >> slot >> texture;
        textureSlots.append({slot, texture});
    }

    return textureSlots;
}

// Returns whether `value` is finite and lies in [`low`, `high`].
[[nodiscard]] bool factor(double value, double low, double high)
{
    return std::isfinite(value) && value >= low && value <= high;
}

// Returns whether the speeds of `sinking` lie in the ranges the block reader allows.
[[nodiscard]] bool validSinking(const QcSinkingDefinition &sinking)
{
    return factor(sinking.speed, 0.05, 1.0) && factor(sinking.sinkSpeed, 0.0, QcSinkingDefinition::maxSinkSpeed)
        && factor(sinking.climbSpeed, 0.0, QcSinkingDefinition::maxClimbSpeed);
}

// The groups a block connects to (at most 16); std::nullopt on bad data.
[[nodiscard]] std::optional<QStringList> connectGroups(QDataStream &stream)
{
    const std::optional<quint32> count = QcStreamLimits::readCount(stream, 16);
    if (!count) {
        return std::nullopt;
    }
    QStringList groups;
    for (quint32 i = 0; i < *count; ++i) {
        QString group;
        stream >> group;
        groups.append(group);
    }
    return groups;
}

// The block with its trailing fields (placement, connections, storage, flow) read and the whole block
// checked; std::nullopt on bad data.
[[nodiscard]] std::optional<QcBlockDefinition> withBehaviour(QDataStream &stream, QcBlockDefinition block)
{
    qint32 lightLevel = 0;
    quint8 facingRule = 0;
    quint8 support = 0;
    stream >> block.itemTexture >> lightLevel >> block.climbable >> block.toggles >> block.hops >> block.door >> block.bed >> facingRule >> support
        >> block.connectGroup;
    const std::optional<QStringList> groups = connectGroups(stream);
    if (!groups) {
        return std::nullopt;
    }
    block.connectsTo = *groups;

    qint32 containerSlots = 0;
    qint32 containerColumns = 0;
    qint32 flowDistance = 0;
    stream >> containerSlots >> containerColumns >> flowDistance >> block.flow.movementFactor;
    quint8 signalKind = 0;
    stream >> block.slowsInside >> block.surfaceSpeed >> block.surfaceJump >> block.slipperiness >> block.slidesDown >> signalKind
        >> block.fire.isFire;
    stream >> block.sinking.speed >> block.sinking.sinkSpeed >> block.sinking.climbSpeed;
    quint8 signLines = 0;
    quint8 signLength = 0;
    qint32 biteFood = 0;
    qint32 campfireSlots = 0;
    stream >> signLines >> signLength;
    stream >> block.floats >> biteFood >> campfireSlots >> block.cauldron.bottle >> block.cauldron.bucket >> block.cauldron.snowBucket
        >> block.cauldron.lavaBucket;
    stream >> block.dripstone.block;
    stream >> block.flame.lights >> block.flame.perAmount;
    block.sign = {signLines, signLength};
    block.bites.food = biteFood;
    block.campfire.slotCount = campfireSlots;
    if (signalKind >= static_cast<quint8>(qcSignalKindCount) || signLines > QcSignDefinition::maxLines || signLength < 1
        || signLength > QcSignDefinition::maxLineLength) {
        stream.setStatus(QDataStream::ReadCorruptData);
        return std::nullopt;
    }
    block.signal.kind = static_cast<QcSignalKind>(signalKind);
    if (flowDistance < 0 || flowDistance > QcLiquidDefinition::maxDistance || !factor(block.flow.movementFactor, 0.05, 2.0)
        || !factor(block.slowsInside, 0.01, 1.0) || !factor(block.surfaceSpeed, 0.1, 2.0) || !factor(block.surfaceJump, 0.1, 2.0)
        || !factor(block.slipperiness, QcBlockDefinition::grippingSlipperiness, QcBlockDefinition::maxSlipperiness)
        || !validSinking(block.sinking)) {
        stream.setStatus(QDataStream::ReadCorruptData);
        return std::nullopt;
    }

    block.flow.distance = flowDistance;
    if (stream.status() != QDataStream::Ok || lightLevel < 0 || lightLevel > QcBlockDefinition::maxLightLevel
        || facingRule > static_cast<quint8>(QcFacingRule::Out) || support > static_cast<quint8>(QcBlockSupport::Faces) || containerSlots < 0
        || containerColumns < 1 || containerColumns > 9
        || containerSlots > QcBlockDefinition::maxContainerSlots || biteFood < 0 || biteFood > QcItemDefinition::maxFood
        || campfireSlots < 0 || campfireSlots > QcCampfireDefinition::maxSlots || !QcBlockStateTable::problem(block).isEmpty()) {
        stream.setStatus(QDataStream::ReadCorruptData);
        return std::nullopt;
    }

    block.lightLevel = lightLevel;
    block.facingRule = static_cast<QcFacingRule>(facingRule);
    block.support = static_cast<QcBlockSupport>(support);
    block.containerSlots = containerSlots;
    block.containerColumns = containerColumns;
    return block;
}

} // namespace

namespace QcBlockSerializer {

bool plausibleFuel(double seconds)
{
    return std::isfinite(seconds) && seconds >= 0.0 && seconds <= 100000.0;
}

void writeBlock(QDataStream &stream, const QcBlockDefinition &block, const QcShapeDefinition &shape)
{
    stream << block.name << block.translationKey << static_cast<quint8>(block.renderLayer) << block.solid << block.opaque
           << block.liquid << block.replaceable << static_cast<qint32>(block.lightOpacity) << block.hardness << block.tool
           << static_cast<qint32>(block.toolLevel) << block.opensCrafting << block.opensStonecutter << block.opensEnchanting << block.opensAnvil
           << block.opensSmithing << block.opensGrindstone << block.opensBeacon << block.machine.category
           << block.machine.speed << block.fuelSeconds << block.machine.sound << block.machine.kinds << block.soundMaterial;
    for (const QString &key : block.soundKeys) {
        stream << key;
    }

    stream << static_cast<quint32>(block.drops.size());
    for (const QcItemDrop &drop : block.drops) {
        stream << drop.item << static_cast<qint32>(drop.count) << drop.chance << static_cast<qint32>(drop.maxCount);
    }

    const QcSaplingDefinition &sapling = block.sapling;
    stream << sapling.feature << sapling.minSeconds << sapling.maxSeconds << sapling.plantChance
           << static_cast<quint32>(sapling.plantOn.size());
    for (const QString &ground : sapling.plantOn) {
        stream << ground;
    }

    for (const QString &texture : block.faceTextures) {
        stream << texture;
    }

    stream << static_cast<quint32>(block.properties.size());
    for (const QcBlockProperty &property : block.properties) {
        stream << property.name << static_cast<quint32>(property.values.size());
        for (const QString &value : property.values) {
            stream << value;
        }
    }

    writeShape(stream, shape);
    stream << static_cast<quint32>(block.textureSlots.size());
    for (const auto &[slot, texture] : block.textureSlots) {
        stream << slot << texture;
    }

    stream << block.itemTexture << static_cast<qint32>(block.lightLevel) << block.climbable << block.toggles << block.hops << block.door << block.bed
           << static_cast<quint8>(block.facingRule) << static_cast<quint8>(block.support) << block.connectGroup
           << static_cast<quint32>(block.connectsTo.size());
    for (const QString &group : block.connectsTo) {
        stream << group;
    }
    stream << static_cast<qint32>(block.containerSlots) << static_cast<qint32>(block.containerColumns)
        << static_cast<qint32>(block.flow.distance) << block.flow.movementFactor;
    stream << block.slowsInside << block.surfaceSpeed << block.surfaceJump << block.slipperiness << block.slidesDown
           << static_cast<quint8>(block.signal.kind);
    // Whether it is fire: the client shows the default fire around burning bodies.
    stream << block.fire.isFire;
    // How bodies sink into it (powder snow, decision E-1505): the client's prediction steps it.
    stream << block.sinking.speed << block.sinking.sinkSpeed << block.sinking.climbSpeed;
    // Signs: the client draws their text and offers the editor (decision E-766).
    stream << static_cast<quint8>(block.sign.lines) << static_cast<quint8>(block.sign.lineLength);
    // What makes the use button act on the block: a lily pad aims at liquids, cake and a lit campfire
    // take the use instead of food being eaten, a cauldron takes its bottle instead of it being drunk.
    stream << block.floats << static_cast<qint32>(block.bites.food) << static_cast<qint32>(block.campfire.slotCount);
    stream << block.cauldron.bottle << block.cauldron.bucket << block.cauldron.snowBucket << block.cauldron.lavaBucket;
    // Pointed dripstone: the client places it by the same rules (decision E-1516).
    stream << block.dripstone.block;
    // Candles and candle cakes: the light of each state (decision E-1537).
    stream << block.flame.lights << block.flame.perAmount;
    // How a hand holds its item (decision E-831).
    QcHoldSerializer::write(stream, block.hold);
    // The material and family of a building part, "<material>/<family>" (the creative tab Building
    // parts sorts by it, decision E-874).
    stream << block.partOf;
    // What the client lets the block give off (decision E-1121).
    QcAtmosphere::writeEmitters(stream, block.particles);
}

std::optional<QcBlockDefinition> readBlock(QDataStream &stream)
{
    std::optional<QcBlockDefinition> block = readBlockCore(stream);
    std::optional<QList<QcItemDrop>> drops = block ? readDrops(stream) : std::nullopt;
    std::optional<QcSaplingDefinition> sapling = drops ? readSapling(stream) : std::nullopt;
    if (!sapling) {
        return std::nullopt;
    }
    block->drops = std::move(*drops);
    block->sapling = std::move(*sapling);

    for (QString &texture : block->faceTextures) {
        stream >> texture;
    }

    std::optional<QList<QcBlockProperty>> properties = readProperties(stream);
    std::optional<QcShapeDefinition> shape = properties ? readShape(stream) : std::nullopt;
    std::optional<QList<std::pair<QString, QString>>> textureSlots = shape ? readTextureSlots(stream) : std::nullopt;
    if (!textureSlots) {
        return std::nullopt;
    }
    block->properties = std::move(*properties);
    block->shape = std::move(*shape);
    block->textureSlots = std::move(*textureSlots);

    block = withBehaviour(stream, std::move(*block));
    std::optional<QcHoldDisplay> hold = block ? QcHoldSerializer::read(stream) : std::nullopt;
    if (!hold) {
        return std::nullopt;
    }
    block->hold = *hold;
    stream >> block->partOf;
    std::optional<QList<QcParticleEmitter>> particles = QcAtmosphere::readEmitters(stream);
    if (!particles || stream.status() != QDataStream::Ok) {
        return std::nullopt;
    }
    block->particles = std::move(*particles);
    return block;
}

} // namespace QcBlockSerializer
