// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/figures/QcArmourLook.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/enchanting/QcGlintRule.h"
#include "common/inventory/QcArmour.h"

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace QcArmourLook {

namespace {

// The box grown by `inflate` on every side and cut to the layer's heights (after growing, so a cut
// edge stays flush with the cut and does not stick out below or above).
[[nodiscard]] std::optional<QcAabb> layerBox(const QcModelBox &box, const QcArmourLayer &layer)
{
    const QcVec3 grow{layer.inflate, layer.inflate, layer.inflate};
    QcAabb result{box.from - grow, box.to + grow};
    result.min.y = std::max(result.min.y, layer.fromY);
    result.max.y = std::min(result.max.y, layer.toY);
    if (result.min.y >= result.max.y) {
        return std::nullopt;
    }
    return result;
}

// Attachments gathered into one list.
class Attachments
{
public:
    // Adds the layer boxes of the boxes of `bone` that `layer` covers.
    void addCovered(const QcArmourLayer &layer, const QcModelBone &bone)
    {
        for (const QcModelBox &box : bone.boxes) {
            const std::optional<QcAabb> grown = layer.covers.contains(box.slot) ? layerBox(box, layer) : std::nullopt;
            if (grown) {
                m_list.append({bone.role, *grown, layer.texture, layer.front});
            }
        }
    }

    [[nodiscard]] QList<QcEntityMesher::Attachment> take() { return std::exchange(m_list, {}); }

private:
    QList<QcEntityMesher::Attachment> m_list;
};

} // namespace

const QcModelDefinition *referenceModel(const QcContentRegistry &content)
{
    return content.assets().model(u"qtcraft:humanoid"_s);
}

QList<QcEntityMesher::Attachment> layers(const QcArmourDefinition &armour, const QcModelDefinition &reference)
{
    Attachments result;
    for (const QcArmourLayer &layer : armour.layers) {
        for (const QcModelBone &bone : reference.bones) {
            result.addCovered(layer, bone);
        }
    }
    return result.take();
}

QList<QcEntityMesher::Attachment> wings(const QString &texture, const QcModelDefinition &reference)
{
    const QcModelBone *body = nullptr;
    for (const QcModelBone &bone : reference.bones) {
        body = bone.role == QcBoneRole::Body && !bone.boxes.isEmpty() ? &bone : body;
    }
    if (!body) {
        return {};
    }

    // Hinged at the outer top corners of the back, each reaching in past the spine.
    double left = body->boxes.front().from.x;
    double right = body->boxes.front().to.x;
    double top = body->boxes.front().to.y;
    double back = body->boxes.front().to.z;
    for (const QcModelBox &box : body->boxes) {
        left = std::min(left, box.from.x);
        right = std::max(right, box.to.x);
        top = std::max(top, box.to.y);
        back = std::max(back, box.to.z);
    }
    QList<QcEntityMesher::Attachment> result;
    for (const int side : {1, -1}) {
        const double edge = (side > 0 ? right : left) + side * wingClearance;
        const QcVec3 hinge{edge, top, back + wingClearance};
        const double inner = edge - side * wingWidth;
        const QcAabb box{{std::min(edge, inner), top - wingLength, hinge.z}, {std::max(edge, inner), top, hinge.z + wingThickness}};
        result.append({.bone = QcBoneRole::Body, .box = box, .texture = texture, .wing = side, .hinge = hinge});
    }
    return result;
}

QList<QcEntityMesher::Attachment> attachments(const QcContentRegistry &content, const QcEquipment &equipment)
{
    QList<QcEntityMesher::Attachment> result;
    const QcModelDefinition *reference = referenceModel(content);
    for (const QcEquipmentSlot slot : {QcEquipmentSlot::Feet, QcEquipmentSlot::Legs, QcEquipmentSlot::Chest, QcEquipmentSlot::Head}) {
        const QcItemStack &stack = equipment.at(slot);
        const QcArmourDefinition *armour = stack.isEmpty() ? nullptr : QcArmour::of(content, stack.item);
        if (!armour) {
            continue;
        }

        // An enchanted piece shimmers with all its boxes (decision E-1270).
        const bool glint = QcGlintRule::shows(content, stack);
        const qsizetype first = result.size();
        if (reference) {
            result.append(layers(*armour, *reference));
        }
        for (const QcArmourPart &part : armour->parts) {
            result.append({part.bone, {part.from, part.to}, part.texture, part.front});
        }
        if (const QString &glider = content.item(stack.item).glider; reference && !glider.isEmpty()) {
            result.append(wings(glider, *reference));
        }
        for (qsizetype index = first; index < result.size(); ++index) {
            result[index].glint = glint;
        }
    }
    return result;
}

QList<QcEntityMesher::Attachment> headFillers(const QcContentRegistry &content, const QcEquipment &equipment, const QString &texture)
{
    const QcItemStack &head = equipment.at(QcEquipmentSlot::Head);
    const QcArmourDefinition *armour = head.isEmpty() ? nullptr : QcArmour::of(content, head.item);
    const QcModelDefinition *reference = referenceModel(content);
    if (!armour || !reference) {
        return {};
    }

    QcArmourDefinition filler = *armour;
    for (QcArmourLayer &layer : filler.layers) {
        layer.inflate = 0.0;
        layer.texture = texture;
        layer.front.clear();
    }
    return layers(filler, *reference);
}

double capeClearance(const QcModelDefinition &wearer, const QList<QcEntityMesher::Attachment> &attachments)
{
    const auto body = std::ranges::find(wearer.bones, QcBoneRole::Body, &QcModelBone::role);
    if (body == wearer.bones.end() || body->boxes.isEmpty()) {
        return 0.0;
    }

    const double back = std::ranges::max(body->boxes, {}, [](const QcModelBox &box) { return box.to.z; }).to.z;
    double clearance = 0.0;
    for (const QcEntityMesher::Attachment &attachment : attachments) {
        if (attachment.bone == QcBoneRole::Body) {
            clearance = std::max(clearance, attachment.box.max.z - back);
        }
    }
    return clearance;
}

} // namespace QcArmourLook
