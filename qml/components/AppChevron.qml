import QtQuick

Canvas {
    required property color arrowColor
    onArrowColorChanged: requestPaint()

    onPaint: {
        const context = getContext("2d")
        context.clearRect(0, 0, width, height)
        context.strokeStyle = arrowColor
        context.lineWidth = 1.6
        context.lineCap = "round"
        context.lineJoin = "round"
        context.beginPath()
        context.moveTo(1, 1)
        context.lineTo(width / 2, height - 1)
        context.lineTo(width - 1, 1)
        context.stroke()
    }
}
