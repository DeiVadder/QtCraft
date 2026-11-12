// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCraft

// A table of the benchmark's result page (decision E-1313): one line per row of
// GameController.benchmark.measures or .details with the label, the shown run's value and, while a
// run is compared, the other run's value and the change; better changes green, worse red, values
// that differ between the two runs in the warning colour. A heading line names the columns.
ColumnLayout {
    id: table

    // The rows: maps with "label", "value", "other" and "change", "verdict" or "differs".
    property var rows: []
    // A run is compared: the other run's column shows.
    property bool compared: false
    // The change column shows (the measured values).
    property bool showChange: false

    Layout.fillWidth: true
    spacing: Ui.space.xs

    // A column of a line: the columns share the width by their stretch factors, whatever their texts.
    component Cell: Label {
        Layout.fillWidth: true
        Layout.preferredWidth: 0
        font.pixelSize: Ui.type.body
        wrapMode: Text.Wrap
    }

    Repeater {
        model: [{ label: "", value: qsTr("This run"), other: qsTr("Compared run"), change: qsTr("Change"), heading: true }].concat(table.rows)

        delegate: RowLayout {
            id: line

            required property var modelData
            readonly property bool heading: modelData.heading === true

            Layout.fillWidth: true
            spacing: Ui.space.m

            Cell {
                Layout.horizontalStretchFactor: 3
                text: line.modelData.label
                color: Theme.textSecondary
            }
            Cell {
                Layout.horizontalStretchFactor: 3
                text: line.modelData.value
                font.bold: line.heading
                color: Theme.text
            }
            Cell {
                Layout.horizontalStretchFactor: 3
                visible: table.compared
                text: line.modelData.other
                font.bold: line.heading
                color: line.modelData.differs === true ? Theme.warning : Theme.textSecondary
            }
            Cell {
                readonly property int verdict: line.modelData.verdict ?? BenchmarkComparison.Verdict.None

                Layout.horizontalStretchFactor: 1
                visible: table.compared && table.showChange
                horizontalAlignment: Text.AlignRight
                text: line.modelData.change
                font.bold: line.heading || verdict === BenchmarkComparison.Verdict.Better || verdict === BenchmarkComparison.Verdict.Worse
                color: verdict === BenchmarkComparison.Verdict.Better ? Theme.statusGood
                     : verdict === BenchmarkComparison.Verdict.Worse ? Theme.statusBad : Theme.textSecondary
            }
        }
    }
}
