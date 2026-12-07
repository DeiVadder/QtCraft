// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/mobs/QcAppearanceDefinition.h"
#include "common/geometry/QcVec3.h"

#include <QString>

/*! \brief One box of a mob's model, in metres relative to the mob's feet centre, facing north
    (-Z). */
struct QcMobPart
{
    /*! Lower corner of the box (\c {"from"}), below \c {to} on every axis. */
    QcVec3 from;
    /*! Upper corner of the box (\c {"to"}). */
    QcVec3 to;
    /*! Content name of the texture on the box (\c {"texture"}). */
    QString texture;
    /*! Tinted with a colour of the creature (QcTint::Collar: the collar of a tame one, decision
        E-480); None for the texture as it is. */
    QcTint tint = QcTint::None;
    /*! Where the box moves while the creature sits (QcPose::Sitting): a sitting dog lowers its
        back and folds its hind legs. */
    QcVec3 sitOffset = {}; // NOLINT(readability-redundant-member-init): keeps aggregate initialisation warning-free
    /*! A tentacle (decision E-974): it turns outwards about the middle of its top as a creature
        that swims in pulses (QcPulseDefinition) glides, and back in as it pushes. */
    bool tentacle = false;
    /*! Shown only while the creature wears a saddle (\c {"saddled"}, QcMsg::Saddled, decision
        E-1054). */
    bool saddled = false;
    /*! Shown only while the creature wears its armour (\c {"armour"}, QcMsg::Armoured, decision
        E-1126; the charred hydra in its second phase and while it charges). */
    bool armour = false;
    /*! Degrees a second the box turns about the upright axis through the feet (\c {"spin"},
        decision E-1056; negative: the other way), at most maxSpin either way. */
    double spin = 0.0;
    /*! The fastest \c {spin}. */
    static constexpr double maxSpin = 720.0;
    /*! Metres the box rises while the creature's shell is open, times how far it is open
        (\c {"lift"}, -maxLift to maxLift; the shellward's lid, decision E-1211): a creature with
        such a box sends how far its shell is open as its pitch (QcMsg::shellOpenAt). */
    double lift = 0.0;
    /*! The largest \c {lift} either way. */
    static constexpr double maxLift = 2.0;
    /*! The index of the joint the box turns with (\c {"joint"}, a name of the creature's
        \c {"joints"}, QcMobDefinition::joints, decision E-1237); -1 for none. */
    int joint = -1;
    /*! The box glows by itself (\c {"glow"}, decision E-1237): as bright in the dark as in the
        light, as the shade dragon's eyes; the rest of the creature takes the light around it. */
    bool glow = false;
};
