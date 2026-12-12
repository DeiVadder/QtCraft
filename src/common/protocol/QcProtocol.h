// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcResult.h"
#include "common/protocol/QcMessages.h"

#include <QByteArray>

/*! \brief Binary wire format: every frame is [quint16 type tag][payload] in QDataStream big-endian
    encoding.

    Transports deliver whole frames; framing on byte streams is the transport's job. */
namespace QcProtocol {

/*! From this version on Hello starts with version, player name and client text, so a server of
    another version still reads who knocked (decision E-834). */
inline constexpr quint32 firstVersionWithClientText = 65;
/*! Bumped whenever a message layout changes (history: decision E-368): 66 sends the threads of
    families with the content (decision E-839), 67 brings the admin channel (decision E-848), 68
    sends the speed of status effects with the content (decision E-838), 69 numbers the predicted
    block actions and acknowledges them (decision E-853), 70 brings the enchanting table and
    enchantments on stacks (decision E-864), 71 the anvil and the prior work on stacks (decision
    E-866), 72 the names of chests and machines (OpenMachine), content keys of chat lines
    (ChatMessage) and items that store their enchantments in the content (decision E-873), 73 the
    building part of a block (\c {partOf}) in the content (decision E-874), 74 the pause of the
    server (PauseRequest, ServerPause; decision E-877), 75 runs every network connection over TLS
    (decision E-872; the messages are unchanged), 76 the band-pass, volume variation and drive of
    sounds in the content (decision E-879), 77 map centres and debug goals over the whole
    technical bound of the world (decision E-883), 78 the rune seed of the enchanting screen
    (EnchantingState::runeSeed, decision E-884), 79 whether a block is a bed in the content
    (decision E-885), 80 the latency probes (LatencyProbe, LatencyEcho) and the round trip of
    each player in the PlayerList (decision E-886), 81 the group and the names of each command in
    the AdminCatalogue (decision E-911), 82 boats: the entity kind Boat, the boat item's
    \c {boatBlock} in the content and the driven boat's state in PlayerState, the Rowing bit of a
    boat whose driver paddles (decision E-920), 83 the advancements: their definitions in the
    content and the player's progress (AdvancementProgress, decision E-923), 84 the player's air
    under water (PlayerAir, decision E-955), 85 a fresh hit and its direction in PlayerHealth
    (decision E-971), 86 the pulse, ink and tentacles of creatures that swim in pulses in the
    content (decision E-974), 87 the drawn placement of held launchers in the content
    (QcHoldDisplay::drawn and thirdPersonDrawn, decision E-984), 88 usingItem in PlayerInput and
    PlayerState (decision E-986), 89 the moving count of status effects in PlayerInput and
    PlayerHealth, absorption in PlayerHealth, the Invisible flag and more fields of effects in the
    content (decision E-992), 90 the dimension the player is in (DimensionChange, decision
    E-1002), 91 creatures that carry a rider: the Saddled and Deflectable flags and the ride seat
    in the content (decisions E-1053, E-1054), 92 the spin of model parts in the content (decision
    E-1056), 93 the bottle and bucket of cauldrons in the content (decision E-1065), 94 the
    smithing table (OpenSmithing, SmithingState, ForgeSmithing, CloseSmithing, \c {smithing} of
    blocks and the smithing recipes in the content) and toughness and knockback resistance of
    armour (decisions E-1115, E-1116), 95 the atmosphere of the player's biome (Atmosphere) and
    the particles of blocks in the content (decisions E-1120, E-1121), 96 the charred hydra: boss
    bars (BossBar), the Armoured flag and armour model parts in the content (decisions E-1126,
    E-1127), 97 the beacon: its screen (OpenBeacon, BeaconState, ChooseBeaconEffects,
    CloseBeacon), its beam (BeaconBeam) and \c {beacon} of blocks in the content (decisions
    E-1142, E-1143), 98 the portals in the content, so the hand puts an eye into a frame
    (decision E-1201), 99 the shellward and the shell box: levitation of effects, the lift of
    model parts and the portable containers that do not open from the hand in the content
    (decisions E-1211, E-1212, E-1215), 102 the primary items and the treasure and curse
    flags of enchantments in the content (decision E-1240), 103 the grindstone (OpenGrindstone,
    GrindstoneState, GrindItem, CloseGrindstone and \c {grindstone} of blocks in the content,
    decision E-1244), 104 the shade dragon: the hitboxes and jointed model
    parts of creatures in the content (decisions E-1230, E-1237), 105 the effects of the tool,
    loot and rod enchantments in the content (silk touch, fortune, looting, mending, luck of the
    sea, lure; decision E-1256), 106 the credits after the End (Credits with \c {show}, answered by
    Respawn; decision E-1265), 107 whether the item an entity holds glints
    (EntitySpawn::heldGlints, EntityMove::heldGlints; decision E-1275), 108 bees: the hive data of
    items, the Pollen flag and the faces a shape part's texture covers in the content (decision
    E-1283), 109 the camera flight in PlayerState (decision E-1296), 110 the slide of blocks in the
    content (decision E-1301), 111 gliding with wings: the glide and rocket of PlayerInput, the
    glide and boost of PlayerState, the Gliding flag, wings and rockets of items in the content
    (decisions E-1340, E-1342), 113 the facing rule \c {out} of blocks in the content (the end
    rod, decision E-1363; 112 stays unused), 116 the End's atmosphere: the boss music of a boss
    bar (BossBar::music), the wing beats and the healing beam of creatures, the trail of items
    and the particle kinds end_rod, smoke and firework_spark with the emitter \c {inside} in the
    content (decisions E-1390, E-1392, E-1394; 114 belongs to the End ship, 115 stays unused),
    117 the hops of blocks in the content (the shade egg, decision E-1382) and the beam target
    of creatures (the revival beams, decision E-1380), 118 the liquid colour of items and the
    particle kind entity_effect in the content (lingering clouds in the potion's colour,
    decisions E-1406, E-1407), 119 the flat crosses of shapes in the content stream (the
    "planes" of crops and nether wart, decision E-1430), 120 the swing into the air
    (SwingArm, decision E-1449), 121 the delay, range and spawned creatures of SpawnerDisplay
    and the particle kind flame in the content (decisions E-1451, E-1452), 122 the
    melee and armour enchantment effects and the flag "not in random loot" of the enchantments in
    the content (decisions E-1470, E-1474), 123 the flag "not sold by librarians" of the
    enchantments in the content (decision E-1466), 124 the bow enchantment effects in the content
    and the flag Burning of projectiles (decision E-1475), 125 the particle kind
    cherry_leaves in the content (decision E-1492), 126 PlayerFrost and how bodies sink
    into blocks in the content (powder snow, decision E-1505), 127 the particle kind
    spore_blossom in the content (decision E-1499), 128 pointed dripstone and the lava bucket
    of cauldrons in the content (decisions E-1516, E-1517), 129 the spyglass of
    items in the content (decision E-1529), 130 the glow of sign texts and of hangings
    in the content (decisions E-1541, E-1542), 131 (next free) the tabs of the advancements in
    the content (decision E-1585). */
inline constexpr quint32 version = 131;
/*! The largest frame decode() accepts. */
inline constexpr int maxFrameBytes = 32 * 1024 * 1024;

/*! The two ends of a connection. */
enum class Peer {
    /*! The client. */
    Client,
    /*! The server. */
    Server
};

/*! Returns whether \a sender may send the message with the variant index \a messageIndex;
    decode() rejects the rest. */
bool isSentBy(std::size_t messageIndex, Peer sender);
/*! Returns the number of the client's block prediction \a message carries if it is a FinishMining
    or UseItem (decision E-853); 0 for other messages and for actions the client predicted nothing
    for. */
quint32 predictionSequence(const QcMessage &message);

/*! Returns the frame of \a message: its type tag and payload. */
QByteArray encode(const QcMessage &message);
/*! Returns the message of \a frame received from \a sender, or why it is invalid: too large,
    empty, of an unknown type or one that peer must not send (rejected before its payload is
    read), undecodable, truncated or with trailing bytes. */
[[nodiscard]] QcResult<QcMessage> decode(const QByteArray &frame, Peer sender);

/*! Writes \a chunk to \a stream: its position, then per section a palette plus run-length
    encoded indices; shared with persistence. */
void writeChunk(QDataStream &stream, const QcChunk &chunk);
/*! Returns the chunk read from \a stream in the encoding of writeChunk(), or why its data is
    corrupt. */
[[nodiscard]] QcResult<std::shared_ptr<QcChunk>> readChunk(QDataStream &stream);

} // namespace QcProtocol
