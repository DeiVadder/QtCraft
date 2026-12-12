// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/worldgen/QcLichenDefinition.h"
#include "common/geometry/QcBlockFace.h"
#include "common/geometry/QcBlockPos.h"
#include "common/world/QcChunk.h"
#include "common/world/QcGeneratorVersion.h"

#include <QSet>

#include <vector>

class QRandomGenerator;
class QcContentRegistry;
class QcTerrainColumnGrid;

/*! \brief Grows the glow lichen on the ceilings and walls of the caves of a chunk from generator
    version 4 on (QcLichenSettings, decision E-1536), as the role model's multiface growth
    feature.

    Each try draws a cell of the chunk deep enough below its column's surface; from an air cell it
    looks along the allowed sides in a drawn order for a cell beside a block the lichen grows on,
    covers that side and, by chance, spreads it once (QcMultifaceRules::spread). Everything stays
    inside the chunk, so a chunk grows the same whatever its neighbours hold. Deterministic per
    seed and chunk, the same on every platform, and thread-safe. */
class QcGlowLichen
{
public:
    /*! The first generator version with glow lichen. */
    static constexpr int firstVersion = QcGeneratorVersion::deepWorld;

    /*! The lichen of the world with \a seed from the terrain settings of \a content. */
    QcGlowLichen(const QcContentRegistry &content, quint64 seed);

    /*! Sets the world generator version to \a version: no lichen before firstVersion. */
    void setVersion(int version) { m_enabled = version >= firstVersion; }

    /*! Grows the lichen in the caves of \a chunk, whose terrain heights \a columns tell; nothing
        before version 4 or without a lichen block. */
    void place(QcChunk &chunk, const QcTerrainColumnGrid &columns) const;

private:
    // Grows from the air cell `origin` (world coordinates in `chunk`); returns whether it did.
    bool growFrom(QcChunk &chunk, QcBlockPos origin, QRandomGenerator &random) const;
    // Covers a side of the cell `pos` (air or lichen) out of `sides` that lies on a block the
    // lichen grows on, and spreads it by chance; returns whether it covered one.
    bool coverSide(QcChunk &chunk, QcBlockPos pos, const std::vector<QcBlockFace> &sides, QRandomGenerator &random) const;
    // The allowed sides in an order drawn by `random`, without `except` (none for Down).
    [[nodiscard]] std::vector<QcBlockFace> sides(QRandomGenerator &random, QcBlockFace except = QcBlockFace::Down) const;
    // Whether the block at `pos` of `chunk` is one the lichen grows on.
    [[nodiscard]] bool growsOn(const QcChunk &chunk, QcBlockPos pos) const;

    const QcContentRegistry &m_content;
    QcLichenSettings m_settings;
    quint64 m_seed = 0;
    // The lichen covering no side, air without one.
    QcBlockId m_bare = qcAirBlockId;
    QSet<QString> m_on;
    bool m_enabled = true;
};
