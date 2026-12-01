// SPDX-License-Identifier: AGPL-3.0-or-later
// The Ghostnote logo (ADR-0226): two quarter rests, the eyes of the Ghost in the
// Groove ghost, between the parentheses of a ghost note. The app icon's drawing
// (icons/ghostnote.svg) without its tile, on a 72 x 70 grid; with `named`, the
// name follows it in the text font. Its height sets its size.
import QtQuick
import QtQuick.Shapes

Item {
    id: root

    /// The eyes and the name.
    property color color: "black"
    /// The parentheses.
    property color bracketColor: color
    /// The name after the mark; without it the mark alone.
    property bool named: true

    // One quarter rest, drawn by hand over the ghost's eyes, in a 39 x 100 box.
    readonly property string rest: "M15 0C24 7 34 18 39 29C30 34 24 42 24 51C24 60 30 70 35.5 80C27 76.5 17 78 17 87C17 92 19 96 21.5 100C10 97 0 90 0 81C0 73 9 69 20 70.5C16 63 9 55 6.5 50C5 46 7 42 10 39C17 32 23 26 22.5 20C22 13 18 6 14.5 2C14 1 14.3 .3 15 0Z"
    // The name's size and its gap from the mark, as shares of the height.
    readonly property real nameSize: 0.62
    readonly property real gap: 0.3

    /// Width for a height of 1.
    readonly property real aspect: 72 / 70 + (named ? gap + nameMetrics.advanceWidth / 100 : 0)

    implicitHeight: 70
    implicitWidth: implicitHeight * aspect
    Accessible.role: Accessible.Graphic
    Accessible.name: "Ghostnote"

    TextMetrics {
        id: nameMetrics

        font.family: name.font.family
        font.bold: true
        font.pixelSize: 100 * root.nameSize
        text: name.text
    }

    Item {
        width: 72
        height: 70
        transformOrigin: Item.TopLeft
        scale: root.height / 70

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeColor: root.bracketColor
                strokeWidth: 7
                capStyle: ShapePath.RoundCap
                fillColor: "transparent"

                PathSvg {
                    path: "M13 4Q-5 35 13 66M59 4Q77 35 59 66"
                }
            }
        }

        Repeater {
            model: [16.79, 40]

            Shape {
                required property real modelData

                x: modelData
                y: 15.5
                width: 39
                height: 100
                transformOrigin: Item.TopLeft
                scale: 0.39
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    strokeColor: "transparent"
                    fillColor: root.color

                    PathSvg {
                        path: root.rest
                    }
                }
            }
        }
    }

    Text {
        id: name

        visible: root.named
        x: root.height * (72 / 70 + root.gap)
        anchors.verticalCenter: parent.verticalCenter
        text: "Ghostnote"
        color: root.color
        font.bold: true
        font.pixelSize: Math.max(1, root.height * root.nameSize)
        Accessible.ignored: true
    }
}
