// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/worldgen/QcCaveBiomeDefinition.h"

class QJsonObject;
struct QcJsonFieldReader;

/*! \brief Parses the \c {"cave"} object of a biome (decision E-1495): \c {"humidity"},
    \c {"continentalness"} (both optional: any column), \c {"minDepth"}, \c {"maxDepth"},
    \c {"replaces"}, the covers \c {"floor"} and \c {"ceiling"} (\c {"block"}, \c {"cover"},
    \c {"plants"} with \c {"density"}), \c {"hanging"} (\c {"block"}, \c {"lit"}, \c {"ceiling"},
    \c {"chance"}, \c {"litChance"}, \c {"lengths"} as \c {[min, max, weight]}), \c {"pools"}
    (\c {"block"}, \c {"liquid"}, \c {"cover"}, \c {"pools"}, \c {"depth"}, \c {"plants"}),
    \c {"trees"} (\c {"feature"}, \c {"root"}, \c {"hanging"}, \c {"perChunk"}) and \c {"dripstone"}
    (\c {"block"}, \c {"pointed"}, decision E-1518). */
namespace QcCaveBiomeParser {

/*! Returns the cave biome read from \a json with \a reader; names without a namespace take
    \a packNamespace. Errors go to \a reader. */
[[nodiscard]] QcCaveBiomeDefinition parse(const QJsonObject &json, QcJsonFieldReader &reader, const QString &packNamespace);

} // namespace QcCaveBiomeParser
