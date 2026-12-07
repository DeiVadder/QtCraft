// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The atmosphere of the End on the client (decisions E-1390 to E-1395): its music and the fight's,
// its ambience, the healing beam, the trails, the block particles and the sounds made from motion.

#include "clientcore/entitymeshes/QcCrystalBeams.h"
#include "clientcore/music/QcMusicDirector.h"
#include "clientcore/session/QcClientBossBars.h"
#include "clientcore/session/QcClientEntity.h"
#include "clientcore/sound/QcMotionSounds.h"
#include "clientcore/sound/QcMusicArrangement.h"
#include "clientcore/sound/QcMusicComposer.h"
#include "clientcore/sound/QcSoundCategorizer.h"
#include "clientcore/weather/QcAtmosphereParticles.h"
#include "clientcore/weather/QcFlightTrails.h"
#include "common/content/mobs/QcMobJoint.h"
#include "common/content/registry/QcBaseContent.h"
#include "common/physics/QcEntityMotion.h"
#include "common/physics/QcPhysics.h"
#include "common/protocol/QcEntityMessages.h"
#include "fixtures/QcTestWorld.h"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

const QString endDimension = u"qtcraft:end"_s;
const QString dragonKind = u"qtcraft:shade_dragon"_s;

// Lets `seconds` pass for `director` in steps of a quarter second; returns every action but None.
QList<QcMusicDirector::Action> run(QcMusicDirector &director, double seconds)
{
    QList<QcMusicDirector::Action> actions;
    const auto steps = static_cast<int>(std::ceil(seconds / 0.25));
    for (int step = 0; step < steps; ++step) {
        const QcMusicDirector::Action action = director.advance(0.25);
        if (action.kind != QcMusicDirector::Action::Kind::None) {
            actions.append(action);
        }
    }
    return actions;
}

int countOf(const QList<QcAtmosphereParticles::Particle> &particles, QcParticleKind kind)
{
    return static_cast<int>(std::ranges::count(particles, kind, &QcAtmosphereParticles::Particle::kind));
}

} // namespace

class TestEndAtmosphere : public QObject
{
    Q_OBJECT

    std::shared_ptr<const QcContentRegistry> m_base;

    const QcContentRegistry &content() const { return *m_base; }

    QcClientEntity creature(quint32 id, const QString &kind, const QcVec3 &at) const
    {
        QcClientEntity entity;
        entity.id = id;
        entity.kind = QcEntityKind::Creature;
        entity.creatureType = *content().mobKind(kind);
        entity.position = at;
        entity.previousPosition = at;
        return entity;
    }

    QcClientEntity projectile(quint32 id, const QString &item, const QcVec3 &at) const
    {
        QcClientEntity entity;
        entity.id = id;
        entity.kind = QcEntityKind::Projectile;
        entity.item.item = *content().itemId(item);
        entity.item.count = 1;
        entity.position = at;
        entity.previousPosition = at;
        return entity;
    }

private slots:
    void initTestCase()
    {
        const QcResult<QcBaseContent::Loaded> base = QcBaseContent::load();
        QVERIFY(base);
        m_base = base->registry;
    }

    // Every biome of the End sends the same atmosphere: its hums and its music (decision E-1391).
    void endBiomesHumAndPlayTheirMusic()
    {
        for (const QString &biome : {u"the_end"_s, u"end_highlands"_s, u"end_midlands"_s, u"end_barrens"_s, u"end_small_islands"_s}) {
            const QcBiomeDefinition *found = content().worldgen().biome(u"qtcraft:"_s + biome);
            QVERIFY2(found, qPrintable(biome));
            const QcBiomeAtmosphere &atmosphere = found->atmosphere;
            QCOMPARE(atmosphere.loop, u"qtcraft:ambient.end.loop"_s);
            QCOMPARE(atmosphere.additions, u"qtcraft:ambient.end.additions"_s);
            QVERIFY(atmosphere.music);
            QCOMPARE(atmosphere.music->scale, QcMusicStyle::Scale::Minor);
            QVERIFY(atmosphere.music->drone);
            // Sky and fog stay the dimension's.
            QVERIFY(!atmosphere.fogColour && !atmosphere.fogStart && !atmosphere.fogEnd);
        }
    }

    // The End's pieces take the End's layout and the biome's style; the fight's own style wins
    // over the biome's (decisions E-1390, E-1391).
    void endAndFightHaveTheirArrangements()
    {
        const QcMusicDirector::Situation end = QcMusicDirector::world(endDimension, u"qtcraft:the_end"_s, 0.0, 0.0f);
        QCOMPARE(QcMusicArrangement::forPlaces(end.places).place, u"dimension:qtcraft:end"_s);
        const QcMusicStyle biome = *content().worldgen().biome(u"qtcraft:the_end"_s)->atmosphere.music;
        QCOMPARE(QcMusicArrangement::forPlaces(end.places).styleFor(biome), biome);
        // The place's own style is the biomes' (for mod biomes and the sound export).
        QCOMPARE(QcMusicArrangement::forPlaces(end.places).styleFor(std::nullopt), biome);

        const QcMusicDirector::Situation fight = QcMusicDirector::fight(dragonKind);
        QCOMPARE(fight.places, QStringList{u"boss:qtcraft:shade_dragon"_s});
        QVERIFY(QcMusicDirector::isFight(fight.family));
        QVERIFY(!QcMusicDirector::isFight(end.family));
        const QcMusicArrangement &arrangement = QcMusicArrangement::forPlaces(fight.places);
        QCOMPARE(arrangement.place, u"boss:qtcraft:shade_dragon"_s);
        const QcMusicStyle style = arrangement.styleFor(biome);
        QVERIFY(style != biome);
        QCOMPARE(style, *arrangement.style);
        // Faster and denser than the End's: a chord a bar, a running broken chord.
        QVERIFY(style.slowestTempo > biome.fastestTempo);
        QCOMPARE(arrangement.barsPerChord, 1);
        QVERIFY(arrangement.keysNotesPerBar > QcMusicArrangement::forPlaces(end.places).keysNotesPerBar);

        // Its pieces keep to it.
        for (quint64 seed = 1; seed <= 3; ++seed) {
            const QcMusicComposer::Piece piece = QcMusicComposer::compose(seed, style, arrangement);
            QVERIFY(piece.minor);
            QVERIFY(piece.beatsPerMinute >= style.slowestTempo && piece.beatsPerMinute <= style.fastestTempo);
            QVERIFY(piece.seconds - QcMusicComposer::tailSeconds(piece) <= arrangement.longestSeconds + 1e-9);
        }
    }

    // A boss bar that asks for music makes the fight the place; one without does not.
    void bossBarsNameTheFight()
    {
        QcClientBossBars bars;
        QVERIFY(bars.musicBoss().isEmpty());
        bars.handle(QcMsg::BossBar{.entity = 7, .kind = u"qtcraft:charred_hydra"_s, .name = {}, .progress = 1.0f, .colour = 0, .shown = true, .music = false});
        QVERIFY(bars.musicBoss().isEmpty());
        bars.handle(QcMsg::BossBar{.entity = 9, .kind = dragonKind, .name = {}, .progress = 0.5f, .colour = 0, .shown = true, .music = true});
        QCOMPARE(bars.musicBoss(), dragonKind);
        bars.handle(QcMsg::BossBar{.entity = 9, .kind = dragonKind, .name = {}, .progress = 0.0f, .colour = 0, .shown = false, .music = true});
        QVERIFY(bars.musicBoss().isEmpty());
        // The dragon's data asks for it.
        QVERIFY(content().mobs()[*content().mobKind(dragonKind)].bossBar->music);
    }

    // The fight's music follows at once and plays without pauses; the End's returns after it
    // (decision E-1390, the role model's boss music).
    void fightMusicReplacesTheEndsAndPlaysOn()
    {
        using Kind = QcMusicDirector::Action::Kind;
        QcMusicDirector director(41);
        director.setSource(QcMusicSource::Generated);
        director.setSituation(QcMusicDirector::world(endDimension, {}, 0.0, 0.0f));
        director.setEnabled(true);
        QList<QcMusicDirector::Action> actions = run(director, QcMusicDirector::firstDelay.longest + 1.0);
        QCOMPARE(actions.size(), 1);
        QCOMPARE(actions.first().kind, Kind::PlayGenerated);
        QVERIFY(director.started(250.0));

        // The fight begins: the End's piece fades and the fight's comes within bossDelay.
        director.setSituation(QcMusicDirector::fight(dragonKind));
        actions = run(director, QcMusicDirector::fadeSeconds + QcMusicDirector::bossDelay.longest + 0.5);
        QCOMPARE(actions.size(), 2);
        QCOMPARE(actions[0].kind, Kind::FadeOut);
        QCOMPARE(actions[1].kind, Kind::PlayGenerated);
        QVERIFY(director.started(30.0));

        // A fight piece ends: the next follows within bossDelay, not after minutes.
        actions = run(director, 30.0 + QcMusicDirector::bossDelay.longest + 0.5);
        QCOMPARE(actions.size(), 1);
        QCOMPARE(actions.first().kind, Kind::PlayGenerated);
        QVERIFY(director.started(30.0));

        // The dragon died: the fight's piece fades, the End's waits its change delay.
        director.setSituation(QcMusicDirector::world(endDimension, {}, 0.0, 0.0f));
        actions = run(director, QcMusicDirector::fadeSeconds + 1.0);
        QCOMPARE(actions.size(), 1);
        QCOMPARE(actions.first().kind, Kind::FadeOut);
        QCOMPARE(director.state(), QcMusicDirector::State::Waiting);
        QVERIFY(director.remaining() >= QcMusicDirector::changeDelay.shortest - 1.0);
    }

    // The new sounds exist and fall under the right sliders (decision E-1150).
    void newSoundsAreCategorised_data()
    {
        QTest::addColumn<QString>("sound");
        QTest::addColumn<QcSoundCategory>("category");
        QTest::newRow("end loop") << u"qtcraft:ambient.end.loop"_s << QcSoundCategory::Ambient;
        QTest::newRow("end additions") << u"qtcraft:ambient.end.additions"_s << QcSoundCategory::Ambient;
        QTest::newRow("dragon flap") << u"qtcraft:mob.shade_dragon.flap"_s << QcSoundCategory::Hostile;
        QTest::newRow("shell open") << u"qtcraft:mob.shellward.open"_s << QcSoundCategory::Hostile;
        QTest::newRow("shell close") << u"qtcraft:mob.shellward.close"_s << QcSoundCategory::Hostile;
        QTest::newRow("chorus grow") << u"qtcraft:block.chorus_flower.grow"_s << QcSoundCategory::Blocks;
        QTest::newRow("chorus death") << u"qtcraft:block.chorus_flower.death"_s << QcSoundCategory::Blocks;
        QTest::newRow("rocket blast") << QString::fromLatin1(QcMotionSounds::blastKey) << QcSoundCategory::Players;
        QTest::newRow("glide wind") << QString::fromLatin1(QcMotionSounds::windKey) << QcSoundCategory::Players;
    }

    void newSoundsAreCategorised()
    {
        QFETCH(QString, sound);
        QFETCH(QcSoundCategory, category);
        const QcSoundDefinition *definition = content().assets().sound(sound);
        QVERIFY2(definition, qPrintable(sound));
        QCOMPARE(QcSoundCategorizer(content()).category(*definition), category);
    }

    // The data names them: wing beats, the lid and the flower.
    void creaturesAndBlocksNameTheirSounds()
    {
        QCOMPARE(content().mobs()[*content().mobKind(dragonKind)].flapSound, u"qtcraft:mob.shade_dragon.flap"_s);
        const QcMobDefinition &shellward = content().mobs()[*content().mobKind(u"qtcraft:shellward"_s)];
        QCOMPARE(shellward.shell->openSound, u"qtcraft:mob.shellward.open"_s);
        QCOMPARE(shellward.shell->closeSound, u"qtcraft:mob.shellward.close"_s);
        const QcBlockDefinition &flower = content().block(*content().blockId(u"qtcraft:chorus_flower"_s));
        QCOMPARE(flower.chorus.growSound, u"qtcraft:block.chorus_flower.grow"_s);
        QCOMPARE(flower.chorus.deathSound, u"qtcraft:block.chorus_flower.death"_s);
    }

    // The dragon heals from its nearest crystal in reach, and the client draws that beam.
    void theBeamRunsToTheNearestCrystalInReach()
    {
        QHash<quint32, QcClientEntity> entities;
        entities.insert(1, creature(1, dragonKind, {0.0, 80.0, 0.0}));
        entities.insert(2, creature(2, u"qtcraft:shade_crystal"_s, {30.0, 80.0, 0.0}));
        entities.insert(3, creature(3, u"qtcraft:shade_crystal"_s, {0.0, 80.0, 20.0}));
        // Beyond the reach of 32 around the body.
        entities.insert(4, creature(4, u"qtcraft:shade_crystal"_s, {0.0, 80.0, -100.0}));
        QList<QcCrystalBeams::Beam> beams = QcCrystalBeams::find(entities, content(), 1.0);
        QCOMPARE(beams.size(), 1);
        QCOMPARE(beams.first().crystalId, 3u);
        QCOMPARE(beams.first().targetId, 1u);
        QCOMPARE(beams.first().target.y, 80.0 + QcCrystalBeams::dragonHeight);

        // Each piece of texture gives eight faces, in the core and in the glow.
        QcEntityMesh core;
        QcCrystalBeams::appendCore(core, beams.first(), 0.0, QRectF(0.0, 0.0, 0.1, 0.1));
        QVERIFY(!core.vertices.isEmpty());
        QCOMPARE(core.vertices.size() % (qsizetype{4} * QcCrystalBeams::sides), 0);
        QcEntityMesh glow;
        QcCrystalBeams::appendGlow(glow, beams.first(), 0.0, QRectF(0.0, 0.0, 0.1, 0.1));
        QCOMPARE(glow.vertices.size(), core.vertices.size());

        // Without a crystal in reach there is none; a dying dragon draws none either.
        entities.remove(2);
        entities.remove(3);
        QVERIFY(QcCrystalBeams::find(entities, content(), 1.0).isEmpty());
        entities.insert(3, creature(3, u"qtcraft:shade_crystal"_s, {0.0, 80.0, 20.0}));
        entities[1].deathTicks = 5;
        QVERIFY(QcCrystalBeams::find(entities, content(), 1.0).isEmpty());
    }

    // A crystal with a beam target (the dragon's revival, decision E-1380) beams to the middle of
    // that block, without a dragon; a dying one does not.
    void aCrystalBeamsToItsTarget()
    {
        QHash<quint32, QcClientEntity> entities;
        QcClientEntity crystal = creature(5, u"qtcraft:shade_crystal"_s, {2.5, 64.0, 0.5});
        entities.insert(5, crystal);
        QVERIFY(QcCrystalBeams::find(entities, content(), 1.0).isEmpty());
        entities[5].beamTarget = QcBlockPos{0, 128, 0};
        const QList<QcCrystalBeams::Beam> beams = QcCrystalBeams::find(entities, content(), 1.0);
        QCOMPARE(beams.size(), 1);
        QCOMPARE(beams.first().crystalId, 5u);
        QCOMPARE(beams.first().targetId, 0u);
        QCOMPARE(beams.first().target, (QcVec3{0.5, 128.5, 0.5}));
        QCOMPARE(beams.first().crystal.y, 64.0 + content().mobs()[*content().mobKind(u"qtcraft:shade_crystal"_s)].height * 0.5);
        entities[5].deathTicks = 2;
        QVERIFY(QcCrystalBeams::find(entities, content(), 1.0).isEmpty());
    }

    // The shade flame trails dragon's breath, the shellward's spark end rod sparks, the rocket
    // sparks while it pushes and bursts as it burns out.
    void flyingThingsLeaveTrails()
    {
        QHash<quint32, QcClientEntity> entities;
        entities.insert(1, projectile(1, u"qtcraft:shade_flame"_s, {1.0, 70.0, 1.0}));
        entities.insert(2, projectile(2, u"qtcraft:shellward_spark"_s, {5.0, 70.0, 1.0}));
        entities.insert(3, projectile(3, u"qtcraft:arrow"_s, {9.0, 70.0, 1.0}));
        QcEntityMotion player;
        player.position = {0.0, 100.0, 0.0};
        player.velocity = {20.0, -2.0, 0.0};
        QList<QcFlightTrails::Trail> trails = QcFlightTrails::trailsOf(entities, content(), player);
        QCOMPARE(trails.size(), 2);
        const auto kinds = [&trails] {
            QList<QcParticleKind> list;
            for (const QcFlightTrails::Trail &trail : std::as_const(trails)) {
                list.append(trail.kind);
            }
            return list;
        };
        QVERIFY(kinds().contains(QcParticleKind::DragonBreath));
        QVERIFY(kinds().contains(QcParticleKind::EndRod));

        player.gliding = true;
        player.boostTicks = 10;
        QcFlightTrails flights;
        QVERIFY(!flights.burstOf(player));
        trails = QcFlightTrails::trailsOf(entities, content(), player);
        QCOMPARE(trails.size(), 3);
        QCOMPARE(trails.last().kind, QcParticleKind::FireworkSpark);
        // Behind the player, against the flight.
        QVERIFY(trails.last().at.x < player.position.x);
        // It spreads over the way of the last tick, so a fast glide leaves no gaps.
        QCOMPARE(trails.last().from.x, trails.last().at.x - player.velocity.x * QcPhysics::tickDuration);
        player.boostTicks = 0;
        QVERIFY(flights.burstOf(player));
        QVERIFY(!flights.burstOf(player));

        // The particles come as many as asked for on average.
        QcAtmosphereParticles particles(100000);
        particles.trail(QcParticleKind::DragonBreath, {0.0, 70.0, 0.0}, {0.0, 70.0, 0.0}, 2.0, 10.0);
        QVERIFY(std::abs(countOf(particles.particles(), QcParticleKind::DragonBreath) - 400) <= 2);
        particles.burst(QcParticleKind::FireworkSpark, {0.0, 70.0, 0.0}, QcFlightTrails::burstSparks, QcFlightTrails::burstSpeed);
        QCOMPARE(countOf(particles.particles(), QcParticleKind::FireworkSpark), QcFlightTrails::burstSparks);
        const auto moving = std::ranges::count_if(particles.particles(), [](const QcAtmosphereParticles::Particle &particle) {
            return particle.kind == QcParticleKind::FireworkSpark && particle.velocity.length() > 0.5 * QcFlightTrails::burstSpeed - 1e-9;
        });
        QCOMPARE(moving, QcFlightTrails::burstSparks);
    }

    // End rods give off white sparks inside their cell, end portals smoke above them (the role
    // model's chances 0.3 and 1).
    void endRodsSparkAndPortalsSmoke()
    {
        QcTestWorld world(content());
        const QcBlockPos rod{0, 64, 0};
        const QcBlockPos portal{4, 64, 0};
        world.set(rod, *content().blockId(u"qtcraft:end_rod"_s));
        world.set(portal, *content().blockId(u"qtcraft:end_portal"_s));
        QcAtmosphereParticles particles(100000);
        for (int i = 0; i < 1000; ++i) {
            particles.sampleBlock(world, rod);
            particles.sampleBlock(world, portal);
        }
        const int sparks = countOf(particles.particles(), QcParticleKind::EndRod);
        QVERIFY2(sparks > 240 && sparks < 360, qPrintable(QString::number(sparks)));
        QCOMPARE(countOf(particles.particles(), QcParticleKind::Smoke), 1000);
        for (const QcAtmosphereParticles::Particle &particle : particles.particles()) {
            const QcBlockPos cell = QcBlockPos{static_cast<int>(std::floor(particle.position.x)), static_cast<int>(std::floor(particle.position.y)),
                                               static_cast<int>(std::floor(particle.position.z))};
            QCOMPARE(cell, particle.kind == QcParticleKind::EndRod ? rod : portal.offset(0, 1, 0));
        }
        // The sparks float and glow, the smoke rises.
        QCOMPARE(QcAtmosphereParticles::look(QcParticleKind::EndRod).selfLight, 1.0f);
        QVERIFY(QcAtmosphereParticles::look(QcParticleKind::Smoke).sink < 0.0);
    }

    // A lingering cloud breathes as densely as the role model's, its particles live 20 to 100
    // ticks and drift; a big cloud thins to its own share, which leaves the others their budget
    // (decision E-1392).
    void cloudsBreatheInTheirOwnShare()
    {
        QcAtmosphereParticles small(10);
        constexpr int ticks = 20;
        for (int tick = 0; tick < ticks; ++tick) {
            small.breathe({0.0, 70.0, 0.0}, 2.0, QcPhysics::tickDuration);
        }
        // pi r² a tick: about 251 in 20 ticks, far over the budget of 10.
        QVERIFY(std::abs(countOf(small.particles(), QcParticleKind::DragonBreath) - 251) <= 30);
        for (const QcAtmosphereParticles::Particle &particle : small.particles()) {
            QVERIFY(particle.life >= 20 * QcPhysics::tickDuration - 1e-9 && particle.life <= 100 * QcPhysics::tickDuration + 1e-9);
            QCOMPARE(particle.velocity.y, 0.0);
            QVERIFY(std::abs(particle.velocity.x) <= QcAtmosphereParticles::breathDrift);
        }

        QcAtmosphereParticles big(10);
        for (int tick = 0; tick < 200; ++tick) {
            big.breathe({0.0, 70.0, 0.0}, 7.0, QcPhysics::tickDuration);
        }
        QVERIFY(countOf(big.particles(), QcParticleKind::DragonBreath) <= QcAtmosphereParticles::breathBudget);
        // The first tick of the big cloud is thinned: 3000 / (pi 49 · 40.24) of pi 49.
        QcAtmosphereParticles once(10);
        once.breathe({0.0, 70.0, 0.0}, 7.0, QcPhysics::tickDuration);
        QVERIFY(countOf(once.particles(), QcParticleKind::DragonBreath) <= 76);
        big.trail(QcParticleKind::EndRod, {0.0, 70.0, 0.0}, {0.0, 70.0, 0.0}, 5.0, QcPhysics::tickDuration);
        QCOMPARE(countOf(big.particles(), QcParticleKind::EndRod), 5);
    }

    // A potion's cloud spawns specks in the potion's colour as densely as the breath, on its
    // height and at rest; they live 8 to 40 ticks, rise and share the clouds' budget; the
    // renderer's instance carries their colour (decisions E-1406, E-1407).
    void potionCloudsSpeckleInTheirColour()
    {
        constexpr quint32 pink = 0xcd5cab;
        QcAtmosphereParticles cloud(10);
        for (int tick = 0; tick < 20; ++tick) {
            cloud.breathe({0.0, 70.0, 0.0}, 3.0, QcPhysics::tickDuration, pink);
        }
        // pi r² a tick: about 565 in 20 ticks, none of them breath.
        QVERIFY(std::abs(countOf(cloud.particles(), QcParticleKind::EntityEffect) - 565) <= 50);
        QCOMPARE(countOf(cloud.particles(), QcParticleKind::DragonBreath), 0);
        for (const QcAtmosphereParticles::Particle &particle : cloud.particles()) {
            QCOMPARE(particle.colour, std::optional<quint32>(pink));
            QVERIFY(particle.life >= 8 * QcPhysics::tickDuration - 1e-9 && particle.life <= 40 * QcPhysics::tickDuration + 1e-9);
            QCOMPARE(particle.velocity.length(), 0.0);
            QCOMPARE(particle.position.y, 70.0);
            QVERIFY(std::hypot(particle.position.x, particle.position.z) <= 3.0 + 1e-9);
        }
        QVERIFY(QcAtmosphereParticles::look(QcParticleKind::EntityEffect).lift > 0.0);

        // They rise from rest.
        const QcTestWorld world(content());
        QcAtmosphereParticles rising(10);
        rising.breathe({0.0, 70.0, 0.0}, 1.0, QcPhysics::tickDuration, pink);
        QVERIFY(!rising.particles().isEmpty());
        rising.move(world, {0.0, 70.0, 0.0}, 0.2);
        for (const QcAtmosphereParticles::Particle &particle : rising.particles()) {
            QVERIFY(particle.velocity.y > 0.0 && particle.position.y > 70.0);
        }

        // The instance carries the colour; the breath and the others keep their palette's.
        const QcPrecipitationDrop speck = QcAtmosphereParticles::dropOf(cloud.particles().constFirst(), {0.0, 64.0, 0.0});
        QCOMPARE(speck.palette, static_cast<quint8>(1 + static_cast<int>(QcParticleKind::EntityEffect)));
        QCOMPARE(std::tuple(speck.red, speck.green, speck.blue, speck.tinted), std::tuple(quint8{0xcd}, quint8{0x5c}, quint8{0xab}, quint8{1}));
        QcAtmosphereParticles breath(10);
        breath.breathe({0.0, 70.0, 0.0}, 3.0, QcPhysics::tickDuration);
        QVERIFY(!breath.particles().isEmpty());
        QCOMPARE(QcAtmosphereParticles::dropOf(breath.particles().constFirst(), {}).tinted, quint8{0});
        static_assert(sizeof(QcPrecipitationDrop) == 20);

        // Specks and breath share the clouds' budget, which leaves the others theirs.
        for (int tick = 0; tick < 200; ++tick) {
            breath.breathe({0.0, 70.0, 0.0}, 8.0, QcPhysics::tickDuration, pink);
            breath.breathe({20.0, 70.0, 0.0}, 7.0, QcPhysics::tickDuration);
        }
        const int clouds = countOf(breath.particles(), QcParticleKind::EntityEffect) + countOf(breath.particles(), QcParticleKind::DragonBreath);
        QVERIFY(clouds <= QcAtmosphereParticles::breathBudget);
        breath.trail(QcParticleKind::EndRod, {0.0, 70.0, 0.0}, {0.0, 70.0, 0.0}, 5.0, QcPhysics::tickDuration);
        QCOMPARE(countOf(breath.particles(), QcParticleKind::EndRod), 5);
    }

    // The wings beat once per beat while the dragon flies, none while it sits.
    void wingsBeatOncePerBeat()
    {
        const int beatTicks = static_cast<int>(std::lround(QcMobJoint::beatSeconds / QcPhysics::tickDuration));
        int beats = 0;
        const quint64 lastTick = 10 * static_cast<quint64>(beatTicks);
        for (quint64 tick = 1; tick <= lastTick; ++tick) {
            beats += QcMotionSounds::beats(tick) ? 1 : 0;
        }
        QCOMPARE(beats, 10);

        QHash<quint32, QcClientEntity> entities;
        entities.insert(1, creature(1, dragonKind, {0.0, 80.0, 0.0}));
        entities.insert(2, creature(2, u"qtcraft:pig"_s, {3.0, 64.0, 0.0}));
        quint64 beat = 1;
        while (!QcMotionSounds::beats(beat)) {
            ++beat;
        }
        QcMotionSounds sounds;
        const QcEntityMotion player;
        QList<QcSoundCue> cues = sounds.update(player, entities, content(), beat);
        QCOMPARE(cues.size(), 1);
        QCOMPARE(cues.first().key, u"qtcraft:mob.shade_dragon.flap"_s);
        QCOMPARE(cues.first().origin, QcSoundCue::Origin::Local);
        QVERIFY(sounds.update(player, entities, content(), beat + 1).isEmpty());

        // Perched (the pitch the server sends, QcMsg::perchedAt): no beats.
        entities[1].pitch = 90.0f;
        QVERIFY(QcMsg::perchedAt(entities[1].pitch) >= QcMotionSounds::perchedShare);
        QVERIFY(sounds.update(player, entities, content(), beat + static_cast<quint64>(beatTicks)).isEmpty());
    }

    // The rocket bursts with a sound as it burns out; the wind of a fast glide rises after a
    // second (decision E-1395).
    void rocketBlastsAndGlideWindRises()
    {
        QcMotionSounds sounds;
        QcEntityMotion player;
        player.gliding = true;
        player.velocity = {40.0, 0.0, 0.0};
        player.boostTicks = 2;
        const QHash<quint32, QcClientEntity> none;
        QVERIFY(sounds.update(player, none, content(), 3).isEmpty());
        player.boostTicks = 0;
        const QList<QcSoundCue> cues = sounds.update(player, none, content(), 4);
        QCOMPARE(cues.size(), 1);
        QCOMPARE(cues.first().key, QString::fromLatin1(QcMotionSounds::blastKey));

        QCOMPARE(sounds.glideWind(), 0.0f);
        for (quint64 tick = 5; tick < 5 + QcMotionSounds::windDelayTicks + QcMotionSounds::windRampTicks; ++tick) {
            std::ignore = sounds.update(player, none, content(), tick);
        }
        QCOMPARE(sounds.glideWind(), 1.0f);
        QCOMPARE(QcMotionSounds::windAt(20.0, 100), 0.25f);
        QCOMPARE(QcMotionSounds::windAt(40.0, QcMotionSounds::windDelayTicks - 1), 0.0f);
        player.gliding = false;
        std::ignore = sounds.update(player, none, content(), 100);
        QCOMPARE(sounds.glideWind(), 0.0f);
    }
};

QTEST_GUILESS_MAIN(TestEndAtmosphere)
#include "test_end_atmosphere.moc"
