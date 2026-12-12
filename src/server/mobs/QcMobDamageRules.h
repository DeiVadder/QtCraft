// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/gameplay/QcServerCombat.h"

class QcContentRegistry;
struct QcCreature;

/*! \brief How much of a hit a creature takes, for QcMobManager and the sounds of QcServerCombat.

    A blow (QcServerCombat::Blow) goes through the rules of the shade dragon (QcDragonRules::taken,
    decision E-1234), the armour of a shut shell (QcShellBrain::armoured, decision E-1211) and the
    resistance of its status effects (QcEffectRules::damageShare, decision E-992), in this order. A
    wound (suffocation, contact damage, burning, drying out, drowning, cramming) has neither a
    player nor an explosion behind it: it goes through the dragon's rules as such a blow (the
    dragon takes none) and the resistance, not the armour. */
namespace QcMobDamageRules {

/*! Returns what is left of \a amount on \a mob after the resistance of its status effects with
    the kinds of \a content. */
[[nodiscard]] double resisted(const QcContentRegistry &content, const QcCreature &mob, double amount);
/*! Returns the damage \a blow deals to \a mob with the kinds of \a content. */
[[nodiscard]] double ofBlow(const QcContentRegistry &content, const QcCreature &mob, const QcServerCombat::Blow &blow);
/*! Returns the damage a wound of \a amount without a source deals to \a mob with the kinds of
    \a content. */
[[nodiscard]] double ofWound(const QcContentRegistry &content, const QcCreature &mob, double amount);

} // namespace QcMobDamageRules
