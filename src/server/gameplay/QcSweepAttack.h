// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QList>
#include <QtGlobal>

class QcServerSounds;
struct QcServerClient;
class QcServerState;

/*! \brief The sweep of a sword (decision E-1471), as in the role model: a player who strikes a
    creature with a sword, standing on the ground and not sprinting, also hits the creatures
    around it.

    Those within sideReach (and heightReach up and down) of the struck creature's box and closer
    to the player than playerReach take 1 + the share of sweeping edge (QcCombatEnchanting::
    sweepShare) of the blow without enchantments, plus what the weapon's enchantments add against
    each, and a blow's push away from the player. Tame creatures are spared. */
namespace QcSweepAttack {

/*! How far the box of the struck creature reaches out to the sides and up and down, and how close
    to the player a swept creature must be. \qcshared */
inline constexpr double sideReach = 1.0;
inline constexpr double heightReach = 0.25;
inline constexpr double playerReach = 3.0;

/*! Returns whether a blow of \a client in \a state sweeps: a sword in the hand, on the ground, not
    sprinting. */
[[nodiscard]] bool sweeps(const QcServerState &state, const QcServerClient &client);
/*! Returns the creatures of \a state a sweep of \a client around the creature \a target reaches;
    taken before the blow, which may remove the target. */
[[nodiscard]] QList<quint32> targets(const QcServerState &state, const QcServerClient &client, quint32 target);
/*! Hurts the creatures \a swept by a sweep of \a client whose blow dealt \a baseDamage without the
    enchantments' damage, with the creatures' \a sounds, in \a state. Returns how many it hurt. */
int hit(QcServerState &state, QcServerSounds &sounds, const QcServerClient &client, const QList<quint32> &swept, double baseDamage);

} // namespace QcSweepAttack
