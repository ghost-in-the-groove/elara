// SPDX-License-Identifier: AGPL-3.0-or-later
// The ghost of Ghost in the Groove, the app's publisher (ADR-0227), in one colour:
// its eyes are the two quarter rests of the Ghostnote logo, cut out of it. On a
// box 100 high; its height sets its size.
import QtQuick
import QtQuick.Shapes

Item {
    id: root

    property color color: "black"

    /// Width for a height of 1.
    readonly property real aspect: 88.32 / 100

    implicitHeight: 100
    implicitWidth: implicitHeight * aspect
    Accessible.role: Accessible.Graphic
    Accessible.name: "Ghost in the Groove"

    Shape {
        width: 88.32
        height: 100
        transformOrigin: Item.TopLeft
        scale: root.height / 100
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: "transparent"
            fillColor: root.color
            fillRule: ShapePath.OddEvenFill

            PathSvg {
                path: "M3.6 40.56A40.56 40.56 0 0 1 84.72 40.56L88.29 95.72C88.61 99.77 86.02 100.91 83.1 99.29C77.9 96.04 73.04 89.23 66.55 89.23C58.44 89.23 51.95 97.34 44.16 97.34C36.37 97.34 29.88 89.23 21.77 89.23C15.28 89.23 10.42 96.04 5.22 99.29C2.3 100.91 -0.29 99.77 0.03 95.72ZM26.87 18.9C30.51 21.73 34.56 26.19 36.59 30.64C32.94 32.66 30.51 35.9 30.51 39.54C30.51 43.19 32.94 47.23 35.17 51.28C31.73 49.87 27.68 50.47 27.68 54.12C27.68 56.14 28.49 57.76 29.5 59.38C24.85 58.16 20.8 55.33 20.8 51.69C20.8 48.45 24.44 46.83 28.89 47.44C27.27 44.4 24.44 41.16 23.43 39.14C22.82 37.52 23.63 35.9 24.85 34.69C27.68 31.85 30.11 29.42 29.91 27C29.7 24.16 28.08 21.33 26.67 19.71C26.46 19.31 26.59 19.02 26.87 18.9ZM56.96 18.98C60.61 21.81 64.65 26.27 66.68 30.72C63.04 32.74 60.61 35.98 60.61 39.63C60.61 43.27 63.04 47.32 65.26 51.36C61.82 49.95 57.77 50.55 57.77 54.2C57.77 56.22 58.58 57.84 59.59 59.46C54.94 58.24 50.89 55.41 50.89 51.77C50.89 48.53 54.54 46.91 58.99 47.52C57.37 44.48 54.54 41.24 53.52 39.22C52.92 37.6 53.73 35.98 54.94 34.77C57.77 31.93 60.2 29.51 60 27.08C59.8 24.24 58.18 21.41 56.76 19.79C56.56 19.39 56.68 19.1 56.96 18.98Z"
            }
        }
    }
}
