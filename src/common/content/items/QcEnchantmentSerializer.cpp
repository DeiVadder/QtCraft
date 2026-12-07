// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/items/QcEnchantmentSerializer.h"

#include "common/content/items/QcEnchantmentParser.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/inventory/QcItemStack.h"
#include "common/protocol/QcStreamLimits.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

using QcEnchantmentParser::maxKindLength;

// The flags byte after the power ranges (decisions E-1240, E-1466; a clear bit is the default,
// so a peer that does not know a bit reads what it always read).
constexpr quint8 treasureFlag = 1;
constexpr quint8 curseFlag = 2;
// Left out of random loot (decision E-1470).
constexpr quint8 noRandomLootFlag = 4;
// Not sold by librarians (decision E-1466).
constexpr quint8 untradeableFlag = 8;

bool plausible(const QcEnchantmentDefinition &enchantment, quint8 effect)
{
    const auto allKinds = [](const QStringList &kinds) { return std::ranges::all_of(kinds, QcEnchantmentParser::isItemKind); };
    return !enchantment.name.isEmpty() && effect <= static_cast<quint8>(qcLastEnchantmentEffect) && enchantment.maxLevel >= 1
           && enchantment.maxLevel <= QcEnchantmentDefinition::maxLevelLimit && enchantment.weight >= 1 && enchantment.weight <= 1000
           && !enchantment.items.isEmpty() && allKinds(enchantment.items) && allKinds(enchantment.tableItems)
           && enchantment.minPower >= 1 && enchantment.minPower <= 100 && enchantment.powerPerLevel >= 0 && enchantment.powerPerLevel <= 100
           && enchantment.powerSpread >= 0 && enchantment.powerSpread <= 100;
}

} // namespace

namespace QcEnchantmentSerializer {

void write(QDataStream &stream, const QList<QcEnchantmentDefinition> &enchantments)
{
    stream << static_cast<quint32>(enchantments.size());
    for (const QcEnchantmentDefinition &enchantment : enchantments) {
        stream << enchantment.name << enchantment.translationKey << static_cast<quint8>(enchantment.effect) << static_cast<qint32>(enchantment.maxLevel)
               << static_cast<qint32>(enchantment.weight) << enchantment.items << enchantment.conflicts << static_cast<qint32>(enchantment.minPower)
               << static_cast<qint32>(enchantment.powerPerLevel) << static_cast<qint32>(enchantment.powerSpread) << enchantment.tableItems;
        const auto flags = static_cast<quint8>((enchantment.treasure ? treasureFlag : 0) | (enchantment.curse ? curseFlag : 0)
                                               | (enchantment.randomLoot ? 0 : noRandomLootFlag)
                                               | (enchantment.tradeable ? 0 : untradeableFlag));
        stream << flags;
    }
}

QcStatus read(QDataStream &stream, QcContentRegistry &registry)
{
    const std::optional<quint32> count = QcStreamLimits::readCount(stream, QcStreamLimits::maxDefinitions);
    if (!count) {
        return qcError(u"Corrupt content: enchantment table"_s);
    }
    for (quint32 i = 0; i < *count; ++i) {
        QcEnchantmentDefinition enchantment;
        quint8 effect = 0;
        qint32 maxLevel = 0;
        qint32 weight = 0;
        qint32 minPower = 0;
        qint32 powerPerLevel = 0;
        qint32 powerSpread = 0;
        stream >> enchantment.name >> enchantment.translationKey >> effect >> maxLevel >> weight;
        // Bounded reads: QDataStream's own QStringList operator reserves whatever count it reads.
        const std::optional<QStringList> items = QcStreamLimits::readBoundedStrings(stream, QcEnchantmentDefinition::maxItemKinds, maxKindLength);
        const std::optional<QStringList> conflicts =
            items ? QcStreamLimits::readBoundedStrings(stream, QcEnchantmentDefinition::maxConflicts, QcItemData::maxEnchantmentName) : std::nullopt;
        if (!conflicts) {
            return qcError(u"Corrupt content: enchantment %1"_s.arg(i));
        }
        enchantment.items = *items;
        enchantment.conflicts = *conflicts;
        stream >> minPower >> powerPerLevel >> powerSpread;
        const std::optional<QStringList> tableItems = QcStreamLimits::readBoundedStrings(stream, QcEnchantmentDefinition::maxItemKinds, maxKindLength);
        quint8 flags = 0;
        stream >> flags;
        enchantment.tableItems = tableItems.value_or(QStringList());
        enchantment.treasure = (flags & treasureFlag) != 0;
        enchantment.curse = (flags & curseFlag) != 0;
        enchantment.randomLoot = (flags & noRandomLootFlag) == 0;
        enchantment.tradeable = (flags & untradeableFlag) == 0;
        enchantment.effect = static_cast<QcEnchantmentEffect>(effect);
        enchantment.maxLevel = maxLevel;
        enchantment.weight = weight;
        enchantment.minPower = minPower;
        enchantment.powerPerLevel = powerPerLevel;
        enchantment.powerSpread = powerSpread;
        if (!tableItems || stream.status() != QDataStream::Ok || !plausible(enchantment, effect)) {
            return qcError(u"Corrupt content: enchantment %1"_s.arg(i));
        }
        registry.registerEnchantment(std::move(enchantment));
    }
    return {};
}

} // namespace QcEnchantmentSerializer
