// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/blockrules/QcChorusSketch.h"
#include "common/world/QcBlockAccess.h"

#include <optional>

class QcContentRegistry;
struct QcBlockDefinition;

/*! \brief The stems and flowers of chorus plants in a world (decision E-1360, blocks with
    QcBlockDefinition::chorus), as in the role model: what holds them, how a stem joins the cells
    around it and which blocks the cells of a QcChorusSketch become.

    A stem stays on a stem or its ground below, or beside a stem that stands on one, but not beside
    one while stems or blocks lie both above and below it (\c {ChorusPlantBlock.canSurvive}). A
    flower stays on a stem or the ground, or over air with exactly one stem beside it and nothing
    else (\c {ChorusFlowerBlock.canSurvive}). A neighbour of a chunk that is not loaded never lets
    a part fall. */
namespace QcChorusRules {

/*! Returns what the cell at \a pos of \a world holds for the chorus plant of \a part (a stem or
    flower of it). */
[[nodiscard]] QcChorusSketch::Cell cellAt(const QcBlockAccess &world, QcBlockPos pos, const QcBlockDefinition &part);
/*! Returns the look of \a world for a sketch of the plant of \a part. */
[[nodiscard]] QcChorusSketch::Look look(const QcBlockAccess &world, const QcBlockDefinition &part);
/*! Returns whether the chorus part \a id at \a pos of \a world still has what holds it. */
[[nodiscard]] bool isHeld(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id);
/*! Returns the stem \a id at \a pos joined to the sides of \a world where a stem, a flower or
    (below) its ground lies; sides towards a chunk that is not loaded keep their value. */
[[nodiscard]] QcBlockId connectedState(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id);
/*! Returns the block the cell \a grown of a sketch of the plant of the flower \a flower (any
    state) becomes in \a content: its stem, or the flower of the grown age; none when the cell is
    neither or the content lacks it. */
[[nodiscard]] std::optional<QcBlockId> blockOf(const QcContentRegistry &content, QcBlockId flower, const QcChorusSketch::Grown &grown);

} // namespace QcChorusRules
