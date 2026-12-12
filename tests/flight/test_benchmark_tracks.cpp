// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/camera/QcFlightCamera.h"
#include "common/content/dimensions/QcDimensionDefinition.h"
#include "common/flight/QcFlightPath.h"
#include "common/world/QcGeneratorVersion.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/benchmark/QcBenchmarkGenerator.h"
#include "worldgen/generators/QcWorldGenerators.h"

#include <QHash>
#include <QTest>

#include <array>
#include <cmath>
#include <memory>

using namespace Qt::StringLiterals;

// The camera flights of the base content fly through open air (decisions E-1290, E-1331): at every
// quarter second the eye of the figure and the camera behind it are in a cell without a solid block
// or a liquid of the world the track names, generated (fixed generator version and seed, so no
// random seed: the tracks are the data under test) or prepared; a track of the world the player is in
// (the credits', decision E-1667) in its dimension as the newest generator makes it for a few seeds.
// The camera does not move closer at walls (decision E-1294), so a track that grazes a hill shows
// its inside.
class TestBenchmarkTracks : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    // The seeds of the worlds a track of the world the player is in is checked in.
    static constexpr std::array<qint64, 3> currentSeeds{0, 1, 77};

    // The version a track's world is generated with: its own, or for the world the player is in
    // the newest of its dimension's series.
    static int versionOf(const QcFlightWorld &world)
    {
        if (!world.current) {
            return world.generatorVersion;
        }
        if (world.dimension == u"qtcraft:end"_s) {
            return QcGeneratorVersion::end.current;
        }
        return world.dimension == u"qtcraft:nether"_s ? QcGeneratorVersion::nether.current : QcGeneratorVersion::current;
    }

    // The generator of the world of `track` with `seed`; null for one the game cannot make.
    std::unique_ptr<QcWorldGenerator> generatorOf(const QcFlightTrack &track, qint64 seed) const
    {
        const QcFlightWorld &world = track.world;
        if (!world.prepared.isEmpty()) {
            return std::make_unique<QcBenchmarkGenerator>(*m_content, world.prepared);
        }
        const QcDimensionDefinition *dimension = m_content->worldgen().dimension(world.dimension);
        if (dimension != nullptr && !dimension->isOverworld()) {
            return QcWorldGenerators::createDimension(*dimension, m_content, seed, versionOf(world));
        }
        return QcWorldGenerators::create(world.generator, m_content, seed, {}, versionOf(world));
    }

    // The cells of one world, generated chunk by chunk as the track reaches them.
    class Cells
    {
    public:
        Cells(const QcWorldGenerator &generator, const QcContentRegistry &content)
            : m_generator(generator)
            , m_content(content)
        {
        }
        // The block that fills the cell at `at` (solid or liquid); empty when it is open.
        QString blocked(const QcVec3 &at)
        {
            const QcBlockPos cell{static_cast<int>(std::floor(at.x)), static_cast<int>(std::floor(at.y)), static_cast<int>(std::floor(at.z))};
            std::shared_ptr<QcChunk> &chunk = m_chunks[cell.chunk()];
            if (!chunk) {
                chunk = m_generator.generate(cell.chunk());
            }
            const QcBlockDefinition &block = m_content.block(chunk->block(cell.localX(), cell.y, cell.localZ()));
            return block.solid || block.liquid ? block.name : QString();
        }

    private:
        const QcWorldGenerator &m_generator;
        const QcContentRegistry &m_content;
        QHash<QcChunkPos, std::shared_ptr<QcChunk>> m_chunks;
    };

private slots:
    void theTracksFlyThroughOpenAir_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<qint64>("seed");
        for (const QcFlightTrack &track : m_content->flights()) {
            if (!track.world.current) {
                QTest::addRow("%s", qPrintable(track.name)) << track.name << track.world.seed;
                continue;
            }
            for (const qint64 seed : currentSeeds) {
                QTest::addRow("%s seed %lld", qPrintable(track.name), static_cast<long long>(seed)) << track.name << seed;
            }
        }
    }

    void theTracksFlyThroughOpenAir()
    {
        QFETCH(QString, name);
        QFETCH(qint64, seed);
        const QcFlightTrack *track = m_content->flight(name);
        QVERIFY(track);
        const std::unique_ptr<QcWorldGenerator> generator = generatorOf(*track, seed);
        QVERIFY2(generator, qPrintable(track->world.generator));
        QCOMPARE(generator->warnings(), QStringList());

        Cells cells(*generator, *m_content);
        const QcFlightPath path(*track);
        QStringList hits;
        constexpr double sampleStep = 0.25;
        const int samples = static_cast<int>(std::floor(path.duration() / sampleStep));
        for (int step = 0; step <= samples; ++step) {
            const double seconds = step * sampleStep;
            const QcFlightSample sample = path.at(seconds);
            const QString eye = cells.blocked(sample.eye);
            const QString camera = cells.blocked(QcFlightCamera::place(sample, QcCameraMode::Behind).position);
            if (!eye.isEmpty() || !camera.isEmpty()) {
                hits.append(u"%1 s at %2 %3 %4: eye %5, camera %6"_s.arg(seconds)
                                .arg(sample.eye.x, 0, 'f', 0)
                                .arg(sample.eye.y, 0, 'f', 0)
                                .arg(sample.eye.z, 0, 'f', 0)
                                .arg(eye.isEmpty() ? u"open"_s : eye, camera.isEmpty() ? u"open"_s : camera));
            }
        }
        QVERIFY2(hits.isEmpty(), qPrintable(hits.join(u"; "_s)));
    }
};

QTEST_GUILESS_MAIN(TestBenchmarkTracks)
#include "test_benchmark_tracks.moc"
