// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"
#include "common/world/QcAtmosphere.h"

#include <QHash>
#include <QList>

#include <optional>

class QcContentRegistry;
struct QcClientEntity;
struct QcEntityMotion;

/*! \brief The trails of what flies (decision E-1392): projectiles whose look has a trail
    (QcItemDefinition::trail: the shade flame's dragon's breath, the shellward's spark's end rod
    sparks) and the player's firework rocket while it pushes the glide, which bursts into sparks
    as it burns out.

    Says where particles come from; QcAtmosphereParticles spawns them (QcRenderBridge). Other
    players' rockets leave none: the client knows only its own push (QcEntityMotion::boostTicks).
    GUI-free. */
class QcFlightTrails
{
public:
    /*! Rocket sparks a tick while it pushes (our own; the role model's rocket leaves one firework
        particle a tick). */
    static constexpr double rocketSparksPerTick = 3.0;
    /*! How far behind the player the rocket's sparks come, in metres. */
    static constexpr double rocketBehind = 0.6;
    /*! Sparks of a rocket that burns out and their speed in metres per second (our own: the
        rockets have no stars, decision E-1342). \qcshared */
    static constexpr int burstSparks = 24;
    static constexpr double burstSpeed = 3.0;

    /*! \brief Particles that a flying thing leaves where it is now. \qcfields */
    struct Trail
    {
        QcParticleKind kind = QcParticleKind::DragonBreath;
        /*! Where it was a tick ago and where it is now. \qcshared */
        QcVec3 from;
        QcVec3 at;
        double perTick = 1.0;
    };

    /*! Returns the trails of the projectiles among \a entities in \a content and of the rocket
        of the player moving as \a player. Pure. */
    [[nodiscard]] static QList<Trail> trailsOf(const QHash<quint32, QcClientEntity> &entities, const QcContentRegistry &content,
                                               const QcEntityMotion &player);
    /*! Returns where the player's rocket burst when it burnt out since the last call (the player
        moving as \a player); nothing when it did not. */
    [[nodiscard]] std::optional<QcVec3> burstOf(const QcEntityMotion &player);

private:
    // The rocket push seen at the last call.
    int m_boost = 0;
};
