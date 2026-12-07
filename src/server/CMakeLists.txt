# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

qt_add_library(qc_server ${QC_LIBRARY_TYPE})
# Sources per folder, sorted, each header next to its sources (decision E-417;
# scripts/check-cmake-lists.py checks the lists).
target_sources(qc_server PRIVATE
    admin/QcAdminReports.h admin/QcAdminReports.cpp
    admin/QcAdminStatusRecorder.h admin/QcAdminStatusRecorder.cpp
    admin/QcChatLog.h admin/QcChatLog.cpp
    admin/QcServerAdmin.h admin/QcServerAdmin.cpp
)
target_sources(qc_server PRIVATE
    advancements/QcAdvancementEvent.h
    advancements/QcAdvancementMatch.h advancements/QcAdvancementMatch.cpp
    advancements/QcServerAdvancements.h advancements/QcServerAdvancements.cpp
)
target_sources(qc_server PRIVATE
    animals/QcBarterState.h
    animals/QcGoatLeap.h animals/QcGoatLeap.cpp
    animals/QcMobBreeding.h animals/QcMobBreeding.cpp
    animals/QcMobFamilies.h animals/QcMobFamilies.cpp
    animals/QcMobLaying.h animals/QcMobLaying.cpp
    animals/QcPetCare.h animals/QcPetCare.cpp
    animals/QcPetOwners.h animals/QcPetOwners.cpp
    animals/QcRammerBrain.h animals/QcRammerBrain.cpp
    animals/QcRamState.h
    animals/QcServerAnimals.h animals/QcServerAnimals.cpp
    animals/QcServerBarter.h animals/QcServerBarter.cpp
)
target_sources(qc_server PRIVATE
    backup/QcBackupRunner.h backup/QcBackupRunner.cpp
    backup/QcChunkRegeneration.h backup/QcChunkRegeneration.cpp
    backup/QcWorldBackup.h backup/QcWorldBackup.cpp
)

target_sources(qc_server PRIVATE
    bees/QcBeeBrain.h bees/QcBeeBrain.cpp
    bees/QcBeehives.h bees/QcBeehives.cpp
    bees/QcBeeRules.h
    bees/QcBeeState.h
    bees/QcHiveHarvest.h bees/QcHiveHarvest.cpp
    bees/QcServerBees.h bees/QcServerBees.cpp
)
target_sources(qc_server PRIVATE
    blockentities/QcBlockEntities.h blockentities/QcBlockEntities.cpp
    blockentities/QcBlockEntityChecks.h blockentities/QcBlockEntityChecks.cpp
    blockentities/QcBlockEntityExtras.h blockentities/QcBlockEntityExtras.cpp
    blockentities/QcChunkFiled.h
    blockentities/QcServerSigns.h blockentities/QcServerSigns.cpp
    blockentities/QcSignTexts.h blockentities/QcSignTexts.cpp
)
target_sources(qc_server PRIVATE
    blocks/QcBlockDyeing.h blocks/QcBlockDyeing.cpp
    blocks/QcBlockHopping.h blocks/QcBlockHopping.cpp
    blocks/QcBlockSimulation.h blocks/QcBlockSimulation.cpp
    blocks/QcBlockUpdateQueue.h blocks/QcBlockUpdateQueue.cpp
    blocks/QcFallingBlockManager.h blocks/QcFallingBlockManager.cpp
    blocks/QcFireIgnition.h blocks/QcFireIgnition.cpp
    blocks/QcFireQueue.h blocks/QcFireQueue.cpp
    blocks/QcFireRules.h blocks/QcFireRules.cpp
    blocks/QcLiquidFlow.h blocks/QcLiquidFlow.cpp
    blocks/QcOpeners.h blocks/QcOpeners.cpp
    blocks/QcServerBlocks.h blocks/QcServerBlocks.cpp
    blocks/QcServerFallingBlocks.h blocks/QcServerFallingBlocks.cpp
    blocks/QcServerFire.h blocks/QcServerFire.cpp
)
target_sources(qc_server PRIVATE
    bosses/QcCrystalPlacing.h bosses/QcCrystalPlacing.cpp
    bosses/QcDragonBrain.h bosses/QcDragonBrain.cpp
    bosses/QcDragonFight.h bosses/QcDragonFight.cpp
    bosses/QcDragonFlight.h bosses/QcDragonFlight.cpp
    bosses/QcDragonPerch.cpp
    bosses/QcDragonRules.h bosses/QcDragonRules.cpp
    bosses/QcDragonState.h
    bosses/QcHydraBrain.h bosses/QcHydraBrain.cpp
    bosses/QcHydraRules.h bosses/QcHydraRules.cpp
    bosses/QcHydraState.h
    bosses/QcHydraSummoning.h bosses/QcHydraSummoning.cpp
    bosses/QcServerBossBars.h bosses/QcServerBossBars.cpp
    bosses/QcServerDragonFight.h bosses/QcServerDragonFight.cpp
    bosses/QcServerDragonRevival.h bosses/QcServerDragonRevival.cpp
    bosses/QcServerDragons.h bosses/QcServerDragons.cpp
    bosses/QcServerHydras.h bosses/QcServerHydras.cpp
)
target_sources(qc_server PRIVATE
    chunks/QcBlockIndex.h chunks/QcBlockIndex.cpp
    chunks/QcChunkGroups.h chunks/QcChunkGroups.cpp
    chunks/QcChunkLinks.h chunks/QcChunkLinks.cpp
    chunks/QcChunkLoaders.h chunks/QcChunkLoaders.cpp
    chunks/QcChunkLoading.h chunks/QcChunkLoading.cpp
    chunks/QcChunkLoadingNeeds.cpp
    chunks/QcChunkSaveState.h chunks/QcChunkSaveState.cpp
    chunks/QcChunkStreaming.h chunks/QcChunkStreaming.cpp
    chunks/QcChunkTickets.h chunks/QcChunkTickets.cpp
    chunks/QcSectionMarks.h chunks/QcSectionMarks.cpp
    chunks/QcSignalChunks.h chunks/QcSignalChunks.cpp
)
target_sources(qc_server PRIVATE
    commands/QcAdvancementCommands.h commands/QcAdvancementCommands.cpp
    commands/QcAdventureCommands.h commands/QcAdventureCommands.cpp
    commands/QcBlockCommands.h commands/QcBlockCommands.cpp
    commands/QcCheatCommands.h commands/QcCheatCommands.cpp
    commands/QcChunkCommands.h commands/QcChunkCommands.cpp
    commands/QcCommandArguments.h commands/QcCommandArguments.cpp
    commands/QcCommandHelp.h commands/QcCommandHelp.cpp
    commands/QcCommandRegistry.h commands/QcCommandRegistry.cpp
    commands/QcCommandSource.h commands/QcCommandSource.cpp
    commands/QcEffectCommands.h commands/QcEffectCommands.cpp
    commands/QcEnchantCommands.h commands/QcEnchantCommands.cpp
    commands/QcExperienceCommands.h commands/QcExperienceCommands.cpp
    commands/QcFlightCommands.h commands/QcFlightCommands.cpp
    commands/QcGameRules.h commands/QcGameRules.cpp
    commands/QcLimitCommands.h commands/QcLimitCommands.cpp
    commands/QcMobCommands.h commands/QcMobCommands.cpp
    commands/QcPendingCommands.h commands/QcPendingCommands.cpp
    commands/QcPermission.h
    commands/QcPlayerCommands.h commands/QcPlayerCommands.cpp
    commands/QcServerCommands.h commands/QcServerCommands.cpp
    commands/QcStandCommands.h commands/QcStandCommands.cpp
    commands/QcTickCommands.h commands/QcTickCommands.cpp
    commands/QcVillageCommands.h commands/QcVillageCommands.cpp
    commands/QcWeatherCommands.h commands/QcWeatherCommands.cpp
    commands/QcWorldCommands.h commands/QcWorldCommands.cpp
)
target_sources(qc_server PRIVATE
    core/QcContactDamage.h core/QcContactDamage.cpp
    core/QcEntitySync.h core/QcEntitySync.cpp
    core/QcPlayerScreen.h
    core/QcRateLimiter.h core/QcRateLimiter.cpp
    core/QcSaveSchedule.h core/QcSaveSchedule.cpp
    core/QcServer.h core/QcServer.cpp
    core/QcServerClient.h
    core/QcServerConfig.h
    core/QcServerDebug.h core/QcServerDebug.cpp
    core/QcServerLimits.h core/QcServerLimits.cpp
    core/QcServerLogging.h core/QcServerLogging.cpp
    core/QcServerSetup.h core/QcServerSetup.cpp
    core/QcServerSounds.h core/QcServerSounds.cpp
    core/QcServerState.h core/QcServerState.cpp
    core/QcServerSystems.h
    core/QcServerTick.cpp
    core/QcServerVehicles.h core/QcServerVehicles.cpp
    core/QcServerWorld.h core/QcServerWorld.cpp
    core/QcSpawnPoint.h core/QcSpawnPoint.cpp
)
target_sources(qc_server PRIVATE
    dimensions/QcDimensions.h dimensions/QcDimensions.cpp
    dimensions/QcEntityTravel.h dimensions/QcEntityTravel.cpp
    dimensions/QcGatewayLinks.h dimensions/QcGatewayLinks.cpp
    dimensions/QcPerDimension.h
    dimensions/QcPlayerTravel.h dimensions/QcPlayerTravel.cpp
    dimensions/QcPortalIndex.h dimensions/QcPortalIndex.cpp
    dimensions/QcPortalLinks.h dimensions/QcPortalLinks.cpp
    dimensions/QcServerAnchors.h dimensions/QcServerAnchors.cpp
    dimensions/QcServerDimension.h dimensions/QcServerDimension.cpp
    dimensions/QcServerGateways.h dimensions/QcServerGateways.cpp
    dimensions/QcServerPortals.h dimensions/QcServerPortals.cpp
    dimensions/QcTravellers.h dimensions/QcTravellers.cpp
)
target_sources(qc_server PRIVATE
    entities/QcArmourStand.h
    entities/QcBoat.h
    entities/QcComponent.h
    entities/QcCreature.h entities/QcCreature.cpp
    entities/QcEntities.h entities/QcEntities.cpp
    entities/QcEntity.h
    entities/QcEntityChecks.h entities/QcEntityChecks.cpp
    entities/QcEntityComponent.h
    entities/QcExperienceOrb.h
    entities/QcFallingBlock.h
    entities/QcHangingEntity.h
    entities/QcHurtWindow.h entities/QcHurtWindow.cpp
    entities/QcItemEntity.h
    entities/QcMinecart.h
    entities/QcMovingBlock.h
    entities/QcPrimedExplosive.h
    entities/QcProjectile.h
)
target_sources(qc_server PRIVATE
    explosions/QcBlastBlocks.h explosions/QcBlastBlocks.cpp
    explosions/QcBlastBodies.h explosions/QcBlastBodies.cpp
    explosions/QcBlastField.h explosions/QcBlastField.cpp
    explosions/QcBlastTable.h explosions/QcBlastTable.cpp
    explosions/QcExplosionRays.h explosions/QcExplosionRays.cpp
    explosions/QcPrimedExplosives.h explosions/QcPrimedExplosives.cpp
    explosions/QcServerExplosions.h explosions/QcServerExplosions.cpp
)
target_sources(qc_server PRIVATE
    gameplay/QcArmourStandManager.h gameplay/QcArmourStandManager.cpp
    gameplay/QcBodyBurning.h gameplay/QcBodyBurning.cpp
    gameplay/QcDrowning.h gameplay/QcDrowning.cpp
    gameplay/QcEnvironmentDamage.h gameplay/QcEnvironmentDamage.cpp
    gameplay/QcFlightPilot.h gameplay/QcFlightPilot.cpp
    gameplay/QcFreezing.h gameplay/QcFreezing.cpp
    gameplay/QcHunger.h gameplay/QcHunger.cpp
    gameplay/QcLineOfSight.h gameplay/QcLineOfSight.cpp
    gameplay/QcMovementEpochs.h gameplay/QcMovementEpochs.cpp
    gameplay/QcPlayerHealth.h gameplay/QcPlayerHealth.cpp
    gameplay/QcSafeSpot.h gameplay/QcSafeSpot.cpp
    gameplay/QcServerCombat.h gameplay/QcServerCombat.cpp
    gameplay/QcServerCrafting.h gameplay/QcServerCrafting.cpp
    gameplay/QcServerEffects.h gameplay/QcServerEffects.cpp
    gameplay/QcServerFlight.h
    gameplay/QcServerFlights.h gameplay/QcServerFlights.cpp
    gameplay/QcServerGameModes.h gameplay/QcServerGameModes.cpp
    gameplay/QcServerGliding.h gameplay/QcServerGliding.cpp
    gameplay/QcServerInteraction.h gameplay/QcServerInteraction.cpp
    gameplay/QcServerInventory.h gameplay/QcServerInventory.cpp
    gameplay/QcServerStands.h gameplay/QcServerStands.cpp
    gameplay/QcSpectatorRules.h gameplay/QcSpectatorRules.cpp
    gameplay/QcStandProperties.h gameplay/QcStandProperties.cpp
    gameplay/QcSweepAttack.h gameplay/QcSweepAttack.cpp
    gameplay/QcToolWear.h gameplay/QcToolWear.cpp
)
target_sources(qc_server PRIVATE
    golems/QcGolemBrain.h golems/QcGolemBrain.cpp
    golems/QcGolemGrudges.h golems/QcGolemGrudges.cpp
    golems/QcGolemState.h
    golems/QcServerGolems.h golems/QcServerGolems.cpp
)
target_sources(qc_server PRIVATE
    guardians/QcCrumbling.h guardians/QcCrumbling.cpp
    guardians/QcGuardianBrain.h guardians/QcGuardianBrain.cpp
    guardians/QcGuardians.h guardians/QcGuardians.cpp
    guardians/QcGuardPost.h
)
target_sources(qc_server PRIVATE
    hanging/QcHangingManager.h hanging/QcHangingManager.cpp
    hanging/QcHangingRules.h hanging/QcHangingRules.cpp
    hanging/QcServerHanging.h hanging/QcServerHanging.cpp
)
target_sources(qc_server PRIVATE
    items/QcExperienceOrbManager.h items/QcExperienceOrbManager.cpp
    items/QcItemEntityManager.h items/QcItemEntityManager.cpp
    items/QcPickupPlayer.h
    items/QcServerExperience.h items/QcServerExperience.cpp
    items/QcServerItems.h items/QcServerItems.cpp
)
target_sources(qc_server PRIVATE
    login/QcAccessList.h login/QcAccessList.cpp
    login/QcIdentityStore.h login/QcIdentityStore.cpp
    login/QcPlayerJoin.h login/QcPlayerJoin.cpp
    login/QcServerLogin.h login/QcServerLogin.cpp
)
target_sources(qc_server PRIVATE
    machines/QcBeacons.h machines/QcBeacons.cpp
    machines/QcBlockScreens.h machines/QcBlockScreens.cpp
    machines/QcBrewingRules.h machines/QcBrewingRules.cpp
    machines/QcCampfires.h machines/QcCampfires.cpp
    machines/QcContainerLids.h machines/QcContainerLids.cpp
    machines/QcContainerSounds.h machines/QcContainerSounds.cpp
    machines/QcInventoryAccess.h machines/QcInventoryAccess.cpp
    machines/QcMachineRules.h machines/QcMachineRules.cpp
    machines/QcServerAnvil.h machines/QcServerAnvil.cpp
    machines/QcServerBeacons.h machines/QcServerBeacons.cpp
    machines/QcServerCandles.h machines/QcServerCandles.cpp
    machines/QcServerEnchanting.h machines/QcServerEnchanting.cpp
    machines/QcServerGrindstone.h machines/QcServerGrindstone.cpp
    machines/QcServerKitchen.h machines/QcServerKitchen.cpp
    machines/QcServerMachines.h machines/QcServerMachines.cpp
    machines/QcServerSmithing.h machines/QcServerSmithing.cpp
    machines/QcServerStonecutter.h machines/QcServerStonecutter.cpp
    machines/QcServerWorkstations.h
    machines/QcWorkstationScreen.h
)
target_sources(qc_server PRIVATE
    maps/QcMapPending.h maps/QcMapPending.cpp
    maps/QcMapSaveCodec.h maps/QcMapSaveCodec.cpp
    maps/QcMapStore.h maps/QcMapStore.cpp
    maps/QcMapSurvey.h maps/QcMapSurvey.cpp
    maps/QcServerMaps.h maps/QcServerMaps.cpp
)
target_sources(qc_server PRIVATE
    mobbrains/QcArcherBrain.h mobbrains/QcArcherBrain.cpp
    mobbrains/QcArcherState.h
    mobbrains/QcBarterSight.h mobbrains/QcBarterSight.cpp
    mobbrains/QcCreatureBrains.h mobbrains/QcCreatureBrains.cpp
    mobbrains/QcDrifterBrain.h mobbrains/QcDrifterBrain.cpp
    mobbrains/QcDrifterState.h
    mobbrains/QcFishSwimming.h mobbrains/QcFishSwimming.cpp
    mobbrains/QcMobBrain.h
    mobbrains/QcMobFear.h mobbrains/QcMobFear.cpp
    mobbrains/QcMobHover.h mobbrains/QcMobHover.cpp
    mobbrains/QcMobSteering.h mobbrains/QcMobSteering.cpp
    mobbrains/QcMobTeleport.h mobbrains/QcMobTeleport.cpp
    mobbrains/QcNeutralBrain.h mobbrains/QcNeutralBrain.cpp
    mobbrains/QcShellBrain.h mobbrains/QcShellBrain.cpp
    mobbrains/QcShellState.h mobbrains/QcShellState.cpp
    mobbrains/QcTameBrain.h mobbrains/QcTameBrain.cpp
    mobbrains/QcTameState.h
)
target_sources(qc_server PRIVATE
    mobs/QcCreatureBodies.h mobs/QcCreatureBodies.cpp
    mobs/QcCreatureTraits.h mobs/QcCreatureTraits.cpp
    mobs/QcDimensionDepartures.h mobs/QcDimensionDepartures.cpp
    mobs/QcInfestation.h mobs/QcInfestation.cpp
    mobs/QcMobBehaviour.h mobs/QcMobBehaviour.cpp
    mobs/QcMobCramming.h mobs/QcMobCramming.cpp
    mobs/QcMobCrowd.h mobs/QcMobCrowd.cpp
    mobs/QcMobDamageRules.h mobs/QcMobDamageRules.cpp
    mobs/QcMobDrinking.h mobs/QcMobDrinking.cpp
    mobs/QcMobExchange.h
    mobs/QcMobManager.h mobs/QcMobManager.cpp
    mobs/QcMobManagerStorage.cpp
    mobs/QcMobUpkeep.h mobs/QcMobUpkeep.cpp
    mobs/QcNameTags.h mobs/QcNameTags.cpp
    mobs/QcServerCreatures.h mobs/QcServerCreatures.cpp
    mobs/QcServerMounts.h mobs/QcServerMounts.cpp
)
target_sources(qc_server PRIVATE
    network/QcConnectionLimiter.h network/QcConnectionLimiter.cpp
    network/QcNetworkServer.h network/QcNetworkServer.cpp
    network/QcServerSettings.h network/QcServerSettings.cpp
)
target_sources(qc_server PRIVATE
    pathing/QcDoorPassage.h pathing/QcDoorPassage.cpp
    pathing/QcMobLegs.h pathing/QcMobLegs.cpp
    pathing/QcMobNavigator.h pathing/QcMobNavigator.cpp
    pathing/QcMobPath.h
    pathing/QcOpeningSteering.h pathing/QcOpeningSteering.cpp
    pathing/QcPathCells.h pathing/QcPathCells.cpp
    pathing/QcPathFinder.h pathing/QcPathFinder.cpp
    pathing/QcPathGround.h
    pathing/QcPathPlanner.h pathing/QcPathPlanner.cpp
    pathing/QcPathSteps.h
    pathing/QcPathTerrain.h pathing/QcPathTerrain.cpp
    pathing/QcPathWindow.h pathing/QcPathWindow.cpp
    pathing/QcSwimRoutes.h pathing/QcSwimRoutes.cpp
    pathing/QcSwimSpace.h pathing/QcSwimSpace.cpp
)
target_sources(qc_server PRIVATE
    plants/QcCavePlants.h plants/QcCavePlants.cpp
    plants/QcCropGrowth.h plants/QcCropGrowth.cpp
    plants/QcDripstoneGrowth.h plants/QcDripstoneGrowth.cpp
    plants/QcPlantGrowth.h plants/QcPlantGrowth.cpp
    plants/QcPlantManager.h plants/QcPlantManager.cpp
    plants/QcServerPlants.h plants/QcServerPlants.cpp
    plants/QcVegetationSpread.h plants/QcVegetationSpread.cpp
)
target_sources(qc_server PRIVATE
    projectiles/QcCloudBottling.h projectiles/QcCloudBottling.cpp
    projectiles/QcHitEffects.h projectiles/QcHitEffects.cpp
    projectiles/QcPlayerFishing.h projectiles/QcPlayerFishing.cpp
    projectiles/QcPlayerLaunchers.h projectiles/QcPlayerLaunchers.cpp
    projectiles/QcPlayerThrows.h projectiles/QcPlayerThrows.cpp
    projectiles/QcProjectileFlight.h projectiles/QcProjectileFlight.cpp
    projectiles/QcProjectileManager.h projectiles/QcProjectileManager.cpp
    projectiles/QcSeekFlight.h projectiles/QcSeekFlight.cpp
    projectiles/QcServerLingering.h projectiles/QcServerLingering.cpp
    projectiles/QcServerProjectiles.h projectiles/QcServerProjectiles.cpp
)
target_sources(qc_server PRIVATE
    records/QcBarterCodec.h records/QcBarterCodec.cpp
    records/QcBlockEntityCodec.h records/QcBlockEntityCodec.cpp
    records/QcBlockEntityFormat.h
    records/QcBlockEntityRecord.h
    records/QcBlockEntityRecords.h records/QcBlockEntityRecords.cpp
    records/QcBlockEntityWriter.h records/QcBlockEntityWriter.cpp
    records/QcBoatCodec.h records/QcBoatCodec.cpp
    records/QcComponentFrames.h records/QcComponentFrames.cpp
    records/QcCreatureComponents.h records/QcCreatureComponents.cpp
    records/QcEntityCodec.h records/QcEntityCodec.cpp
    records/QcEntityRecord.h
    records/QcEntityRecords.h records/QcEntityRecords.cpp
    records/QcHangingCodec.h records/QcHangingCodec.cpp
    records/QcItemEntityEntries.h
    records/QcMinecartCodec.h records/QcMinecartCodec.cpp
    records/QcVillagerCodec.h records/QcVillagerCodec.cpp
)
target_sources(qc_server PRIVATE
    signal/QcCircuitComponents.h signal/QcCircuitComponents.cpp
    signal/QcCircuitPlan.h
    signal/QcCircuitState.h signal/QcCircuitState.cpp
    signal/QcComparatorReadings.h signal/QcComparatorReadings.cpp
    signal/QcDaylightSensors.h signal/QcDaylightSensors.cpp
    signal/QcDispenserActions.h signal/QcDispenserActions.cpp
    signal/QcDustNetwork.h signal/QcDustNetwork.cpp
    signal/QcHopperQueue.h signal/QcHopperQueue.cpp
    signal/QcMovingBlocks.h signal/QcMovingBlocks.cpp
    signal/QcNoteBudget.h signal/QcNoteBudget.cpp
    signal/QcPistonMover.h signal/QcPistonMover.cpp
    signal/QcPistonPlanner.h signal/QcPistonPlanner.cpp
    signal/QcPistonStructure.h signal/QcPistonStructure.cpp
    signal/QcServerCircuits.h signal/QcServerCircuits.cpp
    signal/QcServerHoppers.h signal/QcServerHoppers.cpp
    signal/QcSignalPower.h signal/QcSignalPower.cpp
    signal/QcSignalSchedule.h signal/QcSignalSchedule.cpp
    signal/QcSignalTable.h signal/QcSignalTable.cpp
    signal/QcTripwires.h signal/QcTripwires.cpp
)
target_sources(qc_server PRIVATE
    spawners/QcFurnishing.h spawners/QcFurnishing.cpp
    spawners/QcSpawnerRules.h spawners/QcSpawnerRules.cpp
    spawners/QcSpawners.h spawners/QcSpawners.cpp
)
target_sources(qc_server PRIVATE
    spawning/QcChunkSpawns.h spawning/QcChunkSpawns.cpp
    spawning/QcMonsterCap.h spawning/QcMonsterCap.cpp
    spawning/QcNaturalSpawner.h spawning/QcNaturalSpawner.cpp
    spawning/QcNaturalSpawnPlace.cpp
    spawning/QcSpawnAreas.h spawning/QcSpawnAreas.cpp
    spawning/QcSpawnLight.h spawning/QcSpawnLight.cpp
)
target_sources(qc_server PRIVATE
    storage/QcChunkCodec.h storage/QcChunkCodec.cpp
    storage/QcChunkIo.h storage/QcChunkIo.cpp
    storage/QcChunkStore.h storage/QcChunkStore.cpp
    storage/QcGeneratedChunks.h storage/QcGeneratedChunks.cpp
    storage/QcItemDataCodec.h storage/QcItemDataCodec.cpp
    storage/QcLoadWarnings.h
    storage/QcPlayerRecords.h storage/QcPlayerRecords.cpp
    storage/QcPlayerReturn.h
    storage/QcPlayerStorage.h storage/QcPlayerStorage.cpp
    storage/QcRegionFile.h storage/QcRegionFile.cpp
    storage/QcSaveFile.h storage/QcSaveFile.cpp
    storage/QcServerPersistence.h storage/QcServerPersistence.cpp
    storage/QcServerPersistenceRestore.cpp
    storage/QcStackReader.h storage/QcStackReader.cpp
    storage/QcVersionedJson.h storage/QcVersionedJson.cpp
    storage/QcWorldStorage.h storage/QcWorldStorage.cpp
)
target_sources(qc_server PRIVATE
    tick/QcClientSyncPace.h tick/QcClientSyncPace.cpp
    tick/QcLagReport.h tick/QcLagReport.cpp
    tick/QcServerClock.h
    tick/QcServerPause.h tick/QcServerPause.cpp
    tick/QcTickControl.h
    tick/QcTickPhaseTimer.h tick/QcTickPhaseTimer.cpp
    tick/QcTickScheduler.h tick/QcTickScheduler.cpp
    tick/QcTickStats.h tick/QcTickStats.cpp
    tick/QcTickSystems.h tick/QcTickSystems.cpp
    tick/QcTimerResolution.h tick/QcTimerResolution.cpp
)
target_sources(qc_server PRIVATE
    vehicles/QcBoatManager.h vehicles/QcBoatManager.cpp
    vehicles/QcBoxGrid.h vehicles/QcBoxGrid.cpp
    vehicles/QcMinecartCollisions.h vehicles/QcMinecartCollisions.cpp
    vehicles/QcMinecartHoppers.h vehicles/QcMinecartHoppers.cpp
    vehicles/QcMinecartManager.h vehicles/QcMinecartManager.cpp
    vehicles/QcMinecartMotion.h vehicles/QcMinecartMotion.cpp
    vehicles/QcServerBoats.h vehicles/QcServerBoats.cpp
    vehicles/QcServerMinecarts.h vehicles/QcServerMinecarts.cpp
)
target_sources(qc_server PRIVATE
    versions/QcExploredArea.h versions/QcExploredArea.cpp
    versions/QcGeneratorSwitch.h versions/QcGeneratorSwitch.cpp
    versions/QcVersionMapFile.h versions/QcVersionMapFile.cpp
)
target_sources(qc_server PRIVATE
    villages/QcServerTrading.h villages/QcServerTrading.cpp
    villages/QcServerVillagers.h villages/QcServerVillagers.cpp
    villages/QcTradeBooks.h villages/QcTradeBooks.cpp
    villages/QcVillage.h villages/QcVillage.cpp
    villages/QcVillageGolems.h villages/QcVillageGolems.cpp
    villages/QcVillagePopulation.h villages/QcVillagePopulation.cpp
    villages/QcVillager.h
    villages/QcVillagerBehaviour.h villages/QcVillagerBehaviour.cpp
    villages/QcVillagerBreeding.h villages/QcVillagerBreeding.cpp
    villages/QcVillagerHomes.h villages/QcVillagerHomes.cpp
    villages/QcVillagerLooks.h villages/QcVillagerLooks.cpp
    villages/QcVillagerRelocation.h villages/QcVillagerRelocation.cpp
    villages/QcVillagerRoads.h villages/QcVillagerRoads.cpp
    villages/QcVillagerTrades.h villages/QcVillagerTrades.cpp
    villages/QcVillages.h villages/QcVillages.cpp
)
target_sources(qc_server PRIVATE
    weather/QcLightningStrike.h weather/QcLightningStrike.cpp
    weather/QcServerWeather.h weather/QcServerWeather.cpp
    weather/QcSnowfall.h weather/QcSnowfall.cpp
    weather/QcWeatherCycle.h weather/QcWeatherCycle.cpp
)
qc_configure_target(qc_server)
# Includes name the header by its path below src/ ("common/blockrules/QcRails.h", decision E-418):
# src/ is the only include directory a library passes on.
target_include_directories(qc_server PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(qc_server PUBLIC qc_base_content qc_common qc_worldgen qc_network Qt::Core Qt::Concurrent)
if(WIN32)
    # timeBeginPeriod (QcTimerResolution).
    target_link_libraries(qc_server PRIVATE winmm)
endif()
