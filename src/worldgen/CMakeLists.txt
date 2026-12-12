# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

# World generation (decision E-418): terrain, structures, villages and the showcase as pure
# functions of the seed and the content; depends on qc_common only, so the generation tests do not
# link the server.
qt_add_library(qc_worldgen ${QC_LIBRARY_TYPE})
# Sources per folder, sorted, each header next to its sources (decision E-417;
# scripts/check-cmake-lists.py checks the lists).
target_sources(qc_worldgen PRIVATE
    bastion/QcBastionBlocks.h bastion/QcBastionBlocks.cpp
    bastion/QcBastionBuilder.h bastion/QcBastionBuilder.cpp
    bastion/QcBastionForms.h bastion/QcBastionForms.cpp
    bastion/QcBastionGenerator.h bastion/QcBastionGenerator.cpp
    bastion/QcBastionPlan.h
    bastion/QcBastionPlanner.h bastion/QcBastionPlanner.cpp
    bastion/QcBastionSketch.h bastion/QcBastionSketch.cpp
)
target_sources(qc_worldgen PRIVATE
    benchmark/QcBenchmarkGenerator.h benchmark/QcBenchmarkGenerator.cpp
    benchmark/QcBenchmarkPlan.h benchmark/QcBenchmarkPlan.cpp
    benchmark/QcBenchmarkWorlds.h benchmark/QcBenchmarkWorlds.cpp
    benchmark/QcFlyingMachine.h benchmark/QcFlyingMachine.cpp
    benchmark/QcHordeArena.h benchmark/QcHordeArena.cpp
    benchmark/QcMachineField.h benchmark/QcMachineField.cpp
)
target_sources(qc_worldgen PRIVATE
    blending/QcBlendedChunk.h blending/QcBlendedChunk.cpp
    blending/QcBlendField.h blending/QcBlendField.cpp
    blending/QcBlendGrid.h blending/QcBlendGrid.cpp
    blending/QcChunkShape.h blending/QcChunkShape.cpp
    blending/QcRingBlender.h blending/QcRingBlender.cpp
    blending/QcStandingMoves.h blending/QcStandingMoves.cpp
)
target_sources(qc_worldgen PRIVATE
    caves/QcAzaleaRoots.h caves/QcAzaleaRoots.cpp
    caves/QcCaveBiomes.h caves/QcCaveBiomes.cpp
    caves/QcCaveCarver.h caves/QcCaveCarver.cpp
    caves/QcCaveDecorator.h caves/QcCaveDecorator.cpp
    caves/QcDripstoneCanvas.h caves/QcDripstoneCanvas.cpp
    caves/QcDripstoneCaves.h caves/QcDripstoneCaves.cpp
    caves/QcDripstoneCluster.h caves/QcDripstoneCluster.cpp
    caves/QcDripstonePatch.h caves/QcDripstonePatch.cpp
    caves/QcFeatureRandom.h
    caves/QcGeodes.h caves/QcGeodes.cpp
    caves/QcGlowLichen.h caves/QcGlowLichen.cpp
    caves/QcLargeDripstone.h caves/QcLargeDripstone.cpp
)
target_sources(qc_worldgen PRIVATE
    end/QcEndBlocks.h end/QcEndBlocks.cpp
    end/QcEndChorus.h end/QcEndChorus.cpp
    end/QcEndDensity.h end/QcEndDensity.cpp
    end/QcEndFieldCache.h end/QcEndFieldCache.cpp
    end/QcEndGateways.h end/QcEndGateways.cpp
    end/QcEndGenerator.h end/QcEndGenerator.cpp
    end/QcEndIslandField.h end/QcEndIslandField.cpp
    end/QcEndIslands.h end/QcEndIslands.cpp
    end/QcEndMap.h end/QcEndMap.cpp
    end/QcEndOuterIslands.h end/QcEndOuterIslands.cpp
    end/QcEndPillars.h end/QcEndPillars.cpp
    end/QcEndPodium.h end/QcEndPodium.cpp
    end/QcEndRockGrid.h end/QcEndRockGrid.cpp
    end/QcEndSmallIslands.h end/QcEndSmallIslands.cpp
    end/QcEndStation.h end/QcEndStation.cpp
)
target_sources(qc_worldgen PRIVATE
    endcity/QcEndCities.h endcity/QcEndCities.cpp
    endcity/QcEndCityPiece.h
    endcity/QcEndCityPlan.h
    endcity/QcEndCityPlanner.h endcity/QcEndCityPlanner.cpp
    endcity/QcEndCityTemplates.h endcity/QcEndCityTemplates.cpp
)
target_sources(qc_worldgen PRIVATE
    fortress/QcFortressBlocks.h fortress/QcFortressBlocks.cpp
    fortress/QcFortressBuilder.h fortress/QcFortressBuilder.cpp
    fortress/QcFortressCanvas.h fortress/QcFortressCanvas.cpp
    fortress/QcFortressGenerator.h fortress/QcFortressGenerator.cpp
    fortress/QcFortressNet.h fortress/QcFortressNet.cpp
    fortress/QcFortressPlan.h
    fortress/QcFortressPlanner.h fortress/QcFortressPlanner.cpp
    fortress/QcFortressRooms.h fortress/QcFortressRooms.cpp
)
target_sources(qc_worldgen PRIVATE
    generators/QcBiomeMap.h generators/QcBiomeMap.cpp
    generators/QcBossArena.h
    generators/QcChunkCanvas.h generators/QcChunkCanvas.cpp
    generators/QcChunkFurnishing.h
    generators/QcDimensionMaps.h generators/QcDimensionMaps.cpp
    generators/QcFlatGenerator.h generators/QcFlatGenerator.cpp
    generators/QcGuardSite.h
    generators/QcLocatedPlace.h
    generators/QcPlanCache.h
    generators/QcRegionPlans.h
    generators/QcStateResolver.h generators/QcStateResolver.cpp
    generators/QcStructureClosure.h generators/QcStructureClosure.cpp
    generators/QcStructureSites.h
    generators/QcTestTerrainGenerator.h generators/QcTestTerrainGenerator.cpp
    generators/QcVersionedGenerator.h generators/QcVersionedGenerator.cpp
    generators/QcVoidGenerator.h generators/QcVoidGenerator.cpp
    generators/QcWorldGenerator.h
    generators/QcWorldGenerators.h generators/QcWorldGenerators.cpp
    generators/QcWorldgenLogging.h generators/QcWorldgenLogging.cpp
    generators/QcWorldOptions.h generators/QcWorldOptions.cpp
    generators/QcWorldOptionTargets.h generators/QcWorldOptionTargets.cpp
    generators/QcWorldSetup.h
)
target_sources(qc_worldgen PRIVATE
    mineshafts/QcMineshaftAccess.h mineshafts/QcMineshaftAccess.cpp
    mineshafts/QcMineshaftBlocks.h mineshafts/QcMineshaftBlocks.cpp
    mineshafts/QcMineshaftBuilder.h mineshafts/QcMineshaftBuilder.cpp
    mineshafts/QcMineshaftDetails.h mineshafts/QcMineshaftDetails.cpp
    mineshafts/QcMineshaftFrame.h
    mineshafts/QcMineshaftGenerator.h mineshafts/QcMineshaftGenerator.cpp
    mineshafts/QcMineshaftIncline.h mineshafts/QcMineshaftIncline.cpp
    mineshafts/QcMineshaftNetwork.h mineshafts/QcMineshaftNetwork.cpp
    mineshafts/QcMineshaftPlan.h
    mineshafts/QcMineshaftPlanner.h mineshafts/QcMineshaftPlanner.cpp
    mineshafts/QcMineshaftSite.h mineshafts/QcMineshaftSite.cpp
)
target_sources(qc_worldgen PRIVATE
    nether/QcNetherColumns.h nether/QcNetherColumns.cpp
    nether/QcNetherComplexes.h nether/QcNetherComplexes.cpp
    nether/QcNetherDecorator.h nether/QcNetherDecorator.cpp
    nether/QcNetherDefinitions.h nether/QcNetherDefinitions.cpp
    nether/QcNetherDeltas.h nether/QcNetherDeltas.cpp
    nether/QcNetherGenerator.h nether/QcNetherGenerator.cpp
    nether/QcNetherGrowth.h nether/QcNetherGrowth.cpp
    nether/QcNetherMap.h nether/QcNetherMap.cpp
    nether/QcNetherSpawn.h nether/QcNetherSpawn.cpp
    nether/QcNetherStructures.h nether/QcNetherStructures.cpp
    nether/QcNetherTerrain.h nether/QcNetherTerrain.cpp
)
target_sources(qc_worldgen PRIVATE
    rivers/QcDeltaArms.h rivers/QcDeltaArms.cpp
    rivers/QcDeltaSites.h rivers/QcDeltaSites.cpp
    rivers/QcPoolPlacer.h rivers/QcPoolPlacer.cpp
    rivers/QcRiverDelta.h rivers/QcRiverDelta.cpp
    rivers/QcRiverField.h rivers/QcRiverField.cpp
    rivers/QcRiverPieces.h rivers/QcRiverPieces.cpp
    rivers/QcRiverValleys.h rivers/QcRiverValleys.cpp
    rivers/QcSurfaceLakes.h rivers/QcSurfaceLakes.cpp
)
target_sources(qc_worldgen PRIVATE
    showcase/QcShowcaseArea.h
    showcase/QcShowcaseArmourArea.h showcase/QcShowcaseArmourArea.cpp
    showcase/QcShowcaseBlockArea.h showcase/QcShowcaseBlockArea.cpp
    showcase/QcShowcaseCategories.h showcase/QcShowcaseCategories.cpp
    showcase/QcShowcaseCreatureArea.h showcase/QcShowcaseCreatureArea.cpp
    showcase/QcShowcaseGenerator.h showcase/QcShowcaseGenerator.cpp
    showcase/QcShowcaseItemArea.h showcase/QcShowcaseItemArea.cpp
    showcase/QcShowcasePlan.h
    showcase/QcShowcasePlanner.h showcase/QcShowcasePlanner.cpp
    showcase/QcShowcaseSettlement.h showcase/QcShowcaseSettlement.cpp
    showcase/QcShowcaseTreeArea.h showcase/QcShowcaseTreeArea.cpp
    showcase/QcShowcaseVillageArea.h showcase/QcShowcaseVillageArea.cpp
)
target_sources(qc_worldgen PRIVATE
    strongholds/QcStrongholdBlocks.h strongholds/QcStrongholdBlocks.cpp
    strongholds/QcStrongholdBuilder.h strongholds/QcStrongholdBuilder.cpp
    strongholds/QcStrongholdCanvas.h strongholds/QcStrongholdCanvas.cpp
    strongholds/QcStrongholdGenerator.h strongholds/QcStrongholdGenerator.cpp
    strongholds/QcStrongholdPlan.h strongholds/QcStrongholdPlan.cpp
    strongholds/QcStrongholdPlanner.h strongholds/QcStrongholdPlanner.cpp
    strongholds/QcStrongholdRings.h strongholds/QcStrongholdRings.cpp
    strongholds/QcStrongholdRooms.h strongholds/QcStrongholdRooms.cpp
)
target_sources(qc_worldgen PRIVATE
    structures/QcCoastalTowerGenerator.h structures/QcCoastalTowerGenerator.cpp
    structures/QcCoastalTowerPlan.h
    structures/QcCoastalTowerPlanner.h structures/QcCoastalTowerPlanner.cpp
    structures/QcDungeonGenerator.h structures/QcDungeonGenerator.cpp
    structures/QcDungeonPlan.h
    structures/QcDungeonPlanner.h structures/QcDungeonPlanner.cpp
    structures/QcStateRotation.h structures/QcStateRotation.cpp
    structures/QcStructure.h structures/QcStructure.cpp
    structures/QcStructurePlacement.h structures/QcStructurePlacement.cpp
    structures/QcSurfaceBlend.h structures/QcSurfaceBlend.cpp
    structures/QcSurfacePlanner.h structures/QcSurfacePlanner.cpp
    structures/QcSurfaceStructures.h structures/QcSurfaceStructures.cpp
)
target_sources(qc_worldgen PRIVATE
    terrain/QcAquifers.h terrain/QcAquifers.cpp
    terrain/QcClimateBiomes.h terrain/QcClimateBiomes.cpp
    terrain/QcColdEdges.h terrain/QcColdEdges.cpp
    terrain/QcDeepRock.h terrain/QcDeepRock.cpp
    terrain/QcNoise.h terrain/QcNoise.cpp
    terrain/QcOreVeins.h terrain/QcOreVeins.cpp
    terrain/QcSimplexNoise.h terrain/QcSimplexNoise.cpp
    terrain/QcTerrainClimate.h terrain/QcTerrainClimate.cpp
    terrain/QcTerrainColumn.h
    terrain/QcTerrainColumnGrid.h terrain/QcTerrainColumnGrid.cpp
    terrain/QcTerrainColumnMemo.h terrain/QcTerrainColumnMemo.cpp
    terrain/QcTerrainDefinitions.h terrain/QcTerrainDefinitions.cpp
    terrain/QcTerrainGenerator.h terrain/QcTerrainGenerator.cpp
    terrain/QcTerrainGround.cpp
    terrain/QcTerrainLocate.cpp
    terrain/QcTerrainMath.h
    terrain/QcTerrainRivers.cpp
    terrain/QcTerrainSpawn.cpp
    terrain/QcTerrainSurface.h terrain/QcTerrainSurface.cpp
)
target_sources(qc_worldgen PRIVATE
    vegetation/QcAzaleaCrown.h vegetation/QcAzaleaCrown.cpp
    vegetation/QcCherryCrown.h vegetation/QcCherryCrown.cpp
    vegetation/QcFungusCrown.h vegetation/QcFungusCrown.cpp
    vegetation/QcGiantTreePlacer.h vegetation/QcGiantTreePlacer.cpp
    vegetation/QcTreeLayout.h vegetation/QcTreeLayout.cpp
    vegetation/QcTreeNests.h vegetation/QcTreeNests.cpp
    vegetation/QcTreeShape.h vegetation/QcTreeShape.cpp
    vegetation/QcVegetationPatchPlacer.h vegetation/QcVegetationPatchPlacer.cpp
)
target_sources(qc_worldgen PRIVATE
    villages/QcBoardwalkPlanner.h villages/QcBoardwalkPlanner.cpp
    villages/QcJettyPlanner.h villages/QcJettyPlanner.cpp
    villages/QcPiecePlacer.h villages/QcPiecePlacer.cpp
    villages/QcPieceVariation.h villages/QcPieceVariation.cpp
    villages/QcRoadLayer.h villages/QcRoadLayer.cpp
    villages/QcRoadNetworkPlanner.h villages/QcRoadNetworkPlanner.cpp
    villages/QcVillageBlocks.h villages/QcVillageBlocks.cpp
    villages/QcVillageDraft.h villages/QcVillageDraft.cpp
    villages/QcVillageFields.h villages/QcVillageFields.cpp
    villages/QcVillageForecourt.h villages/QcVillageForecourt.cpp
    villages/QcVillageGenerator.h villages/QcVillageGenerator.cpp
    villages/QcVillagePlan.h
    villages/QcVillagePlanCache.h villages/QcVillagePlanCache.cpp
    villages/QcVillagePlanner.h villages/QcVillagePlanner.cpp
    villages/QcVillageRoads.h villages/QcVillageRoads.cpp
    villages/QcVillageStyles.h villages/QcVillageStyles.cpp
    villages/QcWetlandPattern.h villages/QcWetlandPattern.cpp
    villages/QcWetlandShaper.h villages/QcWetlandShaper.cpp
)
qc_configure_target(qc_worldgen)
# Identical terrain on every compiler and CPU: no fused multiply-add contraction in noise maths, nor
# in any other source of the generators that computes with floating point (decision E-1559).
set(qc_worldgen_fp_sources
    caves/QcAzaleaRoots.cpp caves/QcCaveBiomes.cpp caves/QcCaveDecorator.cpp caves/QcDripstoneCaves.cpp caves/QcDripstoneCluster.cpp caves/QcDripstonePatch.cpp caves/QcLargeDripstone.cpp
    end/QcEndDensity.cpp end/QcEndIslandField.cpp end/QcEndIslands.cpp end/QcEndOuterIslands.cpp end/QcEndRockGrid.cpp end/QcEndSmallIslands.cpp
    caves/QcGeodes.cpp
    nether/QcNetherColumns.cpp nether/QcNetherDecorator.cpp nether/QcNetherDeltas.cpp nether/QcNetherGrowth.cpp nether/QcNetherStructures.cpp nether/QcNetherTerrain.cpp
    strongholds/QcStrongholdCanvas.cpp strongholds/QcStrongholdPlanner.cpp strongholds/QcStrongholdRings.cpp strongholds/QcStrongholdRooms.cpp
    terrain/QcAquifers.cpp vegetation/QcAzaleaCrown.cpp caves/QcCaveCarver.cpp vegetation/QcCherryCrown.cpp terrain/QcClimateBiomes.cpp terrain/QcColdEdges.cpp terrain/QcDeepRock.cpp rivers/QcDeltaArms.cpp rivers/QcDeltaSites.cpp vegetation/QcFungusCrown.cpp vegetation/QcGiantTreePlacer.cpp terrain/QcNoise.cpp terrain/QcOreVeins.cpp rivers/QcPoolPlacer.cpp
    rivers/QcRiverDelta.cpp rivers/QcRiverField.cpp rivers/QcRiverPieces.cpp rivers/QcRiverValleys.cpp terrain/QcSimplexNoise.cpp rivers/QcSurfaceLakes.cpp terrain/QcTerrainClimate.cpp terrain/QcTerrainColumnGrid.cpp terrain/QcTerrainDefinitions.cpp
    terrain/QcTerrainGenerator.cpp terrain/QcTerrainGround.cpp terrain/QcTerrainRivers.cpp terrain/QcTerrainSurface.cpp vegetation/QcTreeLayout.cpp vegetation/QcTreeNests.cpp vegetation/QcTreeShape.cpp
    vegetation/QcVegetationPatchPlacer.cpp villages/QcBoardwalkPlanner.cpp villages/QcJettyPlanner.cpp villages/QcPiecePlacer.cpp villages/QcRoadLayer.cpp
    villages/QcRoadNetworkPlanner.cpp villages/QcVillageDraft.cpp villages/QcVillageForecourt.cpp villages/QcVillagePlanner.cpp
    villages/QcWetlandPattern.cpp villages/QcWetlandShaper.cpp)
if(MSVC)
    set_source_files_properties(${qc_worldgen_fp_sources} PROPERTIES COMPILE_OPTIONS /fp:precise)
else()
    set_source_files_properties(${qc_worldgen_fp_sources} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
    # The noise is optimised in debug and sanitizer builds too (decision E-900): unoptimised, its
    # small helpers and the checked std::array access took three quarters of the time of every
    # terrain test. Without fast-math and with contraction off the results stay bit for bit those of
    # the release build.
    set_property(SOURCE terrain/QcNoise.cpp APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")
endif()
# Includes name the header by its path below src/ ("common/blockrules/QcRails.h", decision E-418):
# src/ is the only include directory a library passes on.
target_include_directories(qc_worldgen PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(qc_worldgen PUBLIC qc_common Qt::Core)
