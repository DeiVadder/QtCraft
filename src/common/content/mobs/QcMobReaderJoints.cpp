// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The joints of a box model of QcMobReader (decision E-1237): "joints" and the "joint" of a part.

#include "common/content/mobs/QcMobReader.h"

#include "common/content/registry/QcContentFields.h"

#include <QJsonArray>

#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// The angles under `key` of a joint: three numbers within QcMobJoint::maxAngle degrees, none for
// none; nullopt when they are out of range.
std::optional<QcVec3> anglesOf(const QJsonObject &json, const QString &key)
{
    if (!json.contains(key)) {
        return QcVec3{};
    }
    return QcContentFields::vectorField(json.value(key), QcMobJoint::maxAngle);
}

// One entry of "joints": {"name", "parent", "pivot", "rest", "flight", "perched", "gape", "wave",
// "phase", "perchedWave"}; `names` holds the joints before it.
std::optional<QcMobJoint> parseJoint(const QJsonObject &json, const QHash<QString, int> &names, QcJsonFieldReader &reader)
{
    QcMobJoint joint;
    const QString parent = json.value(u"parent"_s).toString();
    if (!parent.isEmpty() && !names.contains(parent)) {
        reader.fail(u"a joint's 'parent' must name a joint before it"_s);
        return std::nullopt;
    }
    joint.parent = parent.isEmpty() ? -1 : names.value(parent);
    const std::optional<QcVec3> pivot = QcContentFields::vectorField(json.value(u"pivot"_s));
    const std::optional<QcVec3> rest = anglesOf(json, u"rest"_s);
    const std::optional<QcVec3> flight = anglesOf(json, u"flight"_s);
    const std::optional<QcVec3> perched = anglesOf(json, u"perched"_s);
    const std::optional<QcVec3> gape = anglesOf(json, u"gape"_s);
    const std::optional<QcVec3> wave = anglesOf(json, u"wave"_s);
    if (!pivot || !rest || !flight || !perched || !gape || !wave) {
        reader.fail(u"a joint needs a 'pivot' (three numbers within 8 m); its angles are three numbers within %1 degrees"_s.arg(QcMobJoint::maxAngle));
        return std::nullopt;
    }
    joint.pivot = *pivot;
    joint.rest = *rest;
    joint.flight = *flight;
    joint.perched = *perched;
    joint.gape = *gape;
    joint.wave = *wave;
    joint.phase = json.value(u"phase"_s).toDouble(0.0);
    joint.perchedWave = json.value(u"perchedWave"_s).toDouble(1.0);
    if (!(std::abs(joint.phase) <= 16.0) || !(joint.perchedWave >= 0.0 && joint.perchedWave <= 1.0)) {
        reader.fail(u"a joint's 'phase' must lie within 16 beats and its 'perchedWave' within 0 and 1"_s);
        return std::nullopt;
    }
    return joint;
}

} // namespace

QHash<QString, int> QcMobReader::parseJoints()
{
    QHash<QString, int> names;
    const QJsonValue joints = m_json.value(u"joints"_s);
    if (joints.isUndefined()) {
        return names;
    }
    const QJsonArray list = joints.toArray();
    if (!joints.isArray() || list.size() > QcMobJoint::maxJoints) {
        m_reader.fail(u"'joints' must be a list of at most %1 joints"_s.arg(QcMobJoint::maxJoints));
        return names;
    }
    for (const QJsonValueConstRef entry : list) {
        const QJsonObject json = entry.toObject();
        const QString name = json.value(u"name"_s).toString();
        if (name.isEmpty() || names.contains(name)) {
            m_reader.fail(u"every joint needs a 'name' of its own"_s);
            return names;
        }
        const std::optional<QcMobJoint> joint = parseJoint(json, names, m_reader);
        if (!joint) {
            return names;
        }
        names.insert(name, static_cast<int>(m_mob.joints.size()));
        m_mob.joints.append(*joint);
    }
    return names;
}

std::optional<int> QcMobReader::jointOf(const QJsonObject &part, const QHash<QString, int> &joints)
{
    const QString name = part.value(u"joint"_s).toString();
    if (name.isEmpty()) {
        return -1;
    }
    if (!joints.contains(name)) {
        m_reader.fail(u"a model part's 'joint' must name one of 'joints'"_s);
        return std::nullopt;
    }
    return joints.value(name);
}
