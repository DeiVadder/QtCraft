// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Rain and snow keep up with fast flight (stage 102.6, decision E-1445): with the eye moving at
// creative and elytra speeds sideways and climbing or diving, the leading half of the box around
// the eye stays as full as at rest after 1 s and 5 s; no particle wraps into a covered column; the
// budget holds; an update costs about as much as at rest (logged). The ambient particles of the
// atmosphere, which spawn all around the eye every tick, are measured for comparison (logged).

#include "clientcore/session/QcClientWorld.h"
#include "clientcore/weather/QcAtmosphereParticles.h"
#include "clientcore/weather/QcClientWeather.h"
#include "clientcore/weather/QcPrecipitationField.h"
#include "fixtures/QcTestWorld.h"

#include <QElapsedTimer>
#include <QTest>

#include <cmath>

using namespace Qt::StringLiterals;

namespace {

constexpr double frame = 1.0 / 60.0;

// A flight: where it starts, its velocity in metres per second and its name in the log.
struct Flight
{
    QcVec3 start;
    QcVec3 velocity;
    const char *name = "";
};

// The share of the box around the eye that lies ahead along `velocity` (the upper or lower half
// when the eye climbs or dives, about the middle of the box's height).
bool ahead(const QcVec3 &offset, const QcVec3 &velocity)
{
    if (velocity.x != 0.0 || velocity.z != 0.0) {
        return offset.x * velocity.x + offset.z * velocity.z > 0.0;
    }
    const double middle = (QcPrecipitationField::reachUp - QcPrecipitationField::reachDown) / 2.0;
    return (offset.y - middle) * velocity.y > 0.0;
}

} // namespace

class TestPrecipitationFlight : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = std::make_shared<const QcContentRegistry>(qcMakeTestContent());

    QcBlockId stone() const { return *m_content->blockId(u"test:stone"_s); }

    // Chunks x -2..12, z -2..1 with a stone floor at y 60; the chunks x 3 and 7 (z 0) carry a stone
    // roof at y 75, which the flights along x pass under.
    std::unique_ptr<QcClientWorld> flightWorld() const
    {
        auto world = std::make_unique<QcClientWorld>(m_content);
        for (int cx = -2; cx <= 12; ++cx) {
            for (int cz = -2; cz <= 1; ++cz) {
                auto chunk = std::make_shared<QcChunk>(QcChunkPos{cx, cz});
                const bool roofed = (cx == 3 || cx == 7) && cz == 0;
                for (int x = 0; x < QcWorld::chunkSize; ++x) {
                    for (int z = 0; z < QcWorld::chunkSize; ++z) {
                        chunk->setBlock(x, 60, z, stone());
                        if (roofed) {
                            chunk->setBlock(x, 75, z, stone());
                        }
                    }
                }
                world->setChunk(chunk);
            }
        }
        return world;
    }

    static QcClientWeather raining(QcWeather::Climate climate)
    {
        QcClientWeather weather;
        weather.receive({1.0f, 0.0f, climate});
        for (int tick = 0; tick < 200; ++tick) {
            weather.tick(static_cast<quint64>(tick));
        }
        return weather;
    }

    static qsizetype aheadCount(const QcPrecipitationField &field, const QcVec3 &eye, const QcVec3 &velocity)
    {
        return std::ranges::count_if(field.particles(), [&](const QcPrecipitationField::Particle &particle) {
            return ahead(particle.position - eye, velocity);
        });
    }

    // Particles ahead in a field that rested at `eye` for 3 s.
    static qsizetype restingCount(const QcClientWorld &world, const QcClientWeather &weather, const QcVec3 &eye, const QcVec3 &velocity)
    {
        QcPrecipitationField field;
        for (int i = 0; i < 180; ++i) {
            field.update(world, weather, eye, frame);
        }
        return aheadCount(field, eye, velocity);
    }

    // Every particle lies above the top of its column, and there are at most the budget.
    static bool underOpenSky(QcPrecipitationField &field, const QcClientWorld &world)
    {
        if (field.particles().size() > field.budget()) {
            return false;
        }
        return std::ranges::all_of(field.particles(), [&](const QcPrecipitationField::Particle &particle) {
            const QcVec3 &p = particle.position;
            return p.y >= field.columnTop(world, static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.z))) + 1;
        });
    }

private slots:
    void fieldKeepsUpWithTheEye_data()
    {
        QTest::addColumn<bool>("snow");
        QTest::addColumn<double>("across");
        QTest::addColumn<double>("up");
        for (const bool snow : {false, true}) {
            const QString kind = snow ? u"snow"_s : u"rain"_s;
            QTest::newRow(qPrintable(kind + u" at rest"_s)) << snow << 0.0 << 0.0;
            QTest::newRow(qPrintable(kind + u" at 10 m/s"_s)) << snow << 10.0 << 0.0;
            QTest::newRow(qPrintable(kind + u" at 30 m/s"_s)) << snow << 30.0 << 0.0;
            QTest::newRow(qPrintable(kind + u" climbing at 20 m/s"_s)) << snow << 0.0 << 20.0;
            QTest::newRow(qPrintable(kind + u" diving at 20 m/s"_s)) << snow << 0.0 << -20.0;
        }
    }

    void fieldKeepsUpWithTheEye()
    {
        QFETCH(bool, snow);
        QFETCH(double, across);
        QFETCH(double, up);
        const QcVec3 velocity{across, up, 0.0};
        const std::unique_ptr<QcClientWorld> world = flightWorld();
        const QcClientWeather weather = raining(snow ? QcWeather::Climate{false, 0} : QcWeather::Climate{false, QcWeather::noSnow});
        // A dive starts high so that it ends above the floor; the others fly 10 blocks above it.
        const QcVec3 start{0.5, velocity.y < 0.0 ? 175.0 : 70.0, 0.5};
        // At rest the halves are taken as for a flight along x.
        const QcVec3 measured = across == 0.0 && up == 0.0 ? QcVec3{1.0, 0.0, 0.0} : velocity;

        QcPrecipitationField field;
        for (int i = 0; i < 180; ++i) {
            field.update(*world, weather, start, frame);
        }
        QCOMPARE(field.particles().size(), field.budget());

        QcVec3 eye = start;
        QElapsedTimer clock;
        qint64 nanoseconds = 0;
        for (int i = 1; i <= 300; ++i) {
            eye = eye + velocity * frame;
            clock.start();
            field.update(*world, weather, eye, frame);
            nanoseconds += clock.nsecsElapsed();
            QVERIFY2(underOpenSky(field, *world), qPrintable(u"frame %1"_s.arg(i)));
            if (i != 60 && i != 300) {
                continue;
            }
            const qsizetype moving = aheadCount(field, eye, measured);
            const qsizetype resting = restingCount(*world, weather, eye, measured);
            qInfo("%s: after %d s %lld particles ahead, %lld at rest there (%.0f %%), %lld in all", QTest::currentDataTag(), i / 60,
                  static_cast<qint64>(moving), static_cast<qint64>(resting), 100.0 * static_cast<double>(moving) / static_cast<double>(resting),
                  static_cast<qint64>(field.particles().size()));
            QVERIFY(resting > 0);
            QVERIFY2(moving * 5 >= resting * 4, qPrintable(u"%1 ahead, %2 at rest"_s.arg(moving).arg(resting)));
        }
        QVERIFY(field.particles().size() >= field.budget() * 9 / 10);
        qInfo("%s: %.4f ms per update", QTest::currentDataTag(), static_cast<double>(nanoseconds) / 1e6 / 300.0);
    }

    // For comparison only (logged): the white ash of a biome around an eye flying at 30 m/s, ahead
    // of the eye within the near box, against the same eye at rest.
    void atmosphereAtElytraSpeed()
    {
        const std::unique_ptr<QcClientWorld> world = flightWorld();
        QcBiomeAtmosphere atmosphere;
        atmosphere.particles = {{QcParticleKind::WhiteAsh, 0.12}};
        const QcVec3 velocity{30.0, 0.0, 0.0};
        const auto nearAhead = [](const QcAtmosphereParticles &particles, const QcVec3 &eye) {
            return std::ranges::count_if(particles.particles(), [&eye](const QcAtmosphereParticles::Particle &particle) {
                const QcVec3 d = particle.position - eye;
                return d.x > 0.0 && d.x < 16.0 && std::abs(d.y) < 16.0 && std::abs(d.z) < 16.0;
            });
        };

        QcAtmosphereParticles flying;
        QcVec3 eye{0.5, 70.0, 0.5};
        for (int i = 0; i < 300; ++i) {
            flying.update(*world, atmosphere, eye, frame);
        }
        const qsizetype before = nearAhead(flying, eye);
        for (int i = 0; i < 180; ++i) {
            eye = eye + velocity * frame;
            flying.update(*world, atmosphere, eye, frame);
        }
        QcAtmosphereParticles resting;
        for (int i = 0; i < 300; ++i) {
            resting.update(*world, atmosphere, eye, frame);
        }
        const qsizetype moving = nearAhead(flying, eye);
        const qsizetype still = nearAhead(resting, eye);
        qInfo("white ash ahead: %lld at rest before, %lld after 3 s at 30 m/s, %lld at rest there (%.0f %%)", static_cast<qint64>(before),
              static_cast<qint64>(moving), static_cast<qint64>(still), still > 0 ? 100.0 * static_cast<double>(moving) / static_cast<double>(still) : 0.0);
        QVERIFY(still > 0);
    }
};

QTEST_GUILESS_MAIN(TestPrecipitationFlight)

#include "test_precipitation_flight.moc"
