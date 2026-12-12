# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

# Terrain: noise, climate, biomes, rivers, liquids, vegetation, ores, generator versions, world types.
# Included by tests/CMakeLists.txt (decision E-417): paths are relative to tests/, and the test
# properties at the end of that file (labels, costs, required files) apply to these tests.

qc_add_test(test_noise SOURCES terrain/test_noise.cpp LIBRARIES qc_worldgen)
qc_add_test(test_giant_trees SOURCES terrain/test_giant_trees.cpp LIBRARIES qc_server TIMEOUT 300)
qc_add_test(test_cherry_grove SOURCES terrain/test_cherry_grove.cpp LIBRARIES qc_server TIMEOUT 300)
qc_add_test(test_biome_distribution SOURCES terrain/test_biome_distribution.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT 300)
# The terrain tests spend most of their time in the noise, which Clang/GCC debug and sanitizer
# builds optimise (decision E-900); MSVC debug builds do not and keep the limits from before. The
# limits are twice the parallel TSan times measured before E-900 (812, 826 and 446 s): TSan was not
# measured again yet. test_bee_nests takes about 20 s in a Clang Debug build; its 600 s limit
# gets the MSVC factor of test_flower_valley (1680 / 900), not measured in an MSVC debug build.
# test_rivers grew by riversAvoidChainAxes (about 65 s of 240 s in a loaded Clang Debug run,
# decision E-1440): its limits grew by 40 % with it.
if(MSVC)
    set(qc_flower_valley_timeout 1680)
    set(qc_bee_nests_timeout 1120)
    set(qc_rivers_timeout 3240)
    set(qc_river_deltas_timeout 3090)
else()
    set(qc_flower_valley_timeout 900)
    set(qc_bee_nests_timeout 600)
    set(qc_rivers_timeout 2310)
    set(qc_river_deltas_timeout 1680)
endif()
qc_add_test(test_bee_nests SOURCES terrain/test_bee_nests.cpp LIBRARIES qc_server TIMEOUT ${qc_bee_nests_timeout})
qc_add_test(test_flower_valley SOURCES terrain/test_flower_valley.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT ${qc_flower_valley_timeout})
qc_add_test(test_rivers SOURCES terrain/test_rivers.cpp terrain/QcRiverChainSurvey.h terrain/QcRiverChainSurvey.cpp terrain/QcWaterTestUtil.h
    LIBRARIES qc_base_content qc_worldgen TIMEOUT ${qc_rivers_timeout})
qc_add_test(test_river_deltas SOURCES terrain/test_river_deltas.cpp terrain/QcWaterTestUtil.h LIBRARIES qc_base_content qc_worldgen
    TIMEOUT ${qc_river_deltas_timeout})
qc_add_test(test_cold_edges SOURCES terrain/test_cold_edges.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT 780)
qc_add_test(test_climate_order SOURCES terrain/test_climate_order.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT 780)
qc_add_test(test_spawn_ground SOURCES terrain/test_spawn_ground.cpp fixtures/QcRawClient.h LIBRARIES qc_server TIMEOUT 300)
qc_add_test(test_terrain_generator SOURCES terrain/test_terrain_generator.cpp terrain/QcTerrainTestUtil.h LIBRARIES qc_server TIMEOUT 900)
qc_add_test(test_lava_lakes SOURCES terrain/test_lava_lakes.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT 600)
qc_add_test(test_deep_rock SOURCES terrain/test_deep_rock.cpp fixtures/QcTestCrafting.h LIBRARIES qc_base_content qc_worldgen TIMEOUT 600)
qc_add_test(test_dripstone_caves SOURCES terrain/test_dripstone_caves.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT 600)
qc_add_test(test_lush_caves SOURCES terrain/test_lush_caves.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT 600)
qc_add_test(test_glow_lichen SOURCES terrain/test_glow_lichen.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT 600)
qc_add_test(test_noise_caves SOURCES terrain/test_noise_caves.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT 600)
qc_add_test(test_terrain_liquids SOURCES terrain/test_terrain_liquids.cpp terrain/QcTerrainTestUtil.h LIBRARIES qc_server TIMEOUT 900)
# Headless measurement of terrain generation (stage 69); QTCRAFT_TERRAIN_MEASURE=1 in a Release build for the recorded times.
qc_add_test(test_terrain_measure SOURCES terrain/test_terrain_measure.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT 300)
qc_add_test(test_world_types SOURCES terrain/test_world_types.cpp fixtures/QcRawClient.h LIBRARIES qc_server qc_worlds TIMEOUT 120)
# World generation options (decision E-917); reads the example mod's sources (REQUIRED_FILES at the
# end of tests/CMakeLists.txt).
qc_add_test(test_world_options SOURCES terrain/test_world_options.cpp LIBRARIES qc_server qc_worlds TIMEOUT 480)
target_compile_definitions(test_world_options PRIVATE QTCRAFT_MODS_SOURCE_DIR="${PROJECT_SOURCE_DIR}/mods")
qc_add_test(test_nether_forests SOURCES terrain/test_nether_forests.cpp LIBRARIES qc_worldgen qc_base_content TIMEOUT 240)
qc_add_test(test_nether_generator SOURCES terrain/test_nether_generator.cpp LIBRARIES qc_worldgen qc_base_content TIMEOUT 720)
qc_add_test(test_end_generator SOURCES terrain/test_end_generator.cpp fixtures/QcTestUtil.h LIBRARIES qc_worldgen qc_base_content TIMEOUT 120)
qc_add_test(test_end_islands SOURCES terrain/test_end_islands.cpp fixtures/QcTestUtil.h LIBRARIES qc_worldgen qc_base_content TIMEOUT 390)
qc_add_test(test_end_chorus SOURCES terrain/test_end_chorus.cpp fixtures/QcTestUtil.h LIBRARIES qc_worldgen qc_base_content TIMEOUT 120)
qc_add_test(test_end_cities SOURCES terrain/test_end_cities.cpp fixtures/QcTestUtil.h LIBRARIES qc_worldgen qc_base_content TIMEOUT 300)
qc_add_test(test_end_ships SOURCES terrain/test_end_ships.cpp fixtures/QcTestUtil.h LIBRARIES qc_worldgen qc_base_content TIMEOUT 300)
qc_add_test(test_generator_versions SOURCES terrain/test_generator_versions.cpp LIBRARIES qc_worldgen qc_base_content TIMEOUT 750)
target_compile_definitions(test_generator_versions PRIVATE QTCRAFT_GENERATOR_REFERENCE="${CMAKE_CURRENT_SOURCE_DIR}/data/generator-versions.json")
qc_add_test(test_generator_version_worlds SOURCES terrain/test_generator_version_worlds.cpp LIBRARIES qc_server qc_worlds)
qc_add_test(test_vegetation SOURCES terrain/test_vegetation.cpp fixtures/QcServerTestFixture.h fixtures/QcRawClient.h LIBRARIES qc_server TIMEOUT 300)
qc_add_test(test_ores_metals SOURCES terrain/test_ores_metals.cpp fixtures/QcServerTestFixture.h fixtures/QcTestCrafting.h fixtures/QcRawClient.h LIBRARIES qc_server TIMEOUT 180)
qc_add_test(test_geodes SOURCES terrain/test_geodes.cpp LIBRARIES qc_base_content qc_worldgen TIMEOUT 600)
