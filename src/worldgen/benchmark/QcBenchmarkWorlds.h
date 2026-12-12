// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/benchmark/QcBenchmarkPlan.h"

#include <QString>
#include <QStringList>

#include <optional>

class QcContentRegistry;

/*! \brief The prepared benchmark worlds (decision E-1331): worlds a camera flight names with
    \c {"prepared"} (flights/<name>.json), built at the start from code and the content like the
    showcase world, never shipped as saves. A world of generator type \c {"benchmark"}
    (QcWorldGenerators::benchmark) names one as its options. */
namespace QcBenchmarkWorlds {

/*! The horde: 1000 zombies in a walled arena at night (QcHordeArena). */
inline constexpr auto horde = "horde";
/*! The machines: slime and honey flying machines over flat ground (QcMachineField). */
inline constexpr auto machines = "machines";

/*! Returns the names of the prepared worlds. */
[[nodiscard]] QStringList names();
/*! Returns whether \a name names a prepared world. */
[[nodiscard]] bool isKnown(const QString &name);
/*! Returns the layout of the prepared world \a name built from the blocks and creatures of
    \a content; none for an unknown name. */
[[nodiscard]] std::optional<QcBenchmarkPlan> plan(const QString &name, const QcContentRegistry &content);
/*! Returns the flat ground every prepared world stands on, from y 0 up: bedrock, stone, dirt and
    grass of \a content (stone for what it lacks). */
[[nodiscard]] QList<QcBlockId> groundColumn(const QcContentRegistry &content);

} // namespace QcBenchmarkWorlds
