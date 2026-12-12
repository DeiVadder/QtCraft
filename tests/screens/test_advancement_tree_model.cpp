// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/controllers/QcWorldLibraryController.h"
#include "app/models/QcAdvancementTreeModel.h"
#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "audio/QcAudioEngine.h"
#include "clientcore/meshing/QcMeshScheduler.h"
#include "clientcore/session/QcClientSession.h"
#include "common/content/registry/QcContentRegistry.h"
#include "worlds/QcLocalServerHost.h"

#include <QSignalSpy>
#include <QTest>

#include <cmath>

using namespace Qt::StringLiterals;

// The tree view's model for QML (decision E-924) across changes of the progress: equal data emits
// nothing (the screen keeps its delegates, focus and scroll), the chosen tab stays on its tab when
// a tab before it shows up, the chosen advancement is kept by name, and each node carries its
// parent's place. The tabs come from the content (decision E-1585): in their order, with their
// titles and counts, several trees of a tab one below the other.
class TestAdvancementTreeModel : public QObject
{
    Q_OBJECT

private:
    QcSessionParts m_parts;
    QcAudioEngine m_audio;
    QcWorldLibraryController m_library;
    std::unique_ptr<QcSettingsController> m_settings;
    std::unique_ptr<QcAdvancementTreeModel> m_model;

    static QcAdvancementDefinition advancement(const QString &name, const QString &parent, const QString &tab, bool hidden = false)
    {
        QcAdvancementDefinition definition;
        definition.name = name;
        definition.parent = parent;
        definition.tab = tab;
        definition.icon = u"qtcraft:stick"_s;
        definition.hidden = hidden;
        definition.criteria.append({u"c0"_s, QcAdvancementTrigger::Impossible, {}});
        definition.requirements.append({u"c0"_s});
        return definition;
    }

    // A hidden root in the first tab, then an open root with two children in the second.
    static QcContentRegistry content()
    {
        QcContentRegistry registry;
        registry.advancements().addTab({u"t:hidden"_s, u"qtcraft:stick"_s, u"tab.hidden"_s, 0});
        registry.advancements().addTab({u"t:main"_s, u"qtcraft:stick"_s, u"tab.main"_s, 1});
        registry.advancements().add(advancement(u"t:secret"_s, {}, u"t:hidden"_s, true));
        registry.advancements().add(advancement(u"t:open"_s, {}, u"t:main"_s));
        registry.advancements().add(advancement(u"t:left"_s, u"t:open"_s, u"t:main"_s));
        registry.advancements().add(advancement(u"t:right"_s, u"t:open"_s, u"t:main"_s));
        return registry;
    }

    QVariantMap tabEntry(int index) const { return m_model->tabs().value(index).toMap(); }

    QString tabName() const { return m_model->tabs().value(m_model->tab()).toMap().value(u"name"_s).toString(); }

private slots:
    void init()
    {
        m_settings = std::make_unique<QcSettingsController>(m_parts, m_library, &m_audio);
        m_model = std::make_unique<QcAdvancementTreeModel>(m_parts, *m_settings);
    }

    void cleanup()
    {
        m_model.reset();
        m_settings.reset();
    }

    void nodesCarryTheirParentsPlace()
    {
        const QcContentRegistry registry = content();
        m_model->show(&registry, {});
        const QVariantList nodes = m_model->nodes();
        QCOMPARE(nodes.size(), qsizetype{3});
        const QVariantMap root = nodes[0].toMap();
        for (qsizetype index = 1; index < nodes.size(); ++index) {
            const QVariantMap node = nodes[index].toMap();
            QCOMPARE(node.value(u"parent"_s).toInt(), 0);
            QCOMPARE(node.value(u"parentColumn"_s).toInt(), root.value(u"column"_s).toInt());
            QCOMPARE(node.value(u"parentRow"_s).toDouble(), root.value(u"row"_s).toDouble());
        }
    }

    void equalDataChangesNothing()
    {
        const QcContentRegistry registry = content();
        QSignalSpy changed(m_model.get(), &QcAdvancementTreeModel::changed);
        m_model->show(&registry, {});
        QCOMPARE(changed.size(), 1);
        m_model->show(&registry, {});
        QCOMPARE(changed.size(), 1);

        // Progress on an advancement that stays the same on screen: still nothing.
        QcAdvancementProgress progress;
        progress.grant(u"t:elsewhere"_s, u"c0"_s);
        m_model->show(&registry, progress);
        QCOMPARE(changed.size(), 1);

        // A reached one changes the screen: one signal, not two.
        progress.grant(u"t:left"_s, u"c0"_s);
        m_model->show(&registry, progress);
        QCOMPARE(changed.size(), 2);
    }

    void selectionAndTabSurviveAnUpdate()
    {
        const QcContentRegistry registry = content();
        m_model->show(&registry, {});
        QCOMPARE(m_model->tabs().size(), qsizetype{1});
        QCOMPARE(tabName(), u"t:main"_s);
        m_model->setSelected(u"t:right"_s);
        QCOMPARE(m_model->selectedIndex(), 2);

        // The hidden root's tab, before the chosen one, shows up: the choice stays on its tab (now the
        // second).
        QSignalSpy changed(m_model.get(), &QcAdvancementTreeModel::changed);
        QcAdvancementProgress progress;
        progress.grant(u"t:secret"_s, u"c0"_s);
        progress.grant(u"t:left"_s, u"c0"_s);
        m_model->show(&registry, progress);
        QCOMPARE(changed.size(), 1);
        QCOMPARE(m_model->tabs().size(), qsizetype{2});
        QCOMPARE(m_model->tab(), 1);
        QCOMPARE(tabName(), u"t:main"_s);
        QCOMPARE(m_model->selected(), u"t:right"_s);
        QCOMPARE(m_model->selectedIndex(), 2);

        // On another tab the chosen one is not shown; back on its tab it is again.
        m_model->setTab(0);
        QCOMPARE(tabName(), u"t:hidden"_s);
        QCOMPARE(m_model->selectedIndex(), -1);
        m_model->show(&registry, progress);
        QCOMPARE(tabName(), u"t:hidden"_s);
        m_model->setTab(1);
        QCOMPARE(m_model->selectedIndex(), 2);

        // Its tab goes away again: the first tab.
        m_model->setTab(0);
        progress = {};
        m_model->show(&registry, progress);
        QCOMPARE(m_model->tab(), 0);
        QCOMPARE(tabName(), u"t:main"_s);

        // A tab out of range is refused with a warning and changes nothing.
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Ignoring advancement tab 1"_s));
        m_model->setTab(1);
        QCOMPARE(m_model->tab(), 0);
    }

    // The arrow keys and the pad walk the tree: left to the parent, right to the child nearest the
    // row, up and down to the next one in the column.
    void neighboursAlongTheTree()
    {
        const QcContentRegistry registry = content();
        m_model->show(&registry, {});
        const QVariantList nodes = m_model->nodes();
        const auto rowOf = [&nodes](int index) { return nodes[index].toMap().value(u"row"_s).toDouble(); };
        const int upper = rowOf(1) < rowOf(2) ? 1 : 2;
        const int lower = upper == 1 ? 2 : 1;
        const int nearer = std::abs(rowOf(1) - rowOf(0)) <= std::abs(rowOf(2) - rowOf(0)) ? 1 : 2;

        QCOMPARE(m_model->neighbour(0, -1, 0), -1);
        QCOMPARE(m_model->neighbour(0, 1, 0), nearer);
        QCOMPARE(m_model->neighbour(1, -1, 0), 0);
        QCOMPARE(m_model->neighbour(upper, 0, 1), lower);
        QCOMPARE(m_model->neighbour(lower, 0, -1), upper);
        QCOMPARE(m_model->neighbour(upper, 0, -1), -1);
        QCOMPARE(m_model->neighbour(upper, 1, 0), -1);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"No advancement neighbour of node 3"_s));
        QCOMPARE(m_model->neighbour(3, 1, 0), -1);
    }

    // Tabs in their order (not the content's), a tab named by no tab definition after them, an
    // advancement in another tab than its parent rooting a tree there below the tab's other tree,
    // and the counts of each tab.
    void tabsComeFromTheContent()
    {
        QcContentRegistry registry;
        registry.advancements().addTab({u"t:a"_s, u"qtcraft:stick"_s, u"tab.a"_s, 2});
        registry.advancements().addTab({u"t:b"_s, u"qtcraft:apple"_s, u"tab.b"_s, 1});
        registry.advancements().add(advancement(u"t:r1"_s, {}, u"t:a"_s));
        registry.advancements().add(advancement(u"t:c1"_s, u"t:r1"_s, u"t:a"_s));
        registry.advancements().add(advancement(u"t:c2"_s, u"t:r1"_s, u"t:b"_s));
        registry.advancements().add(advancement(u"t:r2"_s, {}, {}));
        registry.advancements().add(advancement(u"t:r3"_s, {}, u"t:b"_s));
        QcAdvancementProgress progress;
        progress.grant(u"t:c2"_s, u"c0"_s);
        m_model->show(&registry, progress);

        QCOMPARE(m_model->tabs().size(), qsizetype{3});
        QCOMPARE(tabEntry(0).value(u"name"_s).toString(), u"t:b"_s);
        QCOMPARE(tabEntry(0).value(u"icon"_s).toString(), u"qtcraft:apple"_s);
        QCOMPARE(tabEntry(0).value(u"note"_s).toString(), u"1/2"_s);
        QCOMPARE(tabEntry(1).value(u"name"_s).toString(), u"t:a"_s);
        QCOMPARE(tabEntry(1).value(u"note"_s).toString(), u"0/2"_s);
        QCOMPARE(tabEntry(2).value(u"name"_s).toString(), QcAdvancementTab::defaultTab());
        QCOMPARE(tabEntry(2).value(u"title"_s).toString(), QcAdvancementTab::defaultTab());

        // The first tab: c2 (cut from its parent in another tab) and r3, one below the other.
        QCOMPARE(m_model->tab(), 0);
        const QVariantList nodes = m_model->nodes();
        QCOMPARE(nodes.size(), qsizetype{2});
        QCOMPARE(nodes[0].toMap().value(u"name"_s).toString(), u"t:c2"_s);
        QCOMPARE(nodes[1].toMap().value(u"name"_s).toString(), u"t:r3"_s);
        QCOMPARE(nodes[0].toMap().value(u"parent"_s).toInt(), -1);
        QCOMPARE(nodes[1].toMap().value(u"parent"_s).toInt(), -1);
        QCOMPARE(nodes[1].toMap().value(u"row"_s).toDouble(), 1.0 + QcAdvancementTree::Page::treeGap);
        QCOMPARE(m_model->rows(), 2.0 + QcAdvancementTree::Page::treeGap);
        QCOMPARE(m_model->columns(), 1);

        // The second: r1 with c1 only.
        m_model->setTab(1);
        QCOMPARE(m_model->nodes().size(), qsizetype{2});
        QCOMPARE(m_model->nodes()[1].toMap().value(u"parent"_s).toInt(), 0);
    }
};

QTEST_MAIN(TestAdvancementTreeModel)
#include "test_advancement_tree_model.moc"
