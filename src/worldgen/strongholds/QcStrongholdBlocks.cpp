// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/strongholds/QcStrongholdBlocks.h"

#include "worldgen/generators/QcStateResolver.h"

using namespace Qt::StringLiterals;

QcStrongholdBlocks::Resolved QcStrongholdBlocks::resolve(const QcStrongholdSettings &settings, const QcContentRegistry &content)
{
    QcStateResolver resolver(content, u"stronghold"_s, u"no strongholds"_s);
    const auto state = [&resolver](const QString &name) { return resolver.state(name); };

    QcStrongholdBlocks blocks;
    blocks.bricks = state(settings.bricks);
    blocks.cracked = state(settings.cracked);
    blocks.mossy = state(settings.mossy);
    blocks.chiseled = state(settings.chiseled);
    blocks.infested = state(settings.infested);
    blocks.slab = state(settings.slab + u"[type=bottom]"_s);
    blocks.barsAlongX = state(settings.bars + u"[east=true,west=true]"_s);
    blocks.barsAlongZ = state(settings.bars + u"[north=true,south=true]"_s);
    blocks.bookshelf = state(settings.bookshelf);
    blocks.planks = state(settings.planks);
    blocks.fenceAlongX = state(settings.fence + u"[east=true,west=true]"_s);
    blocks.fenceAlongZ = state(settings.fence + u"[north=true,south=true]"_s);
    blocks.cobweb = state(settings.cobweb);
    blocks.water = state(settings.water);
    blocks.lava = state(settings.lava);
    blocks.spawner = state(settings.spawner);
    blocks.buttons = resolver.bySide(settings.button, u"attach"_s);
    blocks.ladders = resolver.bySide(settings.ladder, u"attach"_s);
    blocks.torches = resolver.bySide(settings.torch, u"attach"_s);
    blocks.stairs = resolver.facing(settings.stairs, u",half=bottom,shape=straight"_s);
    blocks.woodDoorLower = resolver.facing(settings.woodDoor, u",half=bottom"_s);
    blocks.woodDoorUpper = resolver.facing(settings.woodDoor, u",half=top"_s);
    blocks.ironDoorLower = resolver.facing(settings.ironDoor, u",half=bottom"_s);
    blocks.ironDoorUpper = resolver.facing(settings.ironDoor, u",half=top"_s);
    blocks.chests = resolver.facing(settings.chest);
    blocks.frames = resolver.facing(settings.portalFrame, u",eye=false"_s);
    blocks.framesWithEye = resolver.facing(settings.portalFrame, u",eye=true"_s);
    if (!resolver.resolved()) {
        return {std::nullopt, resolver.warnings()};
    }
    return {blocks, resolver.warnings()};
}
