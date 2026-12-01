// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/blockbehaviour/QcCavePlantParser.h"

#include "common/content/registry/QcJsonFieldReader.h"

#include <QJsonObject>

#include <array>

using namespace Qt::StringLiterals;

namespace {

[[nodiscard]] QcBoneMealDefinition parseBoneMeal(QcJsonFieldReader &reader, const QString &packNamespace)
{
    using Rule = QcBoneMealDefinition::Rule;
    static constexpr std::array<std::pair<std::u16string_view, Rule>, 6> rules{{{u"patch", Rule::Patch},
                                                                                {u"into", Rule::Into},
                                                                                {u"below", Rule::Below},
                                                                                {u"dripleaf", Rule::Dripleaf},
                                                                                {u"grow", Rule::Grow},
                                                                                {u"spread", Rule::Spread}}};

    QcBoneMealDefinition boneMeal;
    const QString rule = reader.string(u"rule"_s);
    for (const auto &[name, value] : rules) {
        if (rule == name) {
            boneMeal.rule = value;
        }
    }
    if (boneMeal.rule == Rule::None) {
        reader.fail(u"'rule' must be patch, into, below, dripleaf, grow or spread"_s);
    }
    boneMeal.block = reader.name(u"block"_s, packNamespace);
    boneMeal.biome = reader.name(u"biome"_s, packNamespace);
    const bool needsBlock = boneMeal.rule == Rule::Into || boneMeal.rule == Rule::Below || boneMeal.rule == Rule::Dripleaf;
    if (reader.ok() && ((needsBlock && boneMeal.block.isEmpty()) || (boneMeal.rule == Rule::Patch && boneMeal.biome.isEmpty()))) {
        reader.fail(u"'into', 'below' and 'dripleaf' need a 'block', 'patch' a 'biome'"_s);
    }
    return boneMeal;
}

} // namespace

namespace QcCavePlantParser {

QcCavePlantDefinition parse(QcJsonFieldReader &reader, const QString &packNamespace)
{
    QcCavePlantDefinition plant;
    reader.nestedObject(u"boneMeal"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) { plant.boneMeal = parseBoneMeal(nested, packNamespace); });
    reader.nestedObject(u"picks"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) {
        plant.picks.into = nested.name(u"into"_s, packNamespace);
        plant.picks.drop = nested.name(u"drop"_s, packNamespace);
        plant.picks.count = nested.integer(u"count"_s, 1, 1, 64);
        plant.picks.sound = nested.string(u"sound"_s);
        if (nested.ok() && (plant.picks.into.isEmpty() || plant.picks.drop.isEmpty())) {
            nested.fail(u"'picks' needs 'into' and 'drop'"_s);
        }
    });
    reader.nestedObject(u"dripleaf"_s, [&](const QJsonObject &, QcJsonFieldReader &nested) {
        plant.dripleaf.stem = nested.name(u"stem"_s, packNamespace);
        plant.dripleaf.tiltDownSound = nested.string(u"tiltDown"_s);
        plant.dripleaf.tiltUpSound = nested.string(u"tiltUp"_s);
        if (nested.ok() && plant.dripleaf.stem.isEmpty()) {
            nested.fail(u"'dripleaf' needs a 'stem'"_s);
        }
    });
    plant.tillDrop = reader.name(u"tillDrop"_s, packNamespace);
    return plant;
}

} // namespace QcCavePlantParser
