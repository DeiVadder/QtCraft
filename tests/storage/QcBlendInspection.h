// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcChunkPos.h"
#include "common/world/QcChunk.h"
#include "worldgen/blending/QcBlendField.h"
#include "worldgen/blending/QcBlendGrid.h"
#include "worldgen/blending/QcChunkShape.h"

#include <QHash>
#include <QImage>
#include <QList>
#include <QSet>
#include <QStringList>

#include <memory>
#include <utility>

class QcWorldGenerator;

// What a ring looks like from outside, counted over all its columns (test_generator_blend).
struct QcBlendFindings
{
    // The columns compared at the two ends of the ring and those that differ.
    int innerColumns = 0;
    int innerDifferent = 0;
    int outerColumns = 0;
    int outerDifferent = 0;
    // The greatest step of the ground between neighbours beyond what the versions have there, and
    // the greatest step of the hard seam the ring replaces.
    int worstExcess = 0;
    int hardSeam = 0;
    // Blocks without a neighbour that are not plants on the ground, water next to air, per ring.
    int floating = 0;
    int waterWalls = 0;
    // The blocks floating in the ring that do not float in a column copied whole from a version.
    int floatingNew = 0;
    // The same in the two versions alone.
    int floatingInVersions = 0;
    int waterWallsInVersions = 0;
    // Columns with water in the ring that are dry in both versions, and how many of them lie
    // apart from every column wet in a version.
    int wetButDry = 0;
    int strayWater = 0;
};

// Inspects a blended ring against its two versions: the findings the test checks, and a picture
// of the ring with the columns behind each finding marked.
class QcBlendInspection
{
public:
    // The chunks of a ring.
    using Chunks = QHash<QcChunkPos, std::shared_ptr<QcChunk>>;
    // A column in world coordinates.
    using Column = std::pair<int, int>;

    // The two versions of a ring, and the seed of its blend.
    struct Versions
    {
        const QcWorldGenerator &older;
        const QcWorldGenerator &newer;
        quint64 seed = 1;
    };

    // Inspects `ring`, the blend of `versions` over `field`.
    QcBlendInspection(const Chunks &ring, const QcBlendField &field, Versions versions);

    [[nodiscard]] const QcBlendFindings &findings() const { return m_findings; }
    // The older version, the ring and the newer version side by side, seen from above, `scale`
    // pixels per column; the columns of the findings in the ring are marked.
    [[nodiscard]] QImage picture(int scale) const;
    // The columns behind the findings, each with what was found there, for the log.
    [[nodiscard]] QStringList marks(int most) const;

private:
    using Shapes = QHash<QcChunkPos, QcChunkShape>;

    // A block without a neighbour, and whether it lies on water.
    struct Floater
    {
        QcBlockPos at;
        QcBlockId block = qcAirBlockId;
        bool onWater = false;
    };

    // What one chunk shows of loose blocks.
    struct Loose
    {
        QList<Floater> floating;
        QList<Column> walls;
    };

    enum Mark : unsigned char {
        Floating = 1,
        WaterWall = 2,
        Step = 4,
        WetOnly = 8,
        EndDifferent = 16,
    };

    static Loose looseIn(const Chunks &chunks, QcChunkPos pos, const QcWorldGenerator &generator);
    void inspectChunk(QcChunkPos pos, const QcBlendField &field);
    void compareEnds(QcChunkPos pos, const QcBlendField &field);
    // Counts the floating blocks of the ring that do not float as in a version.
    void countNewFloating();
    // Whether the column `local` of the ring's chunk `pos` equals the version's (`newer` or the
    // older) but for the caves the blend sealed there.
    [[nodiscard]] bool sameButSealed(QcChunkPos pos, std::pair<int, int> local, bool newer) const;
    // The greatest difference of the ground between the versions in a column.
    [[nodiscard]] int hardSeam() const;
    // Measures the steps of the ring's ground beyond the versions', marking those over `allowed`.
    void measureSteps(int allowed);
    void countStrayWater();
    void mark(Column column, Mark kind);
    [[nodiscard]] QImage panel(const Shapes &shapes, bool marked) const;

    const QcWorldGenerator &m_older;
    const QcWorldGenerator &m_newer;
    const Chunks &m_ring;
    Chunks m_olderChunks;
    Chunks m_newerChunks;
    Shapes m_shapes;
    Shapes m_olderShapes;
    Shapes m_newerShapes;
    std::unique_ptr<const QcBlendGrid> m_grid;
    QHash<Column, unsigned char> m_marks;
    QList<Floater> m_floaters;
    // The floating blocks of the versions, and what floats on their water.
    QSet<QcBlockPos> m_olderFloating;
    QSet<QcBlockPos> m_newerFloating;
    QSet<QcBlockId> m_onWater;
    QcBlendFindings m_findings;
};
