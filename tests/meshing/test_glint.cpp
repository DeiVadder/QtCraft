// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/entitymeshes/QcEntityMesher.h"
#include "clientcore/entitymeshes/QcGlint.h"
#include "clientcore/entitymeshes/QcHangingMesher.h"
#include "clientcore/entitymeshes/QcHeldItemMesher.h"
#include "clientcore/figures/QcArmourLook.h"
#include "clientcore/figures/QcFigureLook.h"
#include "clientcore/preview/QcPreviewScene.h"
#include "clientcore/session/QcClientEntities.h"
#include "common/enchanting/QcGlintRule.h"
#include "fixtures/QcTestUtil.h"

#include <QTest>

#include <cmath>
#include <limits>

using namespace Qt::StringLiterals;

namespace {

QRectF uvOf(const QString &texture)
{
    Q_UNUSED(texture);
    return {0.25, 0.25, 0.01, 0.01};
}

QcClientEntity dropOf(const QcItemStack &stack)
{
    QcClientEntity entity;
    entity.id = 3;
    entity.item = stack;
    entity.position = {4.0, 64.0, 2.0};
    entity.previousPosition = entity.position;
    return entity;
}

// Whether every glint index is one of the mesh's triangles: the glint draws only what the mesh draws.
bool glintWithinMesh(const QcEntityMesh &mesh)
{
    for (qsizetype i = 0; i + 2 < mesh.glintIndices.size(); i += 3) {
        bool found = false;
        for (qsizetype j = 0; j + 2 < mesh.indices.size() && !found; j += 3) {
            found = mesh.indices[j] == mesh.glintIndices[i] && mesh.indices[j + 1] == mesh.glintIndices[i + 1]
                    && mesh.indices[j + 2] == mesh.glintIndices[i + 2];
        }
        if (!found) {
            return false;
        }
    }
    return mesh.glintIndices.size() % 3 == 0;
}

} // namespace

// The glint of enchanted items (decision E-1270): which stacks shimmer, the glint's time, and the
// glint indices the meshes carry for the renderer's extra pass, empty while nothing enchanted is
// drawn (then the renderer draws no glint at all).
class TestGlint : public QObject
{
    Q_OBJECT

    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    QcItemId item(const QString &name) const { return *m_content->itemId(u"qtcraft:"_s + name); }

    QcItemStack enchanted(const QString &name, const QString &enchantment) const
    {
        return QcItemStack{item(name), 1, 0}.withEnchantments({{u"qtcraft:"_s + enchantment, 1}});
    }

private slots:
    void enchantedStacksAndBooksShimmer()
    {
        QVERIFY(!QcGlintRule::shows(*m_content, {}));
        QVERIFY(!QcGlintRule::shows(*m_content, {item(u"diamond_sword"_s), 1, 0}));
        QVERIFY(QcGlintRule::shows(*m_content, enchanted(u"diamond_sword"_s, u"sharpness"_s)));
        // An enchanted book stores its enchantments in the same list.
        QVERIFY(QcGlintRule::shows(*m_content, enchanted(u"enchanted_book"_s, u"mending"_s)));
        // A curse alone shimmers too, as in the reference.
        QVERIFY(QcGlintRule::shows(*m_content, enchanted(u"iron_helmet"_s, u"binding_curse"_s)));
        QVERIFY(QcGlintRule::enchanted(enchanted(u"diamond_sword"_s, u"sharpness"_s)));
        QVERIFY(!QcGlintRule::enchanted({item(u"diamond_sword"_s), 1, 0}));
    }

    // Items with "glint": true shimmer without enchantments (decision E-1273), as the nether star
    // and the enchanted book do in the reference; the content field reaches the look of the item,
    // also where only its id is known (in the hand of another player).
    void itemsThatAlwaysGlint()
    {
        QVERIFY(m_content->item(item(u"nether_star"_s)).glint);
        QVERIFY(m_content->item(item(u"enchanted_book"_s)).glint);
        QVERIFY(!m_content->item(item(u"diamond_sword"_s)).glint);
        QVERIFY(!m_content->item(item(u"book"_s)).glint);

        const QcItemStack star{item(u"nether_star"_s), 1, 0};
        QVERIFY(!QcGlintRule::enchanted(star));
        QVERIFY(QcGlintRule::shows(*m_content, star));
        QVERIFY(!QcGlintRule::shows(*m_content, {item(u"book"_s), 1, 0}));
        QVERIFY(QcFigureLook::item(*m_content, star.item).glint);
        QVERIFY(QcFigureLook::glinting(QcFigureLook::item(*m_content, star.item), star).glint);
        QVERIFY(!QcFigureLook::item(*m_content, item(u"diamond_sword"_s)).glint);

        QcEntityMesh mesh;
        QcEntityMesher::appendItem(mesh, dropOf(star), QcFigureLook::glinting(QcFigureLook::item(*m_content, star.item), star), {1.0, 0.0, 1.0f}, uvOf);
        QVERIFY(!mesh.indices.isEmpty());
        QCOMPARE(mesh.glintIndices, mesh.indices);
    }

    // An enchanted item in an item frame shimmers, the frame's board does not; a plain one has no
    // glint.
    void anEnchantedItemInAFrameShimmers()
    {
        QcClientEntity frame;
        frame.kind = QcEntityKind::Hanging;
        frame.hanging.face = QcBlockFace::South;
        frame.hanging.cell = {4, 64, 7};
        frame.held = item(u"item_frame"_s);
        frame.item = {item(u"diamond_sword"_s), 1, 0};
        QcEntityMesh plain;
        QcHangingMesher::append(plain, frame, *m_content, {1.0f, 0.0f}, uvOf);
        QVERIFY(!plain.indices.isEmpty());
        QVERIFY(plain.glintIndices.isEmpty());

        frame.item = enchanted(u"diamond_sword"_s, u"sharpness"_s);
        QcEntityMesh mesh;
        QcHangingMesher::append(mesh, frame, *m_content, {1.0f, 0.0f}, uvOf);
        QCOMPARE(mesh.indices.size(), plain.indices.size());
        QVERIFY(!mesh.glintIndices.isEmpty());
        QVERIFY(mesh.glintIndices.size() < mesh.indices.size());
        // The item's triangles come after the board's.
        QCOMPARE(mesh.glintIndices, mesh.indices.sliced(mesh.indices.size() - mesh.glintIndices.size()));
    }

    void theTimeStartsOverAfterThePeriod()
    {
        QCOMPARE(QcGlint::seconds(0.0), 0.0f);
        QCOMPARE(QcGlint::seconds(-5.0), 0.0f);
        QCOMPARE(QcGlint::seconds(std::numeric_limits<double>::quiet_NaN()), 0.0f);
        QCOMPARE(QcGlint::seconds(std::numeric_limits<double>::infinity()), 0.0f);
        QCOMPARE(QcGlint::seconds(40.0), 2.0f);
        // A day of play later the float is still exact.
        const double period = QcGlint::periodSeconds * 20.0;
        QCOMPARE(QcGlint::seconds(1000.0 * period + 30.0), 1.5f);
    }

    void aPlainDropHasNoGlint()
    {
        QcEntityMesh mesh;
        const QcItemStack sword{item(u"diamond_sword"_s), 1, 0};
        QcEntityMesher::appendItem(mesh, dropOf(sword), QcFigureLook::glinting(QcFigureLook::item(*m_content, sword.item), sword), {1.0, 0.0, 1.0f}, uvOf);
        QVERIFY(!mesh.indices.isEmpty());
        QVERIFY(mesh.glintIndices.isEmpty());
    }

    void anEnchantedDropShimmersAllOver()
    {
        QcEntityMesh mesh;
        // Something drawn before keeps its own look.
        QcEntityMesher::appendItem(mesh, dropOf({item(u"stone"_s), 1, 0}), QcFigureLook::item(*m_content, item(u"stone"_s)), {1.0, 0.0, 1.0f}, uvOf);
        const qsizetype before = mesh.indices.size();
        const QcItemStack book = enchanted(u"enchanted_book"_s, u"mending"_s);
        QcEntityMesher::appendItem(mesh, dropOf(book), QcFigureLook::glinting(QcFigureLook::item(*m_content, book.item), book), {1.0, 0.0, 1.0f}, uvOf);
        QCOMPARE(mesh.glintIndices, mesh.indices.sliced(before));
    }

    void aHeldEnchantedItemShimmersButNotTheArm()
    {
        const QcItemStack sword = enchanted(u"diamond_sword"_s, u"sharpness"_s);
        const std::optional<QcEntityMesher::ItemLook> look = QcFigureLook::glinting(QcFigureLook::held(*m_content, sword.item), sword);
        QVERIFY(look && look->glint);

        QcEntityMesh mesh;
        // Something else in the same mesh first, as the fist is.
        QcEntityMesher::appendBlock(mesh, QcFigureLook::item(*m_content, item(u"stone"_s)), {{0.0, 0.0, 0.0}}, {1.0f, 0.0f}, uvOf);
        const qsizetype arm = mesh.indices.size();
        const QcEntityMesher::HeldItemPainter painter(mesh, uvOf, {1.0f, 0.0f});
        painter.paint(*look, look->firstPerson, [](const QcVec3 &p) { return p; });
        QCOMPARE(mesh.glintIndices, mesh.indices.sliced(arm));

        // Without the enchantment, nothing shimmers.
        QcEntityMesh plain;
        const QcItemStack bare{sword.item, 1, 0};
        const QcEntityMesher::HeldItemPainter plainPainter(plain, uvOf, {1.0f, 0.0f});
        plainPainter.paint(*QcFigureLook::glinting(QcFigureLook::held(*m_content, bare.item), bare), look->firstPerson, [](const QcVec3 &p) { return p; });
        QVERIFY(!plain.indices.isEmpty());
        QVERIFY(plain.glintIndices.isEmpty());
    }

    void onlyTheEnchantedPieceOfArmourShimmers()
    {
        QcEquipment equipment;
        equipment.at(QcEquipmentSlot::Head) = enchanted(u"iron_helmet"_s, u"protection"_s);
        equipment.at(QcEquipmentSlot::Feet) = {item(u"iron_boots"_s), 1, 0};
        const QList<QcEntityMesher::Attachment> attachments = QcArmourLook::attachments(*m_content, equipment);
        qsizetype shimmering = 0;
        for (const QcEntityMesher::Attachment &attachment : attachments) {
            QCOMPARE(attachment.glint, attachment.bone == QcBoneRole::Head);
            shimmering += attachment.glint ? 1 : 0;
        }
        QVERIFY(shimmering > 0);

        QcPreviewScene::Figure figure;
        figure.equipment = equipment;
        const QcEntityMesh mesh = QcPreviewScene::build(*m_content, figure, uvOf);
        QVERIFY(!mesh.glintIndices.isEmpty());
        QVERIFY(mesh.glintIndices.size() < mesh.indices.size());
        QVERIFY(glintWithinMesh(mesh));
    }

    // The preview's figure holds the whole stack: an enchanted item in its hand shimmers.
    void theHeldItemOfThePreviewShimmers()
    {
        QcPreviewScene::Figure figure;
        figure.held = enchanted(u"diamond_sword"_s, u"sharpness"_s);
        const QcEntityMesh mesh = QcPreviewScene::build(*m_content, figure, uvOf);
        QVERIFY(!mesh.glintIndices.isEmpty());
        QVERIFY(mesh.glintIndices.size() < mesh.indices.size());
        QVERIFY(glintWithinMesh(mesh));
    }

    void aFigureWithoutEnchantmentsHasNoGlint()
    {
        QcPreviewScene::Figure figure;
        figure.equipment.at(QcEquipmentSlot::Chest) = {item(u"diamond_chestplate"_s), 1, 0};
        figure.held = {item(u"diamond_sword"_s), 1, 0};
        const QcEntityMesh mesh = QcPreviewScene::build(*m_content, figure, uvOf);
        QVERIFY(!mesh.indices.isEmpty());
        QVERIFY(mesh.glintIndices.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestGlint)
#include "test_glint.moc"
