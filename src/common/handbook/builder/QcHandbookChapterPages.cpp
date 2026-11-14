// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/handbook/builder/QcHandbookChapterPages.h"

#include "common/handbook/builder/QcHandbookContext.h"
#include "common/handbook/builder/QcHandbookEnchantmentTable.h"
#include "common/handbook/builder/QcHandbookText.h"
#include "common/handbook/QcHandbookLinks.h"

#include <algorithm>

using namespace Qt::StringLiterals;
using Link = QcHandbookEntry::Link;
using Section = QcHandbookEntry::Section;

namespace {

// An item or block, else a creature, else a biome; a link without target when none has the name.
Link relatedLink(const QcHandbookContext &context, const QString &name)
{
    const QcContentRegistry &content = context.content;
    Link link = context.links.itemLink(name);
    if (!link.target.isEmpty()) {
        return link;
    }

    if (const std::optional<QcCreatureKindId> mob = content.mobKind(name)) {
        return context.links.mobLink(content.mobs()[*mob]);
    }
    if (const auto biome = std::ranges::find(content.worldgen().biomes(), name, &QcBiomeDefinition::name); biome != content.worldgen().biomes().end()) {
        return context.links.biomeLink(*biome);
    }
    return link;
}

QcHandbookEntry chapterPage(const QcHandbookContext &context, const QcHandbookChapter &chapter)
{
    QcHandbookText &text = context.text;
    QcHandbookEntry entry;
    entry.id = u"chapter:"_s + chapter.name;
    entry.name = chapter.name;
    entry.category = u"playing"_s;
    entry.pack = QcHandbookLinks::packOf(chapter.name);
    entry.title = context.content.translations().translate(chapter.titleKey, text.language());
    entry.icon = context.links.itemOrMobIcon(chapter.iconItem);
    if (!chapter.iconItem.isEmpty() && entry.icon.isEmpty()) {
        text.addProblem(u"chapter %1: unknown icon %2"_s.arg(chapter.name, chapter.iconItem));
    }

    for (const QString &name : chapter.sections) {
        const QString key = chapter.titleKey + u'.' + name;
        const QString sectionText = text.lookup(key + u".text"_s);
        if (sectionText.isEmpty()) {
            text.addProblem(u"chapter %1: section %2 has no text"_s.arg(chapter.name, name));
            continue;
        }
        entry.sections.append({text.lookup(key + u".title"_s), text.substituteRules(sectionText, u"chapter "_s + chapter.name), {}, {}});
    }
    for (const QString &table : chapter.tables) {
        if (table == QLatin1StringView(QcHandbookEnchantmentTable::name)) {
            entry.sections.append(QcHandbookEnchantmentTable::section(context));
        } else {
            text.addProblem(u"chapter %1: unknown table %2"_s.arg(chapter.name, table));
        }
    }

    Section related{text.label(u"section.related"_s), {}, {}, {}};
    for (const QString &name : chapter.related) {
        related.links.append(relatedLink(context, name));
    }
    if (!related.links.isEmpty()) {
        entry.sections.append(std::move(related));
    }

    entry.englishTitle = context.content.translations().translate(chapter.titleKey, QcHandbookText::english());
    return entry;
}

} // namespace

namespace QcHandbookChapterPages {

QList<QcHandbookEntry> build(const QcHandbookContext &context)
{
    QList<QcHandbookEntry> entries;
    for (const QcHandbookChapter &chapter : context.content.handbookChapters()) {
        entries.append(chapterPage(context, chapter));
    }
    return entries;
}

} // namespace QcHandbookChapterPages
