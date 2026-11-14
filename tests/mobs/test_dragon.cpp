// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/mobs/QcMobHitbox.h"
#include "common/content/mobs/QcMobSerializer.h"
#include "common/core/QcWorldConstants.h"
#include "mobs/QcMobStageFixture.h"
#include "server/bosses/QcDragonBrain.h"
#include "server/explosions/QcBlastBodies.h"
#include "server/explosions/QcServerExplosions.h"
#include "server/gameplay/QcServerEffects.h"
#include "server/projectiles/QcProjectileManager.h"

#include <QDataStream>
#include <QTemporaryDir>
#include <QtMath>

using namespace Qt::StringLiterals;

// The shade dragon (decisions E-1230 to E-1236; the role model's ender dragon): its numbers, the
// hitbox of parts and what each part takes, its phases from the circle to the perch and back, its
// fireball and breath with their clouds, the crystals that heal it and burst, its boss bar and what
// of it reaches the client. Ticks are stepped by hand; the arena (nodes and perch) is set around
// the stage instead of the End's main island.
class TestDragon : public QcMobStageFixture
{
    Q_OBJECT

private:
    const QcMobDefinition &dragonKind() const { return m_content->mobs()[kind(u"shade_dragon"_s)]; }
    QcCreature *mob(quint32 id) { return m_server->mobs().find(id); }
    QcDragonState &stateOf(quint32 id) { return *mob(id)->dragon; }
    QcVec3 feet() const { return {m_feet.x + 0.5, static_cast<double>(m_feet.y), m_feet.z + 0.5}; }

    // A stage of stone 24 blocks to every side with air up to 30, in survival mode.
    void enterArena()
    {
        joinStage(u"survival"_s);
        loadAround(m_feet, 3);
        floorOf("qtcraft:stone", 24, 30);
    }

    // A dragon at `offset` from the player's feet whose arena is the stage: its nodes 20 above the
    // floor around the player, its perch `perch` from the player's feet.
    quint32 spawnDragon(const QcVec3 &offset, const QcVec3 &perch = {0.0, 0.0, 0.0})
    {
        const quint32 id = m_server->mobs().spawn(kind(u"shade_dragon"_s), feet() + offset, m_server->entities().newId());
        QcDragonState &state = stateOf(id);
        for (int node = 0; node < QcDragonFlight::nodeCount; ++node) {
            const QcVec3 at = QcDragonFlight::nodeOffset(node);
            state.nodes.append({feet().x + at.x, feet().y + 20.0, feet().z + at.z});
        }
        state.perch = feet() + perch;
        return id;
    }

    // The projectiles of the kind `name`.
    QList<QcProjectile> projectilesOf(const QString &name) const
    {
        QList<QcProjectile> found;
        for (const QcProjectile &projectile : m_server->entities().projectiles().all()) {
            if (projectile.type == u"qtcraft:"_s + name) {
                found.append(projectile);
            }
        }
        return found;
    }

    // Ticks until `done` holds, at most `limit` ticks; returns whether it held.
    template<typename Done>
    bool tickUntil(Done done, int limit)
    {
        for (int i = 0; i < limit; ++i) {
            if (done()) {
                return true;
            }
            ticks(1);
        }
        return done();
    }

    QcServerCombat::Blow blowAt(quint32 id, double damage, qsizetype part)
    {
        return {.creature = id, .damage = damage, .from = feet(), .attacker = player().id, .knockback = 0.0, .part = part};
    }

    // The index of the dragon's weak part (its head) and the middle of that part's box.
    qsizetype headPart() const { return std::distance(dragonKind().hitboxes.begin(), std::ranges::find_if(dragonKind().hitboxes, &QcMobHitbox::weak)); }
    QcVec3 middleOfPart(quint32 id, qsizetype part)
    {
        const QcAabb box = QcMobHitboxes::boxes(dragonKind().hitboxes, mob(id)->motion.position, mob(id)->yaw)[part];
        return (box.min + box.max) * 0.5;
    }

    // Turns the player's eyes towards `point`.
    void lookAt(const QcVec3 &point)
    {
        const QcVec3 to = point - (player().motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0});
        player().yaw = static_cast<float>(qRadiansToDegrees(std::atan2(to.x, -to.z)));
        player().pitch = static_cast<float>(qRadiansToDegrees(std::asin(to.y / to.length())));
    }

    // Whether `effect` takes on the creature `id` with the kinds of `content`.
    bool takes(const QcContentRegistry &content, quint32 id, const QString &effect)
    {
        return QcServerEffects::giveCreature(content, m_server->mobs(), id, {.name = u"qtcraft:"_s + effect, .level = 1, .ticksLeft = 100});
    }

    bool barShown(quint32 id) const
    {
        const auto last = std::ranges::find_last(m_client->bossBars, id, &QcMsg::BossBar::entity);
        return !last.empty() && last.front().shown;
    }

private slots:
    // The role model's numbers (decision E-1236).
    void theDragonKeepsItsNumbers()
    {
        const QcMobDefinition &dragon = dragonKind();
        QCOMPARE(dragon.ai, QcMobDefinition::Ai::Dragon);
        QCOMPARE(dragon.maxHealth, 200.0);
        QCOMPARE(dragon.width, 16.0);
        QCOMPARE(dragon.height, 8.0);
        QVERIFY(dragon.flying && dragon.hostile && dragon.fireImmune && dragon.dragon && dragon.bossBar);
        QCOMPARE(dragon.hitboxes.size(), 8);
        QCOMPARE(std::ranges::count_if(dragon.hitboxes, &QcMobHitbox::weak), 1);
        QCOMPARE(dragon.dragon->crystalHurt, 10.0);
        QCOMPARE(dragon.dragon->partShare, 0.25);
        QCOMPARE(dragon.dragon->headDamage, 10.0);
        QCOMPARE(dragon.dragon->wingDamage, 5.0);
        QCOMPARE(dragon.dragon->flames, 4);
        QCOMPARE(dragon.bossBar->colour, QcBossBarColour::Pink);
        QCOMPARE(dragon.bossBar->range, 192.0);
        QCOMPARE(*dragon.bossBar->around, (QcVec3{0.0, 128.0, 0.0}));

        const QcMobDefinition &crystal = m_content->mobs()[kind(u"shade_crystal"_s)];
        QCOMPARE(crystal.ai, QcMobDefinition::Ai::Crystal);
        QCOMPARE(crystal.crystal->blastPower, 6.0);
        QCOMPARE(crystal.maxHealth, 1.0);

        const QcProjectileDefinition *cloud = m_content->projectile(u"qtcraft:shade_breath"_s);
        QVERIFY(cloud && cloud->linger);
        QCOMPARE(cloud->linger->radiusAt(0.0), 3.0);
        QVERIFY(qAbs(cloud->linger->radiusAt(31.0) - 7.0) < 1e-3);
        QCOMPARE(cloud->linger->effects.constFirst().level, 2);
        QCOMPARE(m_content->projectile(u"qtcraft:shade_flame"_s)->leaves, u"qtcraft:shade_breath"_s);
    }

    // The parts turn with the dragon: at yaw 0 the head is ahead (north, -z), at yaw 90 east (+x);
    // a ray finds the nearest part along it.
    void thePartsTurnWithTheDragon()
    {
        const QcMobDefinition &dragon = dragonKind();
        const qsizetype head = std::distance(dragon.hitboxes.begin(), std::ranges::find_if(dragon.hitboxes, &QcMobHitbox::weak));
        const QList<QcAabb> north = QcMobHitboxes::boxes(dragon.hitboxes, {}, 0.0);
        QVERIFY(north[head].max.z < -6.0);
        const QList<QcAabb> east = QcMobHitboxes::boxes(dragon.hitboxes, {}, 90.0);
        QVERIFY(east[head].min.x > 6.0);
        const QcVec3 eye{0.0, 2.9, -12.0};
        const std::optional<QcMobHitboxes::Hit> hit = QcMobHitboxes::along(north, eye, {0.0, 0.0, 1.0}, 10.0);
        QVERIFY(hit);
        QCOMPARE(hit->part, head);
        QVERIFY(!QcMobHitboxes::along(north, {0.0, 30.0, 0.0}, {1.0, 0.0, 0.0}, 10.0));
    }

    // The head takes a blow in full, any other part a quarter and one point; only players and
    // explosions hurt it (decision E-1234).
    void theHeadTakesTheBlowInFull()
    {
        enterArena();
        const quint32 id = spawnDragon({0.0, 10.0, 0.0});
        const qsizetype head = std::distance(dragonKind().hitboxes.begin(), std::ranges::find_if(dragonKind().hitboxes, &QcMobHitbox::weak));
        m_server->mobs().damage(blowAt(id, 8.0, head));
        QCOMPARE(mob(id)->health, 192.0);
        ticks(20);
        m_server->mobs().damage(blowAt(id, 8.0, 2));
        QCOMPARE(mob(id)->health, 189.0);
        ticks(20);
        QcServerCombat::Blow lonely = blowAt(id, 8.0, head);
        lonely.attacker = 0;
        m_server->mobs().damage(lonely);
        QCOMPARE(mob(id)->health, 189.0);
        lonely.blast = true;
        m_server->mobs().damage(lonely);
        QCOMPARE(mob(id)->health, 181.0);
    }

    // A shot finds the part it flies into: an arrow into the head hurts it in full.
    void aShotHitsThePartItMeets()
    {
        enterArena();
        const quint32 id = spawnDragon({0.0, 10.0, 0.0});
        mob(id)->yaw = 0.0f;
        const QcAabb head = QcMobHitboxes::boxes(dragonKind().hitboxes, mob(id)->motion.position, 0.0).first();
        const QcVec3 middle = (head.min + head.max) * 0.5;
        m_server->entities().projectiles().launch({player().id, u"qtcraft:arrow"_s, middle - QcVec3{0.0, 0.0, 6.0}, {0.0, 0.0, 40.0}},
                                                  m_server->entities().newId());
        // The dragon keeps still: it is confined for the shot.
        mob(id)->confined = true;
        QVERIFY(tickUntil([&] { return mob(id)->health < 200.0; }, 20));
        QVERIFY(mob(id)->health <= 200.0 - 4.0);
    }

    // Landing on its perch it scans; a player near it for more than 25 ticks makes it roar, then
    // breathe: its cloud comes ten ticks into the breath, and after the breaths it takes off.
    void itPerchesRoarsAndBreathes()
    {
        enterArena();
        const quint32 id = spawnDragon({0.0, 4.0, 0.0}, {0.0, 0.0, 0.0});
        player().motion.position = feet() + QcVec3{12.0, 0.0, 0.0};
        stateOf(id).enter(QcDragonPhase::Landing);
        QVERIFY(tickUntil([&] { return stateOf(id).phase == QcDragonPhase::Scanning; }, 400));
        QVERIFY((mob(id)->motion.position - feet()).length() < QcDragonBrain::perchReach);

        QVERIFY(!stateOf(id).gaping());
        QVERIFY(tickUntil([&] { return stateOf(id).phase == QcDragonPhase::Roaring; }, 40));
        // Perched it settles, folding its wings, and opens its jaw to roar (decision E-1237).
        QVERIFY(stateOf(id).settled > 0.0);
        QVERIFY(stateOf(id).gaping());
        QVERIFY(tickUntil([&] { return stateOf(id).phase == QcDragonPhase::Breathing; }, 50));
        QVERIFY(stateOf(id).gaping());
        QVERIFY(projectilesOf(u"shade_breath_perched"_s).isEmpty());
        ticks(QcDragonBrain::breathCloudTick + 2);
        QCOMPARE(projectilesOf(u"shade_breath_perched"_s).size(), 1);
        stateOf(id).flames = dragonKind().dragon->flames;
        QVERIFY(tickUntil([&] { return stateOf(id).phase == QcDragonPhase::TakingOff; }, QcDragonBrain::breathTicks + 5));
        QVERIFY(tickUntil([&] { return stateOf(id).phase == QcDragonPhase::Circling; }, 200));
        QVERIFY(tickUntil([&] { return stateOf(id).settled <= 0.0; }, QcDragonState::settleTicks + 1));
    }

    // From its ring it flies over the nodes to the perch and lands there, however it comes in.
    void itLandsFromTheRing()
    {
        enterArena();
        const quint32 id = spawnDragon({40.0, 20.0, 0.0});
        player().motion.position = feet() + QcVec3{12.0, 0.0, 12.0};
        ticks(5);
        stateOf(id).enter(QcDragonPhase::Approaching);
        QVERIFY2(tickUntil([&] { return stateOf(id).phase == QcDragonPhase::Scanning; }, 1200),
                 qPrintable(u"phase %1 at %2 m from the perch"_s.arg(static_cast<int>(stateOf(id).phase))
                                .arg((mob(id)->motion.position - stateOf(id).perch).length())));
    }

    // More than a quarter of its health in damage while perched makes it take off.
    void hurtOnItsPerchItTakesOff()
    {
        enterArena();
        const quint32 id = spawnDragon({0.0, 0.0, 0.0});
        player().motion.position = feet() + QcVec3{30.0, 0.0, 0.0};
        stateOf(id).enter(QcDragonPhase::Scanning);
        const qsizetype head = std::distance(dragonKind().hitboxes.begin(), std::ranges::find_if(dragonKind().hitboxes, &QcMobHitbox::weak));
        for (int blow = 0; blow < 6; ++blow) {
            m_server->mobs().damage(blowAt(id, 9.0, head));
            ticks(11);
        }
        QVERIFY(stateOf(id).phase == QcDragonPhase::TakingOff || stateOf(id).phase == QcDragonPhase::Circling);
    }

    // Strafing a player it sees, it shoots its flame once it faces him; where the flame lands it
    // leaves a cloud that harms after its wait (decision E-1233).
    void itStrafesWithAFlameThatLeavesACloud()
    {
        enterArena();
        const quint32 id = spawnDragon({0.0, 12.0, 40.0});
        mob(id)->yaw = 0.0f;
        stateOf(id).strafe(player().id);
        QVERIFY(tickUntil([&] { return !projectilesOf(u"shade_flame"_s).isEmpty(); }, 200));
        // The dragon goes: the flame flies on, the cloud stays.
        m_server->mobs().removeAll();
        QVERIFY(tickUntil([&] { return !projectilesOf(u"shade_breath"_s).isEmpty(); }, 200));
        const QcProjectile cloud = projectilesOf(u"shade_breath"_s).first();
        player().motion.position = cloud.motion.position;
        player().health = QcServerClient::maxHealth;
        ticks(10);
        QCOMPARE(player().health, QcServerClient::maxHealth);
        QVERIFY(tickUntil([&] { return player().health < QcServerClient::maxHealth; }, 30));
    }

    // A crystal within reach heals the dragon; breaking it hurts the dragon by crystalHurt and
    // makes it burst (decision E-1232).
    void aCrystalHealsAndBursts()
    {
        enterArena();
        const quint32 id = spawnDragon({0.0, 10.0, 0.0});
        mob(id)->confined = true;
        mob(id)->health = 100.0;
        const quint32 crystal = spawn(u"shade_crystal"_s, 6.0, 0.0, 1.0);
        QVERIFY(tickUntil([&] { return stateOf(id).crystal == crystal; }, 200));
        const double before = mob(id)->health;
        ticks(QcDragonBrain::healTicks * 3);
        QVERIFY(mob(id)->health > before);

        // The player breaks it from afar; its burst also reaches the dragon.
        const double healed = mob(id)->health;
        player().motion.position = feet() + QcVec3{-20.0, 0.0, 0.0};
        m_server->mobs().damage(blowAt(crystal, 1.0, -1));
        QVERIFY(!mob(crystal));
        const quint64 blasts = m_server->systems().explosions.numbers().explosions;
        ticks(1);
        QVERIFY2(mob(id)->health <= healed - dragonKind().dragon->crystalHurt,
                 qPrintable(u"%1 after %2"_s.arg(mob(id)->health).arg(healed)));
        QCOMPARE(stateOf(id).crystal, 0U);
        QCOMPARE(m_server->systems().explosions.numbers().explosions, blasts + 1);
    }

    // Every player within 192 blocks of the main island's middle sees the bar, wherever the dragon
    // flies (decision E-1235).
    void theBarIsMeasuredFromTheIsland()
    {
        enterArena();
        const quint32 id = spawnDragon({0.0, 10.0, 0.0});
        mob(id)->confined = false;
        player().motion.position = {0.0, 100.0, 150.0};
        ticks(2);
        QVERIFY(barShown(id));
        player().motion.position = {0.0, 100.0, 250.0};
        ticks(2);
        QVERIFY(!barShown(id));
    }

    // The parts, their joints and the hitboxes reach the client (protocol 104, E-1230, E-1237);
    // what a part touches stays with the server.
    void theHitboxesReachTheClient()
    {
        const QcMobDefinition &dragon = dragonKind();
        QVERIFY(!dragon.joints.isEmpty());
        QVERIFY(std::ranges::any_of(dragon.parts, [](const QcMobPart &part) { return part.glow; }));
        QByteArray bytes;
        {
            QDataStream out(&bytes, QIODevice::WriteOnly);
            QcMobSerializer::writeMob(out, dragon);
        }
        QDataStream in(bytes);
        const std::optional<QcMobDefinition> back = QcMobSerializer::readMob(in);
        QVERIFY(back);
        QCOMPARE(back->hitboxes.size(), dragon.hitboxes.size());
        for (qsizetype i = 0; i < dragon.hitboxes.size(); ++i) {
            QCOMPARE(back->hitboxes[i].at, dragon.hitboxes[i].at);
            QCOMPARE(back->hitboxes[i].width, dragon.hitboxes[i].width);
            QCOMPARE(back->hitboxes[i].weak, dragon.hitboxes[i].weak);
        }
        QCOMPARE(back->parts.size(), dragon.parts.size());
        QVERIFY(std::ranges::equal(back->parts, dragon.parts, {}, &QcMobPart::joint, &QcMobPart::joint));
        QVERIFY(std::ranges::equal(back->parts, dragon.parts, {}, &QcMobPart::glow, &QcMobPart::glow));
        QCOMPARE(back->joints.size(), dragon.joints.size());
        for (qsizetype i = 0; i < dragon.joints.size(); ++i) {
            QCOMPARE(back->joints[i].parent, dragon.joints[i].parent);
            QCOMPARE(back->joints[i].pivot, dragon.joints[i].pivot);
            QCOMPARE(back->joints[i].perched, dragon.joints[i].perched);
            QCOMPARE(back->joints[i].wave, dragon.joints[i].wave);
        }
    }

    // A wound has neither a player nor an explosion behind it: with its eyes in stone it does not
    // suffocate, and nothing else of the kind hurts it (decision E-1234).
    void aWoundDoesNotHurtIt()
    {
        enterArena();
        const QcBlockId stone = id("qtcraft:stone");
        const quint32 dragon = spawnDragon({0.0, 10.0, 0.0});
        mob(dragon)->confined = true;
        for (int dx = -10; dx <= 10; ++dx) {
            for (int dz = -10; dz <= 10; ++dz) {
                for (int dy = 8; dy <= 22; ++dy) {
                    m_server->world().setBlock(m_feet.offset(dx, dy, dz), stone);
                }
            }
        }
        ticks(20);
        QCOMPARE(mob(dragon)->health, 200.0);
        QVERIFY(!m_server->mobs().hurt(dragon, 50.0));
        QCOMPARE(mob(dragon)->health, 200.0);
    }

    // A crystal that a wound kills bursts like one a blow kills (decision E-1232).
    void aCrystalKilledByAWoundBursts()
    {
        enterArena();
        const quint32 crystal = spawn(u"shade_crystal"_s, 6.0, 0.0, 1.0);
        const quint64 blasts = m_server->systems().explosions.numbers().explosions;
        QVERIFY(m_server->mobs().hurt(crystal, 5.0));
        ticks(1);
        QCOMPARE(m_server->systems().explosions.numbers().explosions, blasts + 1);
    }

    // An explosion strikes the part it hits hardest: at the head, the head takes it in full
    // (decision E-1234).
    void anExplosionAtTheHeadHurtsInFull()
    {
        enterArena();
        const quint32 id = spawnDragon({0.0, 10.0, 0.0});
        mob(id)->confined = true;
        mob(id)->yaw = 0.0f;
        const double power = 4.0;
        const QcVec3 centre = middleOfPart(id, headPart()) - QcVec3{0.0, 0.0, 1.0};
        m_server->systems().explosions.explode({.centre = centre, .power = power, .breaksBlocks = false, .fire = false});
        ticks(1);
        const double full = QcBlastBodies::damageOf(QcBlastBodies::impact(1.0, power, 1.0), power);
        QVERIFY2(qAbs(mob(id)->health - (200.0 - full)) < 1e-6, qPrintable(u"%1, %2 expected"_s.arg(mob(id)->health).arg(200.0 - full)));
    }

    // It takes no status effect but invisibility and the instant ones (decision E-1236), not one
    // of a mod either; a player's instant damage hurts it as a blow on its body. Its crystals take
    // none.
    void onlyInvisibilityAndInstantEffectsTakeOnIt()
    {
        enterArena();
        const quint32 id = spawnDragon({0.0, 10.0, 0.0});
        mob(id)->confined = true;
        QVERIFY(dragonKind().immuneToAllEffects);
        QVERIFY(takes(*m_content, id, u"invisibility"_s));
        for (const QString &effect : {u"slowness"_s, u"resistance"_s, u"poison"_s, u"regeneration"_s}) {
            QVERIFY2(!takes(*m_content, id, effect), qPrintable(effect));
        }
        auto content = std::make_shared<QcContentRegistry>(*m_content);
        QcEffectDefinition modded = *content->effect(u"qtcraft:slowness"_s);
        modded.name = u"test:sticky"_s;
        content->registerEffect(modded);
        QVERIFY(!QcServerEffects::giveCreature(*content, m_server->mobs(), id, {.name = modded.name, .level = 1, .ticksLeft = 100}));

        // Instant damage without a player does nothing, a player's hurts its body.
        QVERIFY(QcServerEffects::giveCreature(*m_content, m_server->mobs(), id, {.name = u"qtcraft:instant_damage"_s, .level = 1, .ticksLeft = 1}));
        ticks(2);
        QCOMPARE(mob(id)->health, 200.0);
        QVERIFY(QcServerEffects::giveCreature(*m_content, m_server->mobs(), id,
                                              {.name = u"qtcraft:instant_damage"_s, .level = 1, .ticksLeft = 1, .giver = player().id}));
        ticks(2);
        QVERIFY2(mob(id)->health < 200.0 && mob(id)->health > 190.0, qPrintable(QString::number(mob(id)->health)));

        const quint32 crystal = spawn(u"shade_crystal"_s, 6.0, 0.0, 1.0);
        QVERIFY(!takes(*m_content, crystal, u"invisibility"_s));
        QVERIFY(!takes(*m_content, crystal, u"instant_damage"_s));
    }

    // A blow strikes the part the player aims at, within reach of that part: the head from close
    // by in full, a body part a quarter and a point; the head from afar not at all (decision
    // E-1230).
    void aBlowStrikesThePartAimedAt()
    {
        enterArena();
        const quint32 id = spawnDragon({0.0, 0.0, 0.0});
        mob(id)->confined = true;
        mob(id)->yaw = 0.0f;
        const QcVec3 head = middleOfPart(id, headPart());
        player().motion.position = {head.x, feet().y, head.z - 2.5};
        lookAt(head);
        ticks(30);
        send(QcMsg::AttackEntity{id});
        ticks(1);
        const double dealt = 200.0 - mob(id)->health;
        QVERIFY2(dealt > 0.0, "the head took no blow");

        // A wing from beside it.
        ticks(30);
        const qsizetype wing = std::distance(dragonKind().hitboxes.begin(),
                                             std::ranges::find_if(dragonKind().hitboxes, [](const QcMobHitbox &part) { return part.touch == QcMobHitbox::Touch::Buffet; }));
        const QcVec3 side = middleOfPart(id, wing);
        player().motion.position = {side.x + (side.x > 0.0 ? 4.0 : -4.0), feet().y, side.z};
        lookAt(side);
        const double before = mob(id)->health;
        send(QcMsg::AttackEntity{id});
        ticks(1);
        QVERIFY2(qAbs(before - mob(id)->health - (dealt * 0.25 + std::min(dealt, 1.0))) < 1e-6,
                 qPrintable(u"%1 of %2"_s.arg(before - mob(id)->health).arg(dealt)));

        // The head from 10 m: out of reach, although the dragon's middle is near enough for a
        // body of its size.
        ticks(30);
        player().motion.position = {head.x, feet().y, head.z - 10.0};
        lookAt(head);
        const double far = mob(id)->health;
        send(QcMsg::AttackEntity{id});
        ticks(1);
        QCOMPARE(mob(id)->health, far);
    }

    // The dragon and its crystals are saved with the world and stay far from players (decision
    // E-1231).
    void theDragonAndItsCrystalsAreSaved()
    {
        QTemporaryDir dir;
        join(configIn(dir.path()));
        loadAround(m_feet, 3);
        floorOf("qtcraft:stone", 12, 30);
        m_server->mobs().setNaturalSpawning(false);
        m_server->mobs().removeAll();
        const quint32 dragon = spawn(u"shade_dragon"_s, 0.0, 0.0, 20.0);
        spawn(u"shade_crystal"_s, 8.0, 0.0, 1.0);
        mob(dragon)->health = 150.0;
        QVERIFY(m_server->save().has_value());

        reopen(dir.path());
        const auto count = [this](const char *name) { return std::ranges::count(m_server->mobs().mobs(), kind(QString::fromLatin1(name)), &QcCreature::type); };
        QCOMPARE(count("shade_dragon"), 1);
        QCOMPARE(count("shade_crystal"), 1);
        const auto found = std::ranges::find(m_server->mobs().mobs(), kind(u"shade_dragon"_s), &QcCreature::type);
        QVERIFY(found->dragon);
        QCOMPARE(found->health, 150.0);
        // It keeps still, so that its flames hit nothing.
        m_server->mobs().find(found->id)->confined = true;
        player().motion.position = player().motion.position + QcVec3{300.0, 0.0, 0.0};
        ticks(100);
        QCOMPARE(count("shade_crystal"), 1);
        QCOMPARE(count("shade_dragon"), 1);
    }

    // The arena from the terrain: the perch on top of the column at the origin, each node above
    // its column; a column not loaded stays unmeasured until it is (decision E-1231).
    void itLearnsItsArenaFromTheTerrain()
    {
        joinStage();
        const QcBlockPos origin{0, 100, 0};
        loadAround(origin, 3);
        const QcVec3 inner = QcDragonFlight::nodeOffset(QcDragonFlight::nodeCount - 1);
        for (int y = 100; y < QcWorld::worldHeight; ++y) {
            m_server->world().setBlock({0, y, 0}, qcAirBlockId);
            m_server->world().setBlock({static_cast<int>(inner.x), y, static_cast<int>(inner.z)}, qcAirBlockId);
        }
        m_server->world().setBlock(origin, id("qtcraft:stone"));
        m_server->world().setBlock({static_cast<int>(inner.x), 100, static_cast<int>(inner.z)}, id("qtcraft:stone"));

        const QcDragonBrain::Arena arena = QcDragonBrain::learnArena(m_server->world(), QcDragonState{});
        QCOMPARE(arena.perch, (QcVec3{0.5, 101.0, 0.5}));
        QVERIFY(!arena.perchUnmeasured);
        QCOMPARE(arena.nodes.size(), QcDragonFlight::nodeCount);
        QCOMPARE(arena.nodes.last().y, 101.0 + inner.y);
        QVERIFY(!arena.unmeasured.isEmpty());
        QVERIFY(std::ranges::all_of(arena.unmeasured, [](int node) { return node < QcDragonFlight::outerNodes; }));

        loadAround(origin, 5);
        QcDragonState known;
        known.nodes = arena.nodes;
        known.perch = arena.perch;
        known.unmeasured = arena.unmeasured;
        const QcDragonBrain::Arena later = QcDragonBrain::learnArena(m_server->world(), known);
        QVERIFY(later.unmeasured.isEmpty());
        QCOMPARE(later.perch, arena.perch);
        QCOMPARE(later.nodes.last(), arena.nodes.last());
    }
};

QTEST_GUILESS_MAIN(TestDragon)
#include "test_dragon.moc"
