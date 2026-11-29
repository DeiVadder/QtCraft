// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/figures/QcFigureLook.h"

#include "clientcore/entitymeshes/QcSpriteShapes.h"
#include "clientcore/figures/QcArmourLook.h"
#include "clientcore/figures/QcCapeSwing.h"
#include "clientcore/textures/QcTextureAtlas.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/gameplay/QcArmour.h"
#include "common/gameplay/QcGlintRule.h"
#include "common/world/QcLightVolume.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace QcFigureLook {

QcEntityMesher::ModelLook player(const QcContentRegistry &content, const QcAppearance &appearance)
{
    QcEntityMesher::ModelLook look;
    look.model = content.assets().model(u"qtcraft:humanoid"_s);
    look.outfit = content.assets().appearance(appearance.outfit);
    if (!look.outfit || look.outfit->kind != QcAppearanceDefinition::Kind::Outfit) {
        look.outfit = content.assets().appearance(QcAppearance().outfit);
    }
    look.hair = content.assets().appearance(appearance.hair);
    if (look.hair && look.hair->kind != QcAppearanceDefinition::Kind::Hair) {
        look.hair = nullptr;
    }
    look.cape = cape(content, appearance.cape);
    look.colors = appearance;
    return look;
}

namespace {

// `attachments` with their wings in the textures of `cape` (decision E-1344, as the role model
// draws the cape on the elytra): its outside all round and its inside on the face towards the
// back; unchanged for a cape without an outside.
[[nodiscard]] QList<QcEntityMesher::Attachment> wingsInCape(QList<QcEntityMesher::Attachment> attachments, const QcAppearanceDefinition &cape)
{
    const QcAppearanceLayer *outside = cape.layer(u"outside"_s);
    if (!outside) {
        return attachments;
    }

    const QcAppearanceLayer *inside = cape.layer(u"inside"_s);
    for (QcEntityMesher::Attachment &attachment : attachments) {
        if (attachment.wing != 0) {
            attachment.texture = outside->texture;
            attachment.front = inside ? inside->texture : outside->texture;
        }
    }
    return attachments;
}

} // namespace

Dressed armour(const QcContentRegistry &content, const QcEquipment &equipment, QcEntityMesher::ModelLook look)
{
    const QcItemStack &head = equipment.at(QcEquipmentSlot::Head);
    if (!head.isEmpty() && QcArmour::of(content, head.item)) {
        look.hair = nullptr;
    }
    QList<QcEntityMesher::Attachment> attachments = QcArmourLook::attachments(content, equipment);
    if (const QcItemStack &chest = equipment.at(QcEquipmentSlot::Chest); !chest.isEmpty() && content.isValidItem(chest.item) && content.item(chest.item).glides()) {
        // The wings take the cape's place and its look.
        if (look.cape) {
            attachments = wingsInCape(std::move(attachments), *look.cape);
        }
        look.cape = nullptr;
    }
    look.capeClearance = look.model ? QcArmourLook::capeClearance(*look.model, attachments) : 0.0;
    return {std::move(look), std::move(attachments)};
}

QcEntityMesher::ModelLook stand(const QcContentRegistry &content, const QcStandPose &pose)
{
    QcEntityMesher::ModelLook look;
    look.model = content.assets().model(u"qtcraft:armor_stand"_s);
    look.outfit = content.assets().appearance(u"qtcraft:armor_stand"_s);
    look.scale = pose.small ? 0.5 : 1.0;
    return look;
}

Dressed standArmour(const QcContentRegistry &content, const QcEquipment &equipment, QcEntityMesher::ModelLook look)
{
    Dressed dressed = armour(content, equipment, std::move(look));
    const QcEntityMesher::ModelLook &worn = dressed.look;
    if (!worn.model || !worn.outfit) {
        return dressed;
    }

    // The filler takes the texture the outfit gives the stand's own head.
    const auto head = std::ranges::find(worn.model->bones, QcBoneRole::Head, &QcModelBone::role);
    const QcAppearanceLayer *wood = head == worn.model->bones.end() || head->boxes.isEmpty() ? nullptr : worn.outfit->layer(head->boxes.constFirst().slot);
    if (wood) {
        // Drawn before the helmet, which covers it everywhere but at the opening.
        dressed.armour = QcArmourLook::headFillers(content, equipment, wood->texture) + dressed.armour;
    }
    return dressed;
}

quint8 standHiddenBones(const QcStandPose &pose)
{
    using QcEntityMesher::boneBit;
    quint8 hidden = 0;
    if (!pose.arms) {
        hidden |= boneBit(QcBoneRole::LeftArm) | boneBit(QcBoneRole::RightArm);
    }
    if (!pose.basePlate) {
        hidden |= boneBit(QcBoneRole::None);
    }
    return hidden;
}

QcAnimator::BodyPose standBody(const QcStandPose &pose, double seconds)
{
    using Part = QcStandPose::Part;
    static constexpr std::array<std::pair<Part, QcBoneRole>, QcStandPose::partCount> roles{{
        {Part::Head, QcBoneRole::Head},
        {Part::Body, QcBoneRole::Body},
        {Part::LeftArm, QcBoneRole::LeftArm},
        {Part::RightArm, QcBoneRole::RightArm},
        {Part::LeftLeg, QcBoneRole::LeftLeg},
        {Part::RightLeg, QcBoneRole::RightLeg},
    }};

    QcAnimator::BodyPose body;
    for (const auto &[part, role] : roles) {
        const QcStandPose::Rotation &rotation = pose.at(part);
        body.bones[static_cast<std::size_t>(role)] = {rotation.x, rotation.z, rotation.y};
    }
    const QcCapeSwing::Angles cape = QcCapeSwing::target(QcCapeDrive(), seconds);
    body.capeLift = cape.lift;
    body.capeSway = cape.sway;
    return body;
}

const QcAppearanceDefinition *cape(const QcContentRegistry &content, const QString &name)
{
    const QcAppearanceDefinition *definition = name.isEmpty() ? nullptr : content.assets().appearance(name);
    return definition && definition->kind == QcAppearanceDefinition::Kind::Cape ? definition : nullptr;
}

QcBlockId itemState(const QcContentRegistry &content, QcBlockId block)
{
    if (!content.block(block).connectsTo.isEmpty()) {
        block = content.withProperty(content.withProperty(block, u"east"_s, u"true"_s), u"west"_s, u"true"_s);
    }
    return block;
}

namespace {

// The kind of held thing `definition` is, for its hold defaults (decision E-831).
QcHoldCategory categoryOf(const QcItemDefinition &definition, const QcEntityMesher::ItemLook &look)
{
    if (look.cube) {
        return look.boxes.isEmpty() ? QcHoldCategory::Block : QcHoldCategory::PartialBlock;
    }
    if (definition.launcher) {
        return QcHoldCategory::Launcher;
    }
    if (!definition.tool.isEmpty() || definition.fishing) {
        return QcHoldCategory::Tool;
    }
    return definition.attackDamage > 1.0 ? QcHoldCategory::Weapon : QcHoldCategory::Sprite;
}

QcEntityMesher::HeldPlacement placementOf(const QcHoldTransform &transform)
{
    QcEntityMesher::HeldPlacement placement;
    placement.translate = transform.translate.value_or(placement.translate);
    placement.rotate = transform.rotate.value_or(placement.rotate);
    placement.scale = transform.scale.value_or(placement.scale);
    return placement;
}

// `look` with how it is held: the item's own hold over the hold of the block it places over its
// category's defaults.
QcEntityMesher::ItemLook withHold(QcEntityMesher::ItemLook look, const QcContentRegistry &content, const QcItemDefinition &definition,
                                  const QcHoldDisplay &blockHold)
{
    const QcHoldDisplay own = definition.hold.over(blockHold);
    const QcHoldCategory category = own.category.value_or(categoryOf(definition, look));
    const QcHoldDisplay display = own.over(content.holdDefaults().of(category));
    look.grip = display.grip.value_or(QcHoldGrip::Base);
    look.firstPerson = placementOf(display.firstPerson);
    look.thirdPerson = placementOf(display.thirdPerson);
    look.swing = placementOf(display.swing.over(display.firstPerson));
    look.drawn = placementOf(display.drawn.over(display.firstPerson));
    look.thirdPersonDrawn = placementOf(display.thirdPersonDrawn.over(display.thirdPerson));
    return look;
}

} // namespace

QcEntityMesher::ItemLook item(const QcContentRegistry &content, QcItemId item)
{
    QcEntityMesher::ItemLook look;
    if (!content.isValidItem(item)) {
        return look;
    }

    const QcItemDefinition &definition = content.item(item);
    look.sprite = definition.texture;
    look.launcher = definition.launcher.has_value();
    // An item that always glints (decision E-1273), also in the hands of others.
    look.glint = definition.glint;
    const std::optional<QcBlockId> block = content.blockId(definition.placesBlock);
    if (block) {
        look.glow = static_cast<float>(content.block(*block).lightLevel) / static_cast<float>(QcLightVolume::maxLevel);
    }
    if (block && content.block(*block).itemTexture.isEmpty() && !content.state(*block).boxes.isEmpty()
        && content.block(*block).renderLayer != QcRenderLayer::Invisible) {
        look.cube = true;
        look.faces = content.block(*block).faceTextures;
        if (!content.state(itemState(content, *block)).fullCube) {
            look.boxes = content.state(itemState(content, *block)).boxes;
        }
    }
    return withHold(std::move(look), content, definition, block ? content.block(*block).hold : QcHoldDisplay());
}

[[nodiscard]] std::optional<QcEntityMesher::ItemLook> held(const QcContentRegistry &content, QcItemId item)
{
    if (item == qcNoItem || !content.isValidItem(item)) {
        return std::nullopt;
    }
    return QcFigureLook::item(content, item);
}

const QcLauncherDefinition *launcher(const QcContentRegistry &content, QcItemId item)
{
    if (item == qcNoItem || !content.isValidItem(item)) {
        return nullptr;
    }
    const std::optional<QcLauncherDefinition> &launcher = content.item(item).launcher;
    return launcher ? &*launcher : nullptr;
}

int drawStage(double drawProgress)
{
    if (drawProgress < 0.0) {
        return 0;
    }
    const double share = QcLauncherDefinition::shareOf(drawProgress);
    if (share >= 0.9) {
        return 3;
    }
    return share >= 0.65 ? 2 : 1;
}

QString drawSprite(const QString &sprite, int stage)
{
    return QStringLiteral("%1_draw_%2").arg(sprite).arg(stage);
}

QcEntityMesher::ItemLook atDraw(QcEntityMesher::ItemLook look, double drawProgress, const std::function<bool(const QString &)> &hasTexture)
{
    const int stage = drawStage(drawProgress);
    if (look.launcher && stage > 0) {
        QString sprite = drawSprite(look.sprite, stage);
        if (hasTexture(sprite)) {
            look.sprite = std::move(sprite);
        }
    }
    return look;
}

std::optional<QcEntityMesher::ItemLook> heldAtDraw(const QcContentRegistry &content, QcItemId item, double drawProgress, QcSpriteShapes &shapes,
                                                   const std::shared_ptr<const QcTextureAtlas> &atlas)
{
    std::optional<QcEntityMesher::ItemLook> look = held(content, item);
    if (look && !look->cube) {
        look->gripShape = shapes.shape(atlas, look->sprite);
        look = atDraw(std::move(*look), drawProgress, [&atlas](const QString &texture) { return atlas && atlas->contains(texture); });
        look->shape = shapes.shape(atlas, look->sprite);
    }
    return look;
}

QcEntityMesher::ItemLook glinting(QcEntityMesher::ItemLook look, const QcItemStack &stack)
{
    // An item that always glints keeps it (QcFigureLook::item); an enchanted stack adds it.
    look.glint = look.glint || QcGlintRule::enchanted(stack);
    return look;
}

std::optional<QcEntityMesher::ItemLook> glinting(std::optional<QcEntityMesher::ItemLook> look, const QcItemStack &stack)
{
    if (!look) {
        return look;
    }
    return glinting(*std::move(look), stack);
}

QcEntityMesher::ItemLook dropped(const QcContentRegistry &content, QcItemId item, QcSpriteShapes &shapes, const std::shared_ptr<const QcTextureAtlas> &atlas)
{
    QcEntityMesher::ItemLook look = QcFigureLook::item(content, item);
    if (!look.cube) {
        look.shape = shapes.shape(atlas, look.sprite);
    }
    return look;
}

std::optional<QcEntityMesher::ItemLook> flames(const QcContentRegistry &content, double width, double height)
{
    const std::optional<QcBlockId> fire = content.defaultFire();
    if (!fire || height <= 0.0) {
        return std::nullopt;
    }

    QcEntityMesher::ItemLook look;
    look.cube = true;
    look.faces = content.block(*fire).faceTextures;
    look.glow = 1.0f;
    // Walls a little outside the body (gap metres beyond half its width, whatever its shape), as
    // thin as the mesher draws them without flicker. The block is drawn `height` metres high, so
    // the walls are given in units of the height.
    constexpr double gap = 0.06;
    constexpr double thickness = 0.01;
    const double half = (width * 0.5 + gap) / height;
    const double low = 0.5 - half;
    const double high = 0.5 + half;
    look.boxes = {{{low, 0.0, low}, {high, 1.0, low + thickness}},
                  {{low, 0.0, high - thickness}, {high, 1.0, high}},
                  {{low, 0.0, low}, {low + thickness, 1.0, high}},
                  {{high - thickness, 0.0, low}, {high, 1.0, high}}};
    return look;
}

std::optional<QString> fireTexture(const QcContentRegistry &content)
{
    const std::optional<QcBlockId> fire = content.defaultFire();
    if (!fire) {
        return std::nullopt;
    }
    return content.block(*fire).texture(QcBlockFace::North);
}

} // namespace QcFigureLook
