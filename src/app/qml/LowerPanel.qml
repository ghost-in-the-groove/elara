// SPDX-License-Identifier: AGPL-3.0-or-later
// The lower panel under the score (ADR-0265): a tool row, a ruler of the
// measures and sections as the song plays, and lanes stacked under it over one
// grid of measures and beats. Its time is the song as played, at the written
// tempo. It has its own zoom and scroll, follows playback as the score does
// and never moves by itself otherwise.
import QtQuick
import QtQuick.Controls
import Ghostnote.App

Rectangle {
    id: root

    property ScoreDocument document: null
    /// The lanes and how they are shown, which the window keeps.
    property LowerLanes lanes: null
    /// Where playback stands, in the sequence's seconds; negative for
    /// nowhere.
    property real cursorSeconds: -1
    property bool playing: false

    signal seekRequested(real seconds)
    signal closeRequested
    /// The top edge was dragged: the height the player gives the panel.
    signal heightChosen(int height)

    /// The sequence's seconds times this are seconds at the written tempo,
    /// so that the practice speed does not stretch the panel.
    readonly property real speedFactor: document ? document.speed / 100 : 1
    readonly property real duration: document ? document.duration * speedFactor : 0
    /// What shows: `start` seconds at the left edge, `pixelsPerSecond` a
    /// second, both at the written tempo.
    property real start: 0
    property real pixelsPerSecond: 60
    readonly property real minPixelsPerSecond: 2
    readonly property real maxPixelsPerSecond: 1600
    readonly property real timeWidth: Math.max(1, width - Theme.laneHeader)
    readonly property real span: timeWidth / pixelsPerSecond
    readonly property real cursor: cursorSeconds >= 0 ? cursorSeconds * speedFactor : -1
    readonly property bool canZoomIn: pixelsPerSecond < maxPixelsPerSecond
    readonly property bool canZoomOut: pixelsPerSecond > minPixelsPerSecond
    /// The least height it shows at: its tool row, its ruler and a small lane.
    readonly property int smallest: Theme.panelRow + Theme.ruler + 56

    // A scroll by hand holds the view from following playback this long.
    readonly property int followPause: 1500
    property real scrolledByHandAt: 0

    function startAt(seconds: real): real {
        return Math.max(0, Math.min(Math.max(0, duration - span / 2), seconds));
    }
    /// Scrolls by `seconds` (at the written tempo), as the hand does.
    function scrollBy(seconds: real) {
        turn.stop();
        scrolledByHandAt = Date.now();
        start = startAt(start + seconds);
    }
    /// Zooms by `factor`, the time `x` pixels into the lanes staying there.
    function zoomAround(factor: real, x: real) {
        turn.stop();
        const at = start + x / pixelsPerSecond;
        pixelsPerSecond = Math.max(minPixelsPerSecond, Math.min(maxPixelsPerSecond,
                                                                pixelsPerSecond * factor));
        start = startAt(at - x / pixelsPerSecond);
    }
    // The cursor stays where it is while it shows, otherwise the middle.
    function zoomAnchor(): real {
        const x = (cursor - start) * pixelsPerSecond;
        return cursor >= 0 && x >= 0 && x <= timeWidth ? x : timeWidth / 2;
    }
    function zoomIn() {
        zoomAround(1.5, zoomAnchor());
    }
    function zoomOut() {
        zoomAround(1 / 1.5, zoomAnchor());
    }
    function showWholeSong() {
        turn.stop();
        pixelsPerSecond = Math.max(minPixelsPerSecond, Math.min(maxPixelsPerSecond,
                                                                timeWidth / Math.max(1, duration)));
        start = 0;
    }
    /// Shows `seconds` (at the written tempo) a third of the way in.
    function showAt(seconds: real) {
        turn.stop();
        start = startAt(seconds - span / 3);
    }
    /// Shows the caret's measure, as the panel opens.
    function showCaret() {
        if (!document)
            return;
        const at = document.measureStart(document.caretMeasure);
        if (at >= 0)
            showAt(at * speedFactor);
    }
    /// While playback runs and the cursor leaves the view, turns the view so
    /// that the cursor stands a third of the way in; not for a moment after a
    /// scroll by hand.
    function follow() {
        if (!playing || cursor < 0 || !visible)
            return;
        const x = (cursor - start) * pixelsPerSecond;
        if (x >= 0 && x <= timeWidth - 16)
            return;
        if (Date.now() - scrolledByHandAt < followPause)
            return;
        const to = startAt(cursor - span / 3);
        if (turn.running && Math.abs(turn.to - to) * pixelsPerSecond < 1)
            return;
        turn.stop();
        turn.to = to;
        turn.start();
    }
    function wheel(event) {
        if (event.modifiers & Qt.ControlModifier) {
            const steps = (event.angleDelta.y || event.angleDelta.x) / 120;
            zoomAround(Math.pow(1.25, steps), event.x - Theme.laneHeader);
        } else {
            const delta = event.angleDelta.x !== 0 ? event.angleDelta.x : event.angleDelta.y;
            scrollBy(-delta / 120 * span / 8);
        }
    }

    onCursorChanged: follow()
    onVisibleChanged: {
        if (visible)
            showCaret();
    }
    Component.onCompleted: showCaret()

    color: Theme.bar
    clip: true

    NumberAnimation {
        id: turn

        target: root
        property: "start"
        duration: 300
        easing.type: Easing.InOutCubic
    }

    // The top edge, dragged to give the panel its height; with the keyboard
    // on it, Up and Down do (ADR-0235).
    Rectangle {
        width: parent.width
        height: 1
        color: Theme.line
    }
    Item {
        id: edge

        objectName: "lowerPanelEdge"
        z: 2
        width: parent.width
        height: 5
        activeFocusOnTab: true
        Accessible.role: Accessible.Slider
        Accessible.name: qsTr("Height of the lower panel")
        Keys.onUpPressed: root.heightChosen(root.height + 16)
        Keys.onDownPressed: root.heightChosen(root.height - 16)

        Rectangle {
            anchors.fill: parent
            color: Theme.accent
            visible: edge.activeFocus
        }
        MouseArea {
            property real pressedAt: 0
            property real heightAtPress: 0

            anchors.fill: parent
            cursorShape: Qt.SizeVerCursor
            onPressed: mouse => {
                pressedAt = mapToItem(null, mouse.x, mouse.y).y;
                heightAtPress = root.height;
            }
            onPositionChanged: mouse => {
                if (pressed)
                    root.heightChosen(Math.round(heightAtPress
                                                 - (mapToItem(null, mouse.x, mouse.y).y
                                                    - pressedAt)));
            }
        }
    }

    // The tool row: what the panel shows, then its zoom, its lanes and Close.
    Item {
        id: toolRow

        objectName: "lowerToolRow"
        y: 1
        width: parent.width
        height: Theme.panelRow - 1

        Row {
            anchors.left: parent.left
            anchors.leftMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Piano roll")
                font.pixelSize: Theme.fontBody
                font.weight: Font.DemiBold
                color: Theme.ink
            }
            // The caret's track, in its hue.
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                visible: trackName.text.length > 0
                width: 8
                height: 8
                radius: 4
                color: Theme.trackHue(root.document ? root.document.caretTrack : 0)
            }
            Label {
                id: trackName

                anchors.verticalCenter: parent.verticalCenter
                text: root.document && root.document.caretTrack >= 0
                      && root.document.caretTrack < root.document.trackNames.length
                      ? root.document.trackNames[root.document.caretTrack] : ""
                font.pixelSize: Theme.fontSmall
                color: Theme.inkSoft
            }
        }

        Row {
            anchors.right: parent.right
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2

            IconButton {
                objectName: "lowerZoomOut"
                iconPath: Icons.zoomOut
                tip: qsTr("Zoom out")
                keys: KeyMap.labels["panel.zoomOut"] ?? ""
                enabled: root.canZoomOut
                onClicked: root.zoomOut()
            }
            IconButton {
                objectName: "lowerZoomIn"
                iconPath: Icons.zoomIn
                tip: qsTr("Zoom in")
                keys: KeyMap.labels["panel.zoomIn"] ?? ""
                enabled: root.canZoomIn
                onClicked: root.zoomIn()
            }
            IconButton {
                iconPath: Icons.wholeSong
                tip: qsTr("The whole song")
                keys: KeyMap.labels["panel.wholeSong"] ?? ""
                onClicked: root.showWholeSong()
            }
            IconButton {
                id: lanesButton

                iconPath: Icons.lanes
                tip: qsTr("Lanes")
                onClicked: lanesMenu.popup(lanesButton, 0, lanesButton.height + 4)
            }
            IconButton {
                iconPath: Icons.close
                tip: qsTr("Close")
                keys: KeyMap.labels["view.pianoRoll"] ?? ""
                onClicked: root.closeRequested()
            }
        }

        AppMenu {
            id: lanesMenu

            Repeater {
                model: root.lanes

                delegate: AppMenuItem {
                    required property string lane
                    required property string name
                    required property bool shown

                    text: name
                    chosen: shown
                    onTriggered: root.lanes.show(lane, !shown)
                }
            }
        }
    }

    // The ruler, over the lanes' time.
    Rectangle {
        id: rulerRow

        y: Theme.panelRow
        width: parent.width
        height: Theme.ruler
        color: Theme.surface

        TimeRuler {
            id: ruler

            objectName: "lowerRuler"
            x: Theme.laneHeader
            width: root.timeWidth
            height: parent.height
            document: root.document
            start: root.start
            pixelsPerSecond: root.pixelsPerSecond
            ink: Theme.inkSoft
            tick: Theme.faint
            section: Theme.accentInk
            font.pixelSize: Theme.fontCaption
        }
        // A click moves playback there; the wheel scrolls, with Ctrl zooms.
        // From the keyboard the song string and the transport's keys move
        // playback (ADR-0235).
        MouseArea {
            Accessible.ignored: true
            x: Theme.laneHeader
            width: root.timeWidth
            height: parent.height
            onClicked: mouse => {
                const seconds = root.start + mouse.x / root.pixelsPerSecond;
                root.seekRequested(Math.max(0, Math.min(root.duration, seconds)) / root.speedFactor);
            }
            onWheel: wheel => root.wheel({
                modifiers: wheel.modifiers,
                angleDelta: wheel.angleDelta,
                x: wheel.x + Theme.laneHeader
            })
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: Theme.line
        }
    }

    // The lanes, under one grid of the measures and beats.
    Item {
        id: laneArea

        y: Theme.panelRow + Theme.ruler
        width: parent.width
        height: parent.height - y - timeScroll.height

        TimeGrid {
            objectName: "lowerGrid"
            x: Theme.laneHeader
            width: root.timeWidth
            height: Math.min(parent.height, lanesView.contentHeight)
            document: root.document
            start: root.start
            pixelsPerSecond: root.pixelsPerSecond
            measureLine: Theme.line
            beatLine: Qt.alpha(Theme.line, 0.45)
        }

        Flickable {
            id: lanesView

            objectName: "lowerLanes"
            anchors.fill: parent
            contentHeight: laneColumn.height
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: Scroll {}

            // Ctrl and the wheel zoom; Shift and the wheel, or a sideways
            // wheel, scroll the time. The wheel alone scrolls the lanes.
            WheelHandler {
                acceptedModifiers: Qt.ControlModifier
                onWheel: event => root.wheel({
                    modifiers: Qt.ControlModifier,
                    angleDelta: event.angleDelta,
                    x: event.x
                })
            }
            WheelHandler {
                acceptedModifiers: Qt.ShiftModifier
                onWheel: event => root.wheel({
                    modifiers: Qt.NoModifier,
                    angleDelta: Qt.point(event.angleDelta.y || event.angleDelta.x, 0),
                    x: event.x
                })
            }
            WheelHandler {
                orientation: Qt.Horizontal
                acceptedModifiers: Qt.NoModifier
                onWheel: event => root.wheel({
                    modifiers: Qt.NoModifier,
                    angleDelta: Qt.point(event.angleDelta.x, 0),
                    x: event.x
                })
            }

            Column {
                id: laneColumn

                width: lanesView.width

                Repeater {
                    model: root.lanes

                    delegate: Item {
                        id: laneRow

                        required property string lane
                        required property string name
                        required property bool shown
                        required property int size

                        objectName: "lane_" + lane
                        width: laneColumn.width
                        height: shown ? size : 0
                        visible: shown

                        // The lane's name at the left, and Hide.
                        Rectangle {
                            width: Theme.laneHeader
                            height: parent.height
                            color: Theme.bar

                            Label {
                                anchors.left: parent.left
                                anchors.leftMargin: 14
                                anchors.right: hideButton.left
                                y: 8
                                text: laneRow.name
                                elide: Text.ElideRight
                                font.pixelSize: Theme.fontSmall
                                color: Theme.inkSoft
                            }
                            IconButton {
                                id: hideButton

                                anchors.right: parent.right
                                anchors.rightMargin: 4
                                y: 4
                                implicitWidth: 24
                                implicitHeight: 24
                                padding: 5
                                iconPath: Icons.close
                                tip: qsTr("Hide the %1 lane").arg(laneRow.name)
                                onClicked: root.lanes.show(laneRow.lane, false)
                            }
                            Rectangle {
                                anchors.right: parent.right
                                width: 1
                                height: parent.height
                                color: Theme.line
                            }
                        }
                        // The lower edge, dragged to make the lane taller;
                        // with the keyboard on it, Up and Down do.
                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: Theme.line
                        }
                        Item {
                            id: laneEdge

                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: -2
                            width: parent.width
                            height: 5
                            z: 1
                            activeFocusOnTab: true
                            Accessible.role: Accessible.Slider
                            Accessible.name: qsTr("Height of the %1 lane").arg(laneRow.name)
                            Keys.onUpPressed: root.lanes.resize(laneRow.lane, laneRow.size - 8)
                            Keys.onDownPressed: root.lanes.resize(laneRow.lane, laneRow.size + 8)

                            Rectangle {
                                anchors.fill: parent
                                color: Theme.accent
                                visible: laneEdge.activeFocus
                            }
                            MouseArea {
                                property real pressedAt: 0
                                property int sizeAtPress: 0

                                anchors.fill: parent
                                cursorShape: Qt.SizeVerCursor
                                preventStealing: true
                                onPressed: mouse => {
                                    pressedAt = mapToItem(null, mouse.x, mouse.y).y;
                                    sizeAtPress = laneRow.size;
                                }
                                onPositionChanged: mouse => {
                                    if (pressed)
                                        root.lanes.resize(laneRow.lane, sizeAtPress + Math.round(
                                                              mapToItem(null, mouse.x, mouse.y).y
                                                              - pressedAt));
                                }
                            }
                        }
                    }
                }
            }
        }

        Label {
            anchors.centerIn: parent
            visible: root.lanes && root.lanes.shownLanes.length === 0
            text: qsTr("No lane is shown: choose some under Lanes.")
            font.pixelSize: Theme.fontSmall
            color: Theme.inkSoft
        }
    }

    // The time's scroll bar, under the lanes.
    Scroll {
        id: timeScroll

        readonly property real total: Math.max(root.duration, root.start + root.span)

        x: Theme.laneHeader
        anchors.bottom: parent.bottom
        width: root.timeWidth
        orientation: Qt.Horizontal
        size: Math.min(1, root.span / Math.max(0.001, total))
        // Dragged, the bar sets where the view starts; otherwise it shows it.
        Binding on position {
            when: !timeScroll.pressed
            value: root.start / Math.max(0.001, timeScroll.total)
        }
        onPositionChanged: {
            if (pressed) {
                root.scrolledByHandAt = Date.now();
                root.start = root.startAt(position * total);
            }
        }
    }

    // Where playback stands, over the ruler and the lanes.
    Rectangle {
        objectName: "lowerCursor"
        readonly property real at: (root.cursor - root.start) * root.pixelsPerSecond

        visible: root.cursor >= 0 && at >= 0 && at <= root.timeWidth
        x: Theme.laneHeader + at - 1
        y: Theme.panelRow
        width: 2
        height: laneArea.y + laneArea.height - y
        color: Theme.accent
    }
}
