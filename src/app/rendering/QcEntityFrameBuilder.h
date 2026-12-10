// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/rendering/QcForcedPose.h"
#include "clientcore/camera/QcFlightPlayback.h"
#include "clientcore/camera/QcViewCamera.h"
#include "clientcore/effects/QcCampfireSmoke.h"
#include "clientcore/effects/QcEffectPuff.h"
#include "clientcore/effects/QcEnchantingAura.h"
#include "clientcore/effects/QcPortalSparkles.h"
#include "clientcore/entitymeshes/QcBoatRiders.h"
#include "clientcore/entitymeshes/QcEntityCulling.h"
#include "clientcore/entitymeshes/QcEntityMesher.h"
#include "clientcore/entitymeshes/QcSignTextCache.h"
#include "clientcore/entitymeshes/QcSpriteShapes.h"
#include "clientcore/entitymeshes/QcTethers.h"
#include "clientcore/figures/QcCapeTracker.h"
#include "clientcore/maps/QcFramedMapAtlas.h"
#include "common/geometry/QcBlockPos.h"
#include "common/inventory/QcEquipment.h"
#include "common/physics/QcPhysics.h"

#include <QElapsedTimer>
#include <QString>

#include <memory>
#include <optional>
#include <utility>

struct QcClientEntity;
class QcClientWorld;
class QcContentRegistry;
class QcSettingsController;
class QcTextureAtlas;
struct QcSessionParts;

// Builds the entity meshes of one frame from the running session: creatures, armour stands, carts
// with their load, boats, drops, projectiles, flames, lit explosives, the puffs of explosions and ink, beacon beams, the local
// player seen from outside and the
// first-person arm, with their capes and the light they stand in. Hands nothing to the view; that
// is QcRenderBridge's part. Lives in the GUI thread.
class QcEntityFrameBuilder
{
public:
    QcEntityFrameBuilder(const QcSessionParts &parts, const QcSettingsController &settings);

    // Texture atlas of the running world's content; without one no entities are built. A new atlas
    // drops the sign texts cut from the old one.
    // `renderTable`: the block render table built from it, for falling and sliding blocks.
    void setAtlas(std::shared_ptr<const QcTextureAtlas> atlas, std::shared_ptr<const QcBlockRenderTable> renderTable)
    {
        m_atlas = std::move(atlas);
        m_renderTable = std::move(renderTable);
        m_signTexts.clear();
        m_mapColoursStale = true;
    }
    // Test hook: freezes the local player's pose for screenshots (QcForcedPose); the cape then rests
    // on its target for that movement.
    void setForcedPose(const QString &pose) { m_forcedPose.set(pose); }
    // The camera flight of this frame (decision E-1294): the local figure flies its track.
    void setFlight(const std::optional<QcFlightPlayback::View> &flight) { m_flight = flight; }
    // The camera flight of this frame; none without one.
    const std::optional<QcFlightPlayback::View> &flight() const { return m_flight; }

    // The local player's pose at `alpha` between the last two ticks, or the forced pose.
    QcEntityPose localPose(double alpha) const;
    // The pose of a mirrored creature or player, with the walk of the screenshot hook.
    QcEntityPose creaturePose(const QcClientEntity &entity, double alpha) const;
    // The pose the screenshot hook forces (`--pose`; none set: the real one).
    const QcForcedPose &forcedPose() const { return m_forcedPose; }
    // Creatures, dropped items, falling blocks and, seen from outside, the player; null without an
    // atlas. The maps in item frames go into a mesh of their own (framedMaps()). Animated textures
    // (flames on burning bodies) show their frame at `animationTicks` (QcWorldView::animationTicks,
    // decision E-919), in step with the blocks.
    [[nodiscard]] std::shared_ptr<QcEntityMesh> buildEntities(double alpha, QcCameraMode mode, double animationTicks);
    // The maps in item frames of the last buildEntities, drawn with the framed-map texture
    // (decision E-809); null before the first.
    [[nodiscard]] std::shared_ptr<QcEntityMesh> framedMaps() const { return m_framedMapMesh; }
    // The tiles of the framed-map texture the framed maps' coordinates point into.
    [[nodiscard]] std::shared_ptr<const QList<QcFramedMapAtlas::Tile>> framedMapTiles() const { return m_framedMaps.tiles(); }
    // The beams of the shining beacons of the last buildEntities (decision E-1143): their cores,
    // drawn like entities without sun shadows, and their glows, added without depth; null before
    // the first.
    struct BeamMeshes
    {
        std::shared_ptr<QcEntityMesh> core;
        std::shared_ptr<QcEntityMesh> glow;
    };
    [[nodiscard]] const BeamMeshes &beams() const { return m_beams; }
    // The first-person arm with the held item at `eye`; null without an atlas or while dead.
    // Animated textures show their frame at `animationTicks`, as in buildEntities.
    [[nodiscard]] std::shared_ptr<QcEntityMesh> buildHand(double alpha, const QcVec3 &eye, double animationTicks) const;

private:
    // A lit explosive flashes every this many ticks and swells in its last ticks (decision E-604).
    static constexpr int primedFlashTicks = 5;
    static constexpr int primedSwellTicks = 10;

    // What every entity of one frame is drawn with.
    struct EntityFrame
    {
        const QcContentRegistry &content;
        const QcClientWorld &world;
        const QcEntityMesher::UvLookup &uv;
        double alpha = 0.0;
        // The animations' time (QcWorldMirror::animationSeconds, decision E-962), not the time of day.
        double seconds = 0.0;
    };

    // One entity of the session's list, by its kind.
    void appendEntity(QcEntityMesh &mesh, const QcClientEntity &entity, const EntityFrame &frame);
    // A creature; `scale` shrinks it about its feet (the small creature in a spawner).
    void appendCreature(QcEntityMesh &mesh, const QcClientEntity &entity, const EntityFrame &frame, double scale = 1.0);
    // A creature of static boxes in `pose` at `placement`: walking legs, sitting, tentacles and tilt
    // of a pulsing swimmer (decision E-974); the plain player figure for a look that did not load.
    void appendBoxCreature(QcEntityMesh &mesh, const QcClientEntity &entity, const QcEntityMesher::Placement &placement, const EntityFrame &frame,
                           const QcEntityPose &pose);
    // QcEntityFrameSpawners.cpp: the small creature in each monster spawner near the player,
    // turning while the spawner works (decisions E-520, E-1451).
    void appendSpawners(QcEntityMesh &mesh, const EntityFrame &frame);
    // The text on the signs near the player (decision E-766).
    void appendSigns(QcEntityMesh &mesh, const EntityFrame &frame);
    // The items lying on the campfires near the player and the smoke rising from them (decision E-772).
    void appendCampfires(QcEntityMesh &mesh, const EntityFrame &frame);
    // The specks around the lit portals near the player (decision E-1022).
    void appendPortalSparkles(QcEntityMesh &mesh, const EntityFrame &frame);
    // The floating books and flying runes of the enchanting tables near the player that may show
    // within `planes` (decision E-884).
    void appendEnchantingTables(QcEntityMesh &mesh, const EntityFrame &frame, const std::optional<QcEntityCulling::ViewPlanes> &planes);
    // QcEntityFrameBeams.cpp: the beams of the shining beacons that may show within `planes`
    // (decision E-1143).
    [[nodiscard]] BeamMeshes buildBeams(const EntityFrame &frame, const std::optional<QcEntityCulling::ViewPlanes> &planes) const;
    // The maps in item frames (decision E-806), their tiles given nearest to the camera first
    // (decision E-809).
    [[nodiscard]] std::shared_ptr<QcEntityMesh> buildFramedMaps(const EntityFrame &frame);
    // The origin of the frame's entity meshes: the block of the camera (QcEntityMesh::origin).
    [[nodiscard]] QcVec3 meshOrigin() const;
    // A falling or moving block or a lit explosive, drawn as its block.
    void appendBlockEntity(QcEntityMesh &mesh, const QcClientEntity &entity, const EntityFrame &frame);
    // QcEntityFramePuffs.cpp: the puffs of flash and smoke of explosions and the clouds of ink of
    // hurt squids (decision E-974) at the client tick `ticks` (with its fraction).
    void appendExplosions(QcEntityMesh &mesh, const EntityFrame &frame, double ticks);
    void appendInk(QcEntityMesh &mesh, const EntityFrame &frame, double ticks);
    // A puff of smoke, fire or ink drawn as the cube `look` around its middle (decision E-975).
    static void appendPuff(QcEntityMesh &mesh, const QcEntityMesher::ItemLook &look, const QcEffectPuff &puff, QcEntityLight light,
                           const QcEntityMesher::UvLookup &uv);
    void appendLocalPlayer(QcEntityMesh &mesh, const EntityFrame &frame);
    // Flames around a burning body of `width` and `height` standing at `feet` (decision E-393).
    static void appendFlames(QcEntityMesh &mesh, const EntityFrame &frame, const QcVec3 &feet, QcPhysics::BodySize body);
    // A boat of planks of its wood with its paddles, bobbing while it floats (decision E-920).
    void appendBoat(QcEntityMesh &mesh, const QcClientEntity &entity, const EntityFrame &frame) const;
    // The boat `boatId` as drawn when the local player drives it (from the prediction); none for
    // any other boat.
    [[nodiscard]] std::optional<QcBoatRiders::Drawn> ownBoat(quint32 boatId, double alpha, double seconds) const;
    // The block a container or hopper cart carries, inside the cart standing at `position`.
    void appendCartLoad(QcEntityMesh &mesh, const QcClientEntity &entity, const EntityFrame &frame, const QcVec3 &position) const;
    // An armour stand in its pose with what it wears and holds (decision E-238).
    void appendStand(QcEntityMesh &mesh, const QcClientEntity &entity, const QcEntityMesher::Placement &placement, const EntityFrame &frame) const;
    // How the local player moves for the cape: its velocity, or the forced pose's movement.
    QcCapeDrive localCapeDrive(const QcEntityPose &pose) const;
    // What the local player wears, with the first wings of `content` on his back while a scenery
    // flight asks for them (decision E-1668).
    [[nodiscard]] QcEquipment localEquipment(const QcContentRegistry &content);
    // The first wings (glider) of `content`, which a figure of a scenery flight wears (decision
    // E-1668); none without such an item.
    [[nodiscard]] std::optional<QcItemId> wingsItem(const QcContentRegistry &content);
    // Seconds since the previous frame's capes (at most QcCapeSwing::maxAdvance).
    double capeFrameSeconds();
    // Share of sky light at a position (0.35 under a roof, 1 in the open); a cheap stand-in for
    // sampling the meshes' sky light.
    static float skyExposure(const QcClientWorld &world, QcBlockPos pos);
    // Entities under a roof are dimmed by skyExposure().
    QcEntityLight entityLight(const QcClientWorld &world, const QcVec3 &position) const;
    // Block light (0..1) of entities and the hand at a position, as the meshes show it.
    float blockLightAt(QcBlockPos pos) const;
    QcEntityMesher::ModelLook playerLook(const QcAppearance &appearance) const;
    // What a hand holds: a sprite with its shape (decision E-831).
    [[nodiscard]] std::optional<QcEntityMesher::ItemLook> heldLook(QcItemId item, double drawProgress = -1.0) const;
    // What another player, a creature or a stand holds: heldLook() glinting as the server tells
    // (QcClientEntity::heldGlints, decision E-1275).
    [[nodiscard]] std::optional<QcEntityMesher::ItemLook> heldBy(const QcClientEntity &entity, double drawProgress = -1.0) const;

    const QcSessionParts &m_parts;
    const QcSettingsController &m_settings;
    std::shared_ptr<const QcTextureAtlas> m_atlas;
    std::shared_ptr<const QcBlockRenderTable> m_renderTable;
    // A cache: the shapes of held and dropped sprites, cut from the atlas on first use (decision E-831). GUI
    // thread only: frames are built there, and the cache is not locked.
    mutable QcSpriteShapes m_spriteShapes;
    QcForcedPose m_forcedPose;
    std::optional<QcFlightPlayback::View> m_flight;
    // Cape swings of the drawn figures and the clock that advances them (decision E-240).
    QcCapeTracker m_capes;
    // The other players on boats' driver seats this frame, by player id (QcBoatRiders::seats).
    QHash<quint32, QcBoatRiders::Seat> m_boatSeats;
    // The legs of the box creatures (decision E-888), found once per model.
    QcBoxLegsCache m_legs;
    // Text quads of the signs, rebuilt only when a sign changes (decision E-766).
    QcSignTextCache m_signTexts;
    QcCampfireSmoke m_smoke;
    QcPortalSparkles m_sparkles;
    QcEnchantingAura m_aura;
    // Which parent each child of a family is tied to, kept from frame to frame (decision E-839).
    QcTethers m_tethers;
    // The pictures of the framed maps, kept from frame to frame, and the mesh of their quads.
    QcFramedMapAtlas m_framedMaps;
    std::shared_ptr<QcEntityMesh> m_framedMapMesh;
    BeamMeshes m_beams;
    // The map colours come from the atlas; true until worked out for the current one.
    bool m_mapColoursStale = true;
    QElapsedTimer m_capeClock;
    // The wings item of the content it was looked up in (wingsItem()).
    struct WingsItem
    {
        const QcContentRegistry *content = nullptr;
        std::optional<QcItemId> item;
    };
    WingsItem m_wings; // NOLINT(qc-member-access): read and written only in wingsItem()
    // Vertex and index count of the last entity mesh.
    std::pair<qsizetype, qsizetype> m_entityMeshSize;
};
