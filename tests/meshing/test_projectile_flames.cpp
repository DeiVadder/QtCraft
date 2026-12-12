// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/entitymeshes/QcProjectileMesher.h"
#include "clientcore/figures/QcFigureLook.h"
#include "common/content/registry/QcBaseContent.h"
#include "common/content/registry/QcContentRegistry.h"

#include <QTest>
#include <QtMath>

#include <cmath>

// The flames of a burning projectile (decision E-1475): thin crossed sheets of fire along its
// shaft, turned with it, shorter than the arrow and clear of its shaft, so that the arrow shows
// inside them.
class TestProjectileFlames : public QObject
{
    Q_OBJECT

private:
    static QcVec3 forwardOf(double yaw, double pitch)
    {
        const double y = qDegreesToRadians(yaw);
        const double p = qDegreesToRadians(pitch);
        return {std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p)};
    }

    static QcVec3 worldOf(const QcEntityMesh &mesh, const QcEntityVertex &vertex)
    {
        return mesh.origin + QcVec3{vertex.x, vertex.y, vertex.z};
    }

private slots:
    void baseContentHasAFireTexture()
    {
        QcContentRegistry content;
        QVERIFY(QcBaseContent::loadInto(content));
        const std::optional<QString> fire = QcFigureLook::fireTexture(content);
        QVERIFY(fire.has_value());
        QVERIFY(!fire->isEmpty());
        QVERIFY(!QcFigureLook::fireTexture(QcContentRegistry{}).has_value());
    }

    void flamesHugTheShaft_data()
    {
        QTest::addColumn<double>("yaw");
        QTest::addColumn<double>("pitch");
        QTest::newRow("level north") << 0.0 << 0.0;
        QTest::newRow("level east") << 90.0 << 0.0;
        QTest::newRow("rising") << 30.0 << 40.0;
        QTest::newRow("falling") << 200.0 << -60.0;
        QTest::newRow("straight down") << 0.0 << -90.0;
    }

    void flamesHugTheShaft()
    {
        QFETCH(double, yaw);
        QFETCH(double, pitch);
        QcEntityMesh mesh;
        mesh.origin = {10.0, 64.0, -5.0};
        const QcProjectileMesher::Placement placement{{10.5, 65.0, -4.5}, yaw, pitch, {0.5f, 0.0f}};
        const QRectF fire(0.25, 0.5, 0.125, 0.125);
        QcProjectileMesher::appendFlames(mesh, placement, fire);
        QCOMPARE(mesh.vertices.size(), 8);

        const QcVec3 forward = forwardOf(yaw, pitch);
        for (const QcEntityVertex &vertex : std::as_const(mesh.vertices)) {
            const QcVec3 offset = worldOf(mesh, vertex) - placement.centre;
            const double along = offset.dot(forward);
            const double away = (offset - forward * along).length();
            // Along the shaft no farther than the flames reach, never past the arrow's ends.
            QVERIFY(std::abs(std::abs(along) - QcProjectileMesher::flameLength * 0.5) < 1e-4);
            QVERIFY(QcProjectileMesher::flameLength < QcProjectileMesher::length);
            // Close around the shaft: no farther than the flames rise.
            QVERIFY2(away <= QcProjectileMesher::flameAbove + 1e-4, qPrintable(QString::number(away)));
            // Clear of the shaft, which shows beneath them.
            QVERIFY2(away >= QcProjectileMesher::flameGap - 1e-4, qPrintable(QString::number(away)));
            // The fire glows by itself, cut from the fire's rectangle.
            QCOMPARE(vertex.blockLight, 1.0f);
            QCOMPARE(vertex.skyLight, 0.5f);
            QVERIFY(vertex.u >= fire.left() && vertex.u <= fire.right());
            QVERIFY(vertex.v >= fire.top() && vertex.v <= fire.bottom());
        }
    }

    void sheetsStandClearOfTheArrow()
    {
        // The arrow's squares lie in the planes of its up and right; the flame sheets lean away
        // from both, so neither hides the arrow by lying in its plane.
        QcEntityMesh mesh;
        const QcProjectileMesher::Placement placement{{}, 0.0, 0.0, {}};
        QcProjectileMesher::appendFlames(mesh, placement, QRectF(0.0, 0.0, 1.0, 1.0));
        QCOMPARE(mesh.vertices.size(), 8);
        for (qsizetype sheet = 0; sheet < 2; ++sheet) {
            const QcVec3 bottom = worldOf(mesh, mesh.vertices[sheet * 4]);
            const QcVec3 top = worldOf(mesh, mesh.vertices[sheet * 4 + 1]);
            const QcVec3 rise = (top - bottom).normalized();
            // Level north: up is +Y, right is +X.
            QVERIFY(std::abs(rise.y) < 0.95);
            QVERIFY(std::abs(rise.x) < 0.95);
            QVERIFY(rise.y > 0.0);
        }
    }
};

QTEST_GUILESS_MAIN(TestProjectileFlames)
#include "test_projectile_flames.moc"
