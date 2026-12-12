// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/controllers/QcWorldLibraryController.h"
#include "app/models/QcInventoryModel.h"
#include "app/rendering/QcEntityFrameBuilder.h"
#include "app/rendering/QcGpuMeshStore.h"
#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "clientcore/entitymeshes/QcEntityVertex.h"
#include "clientcore/meshing/QcBlockRenderTable.h"
#include "clientcore/meshing/QcMeshScheduler.h"
#include "clientcore/session/QcClientSession.h"
#include "clientcore/textures/QcTextureAtlas.h"
#include "common/inventory/QcInventory.h"
#include "fixtures/QcTestUtil.h"
#include "server/core/QcServerConfig.h"
#include "worldgen/generators/QcTestTerrainGenerator.h"
#include "worlds/QcLocalServerHost.h"

#include <QTest>

#include <algorithm>
#include <memory>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

constexpr int timeoutMs = 30000;

} // namespace

// The glint of enchanted items in the app (decisions E-1270, E-1272, E-1273): the inventory
// model's glint role, the glint indices in the dynamic GPU buffers (on the Null backend), and the
// frame builder's meshes of the running session: the item in the local player's hand seen from
// outside and in first person shimmers once it is enchanted, and so does the one another player
// holds (decision E-1275).
class TestGlintRender : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    QcSessionParts m_parts;
    std::unique_ptr<QcWorldLibraryController> m_library;
    std::unique_ptr<QcSettingsController> m_settings;

    QcItemId item(const QString &name) const { return *m_content->itemId(u"qtcraft:"_s + name); }

    QcClientSession &session() const { return *m_parts.session; }

    // Runs `command` as the player and waits until the selected stack satisfies `done`.
    template<typename Done>
    bool runUntil(const QString &command, Done done)
    {
        session().sendChat(command);
        return QTest::qWaitFor([&] { return done(session().inventory().selectedStack()); }, timeoutMs);
    }

    // A mesh of `triangles` triangles, each `glinting` of them also in the glint indices.
    static QcEntityMesh meshOf(int triangles, int glinting)
    {
        QcEntityMesh mesh;
        for (int i = 0; i < triangles * 3; ++i) {
            mesh.vertices.append(QcEntityVertex{});
            mesh.indices.append(static_cast<quint32>(i));
        }
        mesh.glintIndices = mesh.indices.first(static_cast<qsizetype>(glinting) * 3);
        return mesh;
    }

private slots:
    void initTestCase()
    {
        QcServerConfig config;
        config.viewDistance = 2;
        config.worldName = u"Glint"_s;
        config.operators = {u"Shiny"_s, u"Other"_s};
        m_parts.server = std::make_unique<QcLocalServerHost>(config, m_content, std::make_unique<QcTestTerrainGenerator>(m_content));
        m_parts.session = std::make_unique<QcClientSession>(m_parts.server->connectClient(), u"Shiny"_s);
        session().start();
        QTRY_VERIFY_WITH_TIMEOUT(session().state() == QcClientSession::State::Playing && session().world(), timeoutMs);
        // The frame builder reads the block light from it; unfed, it gives 0 everywhere.
        m_parts.meshes = std::make_unique<QcMeshScheduler>();
        m_library = std::make_unique<QcWorldLibraryController>();
        m_settings = std::make_unique<QcSettingsController>(m_parts, *m_library, nullptr);
    }

    void cleanupTestCase()
    {
        m_settings.reset();
        m_parts.meshes.reset();
        m_parts.session.reset();
        QVERIFY(m_parts.server->shutdown().has_value());
        m_parts.server.reset();
    }

    // The role `glint` is true for an enchanted stack and an item that always glints, false for a
    // plain one and an empty slot.
    void theInventoryModelTellsWhatGlints()
    {
        QcInventoryModel model;
        model.setContent(m_content, u"en"_s);
        QcInventory inventory;
        inventory.setSlot(0, QcItemStack{item(u"diamond_sword"_s), 1, 0}.withEnchantments({{u"qtcraft:sharpness"_s, 1}}));
        inventory.setSlot(1, QcItemStack{item(u"diamond_sword"_s), 1, 0});
        inventory.setSlot(2, QcItemStack{item(u"nether_star"_s), 1, 0});
        model.setInventory(inventory);

        const QHash<int, QByteArray> roles = model.roleNames();
        QCOMPARE(roles.value(QcInventoryModel::GlintRole), QByteArray("glint"));
        QCOMPARE(roles.key("glint"), static_cast<int>(QcInventoryModel::GlintRole));
        QCOMPARE(model.data(model.index(0), QcInventoryModel::GlintRole), QVariant(true));
        QCOMPARE(model.data(model.index(1), QcInventoryModel::GlintRole), QVariant(false));
        QCOMPARE(model.data(model.index(2), QcInventoryModel::GlintRole), QVariant(true));
        QCOMPARE(model.data(model.index(3), QcInventoryModel::GlintRole), QVariant(false));
    }

    // The glint indices go behind the mesh's own in the same index buffer; the next mesh without
    // glint sets the count back to 0, so the renderer draws no glint pass.
    void theGpuBuffersCarryTheGlintBehindTheMesh()
    {
        QRhiNullInitParams params;
        const std::unique_ptr<QRhi> rhi(QRhi::create(QRhi::Null, &params));
        QVERIFY(rhi);
        QRhiCommandBuffer *commands = nullptr;
        QCOMPARE(rhi->beginOffscreenFrame(&commands), QRhi::FrameOpSuccess);
        QRhiResourceUpdateBatch *updates = rhi->nextResourceUpdateBatch();

        QcGpuBuffers buffers;
        const QcEntityMesh shiny = meshOf(4, 1);
        const quint32 indexBytes = static_cast<quint32>((shiny.indices.size() + shiny.glintIndices.size()) * static_cast<qsizetype>(sizeof(quint32)));
        const quint32 vertexBytes = static_cast<quint32>(shiny.vertices.size() * static_cast<qsizetype>(sizeof(QcEntityVertex)));
        QCOMPARE(buffers.uploadDynamic(rhi.get(), updates, &shiny), vertexBytes + indexBytes);
        QCOMPARE(buffers.indexCount, 12u);
        QCOMPARE(buffers.glintCount, 3u);
        QVERIFY(buffers.indices);
        QVERIFY(buffers.indices->size() >= indexBytes);

        const QcEntityMesh plain = meshOf(4, 0);
        static_cast<void>(buffers.uploadDynamic(rhi.get(), updates, &plain));
        QCOMPARE(buffers.indexCount, 12u);
        QCOMPARE(buffers.glintCount, 0u);
        static_cast<void>(buffers.uploadDynamic(rhi.get(), updates, nullptr));
        QCOMPARE(buffers.indexCount, 0u);
        QCOMPARE(buffers.glintCount, 0u);

        updates->release();
        QCOMPARE(rhi->endOffscreenFrame(), QRhi::FrameOpSuccess);
    }

    // The local player's own figure seen from behind and the first-person hand: glint indices
    // once the sword in the hand is enchanted, none before.
    void theLocalPlayersEnchantedItemShimmers()
    {
        const auto atlas = std::make_shared<const QcTextureAtlas>(QcTextureAtlas::build(*m_content));
        QcEntityFrameBuilder builder(m_parts, *m_settings);
        builder.setAtlas(atlas, std::make_shared<const QcBlockRenderTable>(*m_content, *atlas));
        const QcVec3 eye = session().playerMotion().position + QcVec3{0.0, 1.6, 0.0};

        QVERIFY(runUntil(u"/give qtcraft:diamond_sword"_s, [this](const QcItemStack &stack) { return stack.item == item(u"diamond_sword"_s); }));
        const std::shared_ptr<QcEntityMesh> plain = builder.buildEntities(1.0, QcCameraMode::Behind, 0.0);
        QVERIFY(plain && !plain->indices.isEmpty());
        QVERIFY(plain->glintIndices.isEmpty());
        const std::shared_ptr<QcEntityMesh> plainHand = builder.buildHand(1.0, eye, 0.0);
        QVERIFY(plainHand && !plainHand->indices.isEmpty());
        QVERIFY(plainHand->glintIndices.isEmpty());

        // /enchant does not send the inventory itself; the next /give does.
        session().sendChat(u"/enchant sharpness 2"_s);
        QVERIFY(runUntil(u"/give qtcraft:stick"_s, [](const QcItemStack &stack) { return !stack.enchantments().isEmpty(); }));
        const std::shared_ptr<QcEntityMesh> shiny = builder.buildEntities(1.0, QcCameraMode::Behind, 0.0);
        QVERIFY(shiny && !shiny->glintIndices.isEmpty());
        QVERIFY(shiny->glintIndices.size() < shiny->indices.size());
        const std::shared_ptr<QcEntityMesh> hand = builder.buildHand(1.0, eye, 0.0);
        QVERIFY(hand && !hand->glintIndices.isEmpty());
        QVERIFY(hand->glintIndices.size() < hand->indices.size());

        // In first person the figure is not drawn, nor its glint.
        const std::shared_ptr<QcEntityMesh> firstPerson = builder.buildEntities(1.0, QcCameraMode::FirstPerson, 0.0);
        QVERIFY(firstPerson && firstPerson->glintIndices.isEmpty());
    }

    // Another player's figure (first person: the local one is not drawn): glint indices once the
    // sword in that player's hand is enchanted, which the server tells with the held item.
    void anotherPlayersEnchantedItemShimmers()
    {
        QcClientSession other(m_parts.server->connectClient(), u"Other"_s);
        other.start();
        QVERIFY(QTest::qWaitFor([&other] { return other.state() == QcClientSession::State::Playing; }, timeoutMs));
        const auto seen = [this] {
            const QHash<quint32, QcClientEntity> &entities = session().entities();
            return std::ranges::any_of(entities, [](const QcClientEntity &entity) { return entity.name == u"Other"_s; });
        };
        QVERIFY(QTest::qWaitFor(seen, timeoutMs));

        const auto atlas = std::make_shared<const QcTextureAtlas>(QcTextureAtlas::build(*m_content));
        QcEntityFrameBuilder builder(m_parts, *m_settings);
        builder.setAtlas(atlas, std::make_shared<const QcBlockRenderTable>(*m_content, *atlas));
        const auto othersHeld = [this] {
            for (const QcClientEntity &entity : session().entities()) {
                if (entity.name == u"Other"_s) {
                    return std::pair{entity.held, entity.heldGlints};
                }
            }
            return std::pair{qcNoItem, false};
        };

        other.sendChat(u"/give qtcraft:diamond_sword"_s);
        QVERIFY(QTest::qWaitFor([&] { return othersHeld() == std::pair{item(u"diamond_sword"_s), false}; }, timeoutMs));
        const std::shared_ptr<QcEntityMesh> plain = builder.buildEntities(1.0, QcCameraMode::FirstPerson, 0.0);
        QVERIFY(plain && !plain->indices.isEmpty());
        QVERIFY(plain->glintIndices.isEmpty());

        other.sendChat(u"/enchant sharpness 2"_s);
        QVERIFY(QTest::qWaitFor([&] { return othersHeld() == std::pair{item(u"diamond_sword"_s), true}; }, timeoutMs));
        const std::shared_ptr<QcEntityMesh> shiny = builder.buildEntities(1.0, QcCameraMode::FirstPerson, 0.0);
        QVERIFY(shiny && !shiny->glintIndices.isEmpty());
        QVERIFY(shiny->glintIndices.size() < shiny->indices.size());
    }
};

QTEST_MAIN(TestGlintRender)
#include "test_glint_render.moc"
