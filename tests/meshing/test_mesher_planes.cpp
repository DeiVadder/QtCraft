// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Single upright planes of shapes (decision E-1430): the "planes" of a shape file, read and sent
// with the content, meshed on both sides like crosses, pointed at by one box around them; the
// crops of the base game stand as four planes in a "#".

#include "clientcore/meshing/QcChunkMesher.h"
#include "clientcore/textures/QcTextureAtlas.h"
#include "common/content/loader/QcBaseContent.h"
#include "common/content/registry/QcContentParser.h"
#include "common/content/registry/QcContentRegistry.h"
#include "fixtures/QcTestUtil.h"

#include <QJsonDocument>
#include <QTest>

#include <algorithm>
#include <map>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

QJsonObject json(const char *text)
{
    return QJsonDocument::fromJson(QByteArray(text)).object();
}

// The four planes of a crop's "#" up to `height`.
QList<QcAabb> hashOf(double height)
{
    return {{{0.25, 0.0, 0.0}, {0.25, height, 1.0}},
            {{0.75, 0.0, 0.0}, {0.75, height, 1.0}},
            {{0.0, 0.0, 0.25}, {1.0, height, 0.25}},
            {{0.0, 0.0, 0.75}, {1.0, height, 0.75}}};
}

constexpr double cropHeight = 0.625;

// Stone and a crop of four planes (`t:crop`), meshed in a chunk with empty neighbours.
struct Fixture
{
    QcContentRegistry content;
    std::shared_ptr<const QcBlockRenderTable> table;

    Fixture()
    {
        const QcResult<QcShapeDefinition> shape = QcContentParser::parseShape(
            json(R"({"name":"crop","planes":[[0.25,0,0,0.25,0.625,1],[0.75,0,0,0.75,0.625,1],[0,0,0.25,1,0.625,0.25],[0,0,0.75,1,0.625,0.75]]})"),
            u"t"_s);
        if (!shape || !content.registerShape(*shape)) {
            // Builds content for a member initialiser, outside any test case; no case can run without it.
            qFatal("cannot register the crop shape");
        }
        for (const char *block : {R"({"name":"stone","textures":{"all":"stone"}})",
                                  R"({"name":"crop","shape":"crop","solid":false,"render":"cutout","lightOpacity":0,"textures":{"all":"stone"}})"}) {
            const QcResult<QcBlockDefinition> parsed = QcContentParser::parseBlock(json(block), u"t"_s);
            if (!parsed || !content.registerBlock(*parsed)) {
                qFatal("cannot register %s", block);
            }
        }
        table = std::make_shared<const QcBlockRenderTable>(content, QcTextureAtlas::build(content));
    }

    QcBlockId id(const QString &name) const { return *content.blockId(name); }

    QcMeshInput input(const std::shared_ptr<QcChunk> &centre) const
    {
        QcMeshInput in;
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                const auto index = static_cast<std::size_t>(dz + 1) * 3 + static_cast<std::size_t>(dx + 1);
                in.chunks[index] = std::make_shared<QcChunk>(QcChunkPos{dx, dz});
            }
        }
        in.chunks[4] = centre;
        in.renderTable = table;
        return in;
    }
};

// The horizontal normal of quad `quad` of a cut-out list from its winding: (x, z), each -1, 0 or 1.
std::pair<int, int> normalOf(const QcChunkMesh &mesh, qsizetype quad)
{
    const quint32 *index = mesh.cutoutIndices.constData() + quad * 6;
    const QcBlockVertex &a = mesh.cutoutVertices[index[0]];
    const QcBlockVertex &b = mesh.cutoutVertices[index[1]];
    const QcBlockVertex &c = mesh.cutoutVertices[index[2]];
    const float ux = b.x - a.x;
    const float uy = b.y - a.y;
    const float uz = b.z - a.z;
    const float vx = c.x - a.x;
    const float vy = c.y - a.y;
    const float vz = c.z - a.z;
    const float nx = uy * vz - uz * vy;
    const float nz = ux * vy - uy * vx;
    const auto sign = [](float value) { return value > 1e-6f ? 1 : (value < -1e-6f ? -1 : 0); };
    return {sign(nx), sign(nz)};
}

} // namespace

class TestMesherPlanes : public QObject
{
    Q_OBJECT

private slots:
    void planesMustBeFlatAndCrossesMustNot()
    {
        QVERIFY(QcShapePart::isPlane({{0.25, 0.0, 0.0}, {0.25, 1.0, 1.0}}));
        QVERIFY(QcShapePart::isPlane({{0.0, 0.0, 0.75}, {1.0, 0.5, 0.75}}));
        QVERIFY(!QcShapePart::isPlane({{0.2, 0.0, 0.2}, {0.8, 1.0, 0.8}}));
        QVERIFY(!QcShapePart::isPlane({{0.5, 0.0, 0.5}, {0.5, 1.0, 0.5}}));
        QVERIFY(!QcShapePart::isPlane({{0.5, 0.5, 0.0}, {0.5, 0.5, 1.0}}));

        for (const char *wrong : {R"({"name":"s","planes":[[0.2,0,0.2,0.8,1,0.8]]})",
                                  R"({"name":"s","planes":[[0.5,0,0.5,0.5,1,0.5]]})",
                                  R"({"name":"s","planes":[[0.5,0,0,0.5,0,1]]})",
                                  R"({"name":"s","planes":[[1.5,0,0,1.5,1,1]]})",
                                  R"({"name":"s","crosses":[[0.5,0,0,0.5,1,1]]})"}) {
            const QcResult<QcShapeDefinition> parsed = QcContentParser::parseShape(json(wrong), u"t"_s);
            QVERIFY2(!parsed, wrong);
        }
    }

    void planesAreStoredWithTheCrosses()
    {
        const Fixture f;
        const QcBlockState &state = f.content.state(f.id(u"t:crop"_s));
        QCOMPARE(state.crosses, hashOf(cropHeight));
        QVERIFY(state.boxes.isEmpty());
        QVERIFY(state.collision.isEmpty());
        QVERIFY(!state.fullCube);

        // One box around all four planes is pointed at, as wide as the cell.
        QCOMPARE(state.targetBoxes(), (QList<QcAabb>{{{0.0, 0.0, 0.0}, {1.0, cropHeight, 1.0}}}));
    }

    void planesSurviveTheContentStream()
    {
        const Fixture f;
        QByteArray data;
        {
            QDataStream out(&data, QIODevice::WriteOnly);
            f.content.writeTo(out);
        }
        QDataStream in(data);
        const QcResult<QcContentRegistry> copy = QcContentRegistry::readFrom(in);
        QVERIFY2(copy.has_value(), qcErrorText(copy).constData());
        QCOMPARE(copy->state(*copy->blockId(u"t:crop"_s)).crosses, hashOf(cropHeight));
    }

    void hashIsFourPlanesSeenFromBothSides()
    {
        const Fixture f;
        auto chunk = std::make_shared<QcChunk>();
        chunk->setBlock(3, 4, 5, f.id(u"t:crop"_s));
        const QcChunkMesh mesh = QcChunkMesher::mesh(f.input(chunk));

        // Two quads per plane, all cut out, none solid: the planes hide nothing.
        QCOMPARE(mesh.opaqueIndices.size(), 0);
        QCOMPARE(mesh.cutoutIndices.size(), 8 * 6);
        QCOMPARE(mesh.cutoutVertices.size(), 8 * 4);

        // Every corner lies on one of the four planes, at the bottom or at the crop's height, and
        // carries the whole texture's width and height like a cross.
        for (const QcBlockVertex &v : mesh.cutoutVertices) {
            const bool alongZ = v.x == 3.25f || v.x == 3.75f;
            const bool alongX = v.z == 5.25f || v.z == 5.75f;
            QVERIFY(alongZ || alongX);
            QVERIFY(v.x >= 3.0f && v.x <= 4.0f && v.z >= 5.0f && v.z <= 6.0f);
            QVERIFY(v.y == 4.0f || v.y == 4.0f + static_cast<float>(cropHeight));
            QCOMPARE(v.material(), QcSurfaceMaterial::Plant);
        }

        // Each plane twice, facing opposite ways along its normal axis.
        std::map<std::pair<int, int>, int> normals;
        for (qsizetype quad = 0; quad < 8; ++quad) {
            ++normals[normalOf(mesh, quad)];
        }
        const std::map<std::pair<int, int>, int> expected{{{1, 0}, 2}, {{-1, 0}, 2}, {{0, 1}, 2}, {{0, -1}, 2}};
        QCOMPARE(normals, expected);
    }

    void cropsOfTheBaseGameStandAsAHash()
    {
        const QcResult<QcBaseContent::Loaded> loaded = QcBaseContent::load();
        QVERIFY(loaded.has_value());
        const QcContentRegistry &content = *loaded->registry;

        // Crops without a fruit draw a "#" in every state, stems with a fruit and other plants
        // stay crosses.
        int crops = 0;
        for (QcBlockId id = 0; static_cast<qsizetype>(id) < content.stateCount(); ++id) {
            const QcBlockDefinition &block = content.block(id);
            const QList<QcAabb> &crosses = content.state(id).crosses;
            const bool planes = std::ranges::any_of(crosses, QcShapePart::isPlane);
            if (!block.crop.isCrop() || !block.crop.fruit.isEmpty()) {
                QVERIFY2(!planes, qPrintable(content.stateName(id)));
                continue;
            }
            ++crops;
            QCOMPARE(crosses.size(), 4);
            QCOMPARE(crosses, hashOf(crosses.constFirst().max.y));
        }
        // Wheat (8 ages), carrots, potatoes and nether wart (4 each).
        QVERIFY2(crops >= 20, qPrintable(QString::number(crops)));
    }
};

QTEST_GUILESS_MAIN(TestMesherPlanes)
#include "test_mesher_planes.moc"
