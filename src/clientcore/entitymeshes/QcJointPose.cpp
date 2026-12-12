// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/entitymeshes/QcJointPose.h"

#include <cmath>
#include <numbers>

QcJointPose::QcJointPose(const QList<QcMobJoint> &joints, const Drive &drive)
    : m_joints(joints)
{
    m_turns.reserve(static_cast<std::size_t>(joints.size()));
    for (const QcMobJoint &joint : joints) {
        const QcVec3 angles = anglesOf(joint, drive);
        m_turns.emplace_back(angles.x, angles.z, angles.y);
    }
}

QcVec3 QcJointPose::anglesOf(const QcMobJoint &joint, const Drive &drive)
{
    // The swing calms down as the creature settles, to perchedWave of itself.
    const double calm = 1.0 - drive.perched * (1.0 - joint.perchedWave);
    const double swing = calm * std::sin(2.0 * std::numbers::pi * (drive.seconds / QcMobJoint::beatSeconds - joint.phase));
    return joint.rest + joint.flight * (1.0 - drive.perched) + joint.perched * drive.perched + joint.gape * drive.gape + joint.wave * swing;
}

QcVec3 QcJointPose::place(int joint, QcVec3 p) const
{
    // A parent comes before its joint (the reader and the serializer check it), so this ends.
    while (joint >= 0 && joint < m_joints.size()) {
        const QcMobJoint &node = m_joints.at(joint);
        p = node.pivot + m_turns[static_cast<std::size_t>(joint)](p - node.pivot);
        joint = node.parent;
    }
    return p;
}
