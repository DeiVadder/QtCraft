// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/rendering/QcEntityFrameBuilder.h"

#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "clientcore/camera/QcRenderOrigin.h"
#include "clientcore/entitymeshes/QcBoatModel.h"
#include "clientcore/entitymeshes/QcEnchantingMesher.h"
#include "clientcore/entitymeshes/QcEntityCulling.h"
#include "clientcore/entitymeshes/QcHangingMesher.h"
#include "clientcore/entitymeshes/QcMeshRotation.h"
#include "clientcore/entitymeshes/QcProjectileMesher.h"
#include "clientcore/entitymeshes/QcTetherMesher.h"
#include "clientcore/figures/QcFigureLook.h"
#include "clientcore/figures/QcSwimmerPose.h"
#include "clientcore/maps/QcMapColors.h"
#include "clientcore/meshing/QcMeshScheduler.h"
#include "clientcore/session/QcClientSession.h"
#include "clientcore/textures/QcTextureAtlas.h"
#include "common/gameplay/QcEffectRules.h"
#include "common/world/QcLightVolume.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

// Server ticks a jaw takes to open (decision E-1237).
constexpr double gapeTicks = 4.0;

QcVec3 lerp(const QcVec3 &a, const QcVec3 &b, double t)
{
    return a + (b - a) * t;
}

double lerpYaw(float from, float to, double t)
{
    const float delta = std::fmod(to - from + 540.0f, 360.0f) - 180.0f;
    return static_cast<double>(from + delta * static_cast<float>(t));
}

// Glowing creatures pulse slowly, each in its own rhythm (`phase`); at full glow they are drawn
// brighter than any lit surface (the shader multiplies, so values above 1 shine).
QcEntityLight glowingLight(QcEntityLight light, const QcMobDefinition &mob, double phase, double seconds)
{
    constexpr double emission = 1.8;
    const double pulse = 0.75 + 0.25 * std::sin(seconds * 2.2 + phase);
    const float glow = static_cast<float>(emission * pulse * mob.glow / static_cast<double>(QcMobDefinition::maxGlow));
    return QcEntityLight(light.sky, std::max(light.block, glow));
}

// The highest y of `column` whose block holds back sky light, -1 for none: glass and other blocks
// with a lightOpacity of 0 let the sky through, so a creature in a glass pen is not in shade.
int highestShading(const QcChunk &chunk, const QcContentRegistry &content, QcBlockPos column)
{
    int y = chunk.highestNonAir(column.localX(), column.localZ());
    for (; y >= 0; --y) {
        const QcBlockId block = chunk.block(column.localX(), y, column.localZ());
        if (block != qcAirBlockId && (!content.isValidBlock(block) || content.block(block).lightOpacity > 0)) {
            return y;
        }
    }
    return y;
}

} // namespace

QcEntityFrameBuilder::QcEntityFrameBuilder(const QcSessionParts &parts, const QcSettingsController &settings)
    : m_parts(parts)
    , m_settings(settings)
{
}

float QcEntityFrameBuilder::blockLightAt(QcBlockPos pos) const
{
    return static_cast<float>(m_parts.meshes->blockLight(pos)) / static_cast<float>(QcLightVolume::maxLevel);
}

std::optional<QcEntityMesher::ItemLook> QcEntityFrameBuilder::heldLook(QcItemId item, double drawProgress) const
{
    const auto content = m_parts.session->content();
    return content ? QcFigureLook::heldAtDraw(*content, item, drawProgress, m_spriteShapes, m_atlas) : std::nullopt;
}

std::optional<QcEntityMesher::ItemLook> QcEntityFrameBuilder::heldBy(const QcClientEntity &entity, double drawProgress) const
{
    std::optional<QcEntityMesher::ItemLook> look = heldLook(entity.held, drawProgress);
    // The client knows only the item of others; whether its stack is enchanted comes along.
    if (look && entity.heldGlints) {
        look->glint = true;
    }
    return look;
}

QcEntityMesher::ModelLook QcEntityFrameBuilder::playerLook(const QcAppearance &appearance) const
{
    return QcFigureLook::player(*m_parts.session->content(), appearance);
}

QcEntityPose QcEntityFrameBuilder::creaturePose(const QcClientEntity &entity, double alpha) const
{
    return m_forcedPose.creature(QcLocalAnimation::poseOf(entity, alpha, m_parts.session->content().get()));
}

QcEntityPose QcEntityFrameBuilder::localPose(double alpha) const
{
    // Screenshot hook: a fixed moment of an animation, independent of the real movement; on a
    // camera flight the figure glides along the track (decisions E-1294, E-1297).
    const QcEntityPose pose = m_forcedPose.local(m_parts.session->localPose(alpha));
    return flight() ? QcFlightPlayback::figurePose(pose, *flight()) : pose;
}

float QcEntityFrameBuilder::skyExposure(const QcClientWorld &world, QcBlockPos pos)
{
    // Share of the 3 x 3 columns around `pos` open to the sky: light fades gradually under the
    // edge of a roof or a tree instead of switching.
    constexpr float covered = 0.35f;
    int open = 0;
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dz = -1; dz <= 1; ++dz) {
            const QcBlockPos column = pos.offset(dx, 0, dz);
            const std::shared_ptr<const QcChunk> chunk = world.chunk(column.chunk());
            open += !chunk || highestShading(*chunk, world.content(), column) < pos.y ? 1 : 0;
        }
    }
    return covered + (1.0f - covered) * static_cast<float>(open) / 9.0f;
}

QcEntityLight QcEntityFrameBuilder::entityLight(const QcClientWorld &world, const QcVec3 &position) const
{
    const QcBlockPos feet{static_cast<int>(std::floor(position.x)), static_cast<int>(std::floor(position.y)), static_cast<int>(std::floor(position.z))};
    return QcEntityLight(skyExposure(world, feet.offset(0, 1, 0)), blockLightAt(feet.offset(0, 1, 0)));
}

QcCapeDrive QcEntityFrameBuilder::localCapeDrive(const QcEntityPose &pose) const
{
    const QcClientSession &session = *m_parts.session;
    const double yaw = flight() ? flight()->heading : static_cast<double>(session.intent().yaw);
    if (!m_forcedPose.isSet()) {
        return QcCapeDrive::from(flight() ? flight()->sample.velocity : session.playerMotion().velocity, yaw, pose);
    }
    return m_forcedPose.capeDrive(pose, yaw);
}

double QcEntityFrameBuilder::capeFrameSeconds()
{
    const double seconds = m_capeClock.isValid() ? static_cast<double>(m_capeClock.restart()) / 1000.0 : 0.0;
    if (!m_capeClock.isValid()) {
        m_capeClock.start();
    }
    return std::min(seconds, QcCapeSwing::maxAdvance);
}

void QcEntityFrameBuilder::appendCreature(QcEntityMesh &mesh, const QcClientEntity &entity, const EntityFrame &frame, double scale)
{
    const QcMobDefinition *creature = entity.creature(frame.content);
    const QcVec3 position = lerp(entity.previousPosition, entity.position, frame.alpha);
    // Red while hurt and while dying, as in the reference (decision E-971).
    QcEntityMesher::Placement placement{position, lerpYaw(entity.previousYaw, entity.yaw, frame.alpha), entityLight(frame.world, position),
                                        entity.hurtTicks > 0 || entity.deathTicks >= 0};
    placement.scale = scale;
    if ((entity.flags & QcMsg::Young) != 0) {
        placement.scale *= QcMsg::youngScale;
    }
    if (creature && creature->glow > 0) {
        placement.light = glowingLight(placement.light, *creature, static_cast<double>(entity.id % 97), frame.seconds);
    }
    if ((entity.flags & QcMsg::Burning) != 0) {
        const QcPhysics::BodySize body = creature ? QcPhysics::BodySize{creature->width, creature->height}
                                                  : QcPhysics::BodySize{QcPhysics::playerWidth, QcPhysics::playerHeight};
        appendFlames(mesh, frame, position, {body.width * placement.scale, body.height * placement.scale});
    }

    if (entity.isArmourStand()) {
        appendStand(mesh, entity, placement, frame);
        return;
    }

    QcEntityPose pose = creaturePose(entity, frame.alpha);
    if (const auto seat = m_boatSeats.constFind(entity.id); seat != m_boatSeats.constEnd()) {
        // On a boat's driver seat, facing the boat's way with the hands on the paddles.
        const QcBoatRiders::Seated seated = QcBoatRiders::seated(pose, *seat, placement.yaw);
        pose = seated.pose;
        placement.position = seated.feet;
        placement.yaw = seated.yaw;
    }
    QcEntityMesher::ModelLook look;
    if (creature && creature->villager) {
        // Villagers wear the look the server gave them (decision E-411).
        look = playerLook(entity.appearance);
        look.scale = creature->height / QcEntityMesher::modelHeight * placement.scale;
    } else if (creature && !creature->skeleton.isEmpty()) {
        const QcMobDefinition &definition = *creature;
        look.model = frame.content.assets().model(definition.skeleton);
        look.outfit = frame.content.assets().appearance(definition.outfit);
        look.scale = definition.height / QcEntityMesher::modelHeight * placement.scale;
        look.cape = QcFigureLook::cape(frame.content, definition.cape);
        pose.armsForward = definition.armsForward;
    } else if (!creature) {
        look = playerLook(entity.appearance);
    }
    if (!look.isValid()) {
        appendBoxCreature(mesh, entity, placement, frame, pose);
        return;
    }

    QcAnimator::BodyPose body = QcAnimator::animateBody(pose, frame.seconds);
    if (look.cape) {
        // The last tick's move gives the velocity; between ticks the entity glides on.
        const QcVec3 velocity = (entity.position - entity.previousPosition) * QcPhysics::tickRate;
        const QcCapeSwing::Angles cape = m_capes.advance(entity.id, QcCapeDrive::from(velocity, placement.yaw, pose));
        body.capeLift = cape.lift;
        body.capeSway = cape.sway;
    }
    const std::optional<QcEntityMesher::ItemLook> held = heldBy(entity, pose.drawProgress);
    const QcFigureLook::Dressed dressed = QcFigureLook::armour(frame.content, entity.equipment, std::move(look));
    const bool invisible = (entity.flags & QcMsg::Invisible) != 0;
    QcEntityMesher::appendModel(mesh, {dressed.look, held ? &*held : nullptr, &dressed.armour, 0, invisible}, body, placement, frame.uv);
}

void QcEntityFrameBuilder::appendBoxCreature(QcEntityMesh &mesh, const QcClientEntity &entity, const QcEntityMesher::Placement &placement,
                                             const EntityFrame &frame, const QcEntityPose &pose)
{
    if ((entity.flags & QcMsg::Invisible) != 0) {
        return;
    }

    // A skeleton or outfit that did not load: the mob's own boxes, else the plain player figure.
    const QcMobDefinition *creature = entity.creature(frame.content);
    const bool ownParts = creature && !creature->parts.isEmpty();
    const QList<QcMobPart> &boxes = ownParts ? creature->parts : QcEntityMesher::playerParts();
    const bool sitting = QcMsg::poseOf(entity.flags) == QcPose::Sitting;
    // A rider (cart, boat) keeps its legs still; the legs are looked up only while it walks. A
    // creature that swims in pulses moves its tentacles instead (decision E-974).
    const double speed = pose.riding ? 0.0 : pose.speed;
    const bool pulses = ownParts && creature->pulse;
    const QcBoxLegs *legs = !sitting && !pulses && speed > 0.0 ? &m_legs.of(boxes) : nullptr;
    const QcSwimmerPose::Look swum = pulses ? QcSwimmerPose::of(*creature, entity, frame.alpha, frame.seconds, m_forcedPose.pulse()) : QcSwimmerPose::Look{};
    const float pitch = std::lerp(entity.previousPitch, entity.pitch, static_cast<float>(frame.alpha));
    QcEntityMesher::PartLook look{sitting, (entity.flags & QcMsg::Saddled) != 0, entity.appearance, pose.walkDistance, speed, legs, swum.tilt, swum.height, swum.spread, frame.seconds,
                                  (entity.flags & QcMsg::Armoured) != 0, QcMsg::shellOpenAt(pitch)};
    // A creature with joints settles on its perch and opens its jaw (decision E-1237).
    if (ownParts && !creature->joints.isEmpty()) {
        look.joints = &creature->joints;
        look.perched = QcMsg::perchedAt(pitch);
        look.gape = (entity.flags & QcMsg::Gaping) != 0 ? std::clamp((entity.drawTicks + frame.alpha) / gapeTicks, 0.0, 1.0) : 0.0;
    }
    QcEntityMesher::appendParts(mesh, boxes, placement, frame.uv, look);
}

void QcEntityFrameBuilder::appendBlockEntity(QcEntityMesh &mesh, const QcClientEntity &entity, const EntityFrame &frame)
{
    const QcVec3 position = lerp(entity.previousPosition, entity.position, frame.alpha);
    QcEntityMesher::BlockPlacement placement{position};
    QcEntityLight light = entityLight(frame.world, position);
    // A lit explosive flashes white every few ticks and swells in its last ticks (decision E-604).
    if (entity.isPrimedExplosive()) {
        const int fuse = static_cast<int>(entity.health);
        if ((fuse / primedFlashTicks) % 2 == 0) {
            light = QcEntityLight(1.0f, 1.0f);
        }
        if (fuse < primedSwellTicks) {
            placement.size *= 1.0 + 0.2 * (1.0 - static_cast<double>(fuse) / primedSwellTicks);
        }
    }
    // The block is drawn as the world draws it: a shape keeps its boxes, its rotation and its
    // texture cut-outs while it falls or slides (a piston's head with plate and rod, an anvil;
    // decision E-885).
    const QList<QcBlockRenderTable::Quad> quads = m_renderTable ? QcBlockRenderTable::drawnQuads(m_renderTable->entry(entity.block)) : QList<QcBlockRenderTable::Quad>{};
    if (!quads.isEmpty()) {
        QcEntityMesher::appendBlockQuads(mesh, quads, placement, light);
        return;
    }
    QcEntityMesher::ItemLook look;
    look.cube = true;
    look.faces = frame.content.block(entity.block).faceTextures;
    QcEntityMesher::appendBlock(mesh, look, placement, light, frame.uv);
}

void QcEntityFrameBuilder::appendSpawners(QcEntityMesh &mesh, const EntityFrame &frame)
{
    // Only spawners this near are drawn: the creature is small, and a world may hold many.
    constexpr double drawDistance = 48.0;
    // The creature fits into this much of the cage and turns this many degrees a second.
    constexpr double fit = 0.55;
    constexpr double turnSpeed = 120.0;

    const QcClientSession &session = *m_parts.session;
    const QcVec3 viewer = session.playerMotion().position;
    const QHash<QcBlockPos, int> &spawners = session.worldMirror().extras().spawners();
    for (auto it = spawners.cbegin(); it != spawners.cend(); ++it) {
        const QcBlockPos pos = it.key();
        const QcVec3 feet{pos.x + 0.5, pos.y + 0.18, pos.z + 0.5};
        const QcCreatureKindId type{it.value()};
        if (!frame.content.mobs().contains(type) || (feet - viewer).length() > drawDistance) {
            continue;
        }
        const QcMobDefinition &kind = frame.content.mobs()[type];
        QcClientEntity shown;
        // An id no entity of the server has (the capes follow entities by id).
        shown.id = 0xff000000u | (static_cast<quint32>(qHash(pos)) & 0x00ffffffu);
        shown.kind = QcEntityKind::Creature;
        shown.creatureType = type;
        shown.position = feet;
        shown.previousPosition = feet;
        shown.yaw = static_cast<float>(std::fmod(frame.seconds * turnSpeed + (pos.x * 37 + pos.z * 11) % 360, 360.0));
        shown.previousYaw = shown.yaw;
        appendCreature(mesh, shown, frame, std::min(1.0, fit / std::max({kind.height, kind.width, 0.1})));
    }
}

void QcEntityFrameBuilder::appendSigns(QcEntityMesh &mesh, const EntityFrame &frame)
{
    // Text farther away is too small to read; a world may hold many signs.
    constexpr double drawDistance = 32.0;

    const QcChunkExtras &extras = m_parts.session->worldMirror().extras();
    m_signTexts.setSigns(extras.signs(), extras.signGeneration());
    const QList<QcBlockPos> near = m_signTexts.signsNear(m_parts.session->playerMotion().position, drawDistance);
    for (const QcBlockPos pos : near) {
        const std::optional<QcBlockId> block = frame.world.blockAt(pos);
        if (!block) {
            continue;
        }
        // The text lies inside the sign's cell, so it has the light of the cell's middle.
        const QcEntityLight light = entityLight(frame.world, {pos.x + 0.5, pos.y + 0.5, pos.z + 0.5});
        // The quads lie relative to the sign's corner; the corner relative to the mesh's origin.
        const QcEntityVertex corner = mesh.vertexAt(QcRenderOrigin::toVec3(pos));
        for (QcSignTextMesher::Quad quad : m_signTexts.quads(pos, *block, light, frame.content, frame.uv)) {
            for (QcEntityVertex &vertex : quad) {
                vertex.x += corner.x;
                vertex.y += corner.y;
                vertex.z += corner.z;
            }
            mesh.addQuad(quad);
        }
    }
}

void QcEntityFrameBuilder::appendCampfires(QcEntityMesh &mesh, const EntityFrame &frame)
{
    // Items lie on the logs, one on each side, turned towards the middle.
    constexpr double drawDistance = 48.0;
    constexpr double top = 7.0 / 16.0;
    constexpr double offset = 0.22;
    static constexpr std::array<std::pair<double, double>, 4> places{{{-offset, -offset}, {offset, -offset}, {offset, offset}, {-offset, offset}}};

    const QcClientSession &session = *m_parts.session;
    const QcVec3 viewer = session.playerMotion().position;
    const QHash<QcBlockPos, QList<quint32>> &campfires = session.worldMirror().extras().campfires();
    for (auto it = campfires.cbegin(); it != campfires.cend(); ++it) {
        const QcBlockPos pos = it.key();
        const QcVec3 centre{pos.x + 0.5, pos.y + top, pos.z + 0.5};
        if ((centre - viewer).length() > drawDistance) {
            continue;
        }
        for (qsizetype slot = 0; slot < std::min<qsizetype>(it->size(), static_cast<qsizetype>(places.size())); ++slot) {
            const QcItemId item = it->at(slot);
            if (!frame.content.isValidItem(item)) {
                continue;
            }
            const auto [dx, dz] = places[static_cast<std::size_t>(slot)];
            const QcEntityMesher::LyingPlacement placement{centre + QcVec3{dx, 0.0, dz}, 45.0 + 90.0 * static_cast<double>(slot),
                entityLight(frame.world, centre)};
            QcEntityMesher::appendLyingItem(mesh, QcFigureLook::item(frame.content, item), placement, frame.uv);
        }
    }

    QcEntityMesher::ItemLook smoke;
    smoke.cube = true;
    smoke.faces.fill(QString::fromLatin1(QcExplosionEffects::smokeTexture));
    m_smoke.refresh(frame.world, viewer, session.tickCount());
    for (const QcBlockPos &campfire : m_smoke.campfires()) {
        const QList<QcEffectPuff> puffs = QcCampfireSmoke::puffsOf(campfire, frame.seconds);
        for (const QcEffectPuff &puff : puffs) {
            appendPuff(mesh, smoke, puff, entityLight(frame.world, puff.position), frame.uv);
        }
    }
}

void QcEntityFrameBuilder::appendPortalSparkles(QcEntityMesh &mesh, const EntityFrame &frame)
{
    const QcClientSession &session = *m_parts.session;
    m_sparkles.refresh(frame.world, session.playerMotion().position, session.tickCount());
    for (const QcBlockPos &pos : m_sparkles.blocks()) {
        const std::optional<QcBlockId> block = frame.world.blockAt(pos);
        if (!block || !frame.content.isValidBlock(*block)) {
            continue;
        }
        // The specks glow in the portal's own texture.
        QcEntityMesher::ItemLook speck;
        speck.cube = true;
        speck.faces.fill(frame.content.block(*block).texture(QcBlockFace::Up));
        constexpr QcEntityLight light{0.0f, 1.0f};
        const QList<QcEffectPuff> specks = QcPortalSparkles::specksOf(pos, frame.seconds);
        for (const QcEffectPuff &puff : specks) {
            appendPuff(mesh, speck, puff, light, frame.uv);
        }
    }
}

void QcEntityFrameBuilder::appendEnchantingTables(QcEntityMesh &mesh, const EntityFrame &frame, const std::optional<QcEntityCulling::ViewPlanes> &planes)
{
    // Book and runes stay within this distance of the table's middle (the shelves are two blocks away).
    constexpr double reach = 2.5;

    const QcClientSession &session = *m_parts.session;
    const QcVec3 eye = session.playerMotion().position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0};
    // The book and the runes face the camera, which in third person is not at the player's eye.
    const QcVec3 viewer = m_parts.view ? m_parts.view->camera().position : eye;
    m_aura.refresh(frame.world, eye, session.tickCount());
    for (const QcEnchantingAura::Table &table : m_aura.tables()) {
        const QcVec3 middle{table.pos.x + 0.5, table.pos.y + 1.0, table.pos.z + 0.5};
        if (!QcEntityCulling::mayBeSeen(planes, {middle - QcVec3{reach, reach, reach}, middle + QcVec3{reach, reach, reach}})) {
            continue;
        }
        const QcEnchantingAura::Book pose = QcEnchantingAura::bookOf(table.pos, viewer, frame.seconds);
        QcEnchantingMesher::appendBook(mesh, pose, entityLight(frame.world, pose.spine), frame.uv);
        for (const QcEnchantingAura::Rune &rune : m_aura.runesOf(table, frame.seconds)) {
            QcEnchantingMesher::appendRune(mesh, rune, viewer, frame.uv);
        }
    }
}

void QcEntityFrameBuilder::appendStand(QcEntityMesh &mesh, const QcClientEntity &entity, const QcEntityMesher::Placement &placement,
                                 const EntityFrame &frame) const
{
    QcEntityMesher::ModelLook look = QcFigureLook::stand(frame.content, entity.stand);
    if (!look.isValid()) {
        return;
    }

    look.cape = QcFigureLook::cape(frame.content, entity.appearance.cape);
    const std::optional<QcEntityMesher::ItemLook> held = entity.stand.arms ? heldBy(entity) : std::nullopt;
    const QcFigureLook::Dressed dressed = QcFigureLook::standArmour(frame.content, entity.equipment, std::move(look));
    QcEntityMesher::appendModel(mesh, {dressed.look, held ? &*held : nullptr, &dressed.armour, QcFigureLook::standHiddenBones(entity.stand)},
                                QcFigureLook::standBody(entity.stand, frame.seconds), placement, frame.uv);
}

void QcEntityFrameBuilder::appendCartLoad(QcEntityMesh &mesh, const QcClientEntity &entity, const EntityFrame &frame, const QcVec3 &position) const
{
    const std::optional<QcBlockId> block = entity.cartBlock(frame.content);
    const std::optional<QcItemId> item = block ? frame.content.itemId(frame.content.block(*block).name) : std::nullopt;
    if (!item) {
        return;
    }
    // A block of 0.7 m standing on the floor of the cart.
    constexpr double size = 0.7;
    const QcVec3 floor = position + QcVec3{0.0, 0.18, 0.0};
    QcEntityMesher::appendBlock(mesh, QcFigureLook::item(frame.content, *item), {floor, size}, entityLight(frame.world, floor), frame.uv);
}

void QcEntityFrameBuilder::appendLocalPlayer(QcEntityMesh &mesh, const EntityFrame &frame)
{
    const QcClientSession &session = *m_parts.session;
    const QcItemStack &selected = session.inventory().selectedStack();
    QcEntityPose pose = localPose(frame.alpha);
    const std::optional<QcEntityMesher::ItemLook> held = QcFigureLook::glinting(heldLook(selected.isEmpty() ? qcNoItem : selected.item, pose.drawProgress), selected);
    const QcFigureLook::Dressed dressed = QcFigureLook::armour(frame.content, session.inventoryMirror().equipment(), playerLook(m_settings.character()->appearance()));
    QcVec3 feet = flight() ? flight()->feet : lerp(session.prediction().previousMotion().position, session.playerMotion().position, frame.alpha);
    double yaw = flight() ? flight()->heading : static_cast<double>(session.intent().yaw);
    if (const std::optional<QcBoatRiders::Drawn> boat = ownBoat(session.prediction().riding().vehicle(), frame.alpha, frame.seconds)) {
        // Driving: on the seat of the boat as drawn, facing its way, the head following the view.
        const QcBoatRiders::Seated seated = QcBoatRiders::seated(pose, QcBoatRiders::seatIn(session.prediction().riding().vehicle(), *boat), yaw);
        pose = seated.pose;
        feet = seated.feet;
        yaw = seated.yaw;
    }

    QcAnimator::BodyPose body = QcAnimator::animateBody(pose, frame.seconds);
    if (dressed.look.cape) {
        const QcCapeDrive drive = localCapeDrive(pose);
        QcCapeSwing::Angles cape = m_capes.advance(QcCapeTracker::localPlayer, drive);
        if (m_forcedPose.isSet()) {
            // Screenshots show the cape at rest on its target for the forced movement.
            cape = QcCapeSwing::target(drive, frame.seconds);
        }
        body.capeLift = cape.lift;
        body.capeSway = cape.sway;
    }
    const bool invisible = QcEffectRules::invisible(frame.content, session.vitals().effects());
    QcEntityMesher::appendModel(mesh, {dressed.look, held ? &*held : nullptr, &dressed.armour, 0, invisible}, body,
                                {feet, yaw, entityLight(frame.world, feet), pose.hurtProgress >= 0.0}, frame.uv);
    if (session.vitals().burning()) {
        appendFlames(mesh, frame, feet, {QcPhysics::playerWidth, QcPhysics::playerHeight});
    }
}

std::optional<QcBoatRiders::Drawn> QcEntityFrameBuilder::ownBoat(quint32 boatId, double alpha, double seconds) const
{
    // The own boat where the prediction has it (decision E-920), its paddles rowing while the keys
    // paddle or turn.
    const QcPrediction &prediction = m_parts.session->prediction();
    if (!prediction.riding().drivesBoat() || prediction.riding().vehicle() != boatId || !prediction.boat() || !prediction.previousBoat()) {
        return std::nullopt;
    }
    const QcBoatState &now = *prediction.boat();
    const QcBoatState &before = *prediction.previousBoat();
    QcBoatRiders::Drawn boat{lerp(before.motion.position, now.motion.position, alpha), lerpYaw(before.yaw, now.yaw, alpha), -1.0};
    if (now.motion.inWater) {
        boat.position.y += QcBoatModel::bob(seconds, boatId);
    }
    const QcPlayerInput &intent = m_parts.session->intent();
    boat.rowPhase = QcBoatModel::rowPhase(seconds, intent.forward != 0.0f || intent.strafe != 0.0f);
    return boat;
}

void QcEntityFrameBuilder::appendBoat(QcEntityMesh &mesh, const QcClientEntity &entity, const EntityFrame &frame) const
{
    // The others as the mirror shows them, the own one where the prediction has it.
    const QcBoatRiders::Drawn boat = ownBoat(entity.id, frame.alpha, frame.seconds).value_or(QcBoatRiders::drawn(entity, frame.alpha, frame.seconds));
    const QString planks = QcBoatModel::planksOf(frame.content, entity.item.item);
    const QcEntityLight light = entityLight(frame.world, boat.position);
    QcEntityMesher::appendParts(mesh, QcBoatModel::parts(planks), {boat.position, boat.yaw, light, entity.hurtTicks > 0}, frame.uv);

    const QcEntityMesher::Turn turn(boat.yaw);
    const QcBoatModel::Paddle paddle = QcBoatModel::paddleAt(boat.rowPhase);
    for (const QcBoatModel::Side side : QcBoatModel::sides) {
        const auto place = [&](const QcVec3 &corner) { return boat.position + turn(QcBoatModel::partPoint(side, paddle, corner)); };
        QcEntityMesher::appendPlacedParts(mesh, QcBoatModel::paddleParts(planks, side), place, light, frame.uv);
    }
}

void QcEntityFrameBuilder::appendFlames(QcEntityMesh &mesh, const EntityFrame &frame, const QcVec3 &feet, QcPhysics::BodySize body)
{
    if (const std::optional<QcEntityMesher::ItemLook> look = QcFigureLook::flames(frame.content, body.width, body.height)) {
        QcEntityMesher::appendBlock(mesh, *look, {feet, body.height}, 1.0f, frame.uv);
    }
}

void QcEntityFrameBuilder::appendEntity(QcEntityMesh &mesh, const QcClientEntity &entity, const EntityFrame &frame)
{
    const double alpha = frame.alpha;
    const QcEntityMesher::UvLookup &uv = frame.uv;
    if (entity.isItem()) {
        QcEntityMesher::appendItem(mesh, entity, QcFigureLook::glinting(QcFigureLook::dropped(frame.content, entity.item.item, m_spriteShapes, m_atlas), entity.item),
                                   {alpha, frame.seconds, entityLight(frame.world, entity.position)}, uv);
    } else if (entity.isExperienceOrb()) {
        QcEntityMesher::appendOrb(mesh, entity, {alpha, frame.seconds, entityLight(frame.world, entity.position)}, uv);
    } else if (entity.isProjectile()) {
        // A lingering cloud shows as its breath only (QcRenderBridge, decision E-1233).
        if (entity.health > 0.0) {
            return;
        }
        const QcVec3 centre = lerp(entity.previousPosition, entity.position, alpha);
        const QcProjectileMesher::Placement placement{centre, lerpYaw(entity.previousYaw, entity.yaw, alpha),
                                                      entity.previousPitch + (entity.pitch - entity.previousPitch) * alpha,
                                                      entityLight(frame.world, centre)};
        QcProjectileMesher::append(mesh, placement, uv(QcFigureLook::item(frame.content, entity.item.item).sprite));
    } else if (entity.isMinecart()) {
        const QcVec3 position = lerp(entity.previousPosition, entity.position, alpha);
        QcEntityMesher::appendParts(mesh, QcEntityMesher::minecartParts(),
                                    {position, lerpYaw(entity.previousYaw, entity.yaw, alpha), entityLight(frame.world, position), false}, uv);
        appendCartLoad(mesh, entity, frame, position);
    } else if (entity.isBoat()) {
        appendBoat(mesh, entity, frame);
    } else if (entity.isBlockEntity()) {
        appendBlockEntity(mesh, entity, frame);
    } else if (entity.isHanging()) {
        QcHangingMesher::append(mesh, entity, frame.content, entityLight(frame.world, entity.position), uv);
    } else {
        appendCreature(mesh, entity, frame);
    }
}

QcVec3 QcEntityFrameBuilder::meshOrigin() const
{
    // Near the camera (decision E-883): the vertices stay small floats, the renderer places the
    // origin relative to the camera (QcDrawOrigins).
    return QcRenderOrigin::blockNear(m_parts.view ? m_parts.view->camera().position : m_parts.session->playerMotion().position);
}

std::shared_ptr<QcEntityMesh> QcEntityFrameBuilder::buildEntities(double alpha, QcCameraMode mode, double animationTicks)
{
    if (!m_atlas) {
        return nullptr;
    }

    auto mesh = std::make_shared<QcEntityMesh>();
    mesh->origin = meshOrigin();
    // Sized like the previous frame's mesh, so the lists do not grow vertex by vertex.
    mesh->vertices.reserve(m_entityMeshSize.first);
    mesh->indices.reserve(m_entityMeshSize.second);
    const QcClientSession &session = *m_parts.session;
    const QcEntityMesher::UvLookup uv = [this, animationTicks](const QString &texture) { return m_atlas->uvAt(texture, animationTicks); };
    const EntityFrame frame{*session.content(), *session.world(), uv, alpha, session.worldMirror().animationSeconds(alpha)};
    m_capes.beginFrame(capeFrameSeconds(), frame.seconds);
    m_boatSeats = QcBoatRiders::seats(session.entities(), alpha, frame.seconds);
    if (m_mapColoursStale) {
        m_framedMaps.setColours(QcMapColors::ofAtlas(frame.content, *m_atlas));
        m_mapColoursStale = false;
    }

    // Entities outside the view are not built (decision E-862).
    const QcWorldView *view = m_parts.view;
    const std::optional<QcEntityCulling::ViewPlanes> planes =
        view ? QcEntityCulling::viewPlanes(view->camera(), view->width(), view->height()) : std::nullopt;
    for (const QcClientEntity &entity : session.entities()) {
        if (!QcEntityCulling::mayBeSeen(planes, QcEntityCulling::viewBox(entity, frame.content))) {
            continue;
        }
        appendEntity(*mesh, entity, frame);
    }
    for (const QcClientEntity &entity : session.entityMirror().dying()) {
        appendCreature(*mesh, entity, frame);
    }
    // The threads of families glow like their creatures (decision E-839).
    const QList<QcTetherMesher::Thread> threads = m_tethers.threads(session.entities(), session.content(), alpha);
    for (const QcTetherMesher::Thread &thread : threads) {
        const QcEntityLight around = entityLight(frame.world, thread.to);
        QcTetherMesher::append(*mesh, thread, uv(thread.texture), QcEntityLight(around.sky, 1.0f));
    }
    appendSpawners(*mesh, frame);
    appendSigns(*mesh, frame);
    appendCampfires(*mesh, frame);
    appendPortalSparkles(*mesh, frame);
    appendEnchantingTables(*mesh, frame, planes);
    appendExplosions(*mesh, frame, static_cast<double>(session.tickCount()) + alpha);
    appendInk(*mesh, frame, static_cast<double>(session.tickCount()) + alpha);
    // In third person the player sees their own character; a spectator has none (decision E-730).
    if (mode != QcCameraMode::FirstPerson && !session.isDead() && session.gameMode().rules().tangible) {
        appendLocalPlayer(*mesh, frame);
    }
    m_capes.endFrame();

    m_entityMeshSize = {mesh->vertices.size(), mesh->indices.size()};
    m_framedMapMesh = buildFramedMaps(frame);
    m_beams = buildBeams(frame, planes);
    return mesh;
}

std::shared_ptr<QcEntityMesh> QcEntityFrameBuilder::buildFramedMaps(const EntityFrame &frame)
{
    struct Framed
    {
        float distance = 0.0f;
        quint32 id = 0;
        const QcClientEntity *entity = nullptr;
    };
    const QcClientSession &session = *m_parts.session;
    const QcVec3 origin = meshOrigin();
    QList<Framed> framed;
    for (const QcClientEntity &entity : session.entities()) {
        if (const std::optional<quint32> id = QcHangingMesher::framedMap(entity, frame.content)) {
            const QcVec3 offset = entity.hanging.centre() - origin;
            framed.append({static_cast<float>(offset.dot(offset)), *id, &entity});
        }
    }

    // The nearest maps get the tiles (decision E-809).
    std::ranges::sort(framed, {}, &Framed::distance);
    QList<quint32> nearestFirst;
    nearestFirst.reserve(framed.size());
    for (const Framed &each : std::as_const(framed)) {
        nearestFirst.append(each.id);
    }
    const QcClientMaps &maps = session.worldMirror().maps();
    m_framedMaps.beginFrame(nearestFirst, maps);
    auto mesh = std::make_shared<QcEntityMesh>();
    mesh->origin = origin;
    for (const Framed &each : std::as_const(framed)) {
        const QRectF tile = m_framedMaps.place(each.id, maps);
        QcHangingMesher::appendFramedMap(*mesh, each.entity->hanging, tile, entityLight(frame.world, each.entity->position));
    }
    return mesh;
}

std::shared_ptr<QcEntityMesh> QcEntityFrameBuilder::buildHand(double alpha, const QcVec3 &eye, double animationTicks) const
{
    const QcClientSession &session = *m_parts.session;
    if (!m_atlas || session.isDead()) {
        return nullptr;
    }
    // A held filled map takes the hand's place, drawn by the HUD (MapInHand.qml, decision E-805).
    const auto content = session.content();
    const QcItemStack &holding = session.inventory().selectedStack();
    if (content && !holding.isEmpty() && content->isValidItem(holding.item) && content->item(holding.item).map == QcMapItem::Filled) {
        return nullptr;
    }

    auto mesh = std::make_shared<QcEntityMesh>();
    mesh->origin = QcRenderOrigin::blockNear(eye);
    const QcEntityMesher::UvLookup uv = [this, animationTicks](const QString &texture) { return m_atlas->uvAt(texture, animationTicks); };
    const QcItemStack &selected = session.inventory().selectedStack();
    const QcEntityPose pose = localPose(alpha);
    const std::optional<QcEntityMesher::ItemLook> held = QcFigureLook::glinting(heldLook(selected.isEmpty() ? qcNoItem : selected.item, pose.drawProgress), selected);
    QcHandTimers timers = session.handTimers(alpha);
    // Screenshot hook: a frozen "swing" is a moment of the mining swing.
    timers.mining = timers.mining || m_forcedPose.swings();
    // A frozen draw holds the hand at the drawn placement (decision E-984).
    if (m_forcedPose.draw()) {
        timers.aim = 1.0;
    }
    const double seconds = session.worldMirror().animationSeconds(alpha);
    const QcAnimator::HandPose hand = QcAnimator::animateHand(pose, seconds, timers);
    // The arm takes the light around the eyes: sky light by how open the sky is, torches nearby.
    const QcBlockPos head{static_cast<int>(std::floor(eye.x)), static_cast<int>(std::floor(eye.y)), static_cast<int>(std::floor(eye.z))};
    const QcEntityLight light(skyExposure(*session.world(), head), blockLightAt(head));
    QcEntityMesher::appendHand(*mesh, {playerLook(m_settings.character()->appearance()), held ? &*held : nullptr}, hand,
                               {eye, session.intent().yaw, session.intent().pitch, light}, uv);
    return mesh;
}
