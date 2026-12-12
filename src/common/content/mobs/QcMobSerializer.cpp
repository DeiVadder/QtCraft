// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/mobs/QcMobSerializer.h"

#include "common/protocol/QcStreamLimits.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

// The boxes of a mob's model; fails on too many or an unknown tint.
[[nodiscard]] std::optional<QList<QcMobPart>> readParts(QDataStream &stream)
{
    const std::optional<quint32> partCount = QcStreamLimits::readCount(stream, 256);
    if (!partCount) {
        return std::nullopt;
    }

    QList<QcMobPart> parts;
    for (quint32 p = 0; p < *partCount; ++p) {
        QcMobPart part;
        quint8 tint = 0;
        qint32 joint = -1;
        stream >> part.from.x >> part.from.y >> part.from.z >> part.to.x >> part.to.y >> part.to.z >> part.texture >> tint >> part.sitOffset.x
            >> part.sitOffset.y >> part.sitOffset.z >> part.tentacle >> part.saddled >> part.armour >> part.spin
            >> part.lift >> joint >> part.glow;
        part.joint = joint;
        const bool tinted = tint == static_cast<quint8>(QcTint::None) || tint == static_cast<quint8>(QcTint::Collar);
        if (!tinted || !(std::abs(part.spin) <= QcMobPart::maxSpin) || !(std::abs(part.lift) <= QcMobPart::maxLift)
            || joint < -1 || joint >= QcMobJoint::maxJoints) {
            return std::nullopt;
        }
        part.tint = static_cast<QcTint>(tint);
        parts.append(part);
    }
    return parts;
}

// Three numbers of a joint read from `stream`.
QcVec3 readVector(QDataStream &stream)
{
    QcVec3 vector;
    stream >> vector.x >> vector.y >> vector.z;
    return vector;
}

// The joints of a box model (decision E-1237); fails on too many, a parent that does not come
// before its joint, or angles and phases out of range.
[[nodiscard]] std::optional<QList<QcMobJoint>> readJoints(QDataStream &stream)
{
    const std::optional<quint32> count = QcStreamLimits::readCount(stream, QcMobJoint::maxJoints);
    if (!count) {
        return std::nullopt;
    }
    const auto angles = [](const QcVec3 &a) {
        return std::abs(a.x) <= QcMobJoint::maxAngle && std::abs(a.y) <= QcMobJoint::maxAngle && std::abs(a.z) <= QcMobJoint::maxAngle;
    };
    QList<QcMobJoint> joints;
    for (quint32 j = 0; j < *count; ++j) {
        QcMobJoint joint;
        qint32 parent = -1;
        stream >> parent;
        joint.parent = parent;
        joint.pivot = readVector(stream);
        joint.rest = readVector(stream);
        joint.flight = readVector(stream);
        joint.perched = readVector(stream);
        joint.gape = readVector(stream);
        joint.wave = readVector(stream);
        stream >> joint.phase >> joint.perchedWave;
        const bool turned = angles(joint.rest) && angles(joint.flight) && angles(joint.perched) && angles(joint.gape) && angles(joint.wave);
        if (parent < -1 || std::cmp_greater_equal(parent, j) || !turned || joint.pivot.length() > 16.0 || !(std::abs(joint.phase) <= 16.0)
            || !(joint.perchedWave >= 0.0 && joint.perchedWave <= 1.0)) {
            return std::nullopt;
        }
        joints.append(joint);
    }
    return joints;
}

// The pulse of a creature that swims in pulses, within what the parser allows; none when the
// stream says it has none. Fails on values out of range.
[[nodiscard]] std::optional<std::optional<QcPulseDefinition>> readPulse(QDataStream &stream)
{
    bool pulses = false;
    stream >> pulses;
    if (!pulses) {
        return std::optional<QcPulseDefinition>{};
    }
    QcPulseDefinition pulse;
    stream >> pulse.seconds >> pulse.thrust >> pulse.speed >> pulse.spread;
    const auto within = [](double value, double low, double high) { return std::isfinite(value) && value >= low && value <= high; };
    if (!within(pulse.seconds, 0.2, 10.0) || !within(pulse.thrust, 0.05, 0.9) || !within(pulse.speed, 0.1, 10.0) || !within(pulse.spread, 0.0, 90.0)) {
        return std::nullopt;
    }
    return std::optional<QcPulseDefinition>{pulse};
}

// The parts of a creature's hitbox (decision E-1230); fails on too many or sizes out of range.
[[nodiscard]] std::optional<QList<QcMobHitbox>> readHitboxes(QDataStream &stream)
{
    const std::optional<quint32> count = QcStreamLimits::readCount(stream, QcMobHitbox::maxParts);
    if (!count) {
        return std::nullopt;
    }
    QList<QcMobHitbox> hitboxes;
    for (quint32 i = 0; i < *count; ++i) {
        QcMobHitbox part;
        stream >> part.at.x >> part.at.y >> part.at.z >> part.width >> part.height >> part.weak;
        const auto within = [](double value, double low, double high) { return std::isfinite(value) && value >= low && value <= high; };
        const double reach = QcMobHitbox::maxSize;
        if (!within(part.at.x, -reach, reach) || !within(part.at.y, -reach, reach) || !within(part.at.z, -reach, reach)
            || !within(part.width, 0.0, reach) || !within(part.height, 0.0, reach)) {
            return std::nullopt;
        }
        hitboxes.append(part);
    }
    return hitboxes;
}

// The rider's seat of a creature; a negative height stands for none.
std::optional<QcRideDefinition> readRide(QDataStream &stream)
{
    double seat = -1.0;
    stream >> seat;
    if (seat < 0.0) {
        return std::nullopt;
    }
    QcRideDefinition ride;
    ride.seat = seat;
    return ride;
}

// The tether of a parent to its children (decision E-839), if it has one; nothing on bad data.
[[nodiscard]] std::optional<std::optional<QcFamilyDefinition>> readTether(QDataStream &stream)
{
    bool tethers = false;
    stream >> tethers;
    if (!tethers) {
        return std::optional<QcFamilyDefinition>();
    }
    QcFamilyDefinition family;
    qint32 child = -1;
    stream >> child >> family.tetherTexture >> family.tetherRange;
    // The table holds at most maxDefinitions creatures; an index below that but beyond the
    // creatures read never matches one (QcTetherMesher, mobs().contains()).
    if (child < 0 || std::cmp_greater_equal(child, QcStreamLimits::maxDefinitions) || family.tetherTexture.isEmpty() || !std::isfinite(family.tetherRange) || family.tetherRange <= 0.0 || family.tetherRange > 64.0) {
        return std::nullopt;
    }
    family.childType = QcCreatureKindId{child};
    return std::optional(family);
}

// Sizes feed physics and the mesher: whether those of `mob` lie within what the parser allows.
bool plausible(const QcMobDefinition &mob)
{
    const auto size = [](double value) { return std::isfinite(value) && std::abs(value) <= 64.0; };
    bool valid = std::isfinite(mob.maxHealth) && mob.maxHealth > 0.0 && mob.maxHealth <= 1000.0 && size(mob.width) && size(mob.height) && mob.width > 0.0
                 && mob.height > 0.0;
    valid = valid && (!mob.ride || mob.ride->seat <= 8.0);
    for (const QcMobPart &part : std::as_const(mob.parts)) {
        valid = valid && size(part.from.x) && size(part.from.y) && size(part.from.z) && size(part.to.x) && size(part.to.y) && size(part.to.z)
                && part.sitOffset.length() <= 1.0 && part.joint < mob.joints.size();
    }
    return valid;
}

} // namespace

namespace QcMobSerializer {

void writeMob(QDataStream &stream, const QcMobDefinition &mob)
{
    stream << mob.name << mob.translationKey << mob.maxHealth << mob.width << mob.height << mob.hostile
           << static_cast<quint32>(mob.parts.size());
    for (const QcMobPart &part : mob.parts) {
        stream << part.from.x << part.from.y << part.from.z << part.to.x << part.to.y << part.to.z << part.texture << static_cast<quint8>(part.tint)
               << part.sitOffset.x << part.sitOffset.y << part.sitOffset.z << part.tentacle << part.saddled << part.armour << part.spin
               << part.lift << static_cast<qint32>(part.joint) << part.glow;
    }
    stream << static_cast<quint32>(mob.joints.size());
    for (const QcMobJoint &joint : mob.joints) {
        stream << static_cast<qint32>(joint.parent);
        for (const QcVec3 &vector : {joint.pivot, joint.rest, joint.flight, joint.perched, joint.gape, joint.wave}) {
            stream << vector.x << vector.y << vector.z;
        }
        stream << joint.phase << joint.perchedWave;
    }
    stream << mob.skeleton << mob.outfit << mob.cape << mob.armsForward << mob.villager << mob.ambientSound << mob.hurtSound << mob.deathSound
           << mob.flying << static_cast<qint32>(mob.glow) << mob.catchWith << mob.catchItem << static_cast<quint32>(mob.breeding.food.size());
    for (const QString &food : mob.breeding.food) {
        stream << food;
    }
    // Every use of a tameable creature goes to the server (decision E-480).
    stream << mob.tameable.has_value();
    // Its milking item is used on it (decision E-500).
    stream << mob.milkWith;
    // The thread from its children to it (decision E-839): the child kind, texture and reach; the
    // rest of the family stays on the server.
    const std::optional<QcCreatureKindId> child = mob.family && !mob.family->tetherTexture.isEmpty() ? mob.family->childType : std::nullopt;
    stream << child.has_value();
    if (child && mob.family) {
        stream << static_cast<qint32>(child->index()) << mob.family->tetherTexture << mob.family->tetherRange;
    }
    // Swimming in pulses and the ink cloud (decision E-974).
    stream << mob.pulse.has_value();
    if (mob.pulse) {
        stream << mob.pulse->seconds << mob.pulse->thrust << mob.pulse->speed << mob.pulse->spread;
    }
    stream << mob.ink;
    stream << (mob.ride ? mob.ride->seat : -1.0);
    // The parts the crosshair finds (decision E-1230).
    stream << static_cast<quint32>(mob.hitboxes.size());
    for (const QcMobHitbox &part : mob.hitboxes) {
        stream << part.at.x << part.at.y << part.at.z << part.width << part.height << part.weak;
    }
    // The wing beats and the healing beam (decisions E-1392, E-1394).
    stream << mob.flapSound << mob.healsDragons << mob.crystalReach;
}

std::optional<QcMobDefinition> readMob(QDataStream &stream)
{
    QcMobDefinition mob;

    stream >> mob.name >> mob.translationKey >> mob.maxHealth >> mob.width >> mob.height >> mob.hostile;
    std::optional<QList<QcMobPart>> parts = readParts(stream);
    if (!parts) {
        return std::nullopt;
    }
    mob.parts = std::move(*parts);
    std::optional<QList<QcMobJoint>> joints = readJoints(stream);
    if (!joints) {
        return std::nullopt;
    }
    mob.joints = std::move(*joints);

    qint32 glow = 0;
    stream >> mob.skeleton >> mob.outfit >> mob.cape >> mob.armsForward >> mob.villager >> mob.ambientSound >> mob.hurtSound >> mob.deathSound
        >> mob.flying >> glow >> mob.catchWith >> mob.catchItem;
    mob.glow = std::clamp(static_cast<int>(glow), 0, QcMobDefinition::maxGlow);
    // What it eats for breeding, so the client knows to use it on the creature (decision E-293).
    const std::optional<quint32> foodCountRead = QcStreamLimits::readCount(stream, 64);
    if (!foodCountRead) {
        return std::nullopt;
    }
    const quint32 foodCount = *foodCountRead;
    for (quint32 f = 0; f < foodCount; ++f) {
        QString food;
        stream >> food;
        mob.breeding.food.append(food);
    }
    bool tameable = false;
    stream >> tameable;
    if (tameable) {
        mob.tameable.emplace();
    }
    stream >> mob.milkWith;
    const std::optional<std::optional<QcFamilyDefinition>> family = readTether(stream);
    if (!family) {
        return std::nullopt;
    }
    mob.family = *family;
    const std::optional<std::optional<QcPulseDefinition>> pulse = readPulse(stream);
    if (!pulse) {
        return std::nullopt;
    }
    mob.pulse = *pulse;
    stream >> mob.ink;
    mob.ride = readRide(stream);
    std::optional<QList<QcMobHitbox>> hitboxes = readHitboxes(stream);
    if (!hitboxes) {
        return std::nullopt;
    }
    mob.hitboxes = std::move(*hitboxes);
    stream >> mob.flapSound >> mob.healsDragons >> mob.crystalReach;
    if (!(mob.crystalReach >= 0.0 && mob.crystalReach <= 128.0)) {
        return std::nullopt;
    }

    if (stream.status() != QDataStream::Ok || !plausible(mob)) {
        return std::nullopt;
    }
    return mob;
}

} // namespace QcMobSerializer
