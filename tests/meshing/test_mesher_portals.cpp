// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The faces of the End's portals (decisions E-1545, E-1546): the end portal and the end gateway of
// the base content are meshed into the portal lists with QcSurfaceMaterial::Portal, nothing else
// is, and each face carries the edges that border no portal in its shade byte. The texture key
// "shader" accepts only "stars".

#include "clientcore/meshing/QcChunkMesher.h"
#include "clientcore/textures/QcTextureAtlas.h"
#include "common/content/registry/QcContentParser.h"
#include "common/content/registry/QcContentRegistry.h"
#include "fixtures/QcTestUtil.h"
#include "fixtures/QcWorldMesh.h"

#include <QJsonObject>
#include <QTest>

#include <cmath>
#include <memory>

using namespace Qt::StringLiterals;

namespace {

// Rim bits of the shade byte (QcChunkMesher): 2 a for the edge towards -a, 2 a + 1 towards +a.
constexpr int towardsMinusX = 1 << 0;
constexpr int towardsPlusX = 1 << 1;
constexpr int towardsMinusY = 1 << 2;
constexpr int towardsPlusY = 1 << 3;
constexpr int towardsMinusZ = 1 << 4;
constexpr int towardsPlusZ = 1 << 5;

// The rim bits of the face in the cell (x, z) whose vertices all lie at height `y`; -1 when there
// is none, -2 when its corners disagree.
int rimsOfFlatFace(const QList<QcBlockVertex> &vertices, int x, int z, float y)
{
    for (qsizetype i = 0; i + 3 < vertices.size(); i += 4) {
        float sumX = 0.0f;
        float sumZ = 0.0f;
        bool flat = true;
        for (qsizetype k = i; k < i + 4; ++k) {
            sumX += vertices[k].x;
            sumZ += vertices[k].z;
            flat = flat && std::abs(vertices[k].y - y) < 1e-4f;
        }
        if (!flat || static_cast<int>(std::floor(sumX / 4.0f)) != x || static_cast<int>(std::floor(sumZ / 4.0f)) != z) {
            continue;
        }
        const int rims = vertices[i].light[QcBlockVertex::shadeIndex];
        for (qsizetype k = i + 1; k < i + 4; ++k) {
            if (vertices[k].light[QcBlockVertex::shadeIndex] != rims) {
                return -2;
            }
        }
        return rims;
    }
    return -1;
}

} // namespace

class TestMesherPortals : public QObject
{
    Q_OBJECT

private:
    QcContentRegistry m_content;
    QcTextureAtlas m_atlas;
    std::shared_ptr<const QcBlockRenderTable> m_table;

    [[nodiscard]] QcBlockId id(const QString &state) const
    {
        const std::optional<QcBlockId> found = m_content.stateId(state);
        if (!found) {
            qFatal("unknown state %s", qPrintable(state));
        }
        return *found;
    }

    [[nodiscard]] QcMeshInput input(const std::shared_ptr<QcChunk> &centre) const
    {
        QcMeshInput in;
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                const auto index = static_cast<std::size_t>(dz + 1) * 3 + static_cast<std::size_t>(dx + 1);
                in.chunks[index] = std::make_shared<QcChunk>(QcChunkPos{dx, dz});
            }
        }
        in.chunks[4] = centre;
        in.sectionIndex = 1;
        in.renderTable = m_table;
        return in;
    }

private slots:
    void initTestCase()
    {
        m_content = *QcTestUtil::loadContent();
        m_atlas = QcTextureAtlas::build(m_content);
        m_table = std::make_shared<const QcBlockRenderTable>(m_content, m_atlas);
    }

    // Both portal blocks are drawn with the stars, other translucent and glowing blocks are not.
    void portalBlocksUseThePortalMaterial()
    {
        QCOMPARE(m_table->entry(id(u"qtcraft:end_portal"_s)).material, QcSurfaceMaterial::Portal);
        QCOMPARE(m_table->entry(id(u"qtcraft:end_gateway"_s)).material, QcSurfaceMaterial::Portal);
        QVERIFY(m_table->entry(id(u"qtcraft:glass"_s)).material != QcSurfaceMaterial::Portal);
        QVERIFY(m_table->entry(id(u"qtcraft:glowstone"_s)).material != QcSurfaceMaterial::Portal);
        QVERIFY(m_table->entry(id(u"qtcraft:nether_portal"_s)).material != QcSurfaceMaterial::Portal);
    }

    // A 3 x 3 end portal in a ring of obsidian: its tops and bottoms are all in the portal lists, the
    // rims lie on the ring's side of each face only.
    void endPortalFacesGoToThePortalListWithTheirRims()
    {
        auto chunk = std::make_shared<QcChunk>();
        for (int z = 6; z <= 10; ++z) {
            for (int x = 6; x <= 10; ++x) {
                const bool inside = x >= 7 && x <= 9 && z >= 7 && z <= 9;
                chunk->setBlock(x, 20, z, id(inside ? u"qtcraft:end_portal"_s : u"qtcraft:obsidian"_s));
            }
        }
        const QcChunkMesh mesh = qcWorldMesh(input(chunk));
        QCOMPARE(mesh.portalIndices.size(), 9 * 2 * 6);
        QVERIFY(mesh.translucentVertices.isEmpty());
        for (const QcBlockVertex &vertex : mesh.portalVertices) {
            QCOMPARE(vertex.material(), QcSurfaceMaterial::Portal);
        }

        const float top = 20.75f;
        QCOMPARE(rimsOfFlatFace(mesh.portalVertices, 8, 8, top), 0);
        QCOMPARE(rimsOfFlatFace(mesh.portalVertices, 7, 7, top), towardsMinusX | towardsMinusZ);
        QCOMPARE(rimsOfFlatFace(mesh.portalVertices, 8, 7, top), towardsMinusZ);
        QCOMPARE(rimsOfFlatFace(mesh.portalVertices, 9, 9, top), towardsPlusX | towardsPlusZ);
        QCOMPARE(rimsOfFlatFace(mesh.portalVertices, 9, 8, 20.375f), towardsPlusX);
    }

    // An end gateway between bedrock above and below shows its four sides as portal faces, each
    // with rims on all four edges.
    void endGatewaySidesHaveRimsAllRound()
    {
        auto chunk = std::make_shared<QcChunk>();
        chunk->setBlock(8, 19, 8, id(u"qtcraft:bedrock"_s));
        chunk->setBlock(8, 20, 8, id(u"qtcraft:end_gateway"_s));
        chunk->setBlock(8, 21, 8, id(u"qtcraft:bedrock"_s));
        const QcChunkMesh mesh = qcWorldMesh(input(chunk));
        QCOMPARE(mesh.portalIndices.size(), 4 * 6);
        for (qsizetype i = 0; i < mesh.portalVertices.size(); ++i) {
            const QcBlockVertex &vertex = mesh.portalVertices[i];
            const std::optional<QcBlockFace> face = vertex.normal();
            QVERIFY(face.has_value());
            const bool alongX = *face == QcBlockFace::North || *face == QcBlockFace::South;
            const int across = alongX ? towardsMinusX | towardsPlusX : towardsMinusZ | towardsPlusZ;
            QCOMPARE(static_cast<int>(vertex.light[QcBlockVertex::shadeIndex]), across | towardsMinusY | towardsPlusY);
        }
    }

    // The content key: only the star shader, kept in the procedural description.
    void textureShaderKeyAcceptsOnlyStars()
    {
        const QJsonObject stars{{u"name"_s, u"glow"_s}, {u"pattern"_s, u"portal"_s}, {u"primary"_s, u"#000000"_s}, {u"shader"_s, u"stars"_s}};
        const QcResult<QcTextureDefinition> parsed = QcContentParser::parseProceduralTexture(stars, u"test"_s);
        QVERIFY(parsed.has_value());
        QVERIFY(parsed->drawnAsStars());

        QJsonObject other = stars;
        other.insert(u"shader"_s, u"water"_s);
        QVERIFY(!QcContentParser::parseProceduralTexture(other, u"test"_s).has_value());

        other.remove(u"shader"_s);
        const QcResult<QcTextureDefinition> plain = QcContentParser::parseProceduralTexture(other, u"test"_s);
        QVERIFY(plain.has_value());
        QVERIFY(!plain->drawnAsStars());
    }
};

QTEST_GUILESS_MAIN(TestMesherPortals)
#include "test_mesher_portals.moc"
