// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/recipes/QcFarmingParser.h"

#include "common/content/registry/QcContentFields.h"
#include "common/content/registry/QcContentNames.h"
#include "common/content/registry/QcJsonFieldReader.h"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// The state property `name` of the block with at least two values, else a failure.
void requireStages(const QcBlockDefinition &block, const QString &name, QcJsonFieldReader &reader)
{
    const QcBlockProperty *property = block.property(name);
    if (reader.ok() && (!property || property->values.size() < 2)) {
        reader.fail(u"'property' must name a state of the block with at least two values"_s);
    }
}

} // namespace

namespace QcFarmingParser {

QcCropDefinition parseCrop(const QcBlockDefinition &block, QcJsonFieldReader &cropReader, const QString &packNamespace)
{
    QcCropDefinition crop;
    crop.property = cropReader.string(u"property"_s, u"age"_s);
    crop.averageSeconds = cropReader.number(u"averageSeconds"_s, 1200.0, 1.0, 86400.0);
    crop.dryFactor = cropReader.number(u"dryFactor"_s, 0.5, 0.0, 1.0);
    crop.minLight = cropReader.integer(u"minLight"_s, 9, 0, QcBlockDefinition::maxLightLevel);
    crop.fruit = cropReader.name(u"fruit"_s, packNamespace);
    crop.fruitSeconds = cropReader.number(u"fruitSeconds"_s, 300.0, 1.0, 86400.0);
    crop.fruitGround = QcContentFields::parseNames(u"fruitGround"_s, packNamespace, cropReader);
    crop.plantChance = cropReader.number(u"plantChance"_s, 0.0, 0.0, 1.0);
    crop.fertilizable = cropReader.boolean(u"fertilizable"_s, true);
    crop.tendedByFarmers = cropReader.boolean(u"tendedByFarmers"_s, true);

    requireStages(block, crop.property, cropReader);
    if (cropReader.ok() && block.support != QcBlockSupport::Below) {
        cropReader.fail(u"crops need 'support': \"below\""_s);
    }
    if (cropReader.ok() && block.solid) {
        cropReader.fail(u"crops must not be solid"_s);
    }
    if (cropReader.ok() && crop.bearsFruit() && crop.fruitGround.isEmpty()) {
        cropReader.fail(u"a 'fruit' needs 'fruitGround'"_s);
    }
    return crop;
}

QcSoilDefinition parseSoil(const QcBlockDefinition &block, QcJsonFieldReader &soilReader, const QString &packNamespace)
{
    QcSoilDefinition soil;
    soil.property = soilReader.string(u"property"_s, u"moist"_s);
    soil.water = soilReader.name(u"water"_s, packNamespace, u"qtcraft:water"_s);
    soil.reach = soilReader.integer(u"reach"_s, 4, 0, 8);
    soil.revertsTo = soilReader.name(u"revertsTo"_s, packNamespace);

    requireStages(block, soil.property, soilReader);
    if (soilReader.ok() && (soil.revertsTo.isEmpty() || soil.revertsTo == block.name)) {
        soilReader.fail(u"'revertsTo' must name another block"_s);
    }
    return soil;
}

QcSaplingDefinition parseSapling(const QcBlockDefinition &block, const QJsonObject &saplingJson, QcJsonFieldReader &saplingReader, const QString &packNamespace)
{
    QcSaplingDefinition sapling;
    sapling.feature = saplingReader.name(u"feature"_s, packNamespace);
    sapling.giantFeature = saplingReader.name(u"giantFeature"_s, packNamespace);
    sapling.boneMealOnly = saplingReader.boolean(u"boneMealOnly"_s, false);
    sapling.minSeconds = saplingReader.number(u"minSeconds"_s, 120.0, 1.0, 86400.0);
    sapling.maxSeconds = saplingReader.number(u"maxSeconds"_s, std::max(300.0, sapling.minSeconds), sapling.minSeconds, 86400.0);
    sapling.plantChance = saplingReader.number(u"plantChance"_s, 0.0, 0.0, 1.0);

    const QJsonValue plantOn = saplingJson.value(u"plantOn"_s);
    if (!plantOn.isUndefined() && (!plantOn.isArray() || plantOn.toArray().size() > 64)) {
        saplingReader.fail(u"'plantOn' must be an array of at most 64 block names"_s);
    }

    const QJsonArray plantOnList = plantOn.toArray();
    for (const auto &entry : plantOnList) {
        const QString name = entry.isString() ? QcContentNames::qualify(entry.toString(), packNamespace) : QString();
        if (name.isEmpty()) {
            saplingReader.fail(u"invalid 'plantOn' entry"_s);
            break;
        }
        sapling.plantOn.append(name);
    }

    if (saplingReader.ok() && sapling.feature.isEmpty()) {
        saplingReader.fail(u"'feature' is required"_s);
    }
    if (saplingReader.ok() && block.solid) {
        saplingReader.fail(u"saplings must not be solid"_s);
    }
    return sapling;
}

} // namespace QcFarmingParser
