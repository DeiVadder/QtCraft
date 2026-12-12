// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/worldgen/QcCaveBiomeParser.h"

#include "common/content/registry/QcContentNames.h"
#include "common/content/registry/QcJsonFieldReader.h"
#include "common/content/worldgen/QcVegetationParser.h"

#include <QJsonArray>
#include <QJsonObject>

using namespace Qt::StringLiterals;

namespace {

// The most entries of "replaces" and "lengths".
constexpr qsizetype maxNames = 32;

[[nodiscard]] QStringList names(const QJsonValue &value, QcJsonFieldReader &reader, const QString &packNamespace)
{
    QStringList result;
    if (value.isUndefined()) {
        return result;
    }
    if (!value.isArray() || value.toArray().size() > maxNames) {
        reader.fail(u"'replaces' must be an array of at most %1 block names"_s.arg(maxNames));
        return result;
    }
    const QJsonArray list = value.toArray();
    for (const QJsonValueConstRef entry : list) {
        result.append(QcContentNames::qualify(entry.toString(), packNamespace));
    }
    return result;
}

// The plants of a cover or of the pools: the layer of the object's "plants" with its "density".
[[nodiscard]] QcVegetationLayer plantsOf(const QJsonObject &json, QcJsonFieldReader &reader, const QString &packNamespace)
{
    if (!json.contains(u"plants"_s)) {
        return {};
    }
    return QcVegetationParser::parseLayer(json, reader, packNamespace);
}

[[nodiscard]] QcCaveCover parseCover(const QJsonObject &json, QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcCaveCover cover;
    cover.block = reader.name(u"block"_s, packNamespace);
    cover.cover = reader.number(u"cover"_s, 0.0, 0.0, 1.0);
    cover.plants = plantsOf(json, reader, packNamespace);
    return cover;
}

[[nodiscard]] QList<QcCaveHanging::Length> parseLengths(const QJsonValue &value, QcJsonFieldReader &reader)
{
    QList<QcCaveHanging::Length> lengths;
    const QJsonArray list = value.toArray();
    if (!value.isArray() || list.isEmpty() || list.size() > maxNames) {
        reader.fail(u"'lengths' must be an array of 1 to %1 [min, max, weight] entries"_s.arg(maxNames));
        return lengths;
    }
    for (const QJsonValueConstRef entry : list) {
        const QJsonArray triple = entry.toArray();
        const QcCaveHanging::Length length{triple.at(0).toInt(), triple.at(1).toInt(), triple.at(2).toInt()};
        if (triple.size() != 3 || length.min < 1 || length.max < length.min || length.max > 64 || length.weight < 1) {
            reader.fail(u"a length is [min, max, weight] with 1 <= min <= max <= 64 and a weight of at least 1"_s);
            return lengths;
        }
        lengths.append(length);
    }
    return lengths;
}

[[nodiscard]] QcCaveHanging parseHanging(const QJsonObject &json, QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcCaveHanging hanging;
    hanging.block = reader.name(u"block"_s, packNamespace);
    hanging.lit = reader.name(u"lit"_s, packNamespace, hanging.block);
    hanging.ceiling = reader.name(u"ceiling"_s, packNamespace);
    hanging.chance = reader.number(u"chance"_s, 0.0, 0.0, 1.0);
    hanging.litChance = reader.number(u"litChance"_s, 0.0, 0.0, 1.0);
    hanging.lengths = parseLengths(json.value(u"lengths"_s), reader);
    return hanging;
}

[[nodiscard]] QcCavePools parsePools(const QJsonObject &json, QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcCavePools pools;
    pools.block = reader.name(u"block"_s, packNamespace);
    pools.liquid = reader.name(u"liquid"_s, packNamespace);
    pools.cover = reader.number(u"cover"_s, 0.0, 0.0, 1.0);
    pools.pools = reader.number(u"pools"_s, 0.0, 0.0, 1.0);
    pools.depth = reader.integer(u"depth"_s, 3, 1, 8);
    pools.plants = plantsOf(json, reader, packNamespace);
    return pools;
}

[[nodiscard]] QcCaveTrees parseTrees(QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcCaveTrees trees;
    trees.feature = reader.name(u"feature"_s, packNamespace);
    trees.root = reader.name(u"root"_s, packNamespace);
    trees.hanging = reader.name(u"hanging"_s, packNamespace);
    trees.perChunk = reader.number(u"perChunk"_s, 0.0, 0.0, 8.0);
    return trees;
}

} // namespace

namespace QcCaveBiomeParser {

QcCaveBiomeDefinition parse(const QJsonObject &json, QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcCaveBiomeDefinition cave;
    cave.cave = true;
    cave.humidity = reader.number(u"humidity"_s, 0.0, 0.0, 1.0);
    cave.continentalness = reader.number(u"continentalness"_s, QcCaveBiomeDefinition::lowestContinent, QcCaveBiomeDefinition::lowestContinent, 2.0);
    cave.minDepth = reader.integer(u"minDepth"_s, cave.minDepth, 0, 384);
    cave.maxDepth = reader.integer(u"maxDepth"_s, cave.maxDepth, cave.minDepth, 384);
    cave.replaces = names(json.value(u"replaces"_s), reader, packNamespace);
    reader.nestedObject(u"floor"_s, [&](const QJsonObject &object, QcJsonFieldReader &nested) {
        cave.floor = parseCover(object, nested, packNamespace);
    });
    reader.nestedObject(u"ceiling"_s, [&](const QJsonObject &object, QcJsonFieldReader &nested) {
        cave.ceiling = parseCover(object, nested, packNamespace);
    });
    reader.nestedObject(u"hanging"_s, [&](const QJsonObject &object, QcJsonFieldReader &nested) {
        cave.hanging = parseHanging(object, nested, packNamespace);
    });
    reader.nestedObject(u"pools"_s, [&](const QJsonObject &object, QcJsonFieldReader &nested) {
        cave.pools = parsePools(object, nested, packNamespace);
    });
    reader.nestedObject(u"trees"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) { cave.trees = parseTrees(nested, packNamespace); });
    reader.nestedObject(u"dripstone"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) {
        cave.dripstone = {nested.name(u"block"_s, packNamespace), nested.name(u"pointed"_s, packNamespace)};
    });
    return cave;
}

} // namespace QcCaveBiomeParser
