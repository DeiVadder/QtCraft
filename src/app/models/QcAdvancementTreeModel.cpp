// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/models/QcAdvancementTreeModel.h"

#include "app/debug/QcAppLogging.h"
#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "clientcore/session/QcClientSession.h"
#include "common/content/registry/QcContentRegistry.h"

#include <cmath>

using namespace Qt::StringLiterals;

QcAdvancementTreeModel::QcAdvancementTreeModel(const QcSessionParts &parts, const QcSettingsController &settings, QObject *parent)
    : QObject(parent)
    , m_parts(parts)
    , m_settings(settings)
{
}

void QcAdvancementTreeModel::setTab(int tab)
{
    // The same tab again changes nothing (the tabs set it on every click).
    if (tab == this->tab()) {
        return;
    }
    if (tab < 0 || tab >= tabs().size()) {
        qCWarning(lcGame) << "Ignoring advancement tab" << tab << ": there are" << tabs().size() << "tabs";
        return;
    }

    m_tab = tab;
    setTabName(tabs()[tab].toMap().value(u"name"_s).toString());
    emit changed();
    emit selectedChanged();
}

int QcAdvancementTreeModel::neighbour(int index, int dx, int dy) const
{
    const QVariantList &nodes = current().nodes;
    if (index < 0 || index >= nodes.size()) {
        qCWarning(lcGame) << "No advancement neighbour of node" << index << ": the tab has" << nodes.size() << "nodes";
        return -1;
    }

    const QVariantMap from = nodes[index].toMap();
    if (dx < 0) {
        return from.value(u"parent"_s).toInt();
    }

    const int column = from.value(u"column"_s).toInt();
    const double row = from.value(u"row"_s).toDouble();
    int best = -1;
    double bestDistance = 0.0;
    for (qsizetype other = 0; other < nodes.size(); ++other) {
        const QVariantMap node = nodes[other].toMap();
        const double otherRow = node.value(u"row"_s).toDouble();
        const bool beyond = dy < 0 ? otherRow < row : otherRow > row;
        const bool inDirection = dx > 0 ? node.value(u"parent"_s).toInt() == index : node.value(u"column"_s).toInt() == column && beyond;
        const double distance = std::abs(otherRow - row);
        if (inDirection && (best < 0 || distance < bestDistance)) {
            best = static_cast<int>(other);
            bestDistance = distance;
        }
    }
    return best;
}

void QcAdvancementTreeModel::setSelected(const QString &name)
{
    // The same one again: the pointer and the focus both choose it.
    if (name == m_selected) {
        return;
    }

    m_selected = name;
    emit selectedChanged();
}

int QcAdvancementTreeModel::selectedIndex() const
{
    if (selected().isEmpty()) {
        return -1;
    }

    const QVariantList &shown = current().nodes;
    for (qsizetype index = 0; index < shown.size(); ++index) {
        if (shown[index].toMap().value(u"name"_s).toString() == selected()) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

std::shared_ptr<const QcContentRegistry> QcAdvancementTreeModel::content() const
{
    return m_parts.session ? m_parts.session->content() : nullptr;
}

const QcAdvancementTreeModel::Shown &QcAdvancementTreeModel::current() const
{
    static const Shown none;
    return tab() < shown().size() ? shown()[tab()] : none;
}

void QcAdvancementTreeModel::update()
{
    const std::shared_ptr<const QcContentRegistry> registry = content();
    show(registry.get(), registry ? m_parts.session->advancements().progress() : QcAdvancementProgress{});
}

void QcAdvancementTreeModel::show(const QcContentRegistry *content, const QcAdvancementProgress &progress)
{
    QVariantList tabs;
    QList<Shown> shown;
    int reached = 0;
    int total = 0;
    if (content) {
        const QList<QcAdvancementDefinition> &advancements = content->advancements().items();
        total = static_cast<int>(advancements.size());
        reached = static_cast<int>(std::ranges::count_if(advancements, [&progress](const auto &advancement) { return progress.isDone(advancement); }));
        const QList<QcAdvancementTree::Page> pages = QcAdvancementTree::pages(advancements, content->advancements().tabs(), progress);
        for (const QcAdvancementTree::Page &page : pages) {
            tabs.append(tabMap(*content, progress, page));
            shown.append(shownPage(*content, progress, page));
        }
    }

    // The choice stays on its tab, wherever that went; a tab no longer shown falls back to the first.
    const int tab = tabOf(tabs, tabName());
    const bool same = tabs == this->tabs() && tab == this->tab() && reached == this->reached() && total == this->total()
                      && (tab < shown.size() ? shown[tab] : Shown{}) == current();
    if (!tabs.isEmpty()) {
        setTabName(tabs[tab].toMap().value(u"name"_s).toString());
    }
    setTabs(std::move(tabs));
    setShown(std::move(shown));
    m_tab = tab;
    m_reached = reached;
    m_total = total;
    // Nothing the screen shows changed: its delegates, focus and scroll stay as they are.
    if (same) {
        return;
    }
    emit changed();
    emit selectedChanged();
}

int QcAdvancementTreeModel::tabOf(const QVariantList &tabs, const QString &name)
{
    for (qsizetype index = 0; index < tabs.size(); ++index) {
        if (tabs[index].toMap().value(u"name"_s).toString() == name) {
            return static_cast<int>(index);
        }
    }
    return 0;
}

QVariantMap QcAdvancementTreeModel::tabMap(const QcContentRegistry &content, const QcAdvancementProgress &progress,
                                           const QcAdvancementTree::Page &page) const
{
    int reached = 0;
    int total = 0;
    for (const QcAdvancementDefinition &advancement : content.advancements().items()) {
        if (QcAdvancementTree::tabOf(advancement) == page.tab) {
            ++total;
            reached += progress.isDone(advancement) ? 1 : 0;
        }
    }
    // A tab the content does not describe (not resolved) shows its name.
    const QcAdvancementTab *tab = content.advancements().findTab(page.tab);
    return {{u"name"_s, page.tab},
            {u"title"_s, tab ? text(content, tab->titleKey) : page.tab},
            {u"icon"_s, tab ? tab->icon : QString()},
            {u"note"_s, u"%1/%2"_s.arg(reached).arg(total)}};
}

QcAdvancementTreeModel::Shown QcAdvancementTreeModel::shownPage(const QcContentRegistry &content, const QcAdvancementProgress &progress,
                                                                const QcAdvancementTree::Page &page) const
{
    Shown shown{{}, page.columns, page.rows};
    for (qsizetype index = 0; index < page.nodes.size(); ++index) {
        shown.nodes.append(nodeMap(content, progress, page, index));
    }
    return shown;
}

QVariantMap QcAdvancementTreeModel::nodeMap(const QcContentRegistry &content, const QcAdvancementProgress &progress, const QcAdvancementTree::Page &page,
                                            qsizetype index) const
{
    const QcAdvancementTree::Node &node = page.nodes[index];
    Q_ASSERT_X(node.advancement >= 0 && node.advancement < content.advancements().items().size(), "QcAdvancementTreeModel::nodeMap",
               "advancement index out of range");
    const QcAdvancementDefinition &advancement = content.advancements().items()[node.advancement];
    const bool partial = node.state == QcAdvancementTree::State::Partial;
    // The parent's place travels with the child: a line reads it without looking the parent up.
    const QcAdvancementTree::Node *parent = node.parent >= 0 ? &page.nodes[node.parent] : nullptr;
    return {{u"name"_s, advancement.name},
            {u"column"_s, node.column},
            {u"row"_s, node.row},
            {u"parent"_s, static_cast<int>(node.parent)},
            {u"parentColumn"_s, parent ? parent->column : 0},
            {u"parentRow"_s, parent ? parent->row : 0.0},
            {u"title"_s, text(content, advancement.titleKey)},
            {u"description"_s, text(content, advancement.descriptionKey)},
            {u"icon"_s, advancement.icon},
            {u"frame"_s, static_cast<int>(advancement.frame)},
            {u"state"_s, static_cast<int>(node.state)},
            {u"progress"_s, partial && node.groups > 1 ? u"%1/%2"_s.arg(node.groupsMet).arg(node.groups) : QString()},
            {u"handbook"_s, advancement.handbook},
            {u"criteria"_s, criteriaOf(content, progress, advancement)}};
}

QVariantList QcAdvancementTreeModel::criteriaOf(const QcContentRegistry &content, const QcAdvancementProgress &progress,
                                                const QcAdvancementDefinition &advancement) const
{
    if (advancement.criteria.size() < 2) {
        return {};
    }

    const QSet<QString> met = progress.criteria(advancement.name);
    QVariantList criteria;
    for (const QcAdvancementCriterion &criterion : advancement.criteria) {
        criteria.append(QVariantMap{{u"text"_s, criterionText(content, advancement.name, criterion.name)}, {u"met"_s, met.contains(criterion.name)}});
    }
    return criteria;
}

QString QcAdvancementTreeModel::criterionText(const QcContentRegistry &content, const QString &advancement, const QString &criterion) const
{
    // A criterion named after an item or a creature of the advancement's pack shows its name.
    const QString name = advancement.section(u':', 0, 0) + u':' + criterion;
    if (const std::optional<QcItemId> item = content.itemId(name)) {
        return text(content, content.item(*item).translationKey);
    }
    if (const std::optional<QcCreatureKindId> mob = content.mobKind(name)) {
        return text(content, content.mobs()[*mob].translationKey);
    }
    QString words = criterion;
    words.replace(u'_', u' ');
    return words;
}

QString QcAdvancementTreeModel::text(const QcContentRegistry &content, const QString &key) const
{
    return content.translations().translate(key, m_settings.contentLanguage());
}
