// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bosses/QcDragonFight.h"

#include "server/storage/QcVersionedJson.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <array>

#include <optional>

using namespace Qt::StringLiterals;

namespace {

// The bool `key` of `json`, false when it is missing; none when it holds something else.
std::optional<bool> flag(const QJsonObject &json, QLatin1StringView key)
{
    const QJsonValue value = json.value(key);
    if (value.isUndefined()) {
        return false;
    }
    return value.isBool() ? std::optional<bool>(value.toBool()) : std::nullopt;
}

// The names of the revival's stages in fight.json, in the order of QcRevivalStage.
constexpr std::array<QLatin1StringView, 4> stageNames{QLatin1StringView("start"), QLatin1StringView("preparing"), QLatin1StringView("pillars"),
                                                      QLatin1StringView("dragon")};

QJsonArray uidsJson(const QList<quint64> &uids)
{
    QJsonArray array;
    for (const quint64 uid : uids) {
        array.append(QString::number(uid));
    }
    return array;
}

// The persistent ids in `value`, an array of texts of numbers; none for anything else.
std::optional<QList<quint64>> uidsOf(const QJsonValue &value)
{
    if (!value.isArray()) {
        return std::nullopt;
    }
    QList<quint64> uids;
    for (const QJsonValue &entry : value.toArray()) {
        bool read = entry.isString();
        const quint64 uid = read ? entry.toString().toULongLong(&read) : 0;
        if (!read) {
            return std::nullopt;
        }
        uids.append(uid);
    }
    return uids;
}

QJsonObject revivalJson(const QcDragonFight::Revival &revival)
{
    return {{u"stage"_s, stageNames[static_cast<std::size_t>(revival.stage)]},
            {u"ticks"_s, revival.ticks},
            {u"crystals"_s, uidsJson(revival.crystals)},
            {u"pillarCrystals"_s, uidsJson(revival.pillarCrystals)}};
}

// The revival in `value`: none when it is missing; an error (outer none) for anything malformed.
std::optional<std::optional<QcDragonFight::Revival>> revivalOf(const QJsonValue &value)
{
    if (value.isUndefined()) {
        return std::optional<QcDragonFight::Revival>{};
    }
    const QJsonObject json = value.toObject();
    const auto stage = std::ranges::find(stageNames, json.value(u"stage"_s).toString());
    const QJsonValue ticks = json.value(u"ticks"_s);
    const std::optional<QList<quint64>> crystals = uidsOf(json.value(u"crystals"_s));
    const std::optional<QList<quint64>> pillarCrystals = uidsOf(json.value(u"pillarCrystals"_s));
    if (!value.isObject() || stage == stageNames.end() || !ticks.isDouble() || ticks.toInt(-1) < 0 || !crystals || crystals->isEmpty() || !pillarCrystals) {
        return std::nullopt;
    }
    return QcDragonFight::Revival{.stage = static_cast<QcRevivalStage>(std::distance(stageNames.begin(), stage)),
                                  .ticks = ticks.toInt(),
                                  .crystals = *crystals,
                                  .pillarCrystals = *pillarCrystals};
}

} // namespace

void QcDragonFight::begin()
{
    State next = state();
    next.begun = true;
    setState(next);
}

void QcDragonFight::beat()
{
    State next = state();
    next.begun = true;
    next.everBeaten = true;
    next.beaten = true;
    // The dead dragon is no one's to look for any more.
    next.dragon = 0;
    setState(next);
}

int QcDragonFight::openGateway()
{
    State next = state();
    ++next.gateways;
    setState(next);
    return state().gateways;
}

void QcDragonFight::beginRevival(const QList<quint64> &crystals)
{
    State next = state();
    next.revival = Revival{.stage = QcRevivalStage::Start, .ticks = 0, .crystals = crystals, .pillarCrystals = {}};
    setState(next);
}

void QcDragonFight::advanceRevival(QcRevivalStage stage, int ticks)
{
    State next = state();
    if (!next.revival) {
        return;
    }
    next.revival->stage = stage;
    next.revival->ticks = ticks;
    setState(next);
}

void QcDragonFight::addPillarCrystal(quint64 uid)
{
    State next = state();
    if (next.revival) {
        next.revival->pillarCrystals.append(uid);
        setState(next);
    }
}

void QcDragonFight::endRevival(bool summoned)
{
    State next = state();
    next.revival.reset();
    next.beaten = next.beaten && !summoned;
    setState(next);
}

void QcDragonFight::adopt(quint64 uid)
{
    State next = state();
    next.dragon = uid;
    setState(next);
    setUnseen(0);
}

bool QcDragonFight::lookedFor(bool seen)
{
    setUnseen(seen ? 0 : unseen() + 1);
    // Without a known dragon at once, then like an unseen one every unseenTicks.
    const int due = state().dragon == 0 ? 1 : unseenTicks;
    return unseen() >= due && (unseen() - due) % unseenTicks == 0;
}

void QcDragonFight::restore(State state)
{
    setState(state);
}

void QcDragonFight::setState(State state)
{
    // The same state again is no change to save.
    if (state == m_state) {
        return;
    }
    m_state = state;
    ++m_changes;
}

QByteArray QcDragonFight::bytes() const
{
    QJsonObject json{{u"version"_s, fileVersion},
                     {u"begun"_s, state().begun},
                     {u"everBeaten"_s, state().everBeaten},
                     {u"beaten"_s, state().beaten},
                     {u"dragon"_s, QString::number(state().dragon)},
                     {u"gateways"_s, state().gateways}};
    if (state().revival) {
        json.insert(u"revival"_s, revivalJson(*state().revival));
    }
    return QJsonDocument(json).toJson(QJsonDocument::Compact);
}

QcResult<QcDragonFight::State> QcDragonFight::fromBytes(const QByteArray &bytes)
{
    const QcResult<QJsonObject> read = qcVersionedJson(bytes, fileName, fileVersion);
    if (!read) {
        return std::unexpected(read.error());
    }
    const QJsonObject &json = *read;
    const std::optional<bool> beaten = flag(json, "beaten"_L1);
    const std::optional<bool> everBeaten = flag(json, "everBeaten"_L1);
    const std::optional<bool> begun = flag(json, "begun"_L1);
    const QJsonValue dragonValue = json.value(u"dragon"_s);
    bool dragonRead = dragonValue.isUndefined() || dragonValue.isString();
    const quint64 dragon = dragonRead ? dragonValue.toString(u"0"_s).toULongLong(&dragonRead) : 0;
    const QJsonValue gateways = json.value(u"gateways"_s);
    const bool gatewaysRead = gateways.isUndefined() || (gateways.isDouble() && gateways.toInt(-1) >= 0 && gateways.toInt(-1) == gateways.toDouble());
    const std::optional<std::optional<Revival>> revival = revivalOf(json.value(u"revival"_s));
    if (!beaten || !everBeaten || !begun || !dragonRead || !gatewaysRead || !revival) {
        return qcError(u"%1 is damaged: a value of the wrong kind"_s.arg(QString::fromLatin1(fileName)));
    }
    // A beaten dragon was beaten once, and a fight with a victory began.
    State state;
    state.beaten = *beaten;
    state.everBeaten = *everBeaten || state.beaten;
    state.begun = *begun || state.everBeaten;
    state.dragon = dragon;
    state.gateways = gateways.toInt(0);
    // A revival runs only after a victory.
    state.revival = state.beaten ? *revival : std::nullopt;
    return state;
}

QcResult<QcDragonFight::State> QcDragonFight::read(const QString &directory)
{
    QFile file(QDir(directory).filePath(QString::fromLatin1(fileName)));
    if (!file.exists()) {
        return State{};
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return qcError(u"%1 cannot be read"_s.arg(file.fileName()));
    }
    return fromBytes(file.readAll());
}
