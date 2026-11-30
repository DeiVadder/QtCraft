// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/worldgen/QcGeodeDefinition.h"

struct QcJsonFieldReader;

/*! \brief Parses the geodes of the terrain (\c {"geodes"} in worldgen/terrain.json, decision
    E-1525); the blocks are checked by the generator. */
namespace QcGeodeParser {

/*! Returns the geode settings read through \a reader, the reader of the \c {"geodes"} object.
    Names are qualified with \a packNamespace. A missing layer block fails \a reader. */
[[nodiscard]] QcGeodeSettings parseGeodes(QcJsonFieldReader &reader, const QString &packNamespace);

} // namespace QcGeodeParser
