// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/handbook/builder/QcHandbookEnchantmentTable.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/gameplay/QcStatusEffects.h"
#include "common/handbook/builder/QcHandbookContext.h"
#include "common/handbook/builder/QcHandbookText.h"
#include "common/handbook/QcHandbook.h"
#include "common/handbook/QcHandbookLinks.h"

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

QString titleOf(const QcHandbookContext &context, const QcEnchantmentDefinition &enchantment)
{
    return context.content.translations().translate(enchantment.translationKey, context.text.language());
}

// The item kinds of QcEnchantmentDefinition::items in words: a label per kind, a tag's title.
QString kindsText(const QcHandbookContext &context, const QStringList &kinds)
{
    QStringList names;
    for (const QString &kind : kinds) {
        names.append(kind.startsWith(u'#') ? context.links.tagTitle(kind.mid(1), context.text.language())
                                           : context.text.label(u"enchantment.kind."_s + kind));
    }
    return names.join(u", "_s);
}

// The enchantments of the content that exclude `enchantment` (it names them or they name it).
QStringList excluded(const QcHandbookContext &context, const QcEnchantmentDefinition &enchantment)
{
    QStringList names;
    for (const QcEnchantmentDefinition &other : context.content.enchantments()) {
        if (other.name != enchantment.name && (enchantment.conflicts.contains(other.name) || other.conflicts.contains(enchantment.name))) {
            names.append(titleOf(context, other));
        }
    }
    std::ranges::sort(names, [](const QString &a, const QString &b) { return QcHandbook::searchKey(a) < QcHandbook::searchKey(b); });
    return names;
}

// What follows the effect: treasure or curse, loot only, the enchantments it excludes.
QStringList remarks(const QcHandbookContext &context, const QcEnchantmentDefinition &enchantment)
{
    const QcHandbookText &text = context.text;
    QStringList parts;
    if (enchantment.curse) {
        parts.append(text.label(u"enchantment.curse"_s));
    } else if (enchantment.treasure) {
        parts.append(text.label(u"enchantment.treasure"_s));
    }
    if (!enchantment.randomLoot) {
        parts.append(text.label(u"enchantment.namedLoot"_s));
    }
    if (const QStringList names = excluded(context, enchantment); !names.isEmpty()) {
        parts.append(text.label(u"enchantment.excludes"_s).arg(names.join(u", "_s)));
    }
    return parts;
}

} // namespace

namespace QcHandbookEnchantmentTable {

QString row(const QcHandbookContext &context, const QcEnchantmentDefinition &enchantment)
{
    QcHandbookText &text = context.text;
    const QString levels = enchantment.maxLevel > 1 ? text.label(u"enchantment.levels"_s).arg(QcStatusEffects::levelName(enchantment.maxLevel))
                                                     : text.label(u"enchantment.oneLevel"_s);
    QString items = kindsText(context, enchantment.items);
    if (!enchantment.tableItems.isEmpty() && enchantment.tableItems != enchantment.items && !enchantment.treasure) {
        items = text.label(u"enchantment.tableItems"_s).arg(items, kindsText(context, enchantment.tableItems));
    }

    const QString key = enchantment.translationKey + u".description"_s;
    const QString effect = text.description(key, u"enchantment "_s + enchantment.name);
    if (effect.isEmpty()) {
        text.addProblem(u"enchantment %1: no description %2"_s.arg(enchantment.name, key));
    }
    QString line = text.label(u"enchantment.row"_s).arg(titleOf(context, enchantment), levels, items, effect);
    const QStringList notes = remarks(context, enchantment);
    for (const QString &remark : notes) {
        line += u' ' + remark;
    }
    return line;
}

QcHandbookEntry::Section section(const QcHandbookContext &context)
{
    QList<std::pair<QString, QString>> rows;
    for (const QcEnchantmentDefinition &enchantment : context.content.enchantments()) {
        rows.append({QcHandbook::searchKey(titleOf(context, enchantment)), u"- "_s + row(context, enchantment)});
    }
    std::ranges::sort(rows, {}, &std::pair<QString, QString>::first);

    QStringList lines{context.text.label(u"table.enchantmentsText"_s), {}};
    for (auto &[key, line] : rows) {
        lines.append(std::move(line));
    }
    return {context.text.label(u"table.enchantments"_s), lines.join(u'\n'), {}, {}};
}

} // namespace QcHandbookEnchantmentTable
