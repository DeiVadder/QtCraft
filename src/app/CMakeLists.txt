# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

# The game's C++ side as a library (decision E-417; shared with QC_SHARED_LIBS, E-890): controllers,
# models, rendering, input, hooks and the multiplayer screens, used by the game and by the tests. It
# is the backing target of the QML module QtCraft as well, because qmltyperegistrar registers only
# the QML types of the module's own target; programs that load the module link qc_app_qml (below).
qt_add_library(qc_app_core ${QC_LIBRARY_TYPE})
# Sources per folder, sorted, each header next to its sources (scripts/check-cmake-lists.py).
target_sources(qc_app_core PRIVATE
    admin/QcAdminCommandList.h admin/QcAdminCommandList.cpp
    admin/QcAdminController.h admin/QcAdminController.cpp
    admin/QcAdminLineModel.h admin/QcAdminLineModel.cpp
    admin/QcAdminSettingNames.h admin/QcAdminSettingNames.cpp
    admin/QcAdminSettingsDraft.h admin/QcAdminSettingsDraft.cpp
    admin/QcAdminViews.h admin/QcAdminViews.cpp
)
target_sources(qc_app_core PRIVATE
    benchmark/QcBenchmarkComparison.h benchmark/QcBenchmarkComparison.cpp
    benchmark/QcBenchmarkController.h benchmark/QcBenchmarkController.cpp
    benchmark/QcBenchmarkMachineInfo.h benchmark/QcBenchmarkMachineInfo.cpp
    benchmark/QcBenchmarkOverrides.h benchmark/QcBenchmarkOverrides.cpp
    benchmark/QcBenchmarkResult.h benchmark/QcBenchmarkResult.cpp
    benchmark/QcBenchmarkRows.h benchmark/QcBenchmarkRows.cpp
    benchmark/QcBenchmarkStore.h benchmark/QcBenchmarkStore.cpp
    benchmark/QcFrameTimeStats.h benchmark/QcFrameTimeStats.cpp
)
target_sources(qc_app_core PRIVATE
    controllers/QcAdvancementQueue.h controllers/QcAdvancementQueue.cpp
    controllers/QcChatFeed.h controllers/QcChatFeed.cpp
    controllers/QcChatInputHistory.h controllers/QcChatInputHistory.cpp
    controllers/QcGameController.h controllers/QcGameController.cpp
    controllers/QcGeneratorUpgradeController.h controllers/QcGeneratorUpgradeController.cpp
    controllers/QcHandbookController.h controllers/QcHandbookController.cpp
    controllers/QcHandbookNavigation.h controllers/QcHandbookNavigation.cpp
    controllers/QcHeldMap.h controllers/QcHeldMap.cpp
    controllers/QcHudState.h controllers/QcHudState.cpp
    controllers/QcMultiplayerController.h controllers/QcMultiplayerController.cpp
    controllers/QcNewWorldDraft.h controllers/QcNewWorldDraft.cpp
    controllers/QcPhotoMode.h controllers/QcPhotoMode.cpp
    controllers/QcPlayerController.h controllers/QcPlayerController.cpp
    controllers/QcScreenState.h controllers/QcScreenState.cpp
    controllers/QcSignController.h controllers/QcSignController.cpp
    controllers/QcWorldLibraryController.h controllers/QcWorldLibraryController.cpp
    controllers/QcWorldOptionsController.h controllers/QcWorldOptionsController.cpp
    controllers/QcWorldPause.h controllers/QcWorldPause.cpp
)
target_sources(qc_app_core PRIVATE
    debug/QcAppLogging.h debug/QcAppLogging.cpp
    debug/QcDebugHud.h debug/QcDebugHud.cpp
    debug/QcDebugSettings.h debug/QcDebugSettings.cpp
    debug/QcDebugVisuals.h debug/QcDebugVisuals.cpp
    debug/QcGraphItem.h debug/QcGraphItem.cpp
    debug/QcStartCheck.h debug/QcStartCheck.cpp
)
target_sources(qc_app_core PRIVATE
    display/QcDisplaySettings.h display/QcDisplaySettings.cpp
    display/QcFrameLimiter.h display/QcFrameLimiter.cpp
    display/QcGraphicsDevice.h display/QcGraphicsDevice.cpp
    display/QcGraphicsGuard.h display/QcGraphicsGuard.cpp
    display/QcWindowPlacement.h display/QcWindowPlacement.cpp
)
target_sources(qc_app_core PRIVATE
    hooks/QcAccessibilityCheck.h hooks/QcAccessibilityCheck.cpp
    hooks/QcBenchmarkRun.h hooks/QcBenchmarkRun.cpp
    hooks/QcFlightRun.h hooks/QcFlightRun.cpp
    hooks/QcFrameMonitor.h hooks/QcFrameMonitor.cpp
    hooks/QcFrameProfile.h hooks/QcFrameProfile.cpp
    hooks/QcLayoutCheck.h hooks/QcLayoutCheck.cpp
    hooks/QcMenuPreselect.h hooks/QcMenuPreselect.cpp
    hooks/QcOffscreenRender.h hooks/QcOffscreenRender.cpp
    hooks/QcPackSwitchHitch.h hooks/QcPackSwitchHitch.cpp
    hooks/QcPendingScreens.h hooks/QcPendingScreens.cpp
    hooks/QcScreenshotHook.h hooks/QcScreenshotHook.cpp
    hooks/QcScriptedPad.h hooks/QcScriptedPad.cpp
    hooks/QcStartupHooks.h hooks/QcStartupHooks.cpp
    hooks/QcStartupHooksWaiting.cpp
)
target_sources(qc_app_core PRIVATE
    input/QcFocusCandidates.h input/QcFocusCandidates.cpp
    input/QcGameInput.h input/QcGameInput.cpp
    input/QcGamepadBackend.h input/QcGamepadBackend.cpp
    input/QcGamepadMenuInputForeign.h
    input/QcGamepadRoster.h input/QcGamepadRoster.cpp
    input/QcGamepadUi.h input/QcGamepadUi.cpp
    input/QcKeyControlsForeign.h
    input/QcMenuNavigator.h input/QcMenuNavigator.cpp
    input/QcPadGlyphPainter.h input/QcPadGlyphPainter.cpp
    input/QcRelativeMouse.h
)
target_sources(qc_app_core PRIVATE
    inventory/QcAnvilController.h inventory/QcAnvilController.cpp
    inventory/QcBeaconController.h inventory/QcBeaconController.cpp
    inventory/QcEnchantingController.h inventory/QcEnchantingController.cpp
    inventory/QcGrindstoneController.h inventory/QcGrindstoneController.cpp
    inventory/QcSlotActions.h
    inventory/QcSlotCursor.h inventory/QcSlotCursor.cpp
    inventory/QcSmithingController.h inventory/QcSmithingController.cpp
    inventory/QcStonecutterController.h inventory/QcStonecutterController.cpp
    inventory/QcTradeController.h inventory/QcTradeController.cpp
    inventory/QcWorkstationControllers.h
)
target_sources(qc_app_core PRIVATE
    models/QcAdvancementTreeModel.h models/QcAdvancementTreeModel.cpp
    models/QcBossBarModel.h models/QcBossBarModel.cpp
    models/QcControlPalette.h models/QcControlPalette.cpp
    models/QcCreativeItemModel.h models/QcCreativeItemModel.cpp
    models/QcDurationText.h models/QcDurationText.cpp
    models/QcEnchantmentTexts.h models/QcEnchantmentTexts.cpp
    models/QcGameModeForeign.h
    models/QcHandbookModel.h models/QcHandbookModel.cpp
    models/QcInventoryModel.h models/QcInventoryModel.cpp
    models/QcItemIconProvider.h models/QcItemIconProvider.cpp
    models/QcItemIcons.h models/QcItemIcons.cpp
    models/QcItemIconUrls.h models/QcItemIconUrls.cpp
    models/QcMapImageProvider.h models/QcMapImageProvider.cpp
    models/QcModStatusForeign.h
    models/QcPixelArtProvider.h models/QcPixelArtProvider.cpp
    models/QcPixelImage.h models/QcPixelImage.cpp
    models/QcPointsRow.h models/QcPointsRow.cpp
    models/QcSlotRange.h models/QcSlotRange.cpp
    models/QcTexturePackForeign.h
    models/QcTexturePackPreviewProvider.h models/QcTexturePackPreviewProvider.cpp
    models/QcUiScaling.h models/QcUiScaling.cpp
    models/QcUiTheme.h
    models/QcWorldLabelModel.h models/QcWorldLabelModel.cpp
    models/QcWorldMapImageProvider.h models/QcWorldMapImageProvider.cpp
)
target_sources(qc_app_core PRIVATE
    multiplayer/QcLanAddresses.h multiplayer/QcLanAddresses.cpp
    multiplayer/QcMultiplayerSettings.h multiplayer/QcMultiplayerSettings.cpp
    multiplayer/QcNetworkClientForeign.h
    multiplayer/QcPlayerList.h multiplayer/QcPlayerList.cpp
    multiplayer/QcServerHistory.h multiplayer/QcServerHistory.cpp
)
target_sources(qc_app_core PRIVATE
    preview/QcCharacterPreview.h preview/QcCharacterPreview.cpp
    preview/QcCharacterPreviewRenderer.h preview/QcCharacterPreviewRenderer.cpp
    preview/QcPreviewAtlasCache.h preview/QcPreviewAtlasCache.cpp
    preview/QcPreviewSource.h preview/QcPreviewSource.cpp
    preview/QcWorldMapPainter.h preview/QcWorldMapPainter.cpp
    preview/QcWorldMapPreview.h preview/QcWorldMapPreview.cpp
    preview/QcWorldMapTexts.h preview/QcWorldMapTexts.cpp
    preview/QcWorldMapWork.h preview/QcWorldMapWork.cpp
)
target_sources(qc_app_core PRIVATE
    realistic/QcAmbientOcclusion.h realistic/QcAmbientOcclusion.cpp
    realistic/QcBloomChain.h realistic/QcBloomChain.cpp
    realistic/QcMaterialTextures.h realistic/QcMaterialTextures.cpp
    realistic/QcPostProcess.h realistic/QcPostProcess.cpp
    realistic/QcShadowMap.h realistic/QcShadowMap.cpp
    realistic/QcWaterSurface.h realistic/QcWaterSurface.cpp
)
target_sources(qc_app_core PRIVATE
    rendering/QcAtlasTexture.h rendering/QcAtlasTexture.cpp
    rendering/QcBufferWrite.h
    rendering/QcDebugLineRenderer.h rendering/QcDebugLineRenderer.cpp
    rendering/QcDrawOrigins.h rendering/QcDrawOrigins.cpp
    rendering/QcEntityFrameBeams.cpp
    rendering/QcEntityFrameBuilder.h rendering/QcEntityFrameBuilder.cpp
    rendering/QcEntityFramePuffs.cpp
    rendering/QcEntityFrameSpawners.cpp
    rendering/QcForcedPose.h rendering/QcForcedPose.cpp
    rendering/QcFramedMapTexture.h rendering/QcFramedMapTexture.cpp
    rendering/QcFramePlan.h
    rendering/QcGpuMeshStore.h rendering/QcGpuMeshStore.cpp
    rendering/QcPrecipitationRenderer.h rendering/QcPrecipitationRenderer.cpp
    rendering/QcRangeAllocator.h rendering/QcRangeAllocator.cpp
    rendering/QcRenderBridge.h rendering/QcRenderBridge.cpp
    rendering/QcRenderPipelines.h rendering/QcRenderPipelines.cpp
    rendering/QcRenderSample.h
    rendering/QcSectionArena.h rendering/QcSectionArena.cpp
    rendering/QcSectionLightPool.h rendering/QcSectionLightPool.cpp
    rendering/QcSkyRenderer.h rendering/QcSkyRenderer.cpp
    rendering/QcTextureStream.h rendering/QcTextureStream.cpp
    rendering/QcWorldRenderer.h rendering/QcWorldRenderer.cpp
    rendering/QcWorldRendererResources.h rendering/QcWorldRendererResources.cpp
    rendering/QcWorldRendererShadows.cpp
    rendering/QcWorldRendererWater.cpp
    rendering/QcWorldView.h rendering/QcWorldView.cpp
)
target_sources(qc_app_core PRIVATE
    session/QcAfterFrame.h session/QcAfterFrame.cpp
    session/QcFrameDriver.h session/QcFrameDriver.cpp
    session/QcLoadingProgress.h session/QcLoadingProgress.cpp
    session/QcNewWorldSetup.h session/QcNewWorldSetup.cpp
    session/QcSceneryFlight.h session/QcSceneryFlight.cpp
    session/QcSessionAudio.h session/QcSessionAudio.cpp
    session/QcSessionParts.h
    session/QcSessionWiring.h session/QcSessionWiring.cpp
    session/QcWorldAtlas.h session/QcWorldAtlas.cpp
    session/QcWorldStarter.h session/QcWorldStarter.cpp
)
target_sources(qc_app_core PRIVATE
    settings/QcAudioSettings.h settings/QcAudioSettings.cpp
    settings/QcCharacterSettings.h settings/QcCharacterSettings.cpp
    settings/QcDiagnosticsSettings.h settings/QcDiagnosticsSettings.cpp
    settings/QcGamepadOptions.h settings/QcGamepadOptions.cpp
    settings/QcRenderSettings.h settings/QcRenderSettings.cpp
    settings/QcSceneOverrides.h settings/QcSceneOverrides.cpp
    settings/QcSettingsController.h settings/QcSettingsController.cpp
    settings/QcSoundVolumeModel.h settings/QcSoundVolumeModel.cpp
    settings/QcTexturePackController.h settings/QcTexturePackController.cpp
)
# The mouse capture talks to the platform (AppKit on macOS).
if(APPLE)
    target_sources(qc_app_core PRIVATE input/QcRelativeMouse_mac.mm)
    target_link_libraries(qc_app_core PRIVATE "-framework AppKit" "-framework ApplicationServices")
else()
    target_sources(qc_app_core PRIVATE input/QcRelativeMouse_other.cpp)
endif()
# Section buffers are written straight into Metal buffers (decision E-813); elsewhere through QRhi.
if(APPLE)
    target_sources(qc_app_core PRIVATE rendering/QcBufferWrite_mac.mm)
    target_link_libraries(qc_app_core PRIVATE "-framework Metal")
else()
    target_sources(qc_app_core PRIVATE rendering/QcBufferWrite_other.cpp)
endif()
# The SDL3 gamepad backend, statically linked, only with QC_GAMEPAD (cmake/QcGamepad.cmake, E-540).
if(QC_GAMEPAD_ENABLED)
    target_sources(qc_app_core PRIVATE input/QcSdlGamepadSource.h input/QcSdlGamepadSource.cpp)
    target_link_libraries(qc_app_core PRIVATE SDL3::SDL3-static)
endif()
target_compile_definitions(qc_app_core PRIVATE QC_HAVE_SDL_GAMEPAD=$<BOOL:${QC_GAMEPAD_ENABLED}>)
qc_configure_target(qc_app_core)
# Includes name the header by its path below src/ ("app/rendering/QcFramePlan.h", decision E-418).
# The include directory is a target of its own: a test that uses only headers of the app
# (test_frame_plan) links it instead of the whole library (decision E-417).
add_library(qc_app_core_headers INTERFACE)
target_include_directories(qc_app_core_headers INTERFACE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(qc_app_core PUBLIC
    qc_app_core_headers qc_common qc_worldgen qc_worlds qc_clientcore qc_audio
    Qt::Gui Qt::GuiPrivate Qt::Quick Qt::QuickControls2)
# The accessibility check of screenshot runs reads the Accessible attached properties
# (QcAccessibilityCheck, E-725). The public QAccessible::queryAccessibleInterface() is no substitute
# in Qt 6.8: without an active platform accessibility (offscreen runs, no screen reader) it returns
# no interface, and after QAccessible::setActive(true) it reports every item invisible with an
# empty name; Accessible.ignored is not exposed publicly at all.
target_link_libraries(qc_app_core PRIVATE Qt::QuickPrivate)

# The sizes of the UI at the player's scale (decision E-725), one instance for every screen.
set_source_files_properties(qml/controls/Ui.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(qc_app_core
    URI QtCraft
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/QtCraft
    QML_FILES
        qml/Main.qml
        qml/Notices.qml
        qml/OverlayScreen.qml
        qml/PadLayer.qml
        qml/Screens.qml
        qml/admin/AdminActionDialog.qml
        qml/admin/AdminChatPage.qml
        qml/admin/AdminCommandIndex.qml
        qml/admin/AdminCommandsPage.qml
        qml/admin/AdminLineList.qml
        qml/admin/AdminListsPage.qml
        qml/admin/AdminLogPage.qml
        qml/admin/AdminOverviewPage.qml
        qml/admin/AdminPlayersPage.qml
        qml/admin/AdminScreen.qml
        qml/admin/AdminServerPage.qml
        qml/admin/AdminSettingRow.qml
        qml/admin/AdminSettingsPage.qml
        qml/advancements/AdvancementDetails.qml
        qml/advancements/AdvancementNode.qml
        qml/advancements/AdvancementsScreen.qml
        qml/character/CharacterEditor.qml
        qml/character/CharacterPresets.qml
        qml/character/CharacterPreviewHost.qml
        qml/character/CharacterPreviewPanel.qml
        qml/character/CharacterScreen.qml
        qml/controls/Bevel.qml
        qml/controls/ControlSlot.qml
        qml/controls/FieldLabel.qml
        qml/controls/FocusOutline.qml
        qml/controls/GameButton.qml
        qml/controls/GameLogo.qml
        qml/controls/GameSwitch.qml
        qml/controls/GameTextField.qml
        qml/controls/HelpLine.qml
        qml/controls/Hint.qml
        qml/controls/ItemGlint.qml
        qml/controls/ItemSlot.qml
        qml/controls/KeyBadge.qml
        qml/controls/KeyHintRow.qml
        qml/controls/LineChart.qml
        qml/controls/ListRow.qml
        qml/controls/ScrollArea.qml
        qml/controls/Segments.qml
        qml/controls/ThemedComboBox.qml
        qml/controls/ThemedScrollBar.qml
        qml/controls/ThemedToolTip.qml
        qml/controls/TitleLabel.qml
        qml/controls/Ui.qml
        qml/controls/WindowFont.qml
        qml/frames/KeepAlive.qml
        qml/frames/LazyScreen.qml
        qml/frames/ModalDialog.qml
        qml/frames/NavButton.qml
        qml/frames/NavList.qml
        qml/frames/ScreenFrame.qml
        qml/frames/ScreenHeader.qml
        qml/frames/SideBar.qml
        qml/frames/SidebarScreen.qml
        qml/frames/UnsavedChangesDialog.qml
        qml/gamepad/FocusRing.qml
        qml/gamepad/HotbarRadial.qml
        qml/gamepad/OnScreenKeyboard.qml
        qml/gamepad/PadGlyph.qml
        qml/gamepad/PadHintRow.qml
        qml/gamepad/PadHints.qml
        qml/gamepad/PadNotice.qml
        qml/handbook/HandbookEntryRow.qml
        qml/handbook/HandbookFacts.qml
        qml/handbook/HandbookLink.qml
        qml/handbook/HandbookPage.qml
        qml/handbook/HandbookRecipe.qml
        qml/handbook/HandbookScreen.qml
        qml/hud/AdvancementToast.qml
        qml/hud/AirBar.qml
        qml/hud/BossBars.qml
        qml/hud/ChatOverlay.qml
        qml/hud/DebugOverlay.qml
        qml/hud/DialDisplay.qml
        qml/hud/FrostOverlay.qml
        qml/hud/HeartIcon.qml
        qml/hud/HeldItemName.qml
        qml/hud/Hud.qml
        qml/hud/HudLabel.qml
        qml/hud/MapInHand.qml
        qml/hud/Notice.qml
        qml/hud/PlayerListOverlay.qml
        qml/hud/PointsIconRow.qml
        qml/hud/SignEditor.qml
        qml/hud/SpyglassOverlay.qml
        qml/hud/WorldLabels.qml
        qml/inventory/AnvilScreen.qml
        qml/inventory/BeaconEffectButton.qml
        qml/inventory/BeaconScreen.qml
        qml/inventory/BrewingScreen.qml
        qml/inventory/ChestScreen.qml
        qml/inventory/CreativeScreen.qml
        qml/inventory/EnchantingOffer.qml
        qml/inventory/EnchantingScreen.qml
        qml/inventory/FuelFlame.qml
        qml/inventory/FurnaceScreen.qml
        qml/inventory/GrindstoneScreen.qml
        qml/inventory/InventoryScreen.qml
        qml/inventory/InventorySlot.qml
        qml/inventory/LevelBadge.qml
        qml/inventory/MachineSlotRow.qml
        qml/inventory/ParchmentField.qml
        qml/inventory/PixelArt.qml
        qml/inventory/PlayerSlots.qml
        qml/inventory/SlotName.qml
        qml/inventory/SlotScreen.qml
        qml/inventory/SmithingScreen.qml
        qml/inventory/StonecutterScreen.qml
        qml/inventory/TradeScreen.qml
        qml/inventory/WorkbenchOutput.qml
        qml/menus/CharacterPage.qml
        qml/menus/CreditsScreen.qml
        qml/menus/DeathScreen.qml
        qml/menus/DisconnectScreen.qml
        qml/menus/HomePage.qml
        qml/menus/LanScreen.qml
        qml/menus/LeaveGameButton.qml
        qml/menus/LoadingBackdrop.qml
        qml/menus/LoadingBar.qml
        qml/menus/LoadingScreen.qml
        qml/menus/LoadingStep.qml
        qml/menus/MainMenu.qml
        qml/menus/MapPreviewGroup.qml
        qml/menus/MapProgress.qml
        qml/menus/MenuSidebar.qml
        qml/menus/MessageScreen.qml
        qml/menus/ModsPage.qml
        qml/menus/MultiplayerPage.qml
        qml/menus/PauseMenu.qml
        qml/menus/ProfileCard.qml
        qml/menus/RecentServerRow.qml
        qml/menus/StartScreen.qml
        qml/settings/AboutPage.qml
        qml/settings/AdvancedPage.qml
        qml/settings/AudioPage.qml
        qml/settings/BenchmarkPage.qml
        qml/settings/BenchmarkTable.qml
        qml/settings/ControlsPage.qml
        qml/settings/DiagnosticsSection.qml
        qml/settings/FrameLimitDropdown.qml
        qml/settings/GamepadBindingRow.qml
        qml/settings/GamepadPage.qml
        qml/settings/GamepadValues.qml
        qml/settings/GraphicsPage.qml
        qml/settings/InterfacePage.qml
        qml/settings/SettingCheck.qml
        qml/settings/SettingChoice.qml
        qml/settings/SettingDropdown.qml
        qml/settings/SettingGroup.qml
        qml/settings/SettingRow.qml
        qml/settings/SettingSlider.qml
        qml/settings/SettingSwitch.qml
        qml/settings/SettingsPage.qml
        qml/settings/SettingsScreen.qml
        qml/settings/TexturePackRow.qml
        qml/settings/TexturePacksPage.qml
        qml/worlds/ContinueCard.qml
        qml/worlds/DeleteWorldDialog.qml
        qml/worlds/GeneratorUpgradeDialog.qml
        qml/worlds/NewWorldFooter.qml
        qml/worlds/NewWorldPage.qml
        qml/worlds/WorldCard.qml
        qml/worlds/WorldOptionsPage.qml
        qml/worlds/WorldRow.qml
        qml/worlds/WorldTile.qml
    # The logo's pixel font (Pixelify Sans, SIL Open Font License 1.1) with its licence.
    RESOURCES
        fonts/OFL.txt
        fonts/PixelifySans.ttf
)
# qmltyperegistrar includes the headers of the QML types by file name only, each behind
# `#if __has_include(<QcName.h>)` (QTBUG-93443): a header it cannot find is skipped without a word,
# and the build breaks only when no other included header declares the type (the admin types were
# found that way through QcGameController.h). So its generated file sees every folder of the
# library's headers, derived from the sources above; the code includes by path below src/ (E-418).
# Only target_sources calls before this point count: a header added to qc_app_core further down
# needs its folder here by hand, or its block moved above.
get_target_property(qc_app_core_sources qc_app_core SOURCES)
set(qc_app_core_header_dirs "")
foreach(qc_source IN LISTS qc_app_core_sources)
    if(qc_source MATCHES "^[a-z][^$]*[.]h$")
        get_filename_component(qc_source_dir "${CMAKE_CURRENT_SOURCE_DIR}/${qc_source}" DIRECTORY)
        list(APPEND qc_app_core_header_dirs "${qc_source_dir}")
    endif()
endforeach()
list(REMOVE_DUPLICATES qc_app_core_header_dirs)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/qc_app_core_qmltyperegistrations.cpp
    TARGET_DIRECTORY qc_app_core
    PROPERTIES INCLUDE_DIRECTORIES "${qc_app_core_header_dirs}")

# The QML module QtCraft for a program that loads it. A static backing library needs the module's
# static plugin, which registers the types at start. A shared one registers them itself when it is
# loaded (the module registration of qmltyperegistrar), and the plugin is a loadable module that
# nothing links; the engine skips it, because qmldir marks it optional (E-890).
add_library(qc_app_qml INTERFACE)
target_link_libraries(qc_app_qml INTERFACE qc_app_core)
if(NOT QC_SHARED_LIBS)
    target_link_libraries(qc_app_qml INTERFACE qc_app_coreplugin)
endif()

# The executable: start-up (command line, hooks of a scripted run), shaders, translations, icon.
qt_add_executable(qtcraft
    hooks/QcScriptedRun.h
    startup/main.cpp
    startup/QcAppLanguage.h startup/QcAppLanguage.cpp
    startup/QcAppOptions.h startup/QcAppOptions.cpp
    startup/QcAppStartup.h startup/QcAppStartup.cpp
    startup/QcAppWindow.h startup/QcAppWindow.cpp
    startup/QcStartFailure.h startup/QcStartFailure.cpp
)
if(APPLE)
    target_sources(qtcraft PRIVATE hooks/QcScriptedRun_mac.mm)
    target_link_libraries(qtcraft PRIVATE "-framework AppKit" "-framework ApplicationServices")
else()
    target_sources(qtcraft PRIVATE hooks/QcScriptedRun_other.cpp)
endif()
qc_configure_target(qtcraft)
target_compile_definitions(qtcraft PRIVATE QTCRAFT_VERSION="${PROJECT_VERSION}")
if(QC_QML_DEBUG)
    target_compile_definitions(qtcraft PRIVATE QT_QML_DEBUG)
endif()
# CFBundleVersion: the build number release builds pass (scripts/release.sh: UTC build time, e.g. 2026.1009.1130).
set(QC_BUILD_NUMBER "${PROJECT_VERSION}" CACHE STRING "Build number of the app bundle (CFBundleVersion)")
set_target_properties(qtcraft PROPERTIES
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_INFO_PLIST ${PROJECT_SOURCE_DIR}/cmake/Info.plist.in
    MACOSX_BUNDLE_BUNDLE_NAME QtCraft
    MACOSX_BUNDLE_GUI_IDENTIFIER org.qtcraft.QtCraft
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${QC_BUILD_NUMBER}
    MACOSX_BUNDLE_INFO_STRING "QtCraft ${PROJECT_VERSION}, a voxel sandbox game built with Qt"
    MACOSX_BUNDLE_COPYRIGHT "Copyright 2026 the QtCraft authors"
    MACOSX_BUNDLE_ICON_FILE QtCraft.icns
    WIN32_EXECUTABLE ON)

if(APPLE)
    # The icon is drawn from the base game's procedural textures (qtcraft-headless --export-icon)
    # and packed by iconutil into Contents/Resources/QtCraft.icns.
    set(QC_ICONSET ${CMAKE_CURRENT_BINARY_DIR}/QtCraft.iconset)
    set(QC_ICNS ${CMAKE_CURRENT_BINARY_DIR}/QtCraft.icns)
    add_custom_command(OUTPUT ${QC_ICNS}
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${QC_ICONSET}
        COMMAND $<TARGET_FILE:qtcraft-headless> --export-icon ${QC_ICONSET}
        COMMAND iconutil --convert icns --output ${QC_ICNS} ${QC_ICONSET}
        DEPENDS qtcraft-headless
        COMMENT "Drawing the application icon"
        VERBATIM)
    target_sources(qtcraft PRIVATE ${QC_ICNS})
    set_source_files_properties(${QC_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
else()
    # Windows and Linux: the same icon for the title bar and the taskbar (QcAppWindow::applyWindowIcon),
    # on Windows also embedded into the .exe for Explorer (decision E-875).
    set(QC_ICO ${PROJECT_SOURCE_DIR}/cmake/windows/QtCraft.ico)
    set_source_files_properties(${QC_ICO} PROPERTIES QT_RESOURCE_ALIAS QtCraft.ico)
    qt_add_resources(qtcraft "qtcraft_icon" PREFIX "/icons" FILES ${QC_ICO})
    qc_add_windows_resources(qtcraft "QtCraft")
endif()

target_link_libraries(qtcraft PRIVATE qc_app_qml)
# The music tracks (content/CMakeLists.txt, decision E-1136).
target_link_libraries(qtcraft PRIVATE qc_music)

qt_add_shaders(qtcraft "qtcraft_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/block.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/block.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/outline.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/outline.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/debugline.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/debugline.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/precipitation.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/precipitation.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/entity.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/entity.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/glint.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/hand.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/sky.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/sky.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/bloom_down.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/bloom_up.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/composite.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/occlusion.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadow.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadow_entity.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadow.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/water.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/water_behind.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/portal.frag
)
# The faces of the End's portals (decision E-1545): the block vertex shader also hands on their
# place in the world to portal.frag.
qt_add_shaders(qtcraft "qtcraft_portal_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_PORTAL=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/block.vert
    OUTPUTS
        shaders/block_portal.vert.qsb
)
# The first halving of the bloom reads the HDR scene and keeps what exceeds the threshold (decision E-899).
qt_add_shaders(qtcraft "qtcraft_bloom_prefilter_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_PREFILTER=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/bloom_down.frag
    OUTPUTS
        shaders/bloom_prefilter.frag.qsb
)
# The block fragment shader of the opaque pass writes alpha 1 (decision E-332).
qt_add_shaders(qtcraft "qtcraft_opaque_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_OPAQUE=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/block.frag
    OUTPUTS
        shaders/block_opaque.frag.qsb
)
# The solid blocks of the opaque pass are drawn without alpha test (decision E-756).
qt_add_shaders(qtcraft "qtcraft_solid_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_OPAQUE=1 QC_SOLID=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/block.frag
    OUTPUTS
        shaders/block_solid.frag.qsb
)
# The solid faces cast their shadow without alpha test (decision E-903).
qt_add_shaders(qtcraft "qtcraft_shadow_solid_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_SOLID=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadow.frag
    OUTPUTS
        shaders/shadow_solid.frag.qsb
)
# The receivers of the sun shadows in the realistic mode (decision E-903): translucent faces,
qt_add_shaders(qtcraft "qtcraft_block_shadow_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_SHADOWS=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/block.frag
    OUTPUTS
        shaders/block_shadow.frag.qsb
)
# cut-out faces,
qt_add_shaders(qtcraft "qtcraft_block_opaque_shadow_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_OPAQUE=1 QC_SHADOWS=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/block.frag
    OUTPUTS
        shaders/block_opaque_shadow.frag.qsb
)
# solid faces
qt_add_shaders(qtcraft "qtcraft_block_solid_shadow_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_OPAQUE=1 QC_SOLID=1 QC_SHADOWS=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/block.frag
    OUTPUTS
        shaders/block_solid_shadow.frag.qsb
)
# the water (decision E-906),
qt_add_shaders(qtcraft "qtcraft_water_shadow_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_SHADOWS=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/water.frag
    OUTPUTS
        shaders/water_shadow.frag.qsb
)
# and entities with the hand; their vertex shaders hand the parts of the light on (the classic ones
# stay as they are).
qt_add_shaders(qtcraft "qtcraft_entity_shadow_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_SHADOWS=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/entity.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/block.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/entity.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/hand.vert
    OUTPUTS
        shaders/entity_shadow.frag.qsb
        shaders/block_shadow.vert.qsb
        shaders/entity_shadow.vert.qsb
        shaders/hand_shadow.vert.qsb
)

# The glows of the beacon beams are added to the colour behind them (decision E-1143), also as
# receivers of the sun shadows.
qt_add_shaders(qtcraft "qtcraft_glow_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_GLOW=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/entity.frag
    OUTPUTS
        shaders/entity_glow.frag.qsb
)
qt_add_shaders(qtcraft "qtcraft_glow_shadow_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_GLOW=1 QC_SHADOWS=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/entity.frag
    OUTPUTS
        shaders/entity_glow_shadow.frag.qsb
)

# The glint of enchanted items over the item icons of the screens (decision E-1270): the world's
# glint shader built for a ShaderEffect, in the QML module that uses it (ItemGlint.qml).
qt_add_shaders(qc_app_core "qc_app_core_glint_shaders"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}
    PREFIX "/"
    DEFINES QC_ICON=1
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/glint.frag
    OUTPUTS
        shaders/item_glint.frag.qsb
)

qt_add_translations(qtcraft
    SOURCE_TARGETS qtcraft qc_app_core qc_clientcore qc_server qc_worlds qc_network
    TS_FILE_DIR ${PROJECT_SOURCE_DIR}/translations
    TS_FILE_BASE qtcraft
    RESOURCE_PREFIX /i18n)
