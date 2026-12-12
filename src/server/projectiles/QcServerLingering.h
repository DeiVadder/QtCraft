// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/dimensions/QcPerDimension.h"
#include "server/projectiles/QcProjectileManager.h"

#include <QHash>
#include <QList>

class QcServerState;
struct QcAabb;
struct QcStatusEffect;

/*! \brief Lingering clouds (QcProjectileDefinition::linger, decisions E-1233, E-1401; the role
    model's area effect clouds of the ender dragon and of lingering potions): a projectile that
    stays where it is and gives its effects to the living bodies in it; part of
    QcServerProjectiles.

    A projectile that leaves a cloud where it breaks (QcProjectileDefinition::leaves, the shade
    dragon's fireball, a lingering potion) leaves it after the pass of the projectiles, as a
    projectile of its shooter. Every QcLingerDefinition::checkSeconds after its
    QcLingerDefinition::waitSeconds a cloud gives its effects to every awake creature and present
    player (but its shooter when it QcLingerDefinition::sparesShooter) whose box reaches into its
    height above its centre and whose feet are within its radius sideways
    (QcLingerDefinition::radiusAt), each body again only after QcLingerDefinition::reapplySeconds;
    each body it reaches changes its radius by QcLingerDefinition::radiusOnUse. Its time up or its
    radius below QcLingerDefinition::minRadius, it goes (QcProjectileManager). The effects of a
    player's cloud are his (QcStatusEffect::giver). */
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
    // The effects of the cloud `cloud` of the kind `linger` to the bodies in it.
    void apply(QcProjectile &cloud, const QcLingerDefinition &linger);
    // The effects of the cloud to the creatures in it but `spared`, as `giver`'s.
    void reachCreatures(QcProjectile &cloud, const QcLingerDefinition &linger, quint32 spared, quint32 giver);
    // The effects of the cloud to the players in it but `spared`, as `giver`'s.
    void reachPlayers(QcProjectile &cloud, const QcLingerDefinition &linger, quint32 spared, quint32 giver);
    // Whether the cloud of the kind `linger`, as it is now, reaches a body `distance` sideways.
    [[nodiscard]] static bool reaches(const QcProjectile &cloud, const QcLingerDefinition &linger, double distance);
    // The status effect `effect` of a cloud of the kind `linger` gives, as `giver`'s.
    [[nodiscard]] QcStatusEffect statusOf(const QcLingerDefinition &linger, const QcPotionEffect &effect, quint32 giver) const;
    // Whether a body with `box` reaches into the height of the cloud at `centre` of `linger`.
    [[nodiscard]] static bool level(const QcVec3 &centre, const QcLingerDefinition &linger, const QcAabb &box);
    // The sideways distance of `feet` from `centre`.
    [[nodiscard]] static double sideways(const QcVec3 &centre, const QcVec3 &feet);
    // Whether the cloud may give its effect to `body` now; notes the next time it may.
    [[nodiscard]] bool due(quint32 cloud, quint32 body, double reapplySeconds);

    // The times of the clouds of the current dimension.
    [[nodiscard]] QHash<quint64, quint64> &next();

    QcServerState &m_state;
    QList<QcProjectileManager::Launch> m_left;
    // The tick from which each cloud may give its effect to each body again, by (cloud, body), per
    // dimension: the projectiles tick once in each, and each pass forgets the clouds gone from its
    // own (decision E-1556).
    QcPerDimension<QHash<quint64, quint64>> m_next;
};
