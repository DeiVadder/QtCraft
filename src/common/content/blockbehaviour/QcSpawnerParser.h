// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blockbehaviour/QcSpawnerDefinition.h"

#include <QString>

struct QcJsonFieldReader;

/*! \brief Parses the "spawner" object of a block (decision E-520): the creature, its ranges,
    delays and spawn area. */
namespace QcSpawnerParser {

/*! Returns the monster spawner read by \a reader, which also takes the failures; names are
    qualified in \a packNamespace. The area's sizes must be odd, so it centres on the block. */
[[nodiscard]] QcSpawnerDefinition parseSpawner(QcJsonFieldReader &reader, const QString &packNamespace);

} // namespace QcSpawnerParser
