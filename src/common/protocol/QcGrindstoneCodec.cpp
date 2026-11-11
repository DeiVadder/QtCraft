// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Payload of the grindstone's messages (QcGrindstoneMessages.h, decision E-1244).

#include "common/protocol/QcProtocolCodec.h"

namespace QcProtocolCodec {

void encode(QDataStream &stream, QcMsg::OpenGrindstone m)
{
    writePos(stream, m.pos);
}

void encode(QDataStream &stream, const QcMsg::GrindstoneState &m)
{
    writeStack(stream, m.top);
    writeStack(stream, m.bottom);
    writeStack(stream, m.output);
}

void encode(QDataStream &stream, const QcMsg::GrindItem &m)
{
    writeStack(stream, m.output);
}

void encode(QDataStream &, QcMsg::CloseGrindstone) {}

[[nodiscard]] QcResult<QcMessage> decode(Tag<QcMsg::OpenGrindstone>, QDataStream &stream)
{
    QcMsg::OpenGrindstone m;
    m.pos = readPos(stream);
    return m;
}

[[nodiscard]] QcResult<QcMessage> decode(Tag<QcMsg::GrindstoneState>, QDataStream &stream)
{
    QcMsg::GrindstoneState m;
    m.top = readStack(stream);
    m.bottom = readStack(stream);
    m.output = readStack(stream);
    return m;
}

[[nodiscard]] QcResult<QcMessage> decode(Tag<QcMsg::GrindItem>, QDataStream &stream)
{
    QcMsg::GrindItem m;
    m.output = readStack(stream);
    return m;
}

[[nodiscard]] QcResult<QcMessage> decode(Tag<QcMsg::CloseGrindstone>, QDataStream &)
{
    return QcMsg::CloseGrindstone{};
}

} // namespace QcProtocolCodec
