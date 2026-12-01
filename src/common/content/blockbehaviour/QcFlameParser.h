// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blockbehaviour/QcFlameDefinition.h"

struct QcBlockDefinition;
struct QcJsonFieldReader;

/*! \brief Parses the \c {"flame"} object of a block (candles and candle cakes, decision E-1537):
    \c {"perAmount"}, \c {"cake"} and \c {"eatsInto"}. The block needs the state \c {lit}
    (false, true), with \c {perAmount} also the state \c {amount}. */
namespace QcFlameParser {

/*! Returns the flame read through the \a reader of \a block, whose states are read; names
    without a namespace take \a packNamespace. Errors go to \a reader. */
[[nodiscard]] QcFlameDefinition parse(const QcBlockDefinition &block, QcJsonFieldReader &reader, const QString &packNamespace);

} // namespace QcFlameParser
