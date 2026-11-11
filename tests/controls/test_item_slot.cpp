// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTest>

#include <algorithm>
#include <memory>

using namespace Qt::StringLiterals;

namespace {

// Two filled slots, one of a stack that glints, and an empty one that is told to glint.
const char *const sceneQml = R"(
import QtQuick
import QtQuick.Controls
import QtCraft

ApplicationWindow {
    width: 320
    height: 120
    visible: true

    Row {
        ItemSlot {
            slotEmpty: false
        }
        ItemSlot {
            slotEmpty: false
            slotGlint: true
        }
        ItemSlot {
            slotGlint: true
        }
    }
}
)";

} // namespace

// ItemSlot creates the glint over its icon (ItemGlint, decision E-1272) only for a filled slot
// whose stack glints: the other slots load nothing.
class TestItemSlot : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QQmlApplicationEngine> m_engine;

    // The slots of the scene, in order.
    QList<QQuickItem *> slotItems() const
    {
        const auto *window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().first());
        QList<QQuickItem *> found;
        QList<QQuickItem *> pending{window->contentItem()};
        while (!pending.isEmpty()) {
            QQuickItem *item = pending.takeLast();
            if (item->metaObject()->indexOfProperty("slotGlint") >= 0) {
                found.append(item);
            }
            pending.append(item->childItems());
        }
        // In the order of the row.
        std::ranges::sort(found, {}, &QQuickItem::x);
        return found;
    }

    // The glint item the slot's loader made; null when it made none.
    static QObject *glintOf(const QQuickItem *slot)
    {
        const QList<QQuickItem *> children = slot->childItems();
        for (const QQuickItem *child : children) {
            if (child->inherits("QQuickLoader")) {
                return child->property("item").value<QObject *>();
            }
        }
        return nullptr;
    }

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(u"Basic"_s);
        m_engine = std::make_unique<QQmlApplicationEngine>();
        m_engine->loadData(sceneQml);
        QVERIFY(!m_engine->rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
    }

    void cleanupTestCase() { m_engine.reset(); }

    void onlyAGlintingFilledSlotLoadsTheGlint()
    {
        const QList<QQuickItem *> items = slotItems();
        QCOMPARE(items.size(), 3);
        QVERIFY(!glintOf(items[0]));
        QObject *glint = glintOf(items[1]);
        QVERIFY(glint);
        QVERIFY(glint->inherits("QQuickShaderEffect"));
        QVERIFY(!glintOf(items[2]));

        // Switched off, it goes; switched on again, it comes back.
        items[1]->setProperty("slotGlint", false);
        QVERIFY(!glintOf(items[1]));
        items[1]->setProperty("slotGlint", true);
        QVERIFY(glintOf(items[1]));
    }
};

QTEST_MAIN(TestItemSlot)
#include "test_item_slot.moc"
