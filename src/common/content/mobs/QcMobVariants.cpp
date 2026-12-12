// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/mobs/QcMobVariants.h"

#include "common/content/registry/QcContentRegistry.h"

#include <QRandomGenerator>

#include <algorithm>

namespace QcMobVariants {

QcCreatureKindId breedOf(const QcContentRegistry &content, QcCreatureKindId type)
{
    if (!content.mobs().contains(type)) {
        return type;
    }
    return content.mobs()[type].variant.ofKind.value_or(type);
}

bool hasVariants(const QcContentRegistry &content, QcCreatureKindId type)
{
    return std::ranges::any_of(content.mobs(), [type](const QcMobDefinition &kind) { return kind.variant.ofKind == type; });
}

QcCreatureKindId roll(const QcContentRegistry &content, QcCreatureKindId type, double draw)
{
    double share = 0.0;
    for (const QcMobDefinition &kind : content.mobs()) {
        if (kind.variant.ofKind != type) {
            continue;
        }
        share += kind.variant.chance;
        if (draw < share) {
            return content.mobKind(kind.name).value_or(type);
        }
    }
    return type;
}

QcCreatureKindId roll(const QcContentRegistry &content, QcCreatureKindId type, QRandomGenerator &random)
{
    return hasVariants(content, type) ? roll(content, type, random.generateDouble()) : type;
}

} // namespace QcMobVariants
