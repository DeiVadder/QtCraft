// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/benchmark/QcBenchmarkWorlds.h"

#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/benchmark/QcHordeArena.h"
#include "worldgen/benchmark/QcMachineField.h"

#include <array>

using namespace Qt::StringLiterals;

namespace QcBenchmarkWorlds {

QStringList names()
{
    return {QString::fromLatin1(horde), QString::fromLatin1(machines)};
}

bool isKnown(const QString &name)
{
    return names().contains(name);
}

std::optional<QcBenchmarkPlan> plan(const QString &name, const QcContentRegistry &content)
{
    if (name == QLatin1StringView(horde)) {
        return QcHordeArena::plan(content);
    }
    if (name == QLatin1StringView(machines)) {
        return QcMachineField::plan(content);
    }
    return std::nullopt;
}

QList<QcBlockId> groundColumn(const QcContentRegistry &content)
{
    static constexpr std::array<const char *, 5> layers{"bedrock", "stone", "stone", "dirt", "grass_block"};
    const QcBlockId fallback = content.blockId(u"qtcraft:stone"_s).value_or(qcAirBlockId);
    QList<QcBlockId> column;
    for (const char *layer : layers) {
        column.append(content.blockId(u"qtcraft:"_s + QLatin1StringView(layer)).value_or(fallback));
    }
    return column;
}

} // namespace QcBenchmarkWorlds
