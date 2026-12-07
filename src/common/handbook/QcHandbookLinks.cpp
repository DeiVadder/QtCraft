// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/handbook/QcHandbookLinks.h"

#include "common/content/registry/QcContentFields.h"
#include "common/handbook/builder/QcHandbookText.h"
#include "common/handbook/QcHandbook.h"

#include <algorithm>

using namespace Qt::StringLiterals;
using Link = QcHandbookEntry::Link;

QcHandbookLinks::QcHandbookLinks(const QcContentRegistry &content, const QcHandbookText &text)
    : m_content(content)
    , m_text(text)
{
    for (const QcItemDefinition &item : m_content.items()) {
        for (const QString &tag : item.tags) {
            m_tagMembers[tag].append(item.name);
        }
    }
}

QString QcHandbookLinks::packOf(const QString &name)
{
    const qsizetype colon = name.indexOf(u':');
    return colon < 0 ? QString() : name.left(colon);
}

QString QcHandbookLinks::localPart(const QString &name)
{
    return QcContentFields::localPart(name);
}

QString QcHandbookLinks::humanized(const QString &name)
{
    QString text = localPart(name).replace(u'_', u' ').replace(u'/', u' ');
    if (!text.isEmpty()) {
        text[0] = text[0].toUpper();
    }
    return text;
}

QList<Link> QcHandbookLinks::sortedLinks(QList<Link> links)
{
    std::ranges::stable_sort(links, [](const Link &a, const Link &b) {
        const QString keyA = QcHandbook::searchKey(a.text);
        const QString keyB = QcHandbook::searchKey(b.text);
        return keyA != keyB ? keyA < keyB : a.target < b.target;
    });
    return links;
}

QString QcHandbookLinks::basePack() const
{
    return m_content.packs().isEmpty() ? QString() : m_content.packs().first().id;
}

bool QcHandbookLinks::hasBlockEntry(const QString &name) const
{
    const std::optional<QcBlockId> id = m_content.blockId(name);
    return id && m_content.block(*id).renderLayer != QcRenderLayer::Invisible;
}

bool QcHandbookLinks::drawsBlockIcon(const QcContentRegistry &content, QcBlockId block)
{
    const QcBlockDefinition &definition = content.block(block);
    return !definition.hasItem && !definition.liquid && definition.itemTexture.isEmpty() && definition.renderLayer != QcRenderLayer::Invisible
           && !content.state(block).boxes.isEmpty();
}

QString QcHandbookLinks::itemEntryId(const QString &item) const
{
    if (hasBlockEntry(item)) {
        return u"block:"_s + item;
    }
    if (m_content.itemId(item)) {
        return u"item:"_s + item;
    }
    return {};
}

QString QcHandbookLinks::itemTitle(const QString &item, const QString &language) const
{
    if (const std::optional<QcItemId> id = m_content.itemId(item)) {
        return m_content.translations().translate(m_content.item(*id).translationKey, language);
    }
    if (const std::optional<QcBlockId> id = m_content.blockId(item)) {
        return m_content.translations().translate(m_content.block(*id).translationKey, language);
    }
    return item;
}

QString QcHandbookLinks::tagTitle(const QString &tag, const QString &language) const
{
    const QString title = m_text.lookup(u"tag.%1.%2"_s.arg(packOf(tag), localPart(tag)), language);
    return title.isEmpty() ? u"#"_s + localPart(tag) : title;
}

QString QcHandbookLinks::featureTitle(const QcFeatureDefinition &feature, const QString &language) const
{
    const QString title = m_text.lookup(u"feature.%1.%2"_s.arg(packOf(feature.name), localPart(feature.name)), language);
    return title.isEmpty() ? humanized(feature.name) : title;
}

QString QcHandbookLinks::oreTitle(const QcOreDefinition &ore, const QString &language) const
{
    return m_content.translations().translate(u"handbook.ore.title"_s, language).arg(itemTitle(ore.block, language));
}

Link QcHandbookLinks::itemLink(const QString &item, const QString &note) const
{
    QString icon = itemIcon(item);
    if (icon.isEmpty()) {
        // Liquids show their bucket, other blocks without an item the picture of their model.
        if (const std::optional<QcBlockId> block = m_content.blockId(item)) {
            icon = drawsBlockIcon(m_content, *block) ? blockIcon(item) : itemIcon(m_content.block(*block).flow.bucket);
        }
    }

    return {itemEntryId(item), itemTitle(item, m_text.language()), icon, note};
}

QString QcHandbookLinks::itemOrMobIcon(const QString &name) const
{
    if (m_content.itemId(name)) {
        return name;
    }
    return m_content.mobKind(name) ? mobIcon(name) : QString();
}

QString QcHandbookLinks::biomeIcon(const QcBiomeDefinition &biome) const
{
    const QString icon = itemIcon(biome.icon);
    return icon.isEmpty() ? itemIcon(biome.surfaceBlock) : icon;
}

QString QcHandbookLinks::featureIcon(const QcFeatureDefinition &feature) const
{
    const QString icon = itemIcon(feature.icon);
    return icon.isEmpty() ? itemLink(feature.trunkBlock).icon : icon;
}

Link QcHandbookLinks::tagLink(const QString &tag) const
{
    const QStringList members = m_tagMembers.value(tag);
    // The plainest member stands for the group: the shortest name ("bed", "oak_log", "red_wool"),
    // the first in content order of equally short ones.
    const auto plainest = std::ranges::min_element(members, {}, [](const QString &member) { return localPart(member).size(); });
    return {u"tag:"_s + tag, tagTitle(tag, m_text.language()), plainest == members.end() ? QString() : itemIcon(*plainest), {}};
}

Link QcHandbookLinks::ingredientLink(const QString &ingredient) const
{
    return ingredient.startsWith(u'#') ? tagLink(ingredient.mid(1)) : itemLink(ingredient);
}

Link QcHandbookLinks::mobLink(const QcMobDefinition &mob, const QString &note) const
{
    return {u"mob:"_s + mob.name, m_content.translations().translate(mob.translationKey, m_text.language()), mobIcon(mob.name), note};
}

Link QcHandbookLinks::biomeLink(const QcBiomeDefinition &biome, const QString &note) const
{
    return {u"biome:"_s + biome.name, m_content.translations().translate(biome.translationKey, m_text.language()), biomeIcon(biome), note};
}

Link QcHandbookLinks::featureLink(const QcFeatureDefinition &feature, const QString &note) const
{
    return {u"feature:"_s + feature.name, featureTitle(feature, m_text.language()), featureIcon(feature), note};
}

Link QcHandbookLinks::oreLink(const QcOreDefinition &ore, const QString &note) const
{
    return {u"ore:"_s + ore.name, oreTitle(ore, m_text.language()), itemIcon(ore.block), note};
}

Link QcHandbookLinks::tableLink(const QString &table) const
{
    return {u"table:"_s + table, m_text.label(u"table."_s + table), {}, {}};
}
