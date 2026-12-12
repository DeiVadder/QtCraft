// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCraft

// Asks before kicking or banning a player or stopping the server (decision E-863): modal for the
// whole window (ModalDialog), with what will happen, an optional reason for the player, "Cancel"
// (where the focus starts) and the action named after itself (destructive). `ask()` opens it and
// calls `proceed(reason)` when the action is chosen.
ModalDialog {
    id: dialog

    property string message
    property string actionText
    // The dialog takes a reason the player reads.
    property bool withReason: false
    // The longest reason the server takes (AdminController.reasonLength).
    property int reasonLength
    property var proceed: null

    titleElide: Text.ElideRight

    // Takes the operator rights of `name`; the player's own only after asking (managing ends then).
    function takeRights(admin: AdminController, name: string) {
        if (!admin.isOwnName(name)) {
            admin.deop(name);
            return;
        }
        ask(qsTr("Take your own rights"),
            qsTr("You are no operator afterwards and cannot manage this server until another operator makes you one again."),
            qsTr("Take rights"), false, () => admin.deop(name));
    }

    // Kicks `name` after asking for a reason; the player may join again.
    function kick(admin: AdminController, name: string) {
        ask(qsTr("Kick %1").arg(name), qsTr("%1 leaves the server now and may join again.").arg(name),
            qsTr("Kick"), true, reason => admin.kick(name, reason));
    }

    // Bans `name` after asking for a reason, until unbanned on the Lists page.
    function ban(admin: AdminController, name: string) {
        ask(qsTr("Ban %1").arg(name),
            qsTr("%1 leaves the server now and may not join again until unbanned on the Lists page.").arg(name),
            qsTr("Ban"), true, reason => admin.ban(name, reason));
    }

    function ask(heading: string, text: string, action: string, reason: bool, next: var) {
        title = heading;
        message = text;
        actionText = action;
        withReason = reason;
        proceed = next;
        reasonField.text = "";
        open();
    }

    onOpened: cancelButton.forceActiveFocus(Qt.TabFocusReason)
    onAccepted: {
        const next = proceed;
        proceed = null;
        if (next)
            next(reasonField.text);
    }
    onRejected: proceed = null

    ColumnLayout {
        width: dialog.availableWidth
        spacing: Ui.space.m

        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: dialog.message
            font.pixelSize: Ui.type.body
            color: Theme.text
        }
        Label {
            visible: dialog.withReason
            text: qsTr("Reason")
            font.pixelSize: Ui.type.help
            color: Theme.textSecondary
        }
        GameTextField {
            id: reasonField

            objectName: "adminReasonField"
            Layout.fillWidth: true
            visible: dialog.withReason
            maximumLength: dialog.reasonLength
            placeholderText: qsTr("Optional, the player reads it")
            Accessible.name: qsTr("Reason")
            onAccepted: dialog.accept()
        }
    }

    footer: RowLayout {
        spacing: Ui.space.s

        Item {
            Layout.fillWidth: true
        }
        GameButton {
            id: cancelButton

            objectName: "adminDialogCancel"
            Layout.bottomMargin: Ui.space.xl
            text: qsTr("Cancel")
            onClicked: dialog.reject()
        }
        GameButton {
            objectName: "adminDialogConfirm"
            Layout.bottomMargin: Ui.space.xl
            Layout.rightMargin: Ui.space.xl
            kind: GameButton.Destructive
            text: dialog.actionText
            onClicked: dialog.accept()
        }
    }
}
