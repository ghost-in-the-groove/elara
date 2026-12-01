// SPDX-License-Identifier: AGPL-3.0-or-later
// The status bar along the bottom of the window: where the caret is and what
// the score holds at the left; the layout and the zoom at the right.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Ghostnote.App

Rectangle {
    id: root

    required property ScoreDocument document
    // What is at the document's caret, read and edited.
    required property CaretEditor editor
    /// The view of the score: its page and its zoom.
    required property ScoreView view

    /// A click on the changes made on import asks to read them.
    signal importWarningsRequested
    /// A click on the count of layout issues asks to list them (ADR-0150).
    signal layoutIssuesRequested
    /// A click on the count of measures that do not add up asks to list them.
    signal measureIssuesRequested

    component Dot: Rectangle {
        implicitWidth: 3
        implicitHeight: 3
        radius: 1.5
        color: Theme.faint
    }

    component Note: Label {
        font.pixelSize: Theme.fontSmall
        font.features: {
            "tnum": 1
        }
        color: Theme.inkSoft
    }

    // A group of small tools on one ground.
    component Group: Rectangle {
        default property alias tools: groupRow.data

        implicitWidth: groupRow.implicitWidth
        implicitHeight: 22
        radius: Theme.radiusSmall
        color: Theme.hover

        Row {
            id: groupRow

            anchors.centerIn: parent
        }
    }

    component SmallTool: IconButton {
        implicitWidth: 26
        implicitHeight: 22
        padding: 3
        leftPadding: 5
        rightPadding: 5
        takesFocus: false
    }

    implicitHeight: 28
    color: Theme.bar

    Rectangle {
        width: parent.width
        height: 1
        color: Theme.line
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 8
        spacing: 9

        // Where typing goes.
        Label {
            objectName: "caretStatus"
            visible: text.length > 0
            text: root.document.caretPage >= 0 ? root.editor.caretStatus : ""
            font.pixelSize: Theme.fontSmall
            font.features: {
                "tnum": 1
            }
            color: Theme.ink
            elide: Text.ElideRight
            Layout.maximumWidth: root.width * 0.4
        }
        // Typing inserts beats instead of changing them.
        Label {
            objectName: "insertModeLabel"
            visible: root.document.insertMode
            text: qsTr("Insert")
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
            color: Theme.accentInk
        }
        Dot {
            visible: root.document.caretPage >= 0
        }
        // Strips have no page numbers.
        Note {
            visible: !root.document.showsStrips
            text: qsTr("Page %1 of %2").arg(root.view.currentPage).arg(root.document.pageCount)
        }
        Dot {
            visible: !root.document.showsStrips
        }
        Note {
            text: qsTr("%n measure(s)", "", root.document.measureCount)
        }
        // What opening the file changed or left out, to read again.
        Dot {
            visible: root.document.importWarnings.length > 0
        }
        Label {
            objectName: "importWarningsLabel"
            visible: root.document.importWarnings.length > 0
            text: qsTr("%n change(s) on import", "", root.document.importWarnings.length)
            font.pixelSize: Theme.fontSmall
            font.underline: importWarningsArea.containsMouse
            color: Theme.warning

            MouseArea {
                id: importWarningsArea

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.importWarningsRequested()
            }
        }
        // The voices that do not fill their measure (ADR-0021): made only
        // while there are some.
        Loader {
            active: root.document.measureIssueCount > 0
            visible: active

            sourceComponent: Row {
                spacing: 9

                Dot {
                    anchors.verticalCenter: parent.verticalCenter
                }
                Label {
                    objectName: "measureIssuesLabel"
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("%n measure(s) do not add up", "",
                               root.document.measureIssueCount)
                    font.pixelSize: Theme.fontSmall
                    font.underline: measureIssuesArea.containsMouse
                    color: Theme.warning
                    Accessible.role: Accessible.Button
                    Accessible.name: text

                    MouseArea {
                        id: measureIssuesArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.measureIssuesRequested()
                    }
                }
            }
        }
        // What the layout could not keep (ADR-0150): made only while there is
        // something to tell.
        Loader {
            active: root.document.layoutIssueCount > 0
            visible: active

            sourceComponent: Row {
                spacing: 9

                Dot {
                    anchors.verticalCenter: parent.verticalCenter
                }
                Label {
                    objectName: "layoutIssuesLabel"
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("%n layout issue(s)", "", root.document.layoutIssueCount)
                    font.pixelSize: Theme.fontSmall
                    font.underline: layoutIssuesArea.containsMouse
                    color: Theme.warning
                    Accessible.role: Accessible.Button
                    Accessible.name: text

                    MouseArea {
                        id: layoutIssuesArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.layoutIssuesRequested()
                    }
                }
            }
        }
        Item {
            Layout.fillWidth: true
        }

        // Pages or one continuous scroll (ADR-0057).
        Group {
            SmallTool {
                objectName: "pageViewButton"
                iconPath: Icons.pageView
                tip: qsTr("Page view")
                checked: !root.document.continuous
                onClicked: root.document.continuous = false
            }
            SmallTool {
                objectName: "continuousViewButton"
                iconPath: Icons.continuousView
                tip: qsTr("Continuous view")
                checked: root.document.continuous
                onClicked: root.document.continuous = true
            }
        }

        // Zoom: out, the level (a click fits the width), in.
        Group {
            SmallTool {
                enabled: root.view.zoom > root.view.minZoom
                iconPath: Icons.zoomOut
                tip: qsTr("Zoom out")
                keys: KeyMap.labels["view.zoomOut"] ?? ""
                onClicked: root.view.zoomOut()
            }

            AbstractButton {
                id: zoomLevel

                implicitWidth: 48
                implicitHeight: 22
                hoverEnabled: true
                focusPolicy: Qt.NoFocus
                text: Math.round(root.view.zoom * 100) + "%"
                Accessible.name: qsTr("Zoom: %1").arg(text)
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: KeyMap.tip(qsTr("Fit the page width"), KeyMap.labels["view.fitWidth"] ?? "")
                onClicked: root.view.fitWidth()

                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: zoomLevel.down ? Theme.pressed : zoomLevel.hovered ? Theme.hover : "transparent"
                }

                contentItem: Label {
                    text: zoomLevel.text
                    font.pixelSize: Theme.fontSmall
                    font.features: {
                        "tnum": 1
                    }
                    color: Theme.ink
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            SmallTool {
                enabled: root.view.zoom < root.view.maxZoom
                iconPath: Icons.zoomIn
                tip: qsTr("Zoom in")
                keys: KeyMap.labels["view.zoomIn"] ?? ""
                onClicked: root.view.zoomIn()
            }
        }
    }
}
