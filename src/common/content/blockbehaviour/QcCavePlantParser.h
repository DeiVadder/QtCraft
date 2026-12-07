// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blockbehaviour/QcCavePlantDefinition.h"

struct QcJsonFieldReader;

/*! \brief Parses the fields of the plants of the lush caves on a block (decisions E-1498,
    E-1499): \c {"boneMeal"} (\c {"rule"}: patch, into, below, dripleaf, grow or spread;
    \c {"block"}, \c {"biome"}), \c {"picks"} (\c {"into"}, \c {"drop"}, \c {"count"},
    \c {"sound"}), \c {"dripleaf"} (\c {"stem"}, \c {"tiltDown"}, \c {"tiltUp"}) and
    \c {"tillDrop"}. */
namespace QcCavePlantParser {

/*! Returns the fields read through the block's \a reader; names without a namespace take
    \a packNamespace. Errors go to \a reader. */
[[nodiscard]] QcCavePlantDefinition parse(QcJsonFieldReader &reader, const QString &packNamespace);

} // namespace QcCavePlantParser
