// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCraft

// The graphics page of the settings (decision E-845): the display options first (window mode and
// screen, VSync and the frame rate limits for playing and for menus, a paused game and a window in
// the background; decision E-835), then the world (view distance, field of view), movement and
// comfort (the view widening while sprinting, camera shake) and the quality (texture filtering, decision E-721; the render mode with the
// quality and exposure of the realistic mode, decision E-899). Every change is stored at once; VSync
// takes effect at the next start, the view distance at the next world start.
SettingsPage {
    id: page

    required property GameController game
    readonly property DisplaySettings display: game.settings.display
    readonly property RenderSettings rendering: game.settings.rendering
    // The limits on offer, in the order of the lists.
    readonly property var limitModel: [
        { text: qsTr("Unlimited"), value: DisplaySettings.FrameLimit.Unlimited },
        { text: qsTr("%1 FPS").arg(30), value: DisplaySettings.FrameLimit.Fps30 },
        { text: qsTr("%1 FPS").arg(60), value: DisplaySettings.FrameLimit.Fps60 },
        { text: qsTr("%1 FPS").arg(90), value: DisplaySettings.FrameLimit.Fps90 },
        { text: qsTr("%1 FPS").arg(120), value: DisplaySettings.FrameLimit.Fps120 },
        { text: qsTr("%1 FPS").arg(144), value: DisplaySettings.FrameLimit.Fps144 }
    ]

    // The lists show the stored values whenever the page opens (the fullscreen key may have
    // switched the mode meanwhile).
    function refresh() {
        screenBox.currentIndex = display.screen;
        limitBox.currentIndex = limitBox.indexOfValue(display.frameLimit);
        backgroundLimitBox.currentIndex = backgroundLimitBox.indexOfValue(display.backgroundFrameLimit);
    }

    title: qsTr("Graphics")
    Component.onCompleted: refresh()
    onVisibleChanged: if (visible) refresh()

    Connections {
        target: page.display

        function onChanged() {
            page.refresh();
        }
    }

    SettingGroup {
        title: qsTr("Display")

        SettingChoice {
            objectName: "windowModeChoice"
            label: qsTr("Window mode")
            // The fullscreen key (on a Mac fn+F11) while it has one.
            key: page.game.settings.keys.labels.fullscreen
            model: [
                { text: qsTr("Window"), value: DisplaySettings.WindowMode.Windowed },
                { text: qsTr("Borderless"), value: DisplaySettings.WindowMode.Borderless },
                { text: qsTr("Fullscreen"), value: DisplaySettings.WindowMode.Fullscreen }
            ]
            currentValue: page.display.windowMode
            onActivated: value => page.display.windowMode = value
        }

        SettingDropdown {
            id: screenBox

            objectName: "screenBox"
            label: qsTr("Screen")
            help: count > 1 ? "" : qsTr("Only one screen is connected")
            model: page.display.screens
            enabled: count > 1
            onActivated: index => page.display.screen = index
        }

        SettingSwitch {
            objectName: "vsyncSwitch"
            label: qsTr("VSync")
            help: qsTr("Waits for the display: no tearing")
            badge: page.display.restartNeeded ? qsTr("after a restart") : ""
            checked: page.display.vsync
            onToggled: page.display.vsync = checked
        }

        FrameLimitDropdown {
            id: limitBox

            objectName: "frameLimitBox"
            label: qsTr("Frame rate limit")
            help: qsTr("A lower limit keeps the graphics card cooler and quieter")
            model: page.limitModel
            onActivated: page.display.frameLimit = currentValue
        }

        FrameLimitDropdown {
            id: backgroundLimitBox

            objectName: "backgroundFrameLimitBox"
            label: qsTr("In menus and in the background")
            help: qsTr("Behind the pause menu and while another window has the focus")
            model: page.limitModel
            onActivated: page.display.backgroundFrameLimit = currentValue
        }

        Hint {
            Layout.fillWidth: true
            Layout.bottomMargin: Ui.space.xs
            visible: !page.display.controlsWindow
            text: qsTr("This run places its window itself (a test or measurement); the choices apply at the next normal start.")
        }
    }

    SettingGroup {
        title: qsTr("World")

        // The range comes from the settings (decision E-1320); beyond the usual longest one the
        // badge warns of the load.
        SettingSlider {
            label: qsTr("View distance")
            badge: value > page.game.settings.longestUsualViewDistance ? qsTr("heavy load, from the next world start") : qsTr("from the next world start")
            from: page.game.settings.minViewDistance
            to: page.game.settings.maxViewDistance
            stepSize: 1
            snapMode: Slider.SnapAlways
            value: page.game.settings.viewDistance
            valueText: qsTr("%n chunk(s)", "", Math.round(value))
            onMoved: page.game.settings.viewDistance = value
        }

        SettingSwitch {
            label: qsTr("Extreme view distance")
            help: qsTr("Up to %1 chunks, for strong computers: needs much memory").arg(page.game.settings.extremeMaxViewDistance)
            checked: page.game.settings.extremeViewDistance
            onToggled: page.game.settings.extremeViewDistance = checked
        }

        SettingSlider {
            label: qsTr("Field of view")
            from: 50
            to: 110
            stepSize: 1
            value: page.game.settings.fieldOfView
            valueText: qsTr("%1°").arg(Math.round(value))
            onMoved: page.game.settings.fieldOfView = value
        }
    }

    // What moves the view besides the player (ES-4 of docs/Menue-Pruefung.md).
    SettingGroup {
        title: qsTr("Movement and comfort")

        // How much the view widens while sprinting (0 % keeps it still).
        SettingSlider {
            objectName: "fovEffects"
            label: qsTr("Field of view when sprinting")
            help: qsTr("How much the view widens; 0 % keeps it still")
            from: 0
            to: 1
            stepSize: 0.05
            value: page.game.settings.fovEffects
            valueText: qsTr("%1 %").arg(Math.round(value * 100))
            onMoved: page.game.settings.fovEffects = value
        }

        // Explosions near the player shake the view (decision E-879).
        SettingSwitch {
            objectName: "cameraShake"
            label: qsTr("Camera shake")
            help: qsTr("Explosions nearby shake the view")
            checked: page.game.settings.cameraShake
            onToggled: page.game.settings.cameraShake = checked
        }
    }

    SettingGroup {
        title: qsTr("Quality")

        // Filtering of surfaces seen at a flat angle (decision E-721): more samples keep distant
        // ground sharper and cost more GPU time.
        SettingChoice {
            objectName: "textureFilteringChoice"
            label: qsTr("Texture filtering")
            help: qsTr("Keeps distant ground sharp; more costs more GPU time")
            model: [
                { text: qsTr("Off"), value: GameSettings.TextureFiltering.Off },
                { text: qsTr("%1×").arg(2), value: GameSettings.TextureFiltering.X2 },
                { text: qsTr("%1×").arg(4), value: GameSettings.TextureFiltering.X4 },
                { text: qsTr("%1×").arg(8), value: GameSettings.TextureFiltering.X8 }
            ]
            currentValue: page.game.settings.textureFiltering
            onActivated: value => page.game.settings.textureFiltering = value
        }

        // Classic or realistic (decision E-899): the realistic mode draws the world in HDR with
        // height fog, bloom, tonemapping, ambient occlusion and moving lights (decision E-902) and
        // sun shadows (decision E-903), and costs more GPU time.
        SettingChoice {
            objectName: "renderModeChoice"
            label: qsTr("Render mode")
            help: qsTr("Realistic adds sun shadows, valley fog, glow, soft shade and light from held torches; it costs more GPU time")
            model: [
                { text: qsTr("Classic"), value: RenderSettings.Mode.Classic },
                { text: qsTr("Realistic"), value: RenderSettings.Mode.Realistic }
            ]
            currentValue: page.rendering.mode
            onActivated: value => page.rendering.mode = value
        }

        SettingChoice {
            objectName: "renderQualityChoice"
            label: qsTr("Realistic quality")
            help: qsTr("Higher shows more glow, finer shadows and more moving lights")
            enabled: page.rendering.mode === RenderSettings.Mode.Realistic
            model: [
                { text: qsTr("Low"), value: RenderSettings.Quality.Low },
                { text: qsTr("Medium"), value: RenderSettings.Quality.Medium },
                { text: qsTr("High"), value: RenderSettings.Quality.High }
            ]
            currentValue: page.rendering.quality
            onActivated: value => page.rendering.quality = value
        }

        SettingSlider {
            objectName: "exposure"
            label: qsTr("Exposure")
            help: qsTr("Brightness of the realistic mode")
            enabled: page.rendering.mode === RenderSettings.Mode.Realistic
            from: page.rendering.minExposure
            to: page.rendering.maxExposure
            stepSize: 0.05
            value: page.rendering.exposure
            valueText: qsTr("%1×").arg(value.toLocaleString(Qt.locale(), "f", 2))
            onMoved: page.rendering.exposure = value
        }
    }
}
