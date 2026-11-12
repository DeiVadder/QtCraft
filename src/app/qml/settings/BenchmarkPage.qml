// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCraft

// The benchmark page of the settings (decisions E-1310 to E-1314): a track of the content's camera
// flights, the view (the own figure from behind or its eyes), whether it measures without VSync and
// frame limit (decision E-1315) and Start, which flies the track in
// the world it names and comes back here; below the result of the run chosen from the saved runs
// (newest first), compared with another run (by default the one before it on the same track), and
// what and where it ran. Started from the main menu only; in a world the page shows the results.
SettingsPage {
    id: page

    required property GameController game
    readonly property BenchmarkController benchmark: game.benchmark
    readonly property bool idle: benchmark.state === BenchmarkController.State.Idle

    title: qsTr("Benchmark")
    // The controller keeps the chosen track and runs while tracks and saved runs stay the same.
    Component.onCompleted: benchmark.refresh()
    onVisibleChanged: if (visible) benchmark.refresh()

    SettingGroup {
        title: qsTr("Run")

        SettingDropdown {
            objectName: "benchmarkTrack"
            label: qsTr("Track")
            help: qsTr("A camera flight through a world made from its seed: the same picture on every machine")
            textRole: "text"
            valueRole: "value"
            model: page.benchmark.tracks
            shownValue: page.benchmark.trackIndex
            enabled: page.idle
            onActivated: page.benchmark.trackIndex = currentValue
        }

        SettingChoice {
            objectName: "benchmarkView"
            label: qsTr("View")
            model: [
                { text: qsTr("Third person"), value: BenchmarkController.View.ThirdPerson },
                { text: qsTr("First person"), value: BenchmarkController.View.FirstPerson }
            ]
            currentValue: page.benchmark.view
            enabled: page.idle
            onActivated: value => page.benchmark.view = value
        }

        SettingSwitch {
            objectName: "benchmarkUncapped"
            label: qsTr("Measure uncapped")
            help: qsTr("Without VSync and frame rate limit for the run; your settings come back afterwards")
            checked: page.benchmark.uncapped
            enabled: page.idle
            onToggled: page.benchmark.uncapped = checked
        }

        Hint {
            Layout.fillWidth: true
            Layout.bottomMargin: Ui.space.xs
            visible: page.benchmark.vsyncStays
            text: qsTr("This window keeps VSync until the game restarts: switch VSync off under Graphics and restart to measure without it. The frame rate limit is lifted.")
        }

        SettingRow {
            label: qsTr("Measure")
            help: qsTr("Uses the track's view distance; Esc cancels the run")

            GameButton {
                objectName: "benchmarkStart"
                text: qsTr("Start benchmark")
                enabled: page.idle && page.benchmark.tracks.length > 0
                onClicked: page.benchmark.start()
            }
            Item {
                Layout.fillWidth: true
            }
        }

        Hint {
            Layout.fillWidth: true
            Layout.bottomMargin: Ui.space.xs
            visible: page.benchmark.state === BenchmarkController.State.InWorld
            text: qsTr("Leave the world to run a benchmark; the results stay readable here.")
        }
        Hint {
            Layout.fillWidth: true
            Layout.bottomMargin: Ui.space.xs
            visible: page.benchmark.notice.length > 0
            kind: Hint.Warning
            text: page.benchmark.notice
        }
    }

    SettingGroup {
        title: qsTr("Result")

        Hint {
            Layout.fillWidth: true
            Layout.bottomMargin: Ui.space.xs
            visible: page.benchmark.runs.length === 0
            text: qsTr("No benchmark has run yet. The results are kept in the folder benchmarks of the game's data.")
        }

        SettingDropdown {
            objectName: "benchmarkRun"
            visible: page.benchmark.runs.length > 0
            label: qsTr("Run")
            textRole: "text"
            valueRole: "value"
            model: page.benchmark.runs
            shownValue: page.benchmark.shownRun
            onActivated: page.benchmark.shownRun = currentValue
        }

        SettingDropdown {
            objectName: "benchmarkCompare"
            visible: page.benchmark.runs.length > 0
            label: qsTr("Compare with")
            textRole: "text"
            valueRole: "value"
            model: page.benchmark.comparisons
            shownValue: page.benchmark.comparedRun
            onActivated: page.benchmark.comparedRun = currentValue
        }

        Hint {
            Layout.fillWidth: true
            Layout.bottomMargin: Ui.space.xs
            visible: page.benchmark.pacingNote.length > 0
            kind: Hint.Warning
            text: page.benchmark.pacingNote
        }

        BenchmarkTable {
            visible: page.benchmark.shownRun >= 0
            rows: page.benchmark.measures
            compared: page.benchmark.comparedRun >= 0
            showChange: true
        }
    }

    SettingGroup {
        title: qsTr("Machine and settings")
        visible: page.benchmark.shownRun >= 0

        BenchmarkTable {
            rows: page.benchmark.details
            compared: page.benchmark.comparedRun >= 0
        }
    }
}
