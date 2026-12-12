// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/recipes/QcCookingParser.h"

#include "common/content/items/QcItemDefinition.h"
#include "common/content/recipes/QcMachineDefinition.h"
#include "common/content/recipes/QcSmeltingRecipe.h"
#include "common/content/registry/QcContentFields.h"
#include "common/content/registry/QcJsonFieldReader.h"
#include "common/content/registry/QcSoundKeys.h"

#include <QJsonArray>

using namespace Qt::StringLiterals;

namespace {

constexpr double minMachineSpeed = 0.01;
constexpr double maxMachineSpeed = 100.0;
constexpr int maxFuelUses = 1000;
constexpr qsizetype maxKinds = 16;

// The recipe category of a machine or campfire (default: the base furnace's).
QString recipeCategory(QcJsonFieldReader &reader)
{
    const QString category = reader.string(u"category"_s, QString::fromLatin1(QcSmeltingRecipe::defaultCategory));
    if (reader.ok() && !QcContentFields::isValidCategory(category)) {
        reader.fail(QcContentFields::invalidCategoryMessage());
    }
    return category;
}

// The recipe kinds of "kinds" (QcSmeltingRecipe::kind); empty when the field is missing.
QStringList recipeKinds(const QJsonObject &json, QcJsonFieldReader &reader)
{
    const QJsonValue kinds = json.value(u"kinds"_s);
    if (kinds.isUndefined()) {
        return {};
    }
    if (!kinds.isArray() || kinds.toArray().isEmpty() || kinds.toArray().size() > maxKinds) {
        reader.fail(u"'kinds' must be an array of 1 to 16 recipe kinds"_s);
        return {};
    }

    QStringList list;
    const QJsonArray entries = kinds.toArray();
    for (const auto &entry : entries) {
        const QString kind = entry.toString();
        if (!entry.isString() || !QcContentFields::isValidCategory(kind)) {
            reader.fail(u"invalid 'kinds' entry"_s);
            return {};
        }
        list.append(kind);
    }
    return list;
}

} // namespace

namespace QcCookingParser {

QcMachineDefinition parseMachine(const QJsonObject &json, QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcMachineDefinition machine;
    machine.category = recipeCategory(reader);
    machine.speed = reader.number(u"speed"_s, 1.0, minMachineSpeed, maxMachineSpeed);
    machine.sound = reader.name(u"sound"_s, packNamespace, QString::fromLatin1(QcSoundKeys::machineActive));
    machine.kinds = recipeKinds(json, reader);
    reader.nestedObject(u"brewing"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) {
        QcBrewerDefinition brewing;
        brewing.fuel = nested.name(u"fuel"_s, packNamespace);
        brewing.fuelUses = nested.integer(u"fuelUses"_s, brewing.fuelUses, 1, maxFuelUses);
        brewing.seconds = nested.number(u"seconds"_s, brewing.seconds, QcSmeltingRecipe::minSeconds, QcSmeltingRecipe::maxSeconds);
        brewing.finishSound = nested.name(u"finishSound"_s, packNamespace);
        if (nested.ok() && brewing.fuel.isEmpty()) {
            nested.fail(u"'brewing' needs 'fuel'"_s);
        }
        machine.brewing = brewing;
    });
    return machine;
}

QcCampfireDefinition parseCampfire(const QJsonObject &json, QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcCampfireDefinition campfire;
    campfire.slotCount = reader.integer(u"slots"_s, 0, 0, QcCampfireDefinition::maxSlots);
    campfire.seconds = reader.number(u"seconds"_s, campfire.seconds, QcSmeltingRecipe::minSeconds, QcCampfireDefinition::maxSeconds);
    campfire.category = recipeCategory(reader);
    campfire.kinds = recipeKinds(json, reader);
    campfire.extinguishesInto = reader.name(u"extinguishesInto"_s, packNamespace);
    campfire.lightsInto = reader.name(u"lightsInto"_s, packNamespace);
    if (reader.ok() && !campfire.isCampfire()) {
        reader.fail(u"a campfire needs 'slots' or 'lightsInto'"_s);
    }
    return campfire;
}

QcBitesDefinition parseBites(const QcBlockDefinition &block, QcJsonFieldReader &reader)
{
    QcBitesDefinition bites;
    bites.food = reader.integer(u"food"_s, 2, 1, QcItemDefinition::maxFood);
    bites.saturation = reader.number(u"saturation"_s, bites.saturation, 0.0, QcItemDefinition::maxSaturationModifier);
    const QcBlockProperty *property = block.property(u"bites"_s);
    if (reader.ok() && (!property || property->values.size() < 2)) {
        reader.fail(u"a block with bites needs the state 'bites' with at least two values"_s);
    }
    return bites;
}

QcCauldronDefinition parseCauldron(QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcCauldronDefinition cauldron;
    cauldron.bottle = reader.name(u"bottle"_s, packNamespace);
    cauldron.bucket = reader.name(u"bucket"_s, packNamespace);
    cauldron.snow = reader.name(u"snow"_s, packNamespace);
    cauldron.snowBucket = reader.name(u"snowBucket"_s, packNamespace);
    cauldron.lava = reader.name(u"lava"_s, packNamespace);
    cauldron.lavaBucket = reader.name(u"lavaBucket"_s, packNamespace);
    cauldron.empty = reader.name(u"empty"_s, packNamespace);
    if (reader.ok() && (cauldron.bucket.isEmpty() || (cauldron.bottle.isEmpty() == cauldron.empty.isEmpty()))) {
        reader.fail(u"a cauldron needs 'bucket' and either 'bottle' or 'empty'"_s);
    } else if (reader.ok() && cauldron.snow.isEmpty() != cauldron.snowBucket.isEmpty()) {
        reader.fail(u"a cauldron needs 'snow' and 'snowBucket' together"_s);
    } else if (reader.ok() && cauldron.lava.isEmpty() != cauldron.lavaBucket.isEmpty()) {
        reader.fail(u"a cauldron needs 'lava' and 'lavaBucket' together"_s);
    }
    return cauldron;
}

} // namespace QcCookingParser
