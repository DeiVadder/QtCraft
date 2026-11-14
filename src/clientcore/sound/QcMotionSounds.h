// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/sound/QcSoundCue.h"

#include <QHash>
#include <QList>

class QcContentRegistry;
struct QcClientEntity;
struct QcEntityMotion;

/*! \brief Sounds the client makes from how things move (decisions E-1394, E-1395): the beats of
    jointed wings (QcMobDefinition::flapSound), the blast of the player's rocket that burns out
    and the wind while the player glides fast.

    The server does not send them: the role model's client makes them itself, too. A wing beats
    once per QcMobJoint::beatSeconds of the client's ticks, when the swing of the wings passes
    flapLevel on its way up (the role model's \c {cos(flapTime) >= -0.3}); a creature that sits
    on its perch (QcMsg::perchedAt) beats none. GUI-free; QcClientSession calls update() every
    client tick. */
class QcMotionSounds
{
public:
    /*! The level the swing of the wings passes, from -1 to 1 (the role model's -0.3). */
    static constexpr double flapLevel = -0.3;
    /*! A creature that sits this far on its perch beats no wings. */
    static constexpr double perchedShare = 0.5;
    /*! The glide wind is full at this speed in metres per second (the role model's
        speed² / 4 in blocks per tick: full at 2 blocks a tick). */
    static constexpr double fullWindSpeed = 40.0;
    /*! Ticks of gliding before the wind starts and over which it then fades in (the role model's
        20 and 20). \qcshared */
    static constexpr int windDelayTicks = 20;
    static constexpr int windRampTicks = 20;
    /*! The looped sound of the glide wind (category Players). */
    static constexpr auto windKey = "qtcraft:item.shade_wings.wind";
    /*! The sound of a rocket that burns out. */
    static constexpr auto blastKey = "qtcraft:entity.firework_rocket.blast";

    /*! One client \a tick: wing beats of the creatures among \a entities in \a content, the blast
        of the player's rocket that burnt out and the wind of the player moving as \a player;
        returns the cues to play. */
    [[nodiscard]] QList<QcSoundCue> update(const QcEntityMotion &player, const QHash<quint32, QcClientEntity> &entities,
                                           const QcContentRegistry &content, quint64 tick);
    /*! Returns the level of the glide wind (0..1), for the looped sound windKey. */
    [[nodiscard]] float glideWind() const { return m_wind; }
    /*! Returns whether the swing of the wings passes flapLevel on its way up between the client
        ticks \a tick - 1 and \a tick. Pure. */
    [[nodiscard]] static bool beats(quint64 tick);
    /*! Returns the level of the glide wind at \a speed metres per second after \a glidingTicks
        ticks of gliding. Pure. */
    [[nodiscard]] static float windAt(double speed, int glidingTicks);

private:
    void setWind(float wind) { m_wind = wind; }
    [[nodiscard]] int glidingTicks() const { return m_glidingTicks; }
    void setGlidingTicks(int ticks) { m_glidingTicks = ticks; }

    float m_wind = 0.0f;
    int m_glidingTicks = 0;
    // The rocket push of the last tick (QcEntityMotion::boostTicks).
    int m_boost = 0;
};
