// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/blocks/QcShapeParser.h"

#include "common/content/blocks/QcBlockProperty.h"
#include "common/content/registry/QcContentFields.h"
#include "common/content/registry/QcJsonFieldReader.h"

#include <QJsonArray>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace {

// Whether `box` lies in the cell (up to `maxY` high) with some extent along every axis or, for
// `flat` lists, as a single upright plane (QcShapePart::isPlane).
bool validShapeBox(const QcAabb &box, double maxY, bool flat)
{
    const bool inside = box.min.x >= 0.0 && box.max.x <= 1.0 && box.min.z >= 0.0 && box.max.z <= 1.0 && box.min.y >= 0.0
                        && box.max.y <= maxY;
    if (flat) {
        return inside && QcShapePart::isPlane(box);
    }
    return inside && box.min.x < box.max.x && box.min.y < box.max.y && box.min.z < box.max.z;
}

// Boxes are six numbers [x0, y0, z0, x1, y1, z1] in block-local metres; `flat` lists ("planes")
// take single upright planes instead.
QList<QcAabb> parseShapeBoxes(const QJsonValue &value, double maxY, const QString &key, QcJsonFieldReader &reader, bool flat = false)
{
    QList<QcAabb> boxes;
    if (value.isUndefined()) {
        return boxes;
    }
    const QJsonArray list = value.toArray();
    if (!value.isArray() || list.size() > QcShapeDefinition::maxBoxesPerPart) {
        reader.fail(u"'%1' must be an array of at most %2 boxes"_s.arg(key).arg(QcShapeDefinition::maxBoxesPerPart));
        return boxes;
    }

    for (const auto &entry : list) {
        const QJsonArray numbers = entry.toArray();
        bool ok = entry.isArray() && numbers.size() == 6;
        std::array<double, 6> v{};
        for (int i = 0; ok && i < 6; ++i) {
            ok = numbers.at(i).isDouble();
            v[static_cast<std::size_t>(i)] = numbers.at(i).toDouble();
        }

        const QcAabb box{{v[0], v[1], v[2]}, {v[3], v[4], v[5]}};
        if (ok && flat && !validShapeBox(box, maxY, true)) {
            reader.fail(u"'%1' entries must be [x0, y0, z0, x1, y1, z1] within the cell with x0 = x1 or z0 = z1 (not both) and y0 < y1"_s.arg(key));
            return {};
        }
        if (!ok || !validShapeBox(box, maxY, flat)) {
            reader.fail(u"'%1' entries must be [x0, y0, z0, x1, y1, z1] with 0 <= from < to <= 1 (height up to %2)"_s.arg(key).arg(maxY));
            return {};
        }
        boxes.append(box);
    }
    return boxes;
}

// The faces a part's texture covers ("faces": names of the texture faces, as for a block facing
// north); every face without the key.
quint8 parseTextureFaces(const QJsonValue &value, QcJsonFieldReader &reader)
{
    if (value.isUndefined()) {
        return QcShapePart::allFaces;
    }
    // In the order of QcBlockFace.
    static constexpr std::array<QStringView, 6> names{u"east", u"west", u"top", u"bottom", u"south", u"north"};
    quint8 faces = 0;
    const QJsonArray list = value.toArray();
    for (const auto &entry : list) {
        const QString name = entry.toString();
        const auto found = std::ranges::find(names, QStringView(name));
        if (found == names.end()) {
            reader.fail(u"'faces' must list east, west, top, bottom, south or north"_s);
            return QcShapePart::allFaces;
        }
        faces |= static_cast<quint8>(1U << (found - names.begin()));
    }
    if (!value.isArray() || faces == 0) {
        reader.fail(u"'faces' must be a non-empty array of face names"_s);
        return QcShapePart::allFaces;
    }
    return faces;
}

QcShapePart parseShapePart(const QJsonObject &json, QcJsonFieldReader &reader)
{
    QcShapePart part;
    QcJsonFieldReader partReader{json, reader.context, {}};

    part.when = QcShapeParser::parseConditions(json, partReader);
    part.boxes = parseShapeBoxes(json.value(u"boxes"_s), 1.0, u"boxes"_s, partReader);
    part.crosses = parseShapeBoxes(json.value(u"crosses"_s), 1.0, u"crosses"_s, partReader);
    // Single planes travel with the crosses; the mesher tells them apart by their flat box.
    part.crosses += parseShapeBoxes(json.value(u"planes"_s), 1.0, u"planes"_s, partReader, true);
    if (part.crosses.size() > QcShapeDefinition::maxBoxesPerPart) {
        partReader.fail(u"'crosses' and 'planes' have at most %1 entries together"_s.arg(QcShapeDefinition::maxBoxesPerPart));
    }
    part.customCollision = json.contains(u"collision"_s);
    part.collision = parseShapeBoxes(json.value(u"collision"_s), QcShapeDefinition::maxCollisionHeight, u"collision"_s, partReader);
    part.target = parseShapeBoxes(json.value(u"target"_s), 1.0, u"target"_s, partReader);
    part.texture = partReader.string(u"texture"_s);
    part.stretch = partReader.string(u"uv"_s, u"cell"_s) == u"box"_s;
    part.textureFaces = parseTextureFaces(json.value(u"faces"_s), partReader);

    if (partReader.string(u"uv"_s, u"cell"_s) != u"cell"_s && !part.stretch) {
        partReader.fail(u"'uv' must be cell or box"_s);
    }
    if (part.texture.size() > 32) {
        partReader.fail(u"'texture' names a slot of at most 32 characters"_s);
    }

    reader.adopt(partReader);
    return part;
}

} // namespace

namespace QcShapeParser {

QList<QcShapeCondition> parseConditions(const QJsonObject &json, QcJsonFieldReader &reader)
{
    const QJsonValue when = json.value(u"when"_s);
    if (!when.isUndefined() && (!when.isObject() || when.toObject().size() > QcShapeDefinition::maxConditions)) {
        reader.fail(u"'when' must be an object of at most %1 conditions"_s.arg(QcShapeDefinition::maxConditions));
    }

    QList<QcShapeCondition> result;
    const QJsonObject conditions = when.toObject();
    for (auto it = conditions.constBegin(); it != conditions.constEnd(); ++it) {
        QcShapeCondition condition;
        condition.property = it.key();
        const QJsonArray alternatives = it.value().isArray() ? it.value().toArray() : QJsonArray{it.value()};
        for (const auto &alternative : alternatives) {
            const std::optional<QString> value = QcContentFields::stateValue(alternative);
            if (!value || condition.values.size() >= QcBlockProperty::maxValues) {
                reader.fail(u"'when' values must be strings or booleans"_s);
                break;
            }
            condition.values.append(*value);
        }
        result.append(std::move(condition));
    }
    return result;
}


QcShapeDefinition parseShapeBody(const QJsonObject &json, QcJsonFieldReader &reader)
{
    QcShapeDefinition shape;
    shape.rotate = reader.string(u"rotate"_s);
    shape.flip = reader.string(u"flip"_s);
    shape.spin = reader.string(u"spin"_s);
    shape.lockTextures = reader.boolean(u"lockTextures"_s, false);

    const QJsonValue parts = json.value(u"parts"_s);
    if (!parts.isUndefined()) {
        const QJsonArray list = parts.toArray();
        if (!parts.isArray() || list.isEmpty() || list.size() > QcShapeDefinition::maxParts) {
            reader.fail(u"'parts' must be an array of 1..%1 parts"_s.arg(QcShapeDefinition::maxParts));
            return shape;
        }

        for (const auto &entry : list) {
            if (!entry.isObject()) {
                reader.fail(u"'parts' entries must be objects"_s);
                return shape;
            }
            shape.parts.append(parseShapePart(entry.toObject(), reader));
        }
    } else {
        shape.parts.append(parseShapePart(json, reader));
    }

    const bool empty = std::ranges::all_of(shape.parts, [](const QcShapePart &part) {
        return part.boxes.isEmpty() && part.crosses.isEmpty();
    });
    if (reader.ok() && empty) {
        reader.fail(u"a shape needs at least one box, cross or plane"_s);
    }
    if (reader.ok() && shape.boxCount() > QcShapeDefinition::maxBoxes) {
        reader.fail(u"a shape has at most %1 boxes, crosses, planes, collision and target boxes in all parts together"_s.arg(QcShapeDefinition::maxBoxes));
    }
    return shape;
}

[[nodiscard]] QcResult<QcShapeDefinition> parseShape(const QJsonObject &json, const QString &packNamespace)
{
    QcJsonFieldReader reader{json, u"shape"_s, {}};
    const QString name = reader.name(u"name"_s, packNamespace);
    if (name.isEmpty()) {
        return qcError(reader.ok() ? u"shape: 'name' is required"_s : reader.error);
    }

    reader.context = u"shape '%1'"_s.arg(name);
    QcShapeDefinition shape = parseShapeBody(json, reader);
    shape.name = name;

    if (!reader.ok()) {
        return qcError(reader.error);
    }
    return shape;
}

} // namespace QcShapeParser
