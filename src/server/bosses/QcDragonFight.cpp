// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bosses/QcDragonFight.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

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
    const QJsonObject json{{u"version"_s, fileVersion},
                           {u"begun"_s, state().begun},
                           {u"everBeaten"_s, state().everBeaten},
                           {u"beaten"_s, state().beaten},
                           {u"dragon"_s, QString::number(state().dragon)}};
    return QJsonDocument(json).toJson(QJsonDocument::Compact);
}

QcResult<QcDragonFight::State> QcDragonFight::fromBytes(const QByteArray &bytes)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return qcError(u"%1 is damaged: %2"_s.arg(QString::fromLatin1(fileName), error.errorString()));
    }
    const QJsonObject json = document.object();
    const int version = json.value(u"version"_s).toInt(0);
    if (version < 1 || version > fileVersion) {
        return qcError(u"%1 has version %2, this version reads up to %3"_s.arg(QString::fromLatin1(fileName)).arg(version).arg(fileVersion));
    }
    const std::optional<bool> beaten = flag(json, "beaten"_L1);
    const std::optional<bool> everBeaten = flag(json, "everBeaten"_L1);
    const std::optional<bool> begun = flag(json, "begun"_L1);
    const QJsonValue dragonValue = json.value(u"dragon"_s);
    bool dragonRead = dragonValue.isUndefined() || dragonValue.isString();
    const quint64 dragon = dragonRead ? dragonValue.toString(u"0"_s).toULongLong(&dragonRead) : 0;
    if (!beaten || !everBeaten || !begun || !dragonRead) {
        return qcError(u"%1 is damaged: a value of the wrong kind"_s.arg(QString::fromLatin1(fileName)));
    }
    // A beaten dragon was beaten once, and a fight with a victory began.
    State state;
    state.beaten = *beaten;
    state.everBeaten = *everBeaten || state.beaten;
    state.begun = *begun || state.everBeaten;
    state.dragon = dragon;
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
