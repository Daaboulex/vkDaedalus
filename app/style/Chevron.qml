import QtQuick
import QtQuick.Shapes

Shape {
    id: chevron

    property color ink

    implicitWidth: 10
    implicitHeight: 6
    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeWidth: 1.6
        strokeColor: chevron.ink
        fillColor: "transparent"
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        startX: 1
        startY: 1

        PathLine {
            x: 5
            y: 5
        }
        PathLine {
            x: 9
            y: 1
        }
    }
}
