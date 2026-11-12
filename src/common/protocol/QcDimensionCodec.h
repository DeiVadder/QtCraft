// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// Payload encoders and decoders of the dimension messages (QcDimensionCodec.cpp, decisions E-1002,
// E-1265), beside those of the other messages in QcProtocolCodec.h. Internal to the protocol.

#include "common/protocol/QcProtocolCodec.h"

namespace QcProtocolCodec {

/*! Writes the payload of \a m (QcMsg::DimensionChange) to \a stream. */
void encode(QDataStream &stream, const QcMsg::DimensionChange &m);
/*! Returns the QcMsg::DimensionChange read from \a stream, or why it is invalid. */
[[nodiscard]] QcResult<QcMessage> decode(Tag<QcMsg::DimensionChange>, QDataStream &stream);
/*! Writes the payload of \a m (QcMsg::Atmosphere) to \a stream. */
void encode(QDataStream &stream, const QcMsg::Atmosphere &m);
/*! Returns the QcMsg::Atmosphere read from \a stream, or why it is invalid. */
[[nodiscard]] QcResult<QcMessage> decode(Tag<QcMsg::Atmosphere>, QDataStream &stream);
/*! Writes the payload of \a m (QcMsg::Credits) to \a stream. */
void encode(QDataStream &stream, QcMsg::Credits m);
/*! Returns the QcMsg::Credits read from \a stream. */
[[nodiscard]] QcResult<QcMessage> decode(Tag<QcMsg::Credits>, QDataStream &stream);

} // namespace QcProtocolCodec
