// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/entitymeshes/QcMeshRotation.h"
#include "common/content/mobs/QcMobJoint.h"

#include <QList>

#include <vector>

/*! \brief The joints of a box model (QcMobJoint, decision E-1237) as they stand in one frame: a
    point of a box that names a joint turns about that joint's pivot, then about the pivots of its
    parents up to the root.

    The rotations are worked out once per frame, not per vertex. */
class QcJointPose
{
public:
    /*! \brief What moves the joints: the animation clock \c {seconds}, how far the creature has
        settled on its perch (\c {perched}, 0 flying .. 1 sitting) and how far its jaw is open
        (\c {gape}, 0..1). \qcfields */
    struct Drive
    {
        double seconds = 0.0;
        double perched = 0.0;
        double gape = 0.0;
    };

    /*! Poses \a joints (not owned, alive as long as the pose) as \a drive moves them. */
    QcJointPose(const QList<QcMobJoint> &joints, const Drive &drive);

    /*! Returns the angles in degrees (about x, y and z) of \a joint as \a drive moves it, relative
        to its parent. */
    [[nodiscard]] static QcVec3 anglesOf(const QcMobJoint &joint, const Drive &drive);

    /*! Returns the point \a p of a box on \a joint (an index of the joints; -1 for none, \a p as
        it is) where the posed joints carry it. */
    [[nodiscard]] QcVec3 place(int joint, QcVec3 p) const;

private:
    const QList<QcMobJoint> &m_joints;
    std::vector<QcEntityMesher::Rotate> m_turns;
};
