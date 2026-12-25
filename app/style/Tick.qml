import QtQuick
import QtQuick.Shapes

Shape {
    id: tick

    property color ink
    property bool dash: false

    implicitWidth: 12
    implicitHeight: 12
    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeWidth: 2
        strokeColor: tick.ink
        fillColor: "transparent"
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        startX: 2
        startY: tick.dash ? 6 : 6.5

        PathLine {
            x: tick.dash ? 6 : 5
            y: tick.dash ? 6 : 9.5
        }
        PathLine {
            x: 10
            y: tick.dash ? 6 : 3
        }
    }
}
