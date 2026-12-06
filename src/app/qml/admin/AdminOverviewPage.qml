// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCraft

// The overview of "Manage server" (decision E-863): the server's load as small charts of the last
// ten minutes or the day (ticks a second, a tick's time, players, chunks, entities, memory,
// network), the slowest tick phases and what the server is (world, version, uptime).
SettingsPage {
    id: page

    required property AdminController admin
    readonly property var status: admin.status
    readonly property var charts: admin.charts
    readonly property int capacity: admin.chartCapacity
    // No status came yet: every value shows "–" instead of a zero (AD-5 of docs/Menue-Pruefung.md);
    // the texts come formatted from C++ (QcAdminViews::status).
    readonly property bool measured: status.measured

    title: qsTr("Overview")

    // A chart of the load over the chosen span, two to a row.
    component Chart: LineChart {
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        capacity: page.capacity
        measured: page.measured
    }

    Label {
        Layout.fillWidth: true
        visible: !page.measured
        text: qsTr("Waiting for the server's status …")
        font.pixelSize: Ui.type.body
        color: Theme.textMuted
    }

    SettingGroup {
        title: qsTr("Load")

        Segments {
            objectName: "adminChartSpan"
            label: qsTr("Span")
            model: [{ value: false, text: qsTr("10 minutes") }, { value: true, text: qsTr("24 hours") }]
            currentValue: page.admin.minutes
            onActivated: value => page.admin.minutes = value
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: Ui.space.l
            rowSpacing: Ui.space.m

            Chart {
                title: qsTr("Ticks per second")
                valueText: page.status.tpsText
                values: page.charts.tps ?? []
                limit: page.admin.ticksPerSecond
            }
            Chart {
                title: qsTr("Tick time, 99th percentile")
                valueText: page.status.tickText
                values: page.charts.tickP99 ?? []
                limit: page.admin.tickBudgetMs
            }
            // The charts without a limit line: their title, the key of their values in
            // AdminController.charts and of their current value's text in AdminController.status.
            Repeater {
                model: [
                    { title: qsTr("Players"), chart: "players", text: "playersText" },
                    { title: qsTr("Loaded chunks"), chart: "chunks", text: "chunksText" },
                    { title: qsTr("Entities"), chart: "entities", text: "entitiesText" },
                    { title: qsTr("Memory"), chart: "memory", text: "memoryText" },
                    { title: qsTr("Network sent"), chart: "sent", text: "sentText" },
                    { title: qsTr("Network received"), chart: "received", text: "receivedText" }
                ]

                delegate: Chart {
                    required property var modelData

                    title: modelData.title
                    valueText: page.status[modelData.text]
                    values: page.charts[modelData.chart] ?? []
                }
            }
        }
    }

    SettingGroup {
        title: qsTr("Slowest tick phases")

        Repeater {
            model: page.status.phases

            delegate: SettingRow {
                id: phaseRow

                required property var modelData

                label: modelData.name
                Label {
                    text: phaseRow.modelData.msText
                    font.pixelSize: Ui.type.body
                    color: Theme.text
                }
            }
        }
    }

    SettingGroup {
        title: qsTr("Server")

        Repeater {
            model: [
                { label: qsTr("World"), value: page.status.world },
                { label: qsTr("Version"), value: page.status.versionText },
                { label: qsTr("Running for"), value: page.status.uptimeText },
                { label: qsTr("Peak memory"), value: page.status.peakMemoryText },
                { label: qsTr("Skipped ticks"), value: page.status.skippedText },
                { label: qsTr("Seed"), value: page.status.seed },
                { label: qsTr("Generator"), value: page.status.generator }
            ]

            delegate: SettingRow {
                id: infoRow

                required property var modelData

                label: modelData.label
                Label {
                    Layout.fillWidth: true
                    text: infoRow.modelData.value
                    textFormat: Text.PlainText
                    font.pixelSize: Ui.type.body
                    color: Theme.text
                    wrapMode: Text.WrapAnywhere
                }
            }
        }
    }
}
