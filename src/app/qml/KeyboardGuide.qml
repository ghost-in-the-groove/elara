// SPDX-License-Identifier: AGPL-3.0-or-later
// The keyboard guide (ADR-0205): how a song is moved through, typed and played
// from the keys. The score's own keys with what they do and the window's
// commands with the keys the player gave them come from KeyMap.guide(), the
// note effects with their keys from the caret's editor.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Ghostnote.App

AppDialog {
    id: root

    /// The caret's editor, which names the note effects and their keys.
    required property CaretEditor editor

    /// Asks for the Keys dialog, where the commands' keys are chosen.
    signal chooseKeys

    /// The guide's lines while it shows: {group, keys, through, what}, under
    /// their part's title, the note effects after the palette's line. Read
    /// again when the player gives a command other keys.
    readonly property var rows: {
        KeyMap.labels;
        const found = [];
        if (!visible)
            return found;
        for (const section of KeyMap.guide()) {
            for (const line of section.lines)
                found.push({ group: section.title, keys: line.keys, through: line.through,
                             what: line.what });
            if (!section.effects)
                continue;
            for (let effect = 0; effect < editor.effectCount; ++effect)
                found.push({ group: section.title, keys: [editor.effectKey(effect)],
                             through: false, what: editor.effectName(effect) });
        }
        return found;
    }

    objectName: "keyboardGuide"
    title: qsTr("Keyboard guide")
    focus: true
    width: Math.min(620, (parent ? parent.width : 620) - 48)
    standardButtons: Dialog.Close
    onOpened: list.positionViewAtBeginning()

    ColumnLayout {
        width: root.availableWidth
        spacing: 10

        ListView {
            id: list

            objectName: "keyboardGuideList"
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(460, (root.parent ? root.parent.height : 600) - 240)
            clip: true
            model: root.rows
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: Scroll {}
            section.property: "group"
            section.delegate: Label {
                required property string section

                width: ListView.view.width
                topPadding: 10
                bottomPadding: 4
                text: section
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
                color: Theme.inkSoft
            }

            delegate: RowLayout {
                id: line

                required property var modelData

                width: ListView.view.width - 12
                spacing: 12

                Flow {
                    Layout.preferredWidth: 200
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 3
                    Layout.bottomMargin: 3
                    spacing: 4

                    Repeater {
                        model: line.modelData.keys

                        delegate: Row {
                            id: key

                            required property string modelData
                            required property int index

                            spacing: 4

                            Label {
                                visible: key.index > 0
                                height: 22
                                verticalAlignment: Text.AlignVCenter
                                text: line.modelData.through ? "–" : "/"
                                font.pixelSize: Theme.fontSmall
                                color: Theme.inkSoft
                            }
                            Rectangle {
                                implicitWidth: Math.max(22, cap.implicitWidth + 12)
                                implicitHeight: 22
                                radius: Theme.radiusSmall
                                color: Theme.hover
                                border.color: Theme.line

                                Label {
                                    id: cap

                                    anchors.centerIn: parent
                                    text: key.modelData
                                    font.pixelSize: Theme.fontSmall
                                    color: Theme.ink
                                }
                            }
                        }
                    }
                    Label {
                        // A command the player took every key from.
                        visible: line.modelData.keys.length === 0
                        height: 22
                        verticalAlignment: Text.AlignVCenter
                        text: qsTr("No keys")
                        font.pixelSize: Theme.fontSmall
                        color: Theme.inkSoft
                    }
                }
                Label {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    topPadding: 5
                    bottomPadding: 5
                    text: line.modelData.what
                    wrapMode: Text.Wrap
                    color: Theme.ink
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                Layout.fillWidth: true
                text: qsTr("Every command has its keys beside its name in the menus, and in Find a command.")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSmall
                color: Theme.inkSoft
            }
            TextButton {
                objectName: "keyboardGuideKeys"
                text: qsTr("Choose keys…")
                onClicked: root.chooseKeys()
            }
        }
    }
}
