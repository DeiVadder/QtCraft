// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/session/QcClientSession.h"
#include "fixtures/QcLatencyTransport.h"
#include "worlds/QcLocalServerHost.h"

#include <QTest>

#include <memory>

// A started client session of the player `name` on `host` across a link that delays each message
// by `delayMs` plus up to `jitterMs` (QcLatencyTransport, drawn from `seed`).
inline std::unique_ptr<QcClientSession> qcLatencySession(QcLocalServerHost &host, const QString &name, int delayMs, int jitterMs, quint32 seed)
{
    auto link = std::make_unique<QcLatencyTransport>(host.connectClient(), delayMs, jitterMs, seed);
    auto session = std::make_unique<QcClientSession>(std::move(link), name);
    session->start();
    return session;
}

// Returns whether `session` plays and its player stands on the ground within `timeoutMs`.
inline bool qcWaitUntilStanding(const QcClientSession &session, int timeoutMs)
{
    return QTest::qWaitFor([&session] { return session.state() == QcClientSession::State::Playing && session.playerMotion().onGround; }, timeoutMs);
}

// Runs `session` with its intent until it ticked `ticks` times or `timeoutMs` passed; returns the
// ticks it ran.
inline int qcRunTicks(QcClientSession &session, int ticks, int timeoutMs)
{
    int ran = 0;
    const QMetaObject::Connection connection = QObject::connect(&session, &QcClientSession::ticked, &session, [&ran] { ++ran; });
    std::ignore = QTest::qWaitFor([&ran, ticks] { return ran >= ticks; }, timeoutMs);
    QObject::disconnect(connection);
    return ran;
}
