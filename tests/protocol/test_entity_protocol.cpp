// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/protocol/QcProtocol.h"
#include "common/protocol/QcStreamLimits.h"
#include "fixtures/QcTestUtil.h"

#include <QTest>

#include <limits>

using namespace Qt::StringLiterals;

namespace {

template<typename T>
T roundTrip(const T &message)
{
    const QcMessage wrapped(message);
    const QcResult<QcMessage> decoded = QcProtocol::decode(QcProtocol::encode(wrapped), QcProtocol::Peer::Server);
    if (!decoded || !std::holds_alternative<T>(*decoded)) {
        QcTestUtil::failCase(QStringLiteral("decode failed"));
        return T{};
    }
    return std::get<T>(*decoded);
}

} // namespace

// The entity messages of the protocol (stage 31.2, decision E-365): every kind with what it carries
// (a creature's type, the block of falling and sliding blocks, the armour and pose of stands and
// players, minecarts and riders), and unknown kinds or creature types refused by the decoder.
class TestEntityProtocol : public QObject
{
    Q_OBJECT

private slots:
    void entityKindsRoundTripAndUnknownOnesAreRejected()
    {
        // Every kind arrives as itself (decision E-365); only a creature carries its type.
        for (int value = 0; value < QcEntityKinds::count; ++value) {
            QcMsg::EntitySpawn spawn;
            spawn.id = 70 + static_cast<quint32>(value);
            spawn.kind = static_cast<QcEntityKind>(value);
            spawn.creatureType = QcCreatureKindId{5};
            spawn.name = u"Kind"_s;
            const QcMsg::EntitySpawn copy = roundTrip(spawn);
            QCOMPARE(copy.kind, spawn.kind);
            QCOMPARE(copy.creatureType, QcCreatureKindId{spawn.kind == QcEntityKind::Creature ? 5 : 0});
            QCOMPARE(copy.name, u"Kind"_s);
        }

        // The kind is the byte after the id: [quint16 tag][quint32 id][quint8 kind]. A player's spawn
        // has no creature type after it, so the rest of the frame stays readable with any kind byte.
        constexpr int kindOffset = 6;
        QcMsg::EntitySpawn player;
        player.kind = QcEntityKind::Player;
        const QByteArray valid = QcProtocol::encode(player);
        QVERIFY(QcProtocol::decode(valid, QcProtocol::Peer::Server).has_value());
        QcMsg::EntitySpawn creature;
        creature.kind = QcEntityKind::Creature;
        creature.creatureType = QcCreatureKindId{2};
        for (const quint8 bad : {static_cast<quint8>(QcEntityKinds::count), quint8{10}, quint8{255}}) {
            QByteArray frame = valid;
            frame[kindOffset] = static_cast<char>(bad);
            const bool decoded = QcProtocol::decode(frame, QcProtocol::Peer::Server).has_value();
            QVERIFY2(!decoded, qPrintable(u"kind %1"_s.arg(bad)));
        }
        // Negative and absurd creature types are refused before anything of the entity is used.
        for (const qint32 type : {static_cast<qint32>(-1), static_cast<qint32>(QcStreamLimits::maxDefinitions), std::numeric_limits<qint32>::max()}) {
            QcMsg::EntitySpawn odd = creature;
            odd.creatureType = QcCreatureKindId{type};
            const bool decoded = QcProtocol::decode(QcProtocol::encode(odd), QcProtocol::Peer::Server).has_value();
            QVERIFY2(!decoded, qPrintable(u"creature type %1"_s.arg(type)));
        }
        QcMsg::EntitySpawn last = creature;
        last.creatureType = QcCreatureKindId{static_cast<int>(QcStreamLimits::maxDefinitions) - 1};
        QCOMPARE(roundTrip(last).creatureType, last.creatureType);

        // A creature's beam target travels with it (decision E-1380), none stays none.
        QVERIFY(!roundTrip(creature).beamTarget);
        QcMsg::EntitySpawn beaming = creature;
        beaming.beamTarget = QcBlockPos{0, 128, -3};
        QCOMPARE(roundTrip(beaming).beamTarget, beaming.beamTarget);
    }

    void equipmentOfOthersRoundTrips()
    {
        // Armour slots (stage 23) travel with a player's spawn, so others can draw them.
        QcMsg::EntitySpawn spawn;
        spawn.name = u"Ann"_s;
        spawn.equipment.at(QcEquipmentSlot::Head) = {3, 1, 0};
        spawn.equipment.at(QcEquipmentSlot::Feet) = {4, 1, 120};
        const QcMsg::EntitySpawn copy = roundTrip(spawn);
        QCOMPARE(copy.equipment, spawn.equipment);
        QCOMPARE(copy.equipment.at(QcEquipmentSlot::Feet).damage, 120);
        QCOMPARE(copy.name, u"Ann"_s);
        QCOMPARE(QcEquipment::slotCount, std::size_t(4));
    }

    void armourStandsRoundTrip()
    {
        // Stands (protocol 23) carry their pose and flags; other entities do not.
        QcMsg::EntitySpawn spawn;
        spawn.id = 5;
        spawn.kind = QcEntityKind::ArmourStand;
        spawn.name = u"Tin"_s;
        spawn.held = 12;
        spawn.equipment.at(QcEquipmentSlot::Legs) = {6, 1, 2};
        spawn.stand.at(QcStandPose::Part::RightArm) = {-90.0f, 5.0f, 370.0f};
        spawn.stand.small = true;
        spawn.stand.basePlate = false;
        const QcMsg::EntitySpawn copy = roundTrip(spawn);
        QCOMPARE(copy.equipment, spawn.equipment);
        QCOMPARE(copy.held, QcItemId(12));
        // Angles arrive normalised.
        QCOMPARE(copy.stand.at(QcStandPose::Part::RightArm), (QcStandPose::Rotation{-90.0f, 5.0f, 10.0f}));
        QVERIFY(copy.stand.small && !copy.stand.basePlate && copy.stand.arms);

        QcMsg::EntitySpawn player = spawn;
        player.kind = QcEntityKind::Player;
        QCOMPARE(roundTrip(player).stand, QcStandPose());

        // An experience orb carries its value (decision E-398).
        QcMsg::EntitySpawn orb;
        orb.id = 77;
        orb.kind = QcEntityKind::ExperienceOrb;
        orb.health = 37.0;
        QCOMPARE(roundTrip(orb).kind, QcEntityKind::ExperienceOrb);
        QCOMPARE(roundTrip(orb).health, 37.0);
        QVERIFY(QcProtocol::version >= 107u);
    }

    void theHeldItemTellsWhetherItGlints()
    {
        // Protocol 107 (decision E-1275): the bit travels with the held item in spawns and moves.
        QcMsg::EntitySpawn spawn;
        spawn.id = 6;
        spawn.kind = QcEntityKind::Player;
        spawn.name = u"Ann"_s;
        spawn.held = 12;
        QVERIFY(!roundTrip(spawn).heldGlints);
        spawn.heldGlints = true;
        const QcMsg::EntitySpawn copy = roundTrip(spawn);
        QVERIFY(copy.heldGlints);
        QCOMPARE(copy.held, QcItemId(12));
        QCOMPARE(copy.name, u"Ann"_s);

        QcMsg::EntityMoves moves;
        moves.timeMs = 50;
        QcMsg::EntityMove shiny;
        shiny.id = 6;
        shiny.held = 12;
        shiny.heldGlints = true;
        QcMsg::EntityMove plain = shiny;
        plain.id = 7;
        plain.heldGlints = false;
        moves.moves = {shiny, plain};
        const QcMsg::EntityMoves movesCopy = roundTrip(moves);
        QCOMPARE(movesCopy.moves.size(), 2);
        QVERIFY(movesCopy.moves.at(0).heldGlints);
        QCOMPARE(movesCopy.moves.at(0).held, QcItemId(12));
        QVERIFY(!movesCopy.moves.at(1).heldGlints);
        QCOMPARE(movesCopy.moves.at(1).id, 7u);
    }

    void blockEntitiesCarryTheirBlock()
    {
        // Falling blocks carry their block state.
        QcMsg::EntitySpawn falling{11, QcEntityKind::FallingBlock, QString(), {0.5, 80.0, 0.5}, 0.0f, 0.0, {}, {}, 0.0f, 0, qcNoItem};
        falling.block = 37;
        const QcMsg::EntitySpawn fallingCopy = roundTrip(falling);
        QCOMPARE(fallingCopy.kind, QcEntityKind::FallingBlock);
        QCOMPARE(fallingCopy.block, 37u);
        // So do blocks a piston moves (decision E-337).
        QcMsg::EntitySpawn moving = falling;
        moving.kind = QcEntityKind::MovingBlock;
        moving.block = 4242;
        const QcMsg::EntitySpawn movingCopy = roundTrip(moving);
        QCOMPARE(movingCopy.kind, QcEntityKind::MovingBlock);
        QCOMPARE(movingCopy.block, 4242u);
        QCOMPARE(movingCopy.position, moving.position);
    }

    void minecartsAndRidersRoundTrip()
    {
        // A minecart is kind 6 (protocol 34, decision E-382): its spawn carries its place and yaw only.
        QcMsg::EntitySpawn cart{12, QcEntityKind::Minecart, QString(), {3.5, 64.0, -7.5}, 90.0f, 0.0, {}, {}, 0.0f, QcMsg::OnGround, qcNoItem};
        QCOMPARE(quint8(QcEntityKind::Minecart), quint8(6));
        const QcMsg::EntitySpawn cartCopy = roundTrip(cart);
        QCOMPARE(cartCopy.kind, QcEntityKind::Minecart);
        QCOMPARE(cartCopy.position, cart.position);
        QCOMPARE(cartCopy.yaw, 90.0f);
        QCOMPARE(QcEntityKinds::name(QcEntityKind::Minecart), QLatin1StringView("minecart"));

        // A rider's state names the cart; a rider of others shows the Riding flag (the last bit).
        QcMsg::PlayerState state;
        state.lastInputSequence = 41;
        state.motion.position = {3.5, 63.65, -7.5};
        state.vehicle = 12;
        const QcMsg::PlayerState stateCopy = roundTrip(state);
        QCOMPARE(stateCopy.vehicle, 12u);
        QCOMPARE(stateCopy.lastInputSequence, 41u);
        QCOMPARE(stateCopy.motion.position, state.motion.position);
        state.vehicle = 0;
        QCOMPARE(roundTrip(state).vehicle, 0u);
        QcMsg::EntityMove move{7, {}, 0.0f, 20.0, false, false, 0.0f, QcMsg::Riding, qcNoItem};
        QcMsg::EntityMoves moves{{move}, 5};
        QCOMPARE(roundTrip(moves).moves.constFirst().flags, quint8(QcMsg::Riding));
        QCOMPARE(int(QcMsg::Riding), 128);
    }

    void boatsAndDriversRoundTrip()
    {
        // A boat is kind 11 (protocol 82, decision E-920): its spawn carries its item (the wood).
        QcMsg::EntitySpawn boat{21, QcEntityKind::Boat, QString(), {3.5, 62.8, -7.5}, 135.0f, 0.0, {7, 1, 0}, {}, 0.0f, QcMsg::InWater, qcNoItem};
        QCOMPARE(quint8(QcEntityKind::Boat), quint8(11));
        const QcMsg::EntitySpawn boatCopy = roundTrip(boat);
        QCOMPARE(boatCopy.kind, QcEntityKind::Boat);
        QCOMPARE(boatCopy.position, boat.position);
        QCOMPARE(boatCopy.yaw, 135.0f);
        QCOMPARE(boatCopy.item.item, QcItemId{7});
        QCOMPARE(boatCopy.flags, quint16(QcMsg::InWater));
        QCOMPARE(QcEntityKinds::name(QcEntityKind::Boat), QLatin1StringView("boat"));
        QCOMPARE(QcEntityKinds::fromValue(11), std::optional(QcEntityKind::Boat));
        QCOMPARE(QcEntityKinds::fromValue(12), std::nullopt);

        // A driver's state carries the boat's state for his prediction, exactly.
        QcMsg::PlayerState state;
        state.lastInputSequence = 77;
        state.vehicle = 21;
        QcBoatState driven;
        driven.motion.position = {3.5, 62.815, -7.5};
        driven.motion.velocity = {1.25, -0.03125, 6.5};
        driven.motion.inWater = true;
        driven.yaw = 271.25f;
        driven.spin = -8.5f;
        state.boat = driven;
        const QcMsg::PlayerState stateCopy = roundTrip(state);
        QCOMPARE(stateCopy.vehicle, 21u);
        QVERIFY(stateCopy.boat.has_value());
        QCOMPARE(*stateCopy.boat, driven);
        state.boat.reset();
        QVERIFY(!roundTrip(state).boat.has_value());
    }
};

QTEST_GUILESS_MAIN(TestEntityProtocol)
#include "test_entity_protocol.moc"
