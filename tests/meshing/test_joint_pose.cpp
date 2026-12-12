// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/entitymeshes/QcEntityMesher.h"
#include "clientcore/entitymeshes/QcJointPose.h"
#include "common/content/registry/QcContentRegistry.h"
#include "fixtures/QcTestUtil.h"

#include <QTest>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// Vertices of one box in QcEntityMesher's meshes: six faces of four corners.
constexpr qsizetype boxVertices = 24;

// The middle of the box at `index` of `mesh`.
QcVec3 centreOf(const QcEntityMesh &mesh, qsizetype index)
{
    QcVec3 sum;
    for (qsizetype v = index * boxVertices; v < (index + 1) * boxVertices; ++v) {
        const QcEntityVertex &vertex = mesh.vertices.at(v);
        sum = sum + QcVec3{vertex.x, vertex.y, vertex.z};
    }
    return sum * (1.0 / boxVertices);
}

bool near(const QcVec3 &a, const QcVec3 &b)
{
    return (a - b).length() < 1e-9;
}

} // namespace

// The joints of box models (decision E-1237): angles from rest, flight, perch, jaw and the beat,
// chains of joints, and the shade dragon built on them: wings that beat in flight and fold on the
// perch, a jaw that opens, eyes that glow by themselves.
class TestJointPose : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<QcContentRegistry> m_content = QcTestUtil::loadContent();

    const QcMobDefinition &dragon() const { return m_content->mobs()[*m_content->mobKind(u"qtcraft:shade_dragon"_s)]; }

    // The index of the first part of the dragon on `joint`; -1 for none.
    qsizetype partOn(int joint) const
    {
        const auto it = std::ranges::find(dragon().parts, joint, &QcMobPart::joint);
        return it == dragon().parts.end() ? -1 : std::distance(dragon().parts.begin(), it);
    }

    // The beating joint whose pivot lies farthest along +x: the right wing's tip.
    int rightWingTip() const
    {
        int best = -1;
        for (qsizetype j = 0; j < dragon().joints.size(); ++j) {
            const QcMobJoint &joint = dragon().joints.at(j);
            if (joint.wave.z != 0.0 && (best < 0 || joint.pivot.x > dragon().joints.at(best).pivot.x)) {
                best = static_cast<int>(j);
            }
        }
        return best;
    }

    // The joint that opens downwards with the jaw.
    int jaw() const
    {
        const auto it = std::ranges::find_if(dragon().joints, [](const QcMobJoint &joint) { return joint.gape.x < 0.0; });
        return it == dragon().joints.end() ? -1 : static_cast<int>(std::distance(dragon().joints.begin(), it));
    }

    QcEntityMesh meshOf(const QcJointPose::Drive &drive) const
    {
        QcEntityMesher::PartLook look;
        look.seconds = drive.seconds;
        look.joints = &dragon().joints;
        look.perched = drive.perched;
        look.gape = drive.gape;
        QcEntityMesh mesh;
        QcEntityMesher::appendParts(mesh, dragon().parts, QcEntityMesher::Placement{}, [](const QString &) { return QRectF(0, 0, 1, 1); }, look);
        return mesh;
    }

private slots:
    void theAnglesAddUp()
    {
        QcMobJoint joint;
        joint.rest = {1.0, 0.0, 0.0};
        joint.flight = {0.0, 10.0, 0.0};
        joint.perched = {0.0, 0.0, 20.0};
        joint.gape = {-30.0, 0.0, 0.0};
        joint.wave = {0.0, 0.0, 40.0};
        joint.perchedWave = 0.0;
        // A quarter beat in: the swing at its height.
        const double quarter = QcMobJoint::beatSeconds / 4.0;
        QVERIFY(near(QcJointPose::anglesOf(joint, {quarter, 0.0, 0.0}), QcVec3{1.0, 10.0, 40.0}));
        QVERIFY(near(QcJointPose::anglesOf(joint, {quarter, 1.0, 1.0}), QcVec3{-29.0, 0.0, 20.0}));
        QVERIFY(near(QcJointPose::anglesOf(joint, {quarter, 0.5, 0.0}), QcVec3{1.0, 5.0, 10.0 + 20.0}));
        // A phase of half a beat swings the other way.
        joint.phase = 0.5;
        QVERIFY(near(QcJointPose::anglesOf(joint, {quarter, 0.0, 0.0}), QcVec3{1.0, 10.0, -40.0}));
    }

    void aChildTurnsWithItsParent()
    {
        QcMobJoint root;
        root.rest = {0.0, 90.0, 0.0};
        QcMobJoint child;
        child.parent = 0;
        child.pivot = {0.0, 0.0, -1.0};
        child.rest = {0.0, 90.0, 0.0};
        const QList<QcMobJoint> joints{root, child};
        const QcJointPose pose(joints, {});
        // Yaw 90 turns -z towards +x: the child's point two metres ahead ends up behind the root.
        QVERIFY(near(pose.place(0, {0.0, 0.0, -1.0}), QcVec3{1.0, 0.0, 0.0}));
        QVERIFY(near(pose.place(1, {0.0, 0.0, -2.0}), QcVec3{1.0, 0.0, 1.0}));
        QVERIFY(near(pose.place(-1, {0.0, 0.0, -2.0}), QcVec3{0.0, 0.0, -2.0}));
    }

    void theWingsBeatInFlight()
    {
        const qsizetype tip = partOn(rightWingTip());
        QVERIFY(tip >= 0);
        const double quarter = QcMobJoint::beatSeconds / 4.0;
        const QcVec3 up = centreOf(meshOf({quarter, 0.0, 0.0}), tip);
        const QcVec3 down = centreOf(meshOf({3.0 * quarter, 0.0, 0.0}), tip);
        QVERIFY2(up.y > down.y + 2.0, qPrintable(u"tip at %1 and %2"_s.arg(up.y).arg(down.y)));
    }

    void theWingsFoldOnThePerch()
    {
        const qsizetype tip = partOn(rightWingTip());
        const QcVec3 spread = centreOf(meshOf({0.0, 0.0, 0.0}), tip);
        // Settled, the wing lies back along the body and keeps still through the beat.
        const QcVec3 folded = centreOf(meshOf({0.0, 1.0, 0.0}), tip);
        const QcVec3 later = centreOf(meshOf({QcMobJoint::beatSeconds / 4.0, 1.0, 0.0}), tip);
        QVERIFY2(std::abs(folded.x) < std::abs(spread.x) - 2.0, qPrintable(u"x %1 and %2"_s.arg(spread.x).arg(folded.x)));
        QVERIFY(folded.z > spread.z);
        QVERIFY(near(folded, later));
    }

    void theJawOpens()
    {
        const qsizetype part = partOn(jaw());
        QVERIFY(part >= 0);
        const QcVec3 shut = centreOf(meshOf({0.0, 1.0, 0.0}), part);
        const QcVec3 open = centreOf(meshOf({0.0, 1.0, 1.0}), part);
        QVERIFY(open.y < shut.y - 0.1);
    }

    void onlyTheEyesGlow()
    {
        const QcEntityMesh mesh = meshOf({});
        QCOMPARE(mesh.vertices.size(), dragon().parts.size() * boxVertices);
        qsizetype glowing = 0;
        for (qsizetype index = 0; index < dragon().parts.size(); ++index) {
            const bool emissive = mesh.vertices.at(index * boxVertices).blockLight >= QcEntityVertex::emissiveLight;
            QCOMPARE(emissive, dragon().parts.at(index).glow);
            glowing += emissive ? 1 : 0;
        }
        QCOMPARE(glowing, 2);
        QCOMPARE(dragon().glow, 0);
    }
};

QTEST_GUILESS_MAIN(TestJointPose)
#include "test_joint_pose.moc"
