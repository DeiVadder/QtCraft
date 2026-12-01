// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/plants/QcCavePlants.h"

#include "common/blockrules/QcBlockRules.h"
#include "common/blockrules/QcMultifaceRules.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcLineOfSight.h"

#include <QList>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// How far a moss patch reaches up and down from the clicked block (the role model's 5).
constexpr int patchVerticalRange = 5;
// The chance that an edge column of a moss patch is part of it (the role model's 0.75).
constexpr double patchEdgeChance = 0.75;
// The feet of a body standing on a leaf lie above this height in its cell (the role model's 11/16).
constexpr double leafFloor = 0.6875;

// The plant of `plants` that `roll` in [0, 1) picks by weight; empty for no plants.
QString pickPlant(const QcVegetationLayer &plants, double roll)
{
    int total = 0;
    for (const QcWeightedBlockName &plant : plants.plants) {
        total += plant.weight;
    }
    double left = roll * total;
    for (const QcWeightedBlockName &plant : plants.plants) {
        left -= plant.weight;
        if (left < 0.0) {
            return plant.block;
        }
    }
    return {};
}

} // namespace

QcCavePlants::QcCavePlants(QcServerState &state, QcServerBlocks &blocks, QcServerSounds &sounds)
    : m_state(state)
    , m_blocks(blocks)
    , m_sounds(sounds)
{
}

bool QcCavePlants::fertilize(QcBlockPos target, const QcBlockDefinition &block)
{
    const QcBoneMealDefinition &boneMeal = block.cavePlant.boneMeal;
    switch (boneMeal.rule) {
    case QcBoneMealDefinition::Rule::None:
        return false;
    case QcBoneMealDefinition::Rule::Patch:
        return spreadPatch(target, boneMeal);
    case QcBoneMealDefinition::Rule::Into: {
        const std::optional<QcBlockId> into = m_state.content().blockId(boneMeal.block);
        if (into) {
            m_blocks.setAndBroadcast(target, *into);
        }
        return into.has_value();
    }
    case QcBoneMealDefinition::Rule::Below:
        return growBelow(target, boneMeal);
    case QcBoneMealDefinition::Rule::Dripleaf:
        return growSmallDripleaf(target, boneMeal);
    case QcBoneMealDefinition::Rule::Grow:
        return growBigDripleaf(target, block);
    case QcBoneMealDefinition::Rule::Spread:
        return spreadFaces(target);
    }
    return false;
}

bool QcCavePlants::spreadFaces(QcBlockPos target)
{
    const QcServerWorld &world = m_state.world();
    const std::optional<QcBlockId> block = world.blockAt(target);
    const std::optional<QcPlacedBlock> grew = block ? QcMultifaceRules::spread(world, target, *block, m_state.random().generate64()) : std::nullopt;
    if (grew) {
        m_blocks.setAndBroadcast(grew->pos, grew->block);
    }
    return grew.has_value();
}

bool QcCavePlants::spreadPatch(QcBlockPos target, const QcBoneMealDefinition &boneMeal)
{
    const QList<QcBiomeDefinition> &biomes = m_state.content().worldgen().biomes();
    const auto biome = std::ranges::find(biomes, boneMeal.biome, &QcBiomeDefinition::name);
    if (biome == biomes.end() || m_state.world().blockAt(target.offset(0, 1, 0)) != qcAirBlockId) {
        return false;
    }

    // The role model's moss patch of bone meal: a square of radius 1 or 2 around the block above
    // the clicked one, without its corners and with each edge column by chance.
    const int radius = m_state.random().bounded(1, 3);
    bool grew = false;
    for (int dx = -radius; dx <= radius; ++dx) {
        for (int dz = -radius; dz <= radius; ++dz) {
            const bool edgeX = std::abs(dx) == radius;
            const bool edgeZ = std::abs(dz) == radius;
            if ((edgeX && edgeZ) || ((edgeX || edgeZ) && m_state.random().generateDouble() > patchEdgeChance)) {
                continue;
            }
            grew = patchColumn(target.offset(0, 1, 0), dx, dz, biome->cave.floor) || grew;
        }
    }
    return grew;
}

bool QcCavePlants::patchColumn(QcBlockPos origin, int dx, int dz, const QcCaveCover &cover)
{
    // From the origin's height down through air, then up through the ground: the first air above
    // a floor within reach.
    const QcContentRegistry &content = m_state.content();
    QcBlockPos air = origin.offset(dx, 0, dz);
    for (int step = 0; step < patchVerticalRange && m_state.world().blockAt(air) == qcAirBlockId; ++step) {
        air = air.offset(0, -1, 0);
    }
    for (int step = 0; step < patchVerticalRange && m_state.world().blockAt(air) != qcAirBlockId; ++step) {
        air = air.offset(0, 1, 0);
    }

    const QcBlockPos floor = air.offset(0, -1, 0);
    const std::optional<QcBlockId> ground = m_state.world().blockAt(floor);
    const std::optional<QcBlockId> moss = content.blockId(cover.block);
    const QList<QcBiomeDefinition> &biomes = content.worldgen().biomes();
    const auto replaces = [&](QcBlockId block) {
        const QString &name = content.block(block).name;
        return name == cover.block || std::ranges::any_of(biomes, [&](const QcBiomeDefinition &biome) { return biome.cave.floor.block == cover.block && biome.cave.replaces.contains(name); });
    };
    if (m_state.world().blockAt(air) != qcAirBlockId || !ground || !moss || !content.isValidBlock(*ground) || !replaces(*ground)) {
        return false;
    }

    m_blocks.setAndBroadcast(floor, *moss);
    if (m_state.random().generateDouble() < patchPlantChance) {
        const std::optional<QcBlockId> plant = content.blockId(pickPlant(cover.plants, m_state.random().generateDouble()));
        if (plant && QcBlockRules::isSupported(m_state.world(), air, *plant)) {
            m_blocks.setAndBroadcast(air, *plant);
        }
    }
    return true;
}

bool QcCavePlants::growBelow(QcBlockPos target, const QcBoneMealDefinition &boneMeal)
{
    const QcBlockPos below = target.offset(0, -1, 0);
    const std::optional<QcBlockId> grown = m_state.content().blockId(boneMeal.block);
    if (!grown || m_state.world().blockAt(below) != qcAirBlockId) {
        return false;
    }
    m_blocks.setAndBroadcast(below, *grown);
    return true;
}

bool QcCavePlants::roomAt(QcBlockPos pos) const
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    return pos.isInsideWorldHeight() && block && (*block == qcAirBlockId || m_state.content().block(*block).isWater());
}

bool QcCavePlants::sameAt(QcBlockPos pos, QcBlockId block) const
{
    const std::optional<QcBlockId> here = m_state.world().blockAt(pos);
    return here && m_state.content().isValidBlock(*here) && m_state.content().isSameBlock(*here, block);
}

void QcCavePlants::buildDripleaf(QcBlockPos base, int height, QcBlockId head, const QString &facing)
{
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> stem = content.blockId(content.block(head).cavePlant.dripleaf.stem);
    for (int dy = 0; dy + 1 < height && stem; ++dy) {
        m_blocks.setAndBroadcast(base.offset(0, dy, 0), content.withProperty(*stem, u"facing"_s, facing));
    }
    m_blocks.setAndBroadcast(base.offset(0, height - 1, 0), content.withProperty(head, u"facing"_s, facing));
}

bool QcCavePlants::growSmallDripleaf(QcBlockPos target, const QcBoneMealDefinition &boneMeal)
{
    // The role model's small dripleaf: the big one grows from its lower half, two to five blocks
    // tall as far as there is room, facing the same way.
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> small = m_state.world().blockAt(target);
    const std::optional<QcBlockId> head = content.blockId(boneMeal.block);
    if (!small || !head) {
        return false;
    }
    const QcBlockPos base = content.property(*small, u"half"_s) == u"top"_s ? target.offset(0, -1, 0) : target;
    const QString facing = content.property(*small, u"facing"_s);

    const int wanted = m_state.random().bounded(dripleafMin, dripleafMax + 1);
    int height = 1;
    while (height < wanted && (roomAt(base.offset(0, height, 0)) || sameAt(base.offset(0, height, 0), *small))) {
        ++height;
    }
    m_blocks.setAndBroadcast(base.offset(0, 1, 0), qcAirBlockId);
    buildDripleaf(base, height, *head, facing.isEmpty() ? u"north"_s : facing);
    return true;
}

bool QcCavePlants::growBigDripleaf(QcBlockPos target, const QcBlockDefinition &head)
{
    // A big dripleaf grows from its head: the head moves up a block over a new stem.
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> clicked = m_state.world().blockAt(target);
    const std::optional<QcBlockId> stem = content.blockId(head.cavePlant.dripleaf.stem);
    if (!clicked || !stem || !roomAt(target.offset(0, 1, 0))) {
        return false;
    }
    const QString facing = content.property(*clicked, u"facing"_s);
    m_blocks.setAndBroadcast(target, content.withProperty(*stem, u"facing"_s, facing));
    m_blocks.setAndBroadcast(target.offset(0, 1, 0), content.withProperty(*clicked, u"tilt"_s, u"none"_s));
    m_tilting.remove(target);
    return true;
}

bool QcCavePlants::pick(QcServerClient &client, QcBlockPos target)
{
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> block = m_state.world().blockAt(target);
    if (!block || !content.isValidBlock(*block) || content.block(*block).cavePlant.picks.into.isEmpty() || !QcLineOfSight::isWithinReach(client, target)) {
        return false;
    }

    const QcPickDefinition &picks = content.block(*block).cavePlant.picks;
    const std::optional<QcBlockId> into = content.blockId(picks.into);
    const std::optional<QcItemId> drop = content.itemId(picks.drop);
    if (!into || !drop) {
        return false;
    }
    m_blocks.setAndBroadcast(target, *into);
    m_state.entities().items().spawnScattered({*drop, picks.count, 0}, QcVec3{target.x + 0.5, target.y + 0.5, target.z + 0.5}, m_state.entities().newId());
    if (!picks.sound.isEmpty()) {
        m_sounds.play(picks.sound, QcVec3{target.x + 0.5, target.y + 0.5, target.z + 0.5});
    }
    return true;
}

void QcCavePlants::setTilt(QcBlockPos pos, QcBlockId head, const QString &tilt, int ticks)
{
    m_blocks.setAndBroadcast(pos, m_state.content().withProperty(head, u"tilt"_s, tilt));
    if (ticks > 0) {
        m_tilting.insert(pos, ticks);
    } else {
        m_tilting.remove(pos);
    }
}

void QcCavePlants::startTilts()
{
    const QcContentRegistry &content = m_state.content();
    for (const auto &client : m_state.clients()) {
        if (!client->hasBody() || !client->motion.onGround) {
            continue;
        }
        const QcVec3 feet = client->motion.position;
        const QcBlockPos cell{static_cast<int>(std::floor(feet.x)), static_cast<int>(std::floor(feet.y - 0.01)), static_cast<int>(std::floor(feet.z))};
        const std::optional<QcBlockId> block = m_state.world().blockAt(cell);
        const bool onLeaf = block && content.isValidBlock(*block) && content.block(*block).cavePlant.dripleaf.isHead() && feet.y > cell.y + leafFloor;
        if (onLeaf && content.property(*block, u"tilt"_s) == u"none"_s && !m_tilting.contains(cell)) {
            setTilt(cell, *block, u"unstable"_s, unstableTicks);
        }
    }
}

void QcCavePlants::tick()
{
    // The leaves that start tilting now count their first tick from the next one.
    const QList<QcBlockPos> tilting = m_tilting.keys();
    startTilts();

    // The role model's scheduled ticks: unstable, partial, full, then up again.
    const QcContentRegistry &content = m_state.content();
    for (const QcBlockPos &pos : tilting) {
        const std::optional<QcBlockId> head = m_state.world().blockAt(pos);
        if (!head || !content.isValidBlock(*head) || !content.block(*head).cavePlant.dripleaf.isHead()) {
            m_tilting.remove(pos);
            continue;
        }
        if (--m_tilting[pos] > 0) {
            continue;
        }

        const QcDripleafDefinition &leaf = content.block(*head).cavePlant.dripleaf;
        const QString tilt = content.property(*head, u"tilt"_s);
        const QcVec3 centre{pos.x + 0.5, pos.y + 0.5, pos.z + 0.5};
        const bool down = tilt == u"unstable"_s || tilt == u"partial"_s;
        if (!(down ? leaf.tiltDownSound : leaf.tiltUpSound).isEmpty()) {
            m_sounds.play(down ? leaf.tiltDownSound : leaf.tiltUpSound, centre);
        }
        if (tilt == u"unstable"_s) {
            setTilt(pos, *head, u"partial"_s, partialTicks);
        } else if (tilt == u"partial"_s) {
            setTilt(pos, *head, u"full"_s, fullTicks);
        } else {
            setTilt(pos, *head, u"none"_s, 0);
        }
    }
}
