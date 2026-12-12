// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/items/QcEnchantmentParser.h"

#include "common/content/registry/QcContentFields.h"
#include "common/content/registry/QcJsonFieldReader.h"
#include "common/inventory/QcItemStack.h"

#include <QJsonArray>

#include <algorithm>
#include <array>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

// Reads the item kinds under `key`: 1 to maxItemKinds of them, or none at all when `optional`.
// An item tag gets the pack's namespace when it names none, as in recipes; else the reader fails.
QStringList parseItemKinds(QcJsonFieldReader &reader, const QString &key, bool optional, const QString &packNamespace)
{
    const QJsonValue value = reader.json.value(key);
    if (optional && value.isUndefined()) {
        return {};
    }
    const QJsonArray list = value.toArray();
    if (!value.isArray() || list.isEmpty() || list.size() > QcEnchantmentDefinition::maxItemKinds) {
        reader.fail(u"'%1' must be an array of 1 to %2 item kinds"_s.arg(key).arg(QcEnchantmentDefinition::maxItemKinds));
        return {};
    }
    QStringList kinds;
    for (const auto &entry : list) {
        const QString text = entry.toString();
        const QString kind = text.startsWith(u'#') ? QcContentFields::qualifyIngredient(text, packNamespace) : text;
        if (!QcEnchantmentParser::isItemKind(kind)) {
            reader.fail(u"unknown item kind '%1' in '%2'"_s.arg(text, key));
            return {};
        }
        kinds.append(kind);
    }
    return kinds;
}

} // namespace

namespace QcEnchantmentParser {

std::optional<QcEnchantmentEffect> effectOf(const QString &text)
{
    static constexpr std::array<std::pair<QLatin1StringView, QcEnchantmentEffect>, 32> effects{{
        {QLatin1StringView("efficiency"), QcEnchantmentEffect::Efficiency},
        {QLatin1StringView("unbreaking"), QcEnchantmentEffect::Unbreaking},
        {QLatin1StringView("sharpness"), QcEnchantmentEffect::Sharpness},
        {QLatin1StringView("protection"), QcEnchantmentEffect::Protection},
        {QLatin1StringView("feather_falling"), QcEnchantmentEffect::FeatherFalling},
        {QLatin1StringView("binding"), QcEnchantmentEffect::Binding},
        {QLatin1StringView("vanishing"), QcEnchantmentEffect::Vanishing},
        {QLatin1StringView("silk_touch"), QcEnchantmentEffect::SilkTouch},
        {QLatin1StringView("fortune"), QcEnchantmentEffect::Fortune},
        {QLatin1StringView("looting"), QcEnchantmentEffect::Looting},
        {QLatin1StringView("mending"), QcEnchantmentEffect::Mending},
        {QLatin1StringView("luck_of_the_sea"), QcEnchantmentEffect::LuckOfTheSea},
        {QLatin1StringView("lure"), QcEnchantmentEffect::Lure},
        {QLatin1StringView("smite"), QcEnchantmentEffect::Smite},
        {QLatin1StringView("bane_of_arthropods"), QcEnchantmentEffect::BaneOfArthropods},
        {QLatin1StringView("knockback"), QcEnchantmentEffect::Knockback},
        {QLatin1StringView("fire_aspect"), QcEnchantmentEffect::FireAspect},
        {QLatin1StringView("sweeping_edge"), QcEnchantmentEffect::SweepingEdge},
        {QLatin1StringView("fire_protection"), QcEnchantmentEffect::FireProtection},
        {QLatin1StringView("blast_protection"), QcEnchantmentEffect::BlastProtection},
        {QLatin1StringView("projectile_protection"), QcEnchantmentEffect::ProjectileProtection},
        {QLatin1StringView("thorns"), QcEnchantmentEffect::Thorns},
        {QLatin1StringView("respiration"), QcEnchantmentEffect::Respiration},
        {QLatin1StringView("aqua_affinity"), QcEnchantmentEffect::AquaAffinity},
        {QLatin1StringView("depth_strider"), QcEnchantmentEffect::DepthStrider},
        {QLatin1StringView("frost_walker"), QcEnchantmentEffect::FrostWalker},
        {QLatin1StringView("soul_speed"), QcEnchantmentEffect::SoulSpeed},
        {QLatin1StringView("swift_sneak"), QcEnchantmentEffect::SwiftSneak},
        {QLatin1StringView("power"), QcEnchantmentEffect::Power},
        {QLatin1StringView("punch"), QcEnchantmentEffect::Punch},
        {QLatin1StringView("flame"), QcEnchantmentEffect::Flame},
        {QLatin1StringView("infinity"), QcEnchantmentEffect::Infinity},
    }};
    for (const auto &[name, effect] : effects) {
        if (text == name) {
            return effect;
        }
    }
    return std::nullopt;
}

bool isItemKind(const QString &kind)
{
    // An item tag (decision E-1240): "#" and a tag name.
    if (kind.startsWith(u'#')) {
        return kind.size() > 1 && kind.size() <= maxKindLength;
    }
    static constexpr std::array<QLatin1StringView, 16> kinds{
        QLatin1StringView("pickaxe"),     QLatin1StringView("axe"),         QLatin1StringView("shovel"),
        QLatin1StringView("hoe"),         QLatin1StringView("shears"),      QLatin1StringView("digger"),
        QLatin1StringView("weapon"),      QLatin1StringView("armour"),      QLatin1StringView("armour_head"),
        QLatin1StringView("armour_chest"), QLatin1StringView("armour_legs"), QLatin1StringView("armour_feet"),
        QLatin1StringView("launcher"),    QLatin1StringView("durable"),     QLatin1StringView("fishing_rod"),
        QLatin1StringView("wings"),
    };
    return std::ranges::find(kinds, kind) != kinds.end();
}

QcResult<QcEnchantmentDefinition> parseEnchantment(const QJsonObject &json, const QString &packNamespace)
{
    QcJsonFieldReader reader{json, u"enchantment"_s, {}};
    QcEnchantmentDefinition enchantment;
    enchantment.name = reader.name(u"name"_s, packNamespace);
    if (enchantment.name.isEmpty()) {
        return qcError(reader.ok() ? u"enchantment: 'name' is required"_s : reader.error);
    }
    // The name travels in item data, whose readers refuse longer names (QcItemData::fitsLimits).
    if (enchantment.name.size() > QcItemData::maxEnchantmentName) {
        return qcError(u"enchantment '%1': the name with its namespace is longer than %2 characters"_s.arg(enchantment.name).arg(QcItemData::maxEnchantmentName));
    }
    reader.context = u"enchantment '%1'"_s.arg(enchantment.name);

    enchantment.translationKey = reader.string(u"translation"_s, QcContentFields::translationKey(u"enchantment"_s, enchantment.name));
    const QString effect = reader.string(u"effect"_s);
    if (const std::optional<QcEnchantmentEffect> known = effectOf(effect)) {
        enchantment.effect = *known;
    } else {
        reader.fail(u"unknown 'effect' '%1'"_s.arg(effect));
    }
    enchantment.maxLevel = reader.integer(u"maxLevel"_s, 1, 1, QcEnchantmentDefinition::maxLevelLimit);
    enchantment.weight = reader.integer(u"weight"_s, enchantment.weight, 1, 1000);
    enchantment.items = parseItemKinds(reader, u"items"_s, false, packNamespace);
    enchantment.tableItems = parseItemKinds(reader, u"tableItems"_s, true, packNamespace);
    enchantment.treasure = reader.boolean(u"treasure"_s, false);
    enchantment.curse = reader.boolean(u"curse"_s, false);
    enchantment.randomLoot = reader.boolean(u"randomLoot"_s, true);
    enchantment.tradeable = reader.boolean(u"tradeable"_s, true);
    enchantment.conflicts = QcContentFields::parseNames(u"conflicts"_s, packNamespace, reader);
    // parseNames allows as many names as an enchantment may conflict with; only their length is
    // checked here.
    static_assert(QcContentFields::maxNames <= QcEnchantmentDefinition::maxConflicts);
    if (std::ranges::any_of(enchantment.conflicts, [](const QString &name) { return name.size() > QcItemData::maxEnchantmentName; })) {
        reader.fail(u"'conflicts' names enchantments of at most %1 characters"_s.arg(QcItemData::maxEnchantmentName));
    }
    enchantment.minPower = reader.integer(u"minPower"_s, enchantment.minPower, 1, 100);
    enchantment.powerPerLevel = reader.integer(u"powerPerLevel"_s, enchantment.powerPerLevel, 0, 100);
    enchantment.powerSpread = reader.integer(u"powerSpread"_s, enchantment.powerSpread, 0, 100);
    if (!reader.ok()) {
        return qcError(reader.error);
    }
    return enchantment;
}

} // namespace QcEnchantmentParser
