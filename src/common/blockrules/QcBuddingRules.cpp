// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcBuddingRules.h"

#include "common/blockrules/QcBlockRules.h"
#include "common/content/registry/QcContentRegistry.h"

using namespace Qt::StringLiterals;

namespace QcBuddingRules {

std::optional<QcBlockId> budFacing(const QcContentRegistry &content, const QString &stage, QcBlockFace face)
{
    const std::optional<QcBlockId> bud = content.blockId(stage);
    if (!bud) {
        return std::nullopt;
    }
    return content.withProperty(*bud, u"facing"_s, QcBlockRules::faceName(face));
}

std::optional<QcBlockId> grownAt(const QcContentRegistry &content, const QcBuddingDefinition &budding, QcBlockId there, QcBlockFace face)
{
    if (!budding.buds()) {
        return std::nullopt;
    }
    if (there == qcAirBlockId) {
        return budFacing(content, budding.stages.constFirst(), face);
    }

    // A stage grows on only while it faces out of this face: one on another face of the cell
    // belongs to another budding block.
    if (!content.isValidBlock(there) || content.property(there, u"facing"_s) != QcBlockRules::faceName(face)) {
        return std::nullopt;
    }
    const qsizetype stage = budding.stages.indexOf(content.block(there).name);
    if (stage < 0 || stage + 1 >= budding.stages.size()) {
        return std::nullopt;
    }
    return budFacing(content, budding.stages.at(stage + 1), face);
}

} // namespace QcBuddingRules
