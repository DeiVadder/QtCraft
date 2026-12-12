// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/rendering/QcRenderBridge.h"
#include "app/models/QcItemIconUrls.h"

#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "clientcore/camera/QcRenderOrigin.h"
#include "clientcore/effects/QcExplosionEffects.h"
#include "clientcore/effects/QcSpawnerActivity.h"
#include "clientcore/light/QcMovingLights.h"
#include "clientcore/light/QcSky.h"
#include "clientcore/light/QcWaterLook.h"
#include "clientcore/session/QcClientSession.h"
#include "common/gameplay/QcEffectRules.h"
#include "common/physics/QcPhysics.h"

#include <algorithm>

namespace {

// The widened view stays below a fish-eye even from the widest setting (110°).
constexpr double maxWidenedFieldOfView = 130.0;
// A shaken camera never tips over the vertical.
constexpr float maxShakenPitch = 89.5f;

} // namespace

QcRenderBridge::QcRenderBridge(const QcSessionParts &parts, const QcSettingsController &settings)
    : m_parts(parts)
    , m_settings(settings)
    , m_entities(parts, settings)
{
}

void QcRenderBridge::placeCamera(const QcVec3 &eye, QcCameraMode mode, double frameSeconds, double alpha)
{
    // Sprinting widens the view only while the player is faster than walking: not at a wall, not
    // swimming (where a sprint does nothing).
    const QcEntityPose pose = m_entities.localPose(1.0);
    const bool sprinting = pose.sprinting && !pose.inWater && pose.speed > QcPhysics::walkSpeed + 0.5;
    const QcClientSession &session = *m_parts.session;
    m_fov.setShare(m_settings.fovEffects());
    // A spyglass zooms only the first-person view (decision E-1529).
    const double zoom = mode == QcCameraMode::FirstPerson ? session.hand().zoom() : 1.0;
    const double widening = m_fov.advance({.sprinting = sprinting, .flying = pose.flying, .draw = QcFovEffect::drawShare(pose.drawProgress), .zoom = zoom},
                                          frameSeconds);

    const QcViewCamera::Placement placed = flight() ? flight()->camera : QcViewCamera::place(eye, session.intent().yaw, session.intent().pitch, mode, *session.world());
    QcCamera camera = m_parts.view->camera();
    camera.position = placed.position;
    camera.yaw = placed.yaw;
    camera.pitch = placed.pitch;
    camera.roll = 0.0f;
    // While the world is paused its ticks stand still: the shake stops instead of freezing at a tilt
    // and goes on (with the rest of the blast) once the world runs again.
    if (m_settings.cameraShake() && !session.serverPaused()) {
        // Only the view trembles; the player's aim stays where it was.
        const QcExplosionEffects &explosions = session.worldMirror().extras().explosions();
        const double ticks = static_cast<double>(session.tickCount()) + alpha;
        const QcExplosionEffects::Shake shake = QcExplosionEffects::shake(explosions.shakeAt(eye, ticks), ticks);
        camera.yaw += static_cast<float>(shake.yaw);
        camera.pitch = std::clamp(camera.pitch + static_cast<float>(shake.pitch), -maxShakenPitch, maxShakenPitch);
        // A hit tips the view away and back (decision E-971), in every camera mode as in the reference.
        const std::optional<QcForcedPose::Hurt> forced = m_entities.forcedPose().hurt();
        const QcHurtTilt::Tilt tilt = forced ? QcHurtTilt::at(forced->progress, forced->from) : session.hurtTilt(alpha);
        camera.pitch = std::clamp(camera.pitch + static_cast<float>(tilt.pitch), -maxShakenPitch, maxShakenPitch);
        camera.roll = static_cast<float>(tilt.roll);
    }
    // A flight's field of view is the track's, the same in every run.
    const double fieldOfView = flight() ? flight()->sample.fieldOfView : std::min(m_settings.fieldOfView() * widening, maxWidenedFieldOfView);
    camera.fieldOfView = static_cast<float>(fieldOfView);
    m_parts.view->setCamera(camera);
}

void QcRenderBridge::updateEntities(double alpha, QcCameraMode mode)
{
    // Without an atlas the view keeps the last entity mesh it was given.
    if (std::shared_ptr<QcEntityMesh> mesh = m_entities.buildEntities(alpha, mode, m_parts.view->animationTicks())) {
        m_parts.view->setEntityMesh(std::move(mesh));
        m_parts.view->setFramedMaps(m_entities.framedMaps(), m_entities.framedMapTiles());
        m_parts.view->setBeams(m_entities.beams().core, m_entities.beams().glow);
    }
}

void QcRenderBridge::updateHand(double alpha, const QcVec3 &eye, QcCameraMode mode)
{
    // A spectator has no hand (decision E-730), nor has a camera flight.
    // Nor while it looks through a spyglass (decision E-1529).
    const bool shown = mode == QcCameraMode::FirstPerson && !m_handHidden && !flight() && m_parts.session->gameMode().rules().tangible
                       && !m_parts.session->hand().scoping();
    m_parts.view->setHandMesh(shown ? m_entities.buildHand(alpha, eye, m_parts.view->animationTicks()) : nullptr);
}

void QcRenderBridge::updateMovingLights(double alpha, const QcVec3 &eye)
{
    // Only the realistic mode draws them (decision E-902): the classic one gathers nothing.
    const int count = m_parts.view->renderOptions().movingLights();
    if (count == 0) {
        m_parts.view->setMovingLights({});
        return;
    }
    const QList<QcMovingLight> candidates = QcMovingLights::gather(*m_parts.session, alpha, eye);
    m_parts.view->setMovingLights(QcMovingLights::select(candidates, m_parts.view->camera().position, count));
}

void QcRenderBridge::updateSky(double alpha)
{
    const QcClientSession &session = *m_parts.session;
    const QcClientWeather &weather = session.worldMirror().weather();
    // Sun, moon and colours follow the time of day (decision E-960), the clouds the animation
    // clock, so they drift without a daylight cycle and stand while paused (decision E-968).
    // The dimension sets the kind of sky, its fog, sky light and ambient light (decision E-1003); one
    // without weather has none even before the server's clear weather arrives.
    const QcDimensionDefinition &dimension = session.worldMirror().dimension();
    QcSkyState sky = QcSky::withCloudDrift(QcSky::forDimension(dimension, session.worldMirror().timeAt(alpha)), session.worldMirror().animationSeconds(alpha));
    // The biome's fog, blended when the player walks into another (decision E-1120).
    sky = QcSky::withAtmosphere(sky, session.worldMirror().atmosphere().fog());
    if (dimension.weather) {
        sky = QcSky::withWeather(sky, weather.rain(), weather.thunder(), weather.flash(static_cast<double>(session.tickCount()) + alpha));
    }
    const QcVec3 &eye = m_parts.view->camera().position;
    // No flash while the world is paused (its ticks stand still); it finishes once the world runs again.
    const double flash = session.serverPaused() ? 0.0 : session.worldMirror().extras().explosions().flashAt(eye, static_cast<double>(session.tickCount()) + alpha);
    sky = QcSky::withBlast(sky, flash);
    const auto content = session.content();
    sky = QcSky::withNightVision(sky, content && QcEffectRules::nightVision(*content, session.vitals().effects()));
    m_parts.view->setSky(QcSky::seenFrom(sky, eye.y));
    // The cave level of the ambience (0 outside, 0.5 to 1 under a thick ceiling, eased) clears the
    // height fog of the realistic mode in caves.
    const float cave = session.sounds().ambience().cave;
    m_parts.view->setOutdoors(std::clamp(1.0f - 2.0f * cave, 0.0f, 1.0f));
    // The realistic mode tints the view under water (decision E-906).
    m_parts.view->setUnderwater(session.world() && QcWaterLook::eyeUnderWater(*session.world(), eye));
}

void QcRenderBridge::updateAnimations(double frameSeconds)
{
    m_animationClock.advance(frameSeconds, m_parts.session->serverSpeed());
    // A flight held at a moment (pictures) shows the animations at that moment of the track, the
    // same in every run (decision E-1296).
    const bool held = flight() && flight()->held;
    m_parts.view->setAnimationTime(held ? flight()->sample.seconds / QcPhysics::tickDuration : m_animationClock.ticks());
    // The icons' glint runs on the world's (decision E-1272).
    QcItemIconUrls::instance()->setGlintSeconds(m_parts.view->glintSeconds());
}

void QcRenderBridge::updateWeather(const QcVec3 &eye, double frameSeconds)
{
    const QcClientSession &session = *m_parts.session;
    if (!session.world()) {
        return;
    }

    m_precipitation.update(*session.world(), session.worldMirror().weather(), eye, frameSeconds);
    if (session.worldMirror().dimension().name != particleDimension()) {
        setParticleDimension(session.worldMirror().dimension().name);
        atmosphere().clear();
    }
    // While the world is paused nothing new drifts in; what floats stays where it is.
    const double atmosphereSeconds = session.serverPaused() ? 0.0 : frameSeconds;
    atmosphere().update(*session.world(), session.worldMirror().atmosphere().current(), eye, atmosphereSeconds);
    // Lingering clouds breathe (decision E-1233); a potion's in the colour of its liquid, the
    // dragon's violet (decisions E-1406, E-1407).
    for (const QcClientEntity &entity : session.entities()) {
        if (entity.isProjectile() && entity.health > 0.0) {
            const bool known = session.content() && session.content()->isValidItem(entity.item.item);
            const std::optional<quint32> colour = known ? session.content()->item(entity.item.item).liquidColour : std::nullopt;
            atmosphere().breathe(entity.position, entity.health, atmosphereSeconds, colour);
        }
    }
    // Trails of what flies and the burst of a rocket that burnt out (decision E-1392).
    if (atmosphereSeconds > 0.0 && session.content()) {
        const QList<QcFlightTrails::Trail> trails = QcFlightTrails::trailsOf(session.entities(), *session.content(), session.playerMotion());
        for (const QcFlightTrails::Trail &trail : trails) {
            atmosphere().trail(trail.kind, trail.from, trail.at, trail.perTick, atmosphereSeconds);
        }
    }
    if (const std::optional<QcVec3> burst = m_trails.burstOf(session.playerMotion())) {
        atmosphere().burst(QcParticleKind::FireworkSpark, *burst, QcFlightTrails::burstSparks, QcFlightTrails::burstSpeed);
    }
    placeSpawnerParticles();
    if (m_precipitation.particles().isEmpty() && atmosphere().particles().isEmpty()) {
        m_parts.view->setPrecipitation(nullptr, QcVec3{});
        return;
    }

    const QcVec3 origin = QcRenderOrigin::blockNear(eye);
    m_parts.view->setPrecipitation(m_drops.fill(m_precipitation, session.worldMirror().weather().rain(), atmosphere(), origin), origin);
}

void QcRenderBridge::placeSpawnerParticles()
{
    const QcSpawnerActivity &spawners = m_parts.session->worldMirror().extras().spawnerActivity();
    const QList<QcSpawnerActivity::Emission> emissions = spawners.since(spawnerSerial());
    for (const QcSpawnerActivity::Emission &emission : emissions) {
        atmosphere().place(emission.kind, emission.position);
    }
    if (!emissions.isEmpty()) {
        setSpawnerSerial(emissions.constLast().serial);
    }
}

void QcRenderBridge::updateSelection()
{
    const QcClientSession &session = *m_parts.session;
    const std::optional<QcRaycastHit> &target = session.hand().target();
    QList<QcAabb> selection;
    // A camera flight shows the world without the outline of a block (decision E-1296).
    if (target && !session.hand().targetEntity() && !m_outlineHidden && !flight()) {
        const std::optional<QcBlockId> block = session.world()->blockAt(target->block);
        const QcVec3 corner{static_cast<double>(target->block.x), static_cast<double>(target->block.y), static_cast<double>(target->block.z)};
        if (block && session.content()->isValidBlock(*block)) {
            const QList<QcAabb> boxes = session.content()->state(*block).targetBoxes();
            for (const QcAabb &box : boxes) {
                selection.append(box.moved(corner));
            }
        }
    }
    m_parts.view->setSelection(selection);
}
