// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/rendering/QcEntityFrameBuilder.h"
#include "clientcore/camera/QcFlightPlayback.h"
#include "clientcore/camera/QcFovEffect.h"
#include "clientcore/camera/QcViewCamera.h"
#include "clientcore/textures/QcAnimationClock.h"
#include "clientcore/weather/QcDropPool.h"
#include "clientcore/weather/QcFlightTrails.h"
#include "clientcore/weather/QcPrecipitationField.h"

#include <QString>

#include <array>
#include <memory>
#include <optional>
#include <utility>

class QcSettingsController;
class QcTextureAtlas;
struct QcSessionParts;

// Hands the running world to the world view once per frame: the camera, entity and hand meshes,
// the sky colour and the outline of the targeted block; QcEntityFrameBuilder builds the entity and
// hand meshes it hands over. Lives in the GUI thread.
class QcRenderBridge
{
public:
    QcRenderBridge(const QcSessionParts &parts, const QcSettingsController &settings);

    // Texture atlas of the running world's content; without one no entities are drawn.
    void setAtlas(std::shared_ptr<const QcTextureAtlas> atlas, std::shared_ptr<const QcBlockRenderTable> renderTable)
    {
        m_entities.setAtlas(std::move(atlas), std::move(renderTable));
    }
    // Test hook: freezes the local player's pose ("walk", "sprint", "swing" or "swing:<progress>", "swim", "jump",
    // "fall", "sneak", "death", "hurt:<progress>[:<degrees>]" also tilting the view, "glide" or
    // "glide:<degrees>" also lowering the eyes) for screenshots; the cape then rests on its target
    // for that movement.
    void setForcedPose(const QString &pose) { m_entities.setForcedPose(pose); }
    // The pose the screenshot hook forces (QcForcedPose; none set: the real one).
    const QcForcedPose &forcedPose() const { return m_entities.forcedPose(); }

    // The camera flight of this frame (decision E-1294): its camera and field of view replace the
    // player's, its figure the local player's, and the first-person hand hides; none without one.
    void setFlight(const std::optional<QcFlightPlayback::View> &flight)
    {
        m_flight = flight;
        m_entities.setFlight(flight);
    }
    // The camera flight of this frame; none without one.
    const std::optional<QcFlightPlayback::View> &flight() const { return m_flight; }
    // The camera at the eye, with the field of view widened while sprinting (decision E-280) and
    // shaken by explosions nearby and tilted by a hurt when the settings allow (decisions E-879,
    // E-971); `frameSeconds` advances
    // the widening's easing, `alpha` is the frame's fraction of a tick.
    void placeCamera(const QcVec3 &eye, QcCameraMode mode, double frameSeconds, double alpha);
    // Creatures, dropped items, falling blocks and, seen from outside, the player.
    void updateEntities(double alpha, QcCameraMode mode);
    // The first-person arm with the held item; hidden in the other camera modes and for a spectator.
    void updateHand(double alpha, const QcVec3 &eye, QcCameraMode mode);
    // After placeCamera: the moving lights of the realistic mode (held torches, fireflies; decision
    // E-902), the local player's held light below `eye`; none in the classic mode.
    void updateMovingLights(double alpha, const QcVec3 &eye);
    // After placeCamera: the sky of the time of day under the weather, a lightning flash and the
    // flash of explosions nearby; below the world it darkens with the camera height. With it how
    // far the camera is under the open sky, for the height fog (QcWorldView::setOutdoors).
    void updateSky(double alpha);
    // The time of the animated textures (decision E-878): advanced by `frameSeconds` at the
    // server's speed, so animations follow the server's ticks and stand while the game is paused
    // or /tick freeze holds the world (QcAnimationClock).
    void updateAnimations(double frameSeconds);
    // Rain and snow (decision E-395) and the ambient particles (decision E-1120) around the eye,
    // advanced by `frameSeconds`.
    void updateWeather(const QcVec3 &eye, double frameSeconds);
    // A new session: the ambient particles of the last one go, and its rocket bursts no more.
    void forgetParticles()
    {
        atmosphere().clear();
        setParticleDimension({});
        m_trails = {};
        setSpawnerSerial(0);
    }
    void updateSelection();
    // Photo mode (decision E-692): the outline of the targeted block hides with the HUD, the hand
    // as the settings say.
    void setPhotoMode(bool hideOutline, bool hideHand)
    {
        m_outlineHidden = hideOutline;
        m_handHidden = hideHand;
    }

private:
    QcAtmosphereParticles &atmosphere() { return m_atmosphere; }
    const QString &particleDimension() const { return m_particleDimension; }
    void setParticleDimension(const QString &dimension) { m_particleDimension = dimension; }
    quint64 spawnerSerial() const { return m_spawnerSerial; }
    void setSpawnerSerial(quint64 serial) { m_spawnerSerial = serial; }
    // The smoke and flames the spawners gave off since the last frame (decision E-1452).
    void placeSpawnerParticles();

    const QcSessionParts &m_parts;
    const QcSettingsController &m_settings;
    // Builds the entity and hand meshes this bridge hands to the view.
    QcEntityFrameBuilder m_entities;
    QcFovEffect m_fov;
    QcPrecipitationField m_precipitation{QcPrecipitationField::selectedBudget()};
    QcAtmosphereParticles m_atmosphere;
    QcFlightTrails m_trails;
    // The dimension the particles belong to; another one forgets them.
    QString m_particleDimension;
    // The last spawner emission (QcSpawnerActivity::Emission::serial) put into the particles.
    quint64 m_spawnerSerial = 0;
    QcDropPool m_drops;
    QcAnimationClock m_animationClock;
    bool m_outlineHidden = false;
    bool m_handHidden = false;
    std::optional<QcFlightPlayback::View> m_flight;
};
