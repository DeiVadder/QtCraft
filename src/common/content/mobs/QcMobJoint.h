// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"

/*! \brief A joint of a creature's box model (\c {"joints"}, decision E-1237): the boxes that name
    it (QcMobPart::joint) turn about its \c {pivot}, and with it every joint that names it as its
    \c {parent}.

    Its angles are degrees about the x axis (the nose up or down), the y axis (left or right) and
    the z axis (a roll), turned in the order of QcEntityMesher::Rotate: \c {rest} always,
    \c {flight} while the creature flies and \c {perched} while it sits on its perch (blended by
    how far it has settled), \c {gape} while its jaw is open, and \c {wave} as the amplitude of a
    swing of one beat every beatSeconds, delayed by \c {phase} beats. A chain of joints whose
    phases grow along it bends like a neck or a tail; \c {perchedWave} is the share of the swing
    left once settled (0: wings at rest). \qcfields */
struct QcMobJoint
{
    int parent = -1;
    QcVec3 pivot;
    QcVec3 rest;
    QcVec3 flight;
    QcVec3 perched;
    QcVec3 gape;
    QcVec3 wave;
    double phase = 0.0;
    double perchedWave = 1.0;

    /*! Seconds of one beat of the swing. */
    static constexpr double beatSeconds = 1.6;
    /*! The most joints a model has. */
    static constexpr int maxJoints = 64;
    /*! The largest angle of each kind, in degrees either way. */
    static constexpr double maxAngle = 180.0;
};
