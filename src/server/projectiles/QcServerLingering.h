// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/projectiles/QcProjectileManager.h"

#include <QHash>
#include <QList>

class QcServerState;
struct QcAabb;

/*! \brief Lingering clouds (QcProjectileDefinition::linger, decision E-1233; the role model's area
    effect clouds of the ender dragon): a projectile that stays where it is and gives its effect to
    the living bodies in it; part of QcServerProjectiles.

    A projectile that leaves a cloud where it breaks (QcProjectileDefinition::leaves, the shade
    dragon's fireball) leaves it after the pass of the projectiles, as a projectile of its shooter.
    Every QcLingerDefinition::checkSeconds after its QcLingerDefinition::waitSeconds a cloud gives
    its effect to every awake creature and present player but its shooter whose box reaches into
    its height above its centre and whose feet are within its radius sideways
    (QcLingerDefinition::radiusAt), each body again only after QcLingerDefinition::reapplySeconds;
    its time up, it goes (QcProjectileManager). */
class QcServerLingering
{
public:
    /*! Works on the projectiles of \a state. */
    explicit QcServerLingering(QcServerState &state);

    /*! Notes that \a projectile of the kind \a definition broke: a kind that leaves a cloud leaves
        it in the next tick(). */
    void leave(const QcProjectile &projectile, const QcProjectileDefinition &definition);
    /*! Launches the clouds left since the last tick and gives the effects of the clouds. */
    void tick();

private:
    // The effect of the cloud `cloud` of the kind `linger`, at `radius`, to the bodies in it.
    void apply(const QcProjectile &cloud, const QcLingerDefinition &linger, double radius);
    // Whether a body with `box` and its feet at `feet` is in the cloud at `centre` with `radius`.
    [[nodiscard]] static bool inside(const QcVec3 &centre, double radius, double height, const QcAabb &box, const QcVec3 &feet);
    // Whether the cloud `cloud` may give its effect to `body` now; notes the next time it may.
    [[nodiscard]] bool due(quint32 cloud, quint32 body, double reapplySeconds);

    QcServerState &m_state;
    QList<QcProjectileManager::Launch> m_left;
    // The tick from which each cloud may give its effect to each body again, by (cloud, body).
    QHash<quint64, quint64> m_next;
};
