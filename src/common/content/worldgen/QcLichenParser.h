// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/worldgen/QcLichenDefinition.h"

struct QcJsonFieldReader;

/*! \brief Parses the glow lichen of the caves (\c {"lichen"} in worldgen/terrain.json, decision
    E-1536); the blocks are checked by the generator. */
namespace QcLichenParser {

/*! Returns the lichen settings read through \a reader, the reader of the \c {"lichen"} object.
    Names are qualified with \a packNamespace. A missing \c {block} or \c {on} fails \a reader. */
[[nodiscard]] QcLichenSettings parseLichen(QcJsonFieldReader &reader, const QString &packNamespace);

} // namespace QcLichenParser
