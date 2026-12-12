// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/protocol/QcProtocol.h"
#include "common/protocol/QcProtocolCodec.h"
#include "fixtures/QcTestUtil.h"

#include <QDataStream>

#include <variant>

// Messages through the current encoder and decoder, and frames as clients of older protocol
// versions send them, written byte by byte so they do not follow the current encoder.
namespace QcTestProtocol {

// `message` encoded and decoded again as the side that sends it (client or server) does. A message
// that does not decode, or decodes as another kind, fails the running test case and gives T{}.
template<typename T>
T roundTrip(const T &message)
{
    const QcMessage wrapped(message);
    const QcProtocol::Peer sender =
        QcProtocol::isSentBy(wrapped.index(), QcProtocol::Peer::Client) ? QcProtocol::Peer::Client : QcProtocol::Peer::Server;
    const QcResult<QcMessage> decoded = QcProtocol::decode(QcProtocol::encode(wrapped), sender);
    if (!decoded) {
        QcTestUtil::failCase(QStringLiteral("decode failed: %1").arg(decoded.error()));
        return T{};
    }
    if (!std::holds_alternative<T>(*decoded)) {
        QcTestUtil::failCase(QStringLiteral("decoded wrong alternative"));
        return T{};
    }
    return std::get<T>(*decoded);
}

// The Hello of a client of the version before the client text (decision E-834): version, player
// name, appearance.
inline QByteArray helloWithoutClientText(const QString &name)
{
    using QcProtocolCodec::operator<<;
    QByteArray frame;
    QDataStream stream(&frame, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_6_8);
    stream << static_cast<quint16>(QcMessage(QcMsg::Hello{}).index()) << (QcProtocol::firstVersionWithClientText - 1) << name << QcAppearance{};
    return frame;
}

} // namespace QcTestProtocol
