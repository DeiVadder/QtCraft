// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/textures/QcTextureSpec.h"

#include <QHash>
#include <QStringView>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

using Pattern = QcTextureSpec::Pattern;

// The names of the patterns in texture definitions (content/qtcraft/textures and texture packs).
constexpr std::pair<QStringView, Pattern> patternNames[] = {
    {u"noise", Pattern::Noise},       {u"speckle", Pattern::Speckle},
    {u"planks", Pattern::Planks},     {u"bricks", Pattern::Bricks},
    {u"log_side", Pattern::LogSide},  {u"log_top", Pattern::LogTop},
    {u"leaves", Pattern::Leaves},     {u"glass", Pattern::Glass},
    {u"grass_side", Pattern::GrassSide}, {u"ore", Pattern::Ore},
    {u"water", Pattern::Water},       {u"tool", Pattern::Tool},
    {u"lump", Pattern::Lump},         {u"pickaxe", Pattern::Pickaxe},
    {u"axe", Pattern::Axe},           {u"shovel", Pattern::Shovel},
    {u"sword", Pattern::Sword},       {u"stick", Pattern::Stick},
    {u"ingot", Pattern::Ingot},       {u"gem", Pattern::Gem},
    {u"sapling", Pattern::Sapling},
    {u"face", Pattern::Face},         {u"furnace", Pattern::Furnace},
    {u"torch", Pattern::Torch},       {u"torch_item", Pattern::TorchItem},
    {u"ladder", Pattern::Ladder},     {u"door_lower", Pattern::DoorLower},
    {u"door_upper", Pattern::DoorUpper}, {u"door_item", Pattern::DoorItem}, {u"trapdoor", Pattern::Trapdoor},
    {u"chest_side", Pattern::ChestSide}, {u"chest_front", Pattern::ChestFront},
    {u"chest_top", Pattern::ChestTop},
    {u"lava", Pattern::Lava},         {u"fire", Pattern::Fire},
    {u"flower", Pattern::Flower},
    {u"tall_grass", Pattern::TallGrass}, {u"mushroom", Pattern::Mushroom},
    {u"sugar_cane", Pattern::SugarCane}, {u"bottle", Pattern::Bottle},
    {u"reeds", Pattern::Reeds},
    {u"bucket", Pattern::Bucket},     {u"lantern", Pattern::Lantern},
    {u"limb", Pattern::Limb},         {u"sleeve", Pattern::Sleeve},
    {u"nugget", Pattern::Nugget},     {u"metal_block", Pattern::MetalBlock},
    {u"bars", Pattern::Bars},         {u"bookshelf", Pattern::Bookshelf},
    {u"paper", Pattern::Paper},       {u"book", Pattern::Book},
    {u"bowl", Pattern::Bowl},         {u"stew", Pattern::Stew},
    {u"apple", Pattern::Apple},       {u"leather", Pattern::Leather},
    {u"scrap", Pattern::Scrap},       {u"string", Pattern::String},
    {u"cobweb", Pattern::Cobweb},     {u"dead_bush", Pattern::DeadBush},
    {u"fern", Pattern::Fern},         {u"firefly_glass", Pattern::FireflyGlass},
    {u"barrel_side", Pattern::BarrelSide}, {u"barrel_top", Pattern::BarrelTop},
    {u"stained_glass", Pattern::StainedGlass},
    {u"raw_chunk", Pattern::RawChunk}, {u"raw_block", Pattern::RawBlock},
    {u"chain", Pattern::Chain},       {u"chain_across", Pattern::ChainAcross}, {u"portal", Pattern::Portal},
    {u"backpack_side", Pattern::BackpackSide}, {u"backpack_front", Pattern::BackpackFront},
    {u"backpack_top", Pattern::BackpackTop}, {u"backpack_item", Pattern::BackpackItem},
    {u"helmet", Pattern::Helmet},     {u"chestplate", Pattern::Chestplate},
    {u"leggings", Pattern::Leggings}, {u"boots", Pattern::Boots},
    {u"armour_plate", Pattern::ArmourPlate}, {u"armour_leather", Pattern::ArmourLeather},
    {u"helmet_front", Pattern::HelmetFront}, {u"visor", Pattern::Visor},
    {u"armour_trim", Pattern::ArmourTrim}, {u"armor_stand", Pattern::ArmourStand},
    {u"emblem", Pattern::Emblem},
    {u"hoe", Pattern::Hoe},           {u"crop", Pattern::Crop},
    {u"root_crop", Pattern::RootCrop}, {u"stem", Pattern::Stem},
    {u"nether_wart", Pattern::NetherWart},
    {u"farmland", Pattern::Farmland}, {u"pumpkin_side", Pattern::PumpkinSide},
    {u"pumpkin_top", Pattern::PumpkinTop}, {u"melon_side", Pattern::MelonSide},
    {u"wheat", Pattern::Wheat},       {u"bread", Pattern::Bread},
    {u"carrot", Pattern::Carrot},     {u"melon_slice", Pattern::MelonSlice},
    {u"pie", Pattern::Pie},           {u"hay_side", Pattern::HaySide},
    {u"hay_top", Pattern::HayTop},    {u"flint_and_steel", Pattern::FlintAndSteel},
    {u"dust", Pattern::Dust},         {u"lever", Pattern::Lever},
    {u"repeater", Pattern::Repeater}, {u"piston_side", Pattern::PistonSide},
    {u"hopper", Pattern::Hopper},     {u"hopper_top", Pattern::HopperTop},
    {u"hopper_item", Pattern::HopperItem}, {u"comparator", Pattern::Comparator},
    {u"daylight_sensor", Pattern::DaylightSensor},
    {u"observer_face", Pattern::ObserverFace}, {u"observer_back", Pattern::ObserverBack},
    {u"observer_side", Pattern::ObserverSide}, {u"observer_top", Pattern::ObserverTop},
    {u"observer_bottom", Pattern::ObserverBottom}, {u"dispenser", Pattern::Dispenser},
    {u"dropper", Pattern::Dropper},   {u"rail", Pattern::Rail},
    {u"minecart", Pattern::Minecart}, {u"bow", Pattern::Bow},
    {u"bow_drawn_1", Pattern::BowDrawn1}, {u"bow_drawn_2", Pattern::BowDrawn2},
    {u"bow_drawn_3", Pattern::BowDrawn3},
    {u"arrow", Pattern::Arrow},       {u"tipped_arrow", Pattern::TippedArrow},
    {u"feather", Pattern::Feather},
    {u"bone", Pattern::Bone},         {u"fishing_rod", Pattern::FishingRod},
    {u"carved_pumpkin", Pattern::CarvedPumpkin}, {u"shears", Pattern::Shears},
    {u"mossy_bricks", Pattern::MossyBricks}, {u"cracked_bricks", Pattern::CrackedBricks},
    {u"chiseled_bricks", Pattern::ChiseledBricks}, {u"smooth_stone", Pattern::SmoothStone},
    {u"glazed_terracotta", Pattern::GlazedTerracotta}, {u"icon", Pattern::Icon},
    {u"cake_top", Pattern::CakeTop}, {u"cake_side", Pattern::CakeSide},
    {u"cake_item", Pattern::CakeItem}, {u"campfire_item", Pattern::CampfireItem},
    {u"lily_pad", Pattern::LilyPad}, {u"item_frame", Pattern::ItemFrame},
    {u"painting_landscape", Pattern::PaintingLandscape}, {u"painting_sea", Pattern::PaintingSea},
    {u"painting_abstract", Pattern::PaintingAbstract}, {u"painting_night", Pattern::PaintingNight},
    {u"painting_sunset", Pattern::PaintingSunset}, {u"painting_rings", Pattern::PaintingRings},
    {u"ice", Pattern::Ice},           {u"packed_ice", Pattern::PackedIce},
    {u"slime", Pattern::Slime},       {u"patches", Pattern::Patches}, {u"skull", Pattern::Skull},
    {u"fused_rock", Pattern::FusedRock}, {u"hollow_sand", Pattern::HollowSand},
    {u"crusted_soil", Pattern::CrustedSoil}, {u"column_side", Pattern::ColumnSide},
    {u"column_top", Pattern::ColumnTop}, {u"polished_columns", Pattern::PolishedColumns},
    {u"flow_bands", Pattern::FlowBands}, {u"glassy_stone", Pattern::GlassyStone},
    {u"polished_glass", Pattern::PolishedGlass}, {u"gilded_stone", Pattern::GildedStone},
    {u"ashlar", Pattern::Ashlar}, {u"cracked_ashlar", Pattern::CrackedAshlar},
    {u"carved_ashlar", Pattern::CarvedAshlar}, {u"fired_bricks", Pattern::FiredBricks},
    {u"cracked_fired_bricks", Pattern::CrackedFiredBricks}, {u"carved_fired_bricks", Pattern::CarvedFiredBricks},
    {u"square_tiles", Pattern::SquareTiles}, {u"cracked_square_tiles", Pattern::CrackedSquareTiles},
    {u"quartz_ore", Pattern::QuartzOre}, {u"gold_vein_ore", Pattern::GoldVeinOre},
    {u"magma_crust", Pattern::MagmaCrust}, {u"glow_cluster", Pattern::GlowCluster},
    {u"fungal_felt", Pattern::FungalFelt}, {u"moss_cushions", Pattern::MossCushions}, {u"mat_edge", Pattern::MatEdge},
    {u"rope_stem", Pattern::RopeStem}, {u"pored_stem", Pattern::PoredStem}, {u"stem_section", Pattern::StemSection},
    {u"peeled_fibre", Pattern::PeeledFibre}, {u"fibre_boards", Pattern::FibreBoards}, {u"pitted_boards", Pattern::PittedBoards},
    {u"wart_lumps", Pattern::WartLumps}, {u"wart_folds", Pattern::WartFolds}, {u"glow_lobes", Pattern::GlowLobes},
    {u"mottled_stem", Pattern::MottledStem}, {u"petal_cells", Pattern::PetalCells},
    {u"knobbed_fruit", Pattern::KnobbedFruit}, {u"popped_fruit", Pattern::PoppedFruit},
    {u"steak", Pattern::Steak},       {u"chop", Pattern::Chop},
    {u"drumstick", Pattern::Drumstick}, {u"fish", Pattern::Fish},
    {u"tuber", Pattern::Tuber},       {u"egg", Pattern::Egg},
    {u"orb", Pattern::Orb},           {u"eye", Pattern::Eye},
    {u"powder", Pattern::Powder},     {u"shard", Pattern::Shard},
    {u"strip", Pattern::Strip},
    {u"dripstone_spike", Pattern::DripstoneSpike}, {u"dripstone_merge", Pattern::DripstoneMerge},
    {u"crystal_facets", Pattern::CrystalFacets}, {u"cobbles", Pattern::Cobbles},
    {u"embedded_ore", Pattern::EmbeddedOre}, {u"granular_stone", Pattern::GranularStone},
    {u"wax", Pattern::Wax},           {u"leaf_veins", Pattern::LeafVeins},
    {u"brushed_metal", Pattern::BrushedMetal},
    {u"slate_layers", Pattern::SlateLayers}, {u"porous_stone", Pattern::PorousStone},
    {u"crystalline_stone", Pattern::CrystallineStone}, {u"rooted_soil", Pattern::RootedSoil},
    {u"soft_flame", Pattern::SoftFlame}, {u"glow_rod", Pattern::GlowRod},
    {u"amber_bubbles", Pattern::AmberBubbles}, {u"speckled_shell", Pattern::SpeckledShell},
};

} // namespace

[[nodiscard]] std::optional<QcTextureSpec::Pattern> qcTexturePatternFromName(const QString &name)
{
    static const QHash<QString, Pattern> patterns = [] {
        QHash<QString, Pattern> byName;
        for (const auto &[patternName, pattern] : patternNames) {
            byName.insert(patternName.toString(), pattern);
        }
        return byName;
    }();

    const auto it = patterns.constFind(name);
    if (it == patterns.constEnd()) {
        return std::nullopt;
    }
    return *it;
}
