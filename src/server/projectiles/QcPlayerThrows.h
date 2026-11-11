// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/projectiles/QcProjectileManager.h"

#include <optional>

class QcServerInventory;
class QcServerProjectiles;
class QcServerSounds;
class QcServerState;
struct QcServerClient;

/*! \brief Players throwing items by hand (a snowball, decision E-427; QcMsg::ThrowItem): the
    selected item, when it is throwable (QcItemDefinition::throwable), leaves the eyes as its
    projectile at the item's speed, turned at random by up to its inaccuracy.

    Every throw uses one item, except in creative mode, and the item cannot be thrown again
    before its cooldown ends; the server keeps the cooldown, the client only keeps the arm from
    swinging before it. A projectile that seeks a structure (QcSeekDefinition, a shade eye,
    decision E-1200) starts at rest from the middle of the body towards the nearest structure of
    its kind in the thrower's dimension; without one it is not thrown. */
class QcPlayerThrows
{
public:
    QcPlayerThrows(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory, QcServerProjectiles &projectiles);

    /*! The player of \a client throws the selected item; returns false when nothing was thrown
        (not throwable, the cooldown, the projectile limit, a dead or absent player). */
    bool throwHeld(QcServerClient &client);

private:
    // The shot of a throw of `kind`, which seeks a structure, by `client`; none without one.
    [[nodiscard]] std::optional<QcProjectileManager::Launch> seekingShot(const QcServerClient &client, const QcProjectileDefinition &kind) const;

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerInventory &m_inventory;
    QcServerProjectiles &m_projectiles;
};
