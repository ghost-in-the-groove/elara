// SPDX-License-Identifier: AGPL-3.0-or-later
// The number a grip of the caret's measure drags (ADR-0152), to step or type:
// the room before a column in staff spaces, or the measure's spacing in
// percent. Each change is one undo step, as a key's.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Ghostnote.App

Sheet {
    id: root

    required property ScoreDocument document
    /// The grip it was opened for: a map of ScoreDocument::caretGrips().
    property var grip: ({})
    readonly property bool room: grip.kind === "room"

    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

    contentItem: RowLayout {
        spacing: 10

        Label {
            text: root.room ? qsTr("Room before the beat") : qsTr("Measure spacing")
            font.pixelSize: Theme.fontSmall
            color: Theme.inkSoft
        }
        Stepper {
            id: stepper

            objectName: "gripStepper"
            // Room in quarter staff spaces shown as staff spaces; spacing in
            // percent, ten at a step.
            from: root.room ? -8 : 50
            to: root.room ? 40 : 200
            stepSize: root.room ? 1 : 10
            value: root.grip.value ?? 0
            textFromValue: (value, locale) => root.room
                           ? Number(value / 4).toLocaleString(locale, "f", 2)
                           : qsTr("%1 %").arg(value)
            valueFromText: (text, locale) => {
                try {
                    const number = Number.fromLocaleString(locale, text.replace("%", "").trim());
                    return Math.round(root.room ? number * 4 : number);
                } catch (error) {
                    return value;
                }
            }
            validator: RegularExpressionValidator {
                regularExpression: /-?[0-9]*([.,][0-9]*)?\s*%?/
            }
            Accessible.name: root.room ? qsTr("Room before the beat") : qsTr("Measure spacing")
            onValueModified: {
                if (root.room)
                    root.document.setColumnRoom(root.grip.column, value);
                else
                    root.document.setMeasureSpacing(value);
            }
        }
    }
}
