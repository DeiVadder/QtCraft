// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/blocks/QcDropBonusParser.h"

#include "common/content/blocks/QcShapeParser.h"
#include "common/content/registry/QcJsonFieldReader.h"

#include <QJsonArray>

using namespace Qt::StringLiterals;

namespace QcDropBonusParser {

namespace {

QList<double> readChances(const QJsonValue &value, QcJsonFieldReader &reader)
{
    QList<double> chances;
    if (value.isUndefined()) {
        return chances;
    }
    const QJsonArray list = value.toArray();
    if (!value.isArray() || list.isEmpty() || list.size() > QcDropBonus::maxChances) {
        reader.fail(u"'chances' must be a list of 1 to %1 numbers"_s.arg(QcDropBonus::maxChances));
        return chances;
    }
    for (const QJsonValueConstRef entry : list) {
        const double chance = entry.toDouble(-1.0);
        if (!entry.isDouble() || chance < 0.0 || chance > 1.0) {
            reader.fail(u"'chances' entries must be numbers from 0 to 1"_s);
            return {};
        }
        chances.append(chance);
    }
    return chances;
}

QcDropBonus readObject(const QJsonObject &object, QcJsonFieldReader &nested)
{
    QcDropBonus bonus;
    const int formulas = static_cast<int>(object.contains(u"ore"_s)) + static_cast<int>(object.contains(u"uniform"_s))
                         + static_cast<int>(object.contains(u"binomial"_s)) + static_cast<int>(object.contains(u"rounded"_s));
    if (formulas > 1) {
        nested.fail(u"takes only one of 'ore', 'uniform', 'binomial' and 'rounded'"_s);
    }
    if (nested.boolean(u"ore"_s, false)) {
        bonus.formula = QcDropBonus::Formula::Ore;
    } else if (object.contains(u"uniform"_s)) {
        bonus.formula = QcDropBonus::Formula::Uniform;
        bonus.extra = nested.integer(u"uniform"_s, 1, 1, 8);
    } else if (object.contains(u"rounded"_s)) {
        bonus.formula = QcDropBonus::Formula::Rounded;
        bonus.extra = nested.integer(u"rounded"_s, 1, 1, 8);
    } else if (object.contains(u"binomial"_s)) {
        bonus.formula = QcDropBonus::Formula::Binomial;
        bonus.extra = nested.integer(u"binomial"_s, 0, 0, 8);
        bonus.probability = nested.number(u"probability"_s, 0.5, 0.0, 1.0);
    }
    bonus.chances = readChances(object.value(u"chances"_s), nested);
    bonus.chancePerLevel = nested.number(u"chancePerLevel"_s, 0.0, 0.0, 1.0);
    bonus.limit = nested.integer(u"limit"_s, 0, 1, 64);
    nested.warnUnknownKeys({u"ore", u"uniform", u"binomial", u"rounded", u"probability", u"chances", u"chancePerLevel", u"limit"});
    return bonus;
}

} // namespace

QcDropBonus read(QcJsonFieldReader &reader, const QString &key)
{
    const QJsonValue value = reader.json.value(key);
    if (value.isString()) {
        if (value.toString() != u"ore"_s) {
            reader.fail(u"'%1' must be \"ore\" or an object"_s.arg(key));
        }
        return {.formula = QcDropBonus::Formula::Ore};
    }
    QcDropBonus bonus;
    reader.nestedObject(key, [&bonus](const QJsonObject &object, QcJsonFieldReader &nested) { bonus = readObject(object, nested); });
    return bonus;
}

QcItemDrop withBonus(QcItemDrop drop, QcJsonFieldReader &reader, const QString &key)
{
    drop.bonus = read(reader, key);
    // The chance without the bonus, for the handbook and the draw at level 0.
    if (!drop.bonus.chances.isEmpty()) {
        drop.chance = drop.bonus.chances.front();
    }
    return drop;
}

QcItemDrop blockDrop(QcJsonFieldReader &reader, const QString &packNamespace)
{
    const QcItemDrop plain{reader.name(u"item"_s, packNamespace), reader.integer(u"count"_s, 1, 1, 64), reader.number(u"chance"_s, 1.0, 0.0, 1.0),
                           QcShapeParser::parseConditions(reader.json, reader), reader.integer(u"maxCount"_s, 0, 0, 64)};
    // Fortune and the reference's alternatives (decisions E-1251, E-1252).
    QcItemDrop drop = withBonus(plain, reader, u"fortune"_s);
    drop.otherwise = reader.boolean(u"otherwise"_s, false);
    drop.withTool = reader.boolean(u"withTool"_s, false);
    return drop;
}

QString silkTouchDrop(QcJsonFieldReader &reader, const QString &ownItem, const QString &packNamespace)
{
    const QJsonValue value = reader.json.value(u"silkTouch"_s);
    if (value.isBool()) {
        return value.toBool() ? ownItem : QString();
    }
    if (!value.isUndefined() && !value.isString()) {
        reader.fail(u"'silkTouch' must be true or an item name"_s);
        return {};
    }
    return reader.name(u"silkTouch"_s, packNamespace);
}

} // namespace QcDropBonusParser
