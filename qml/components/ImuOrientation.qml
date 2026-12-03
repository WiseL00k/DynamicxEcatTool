pragma ComponentBehavior: Bound
import QtQuick

// Orthographic view with X forward, Y left and Z up at the reference pose.
Rectangle {
    id: stage
    required property var theme
    property var orientation: []
    property bool ready: false
    property bool live: false
    property bool hasSample: false
    property int sourceKey: 0
    property int previousSource: -1
    property var fromPose: [1, 0, 0, 0]
    property var toPose: [1, 0, 0, 0]
    property real progress: 1
    readonly property bool dark: theme.dark
    // Two horizontal sign changes preserve the handedness of the sensor frame.
    readonly property var axes: [
        { label: "+X", definition: qsTr("朝前 · 传感器 −X"), direction: [-1, 0, 0], color: dark ? "#ff9288" : "#b5393c" },
        { label: "+Y", definition: qsTr("朝左 · 传感器 −Y"), direction: [0, -1, 0], color: dark ? "#72dfad" : "#16764e" },
        { label: "+Z", definition: qsTr("朝上 · 传感器 +Z"), direction: [0, 0, 1], color: dark ? "#85b3ff" : "#2356ad" }
    ]
    radius: theme.radiusMedium
    color: dark ? "#101f30" : "#edf4f7"
    clip: true

    // q and -q describe the same rotation. Choose their shortest spherical arc.
    function intermediate() {
        if (progress >= 1)
            return toPose
        const dot = Math.max(-1, Math.min(1, fromPose.reduce((s, n, i) => s + n * toPose[i], 0)))
        const a = Math.acos(dot)
        const sinA = Math.sin(a)
        if (sinA < 0.000001)
            return toPose
        return fromPose.map((v, i) => (Math.sin((1 - progress) * a) * v + Math.sin(progress * a) * toPose[i]) / sinA)
    }

    function updatePose() {
        if (!ready || !orientation || orientation.length !== 4) {
            interpolation.stop()
            if (!hasSample || sourceKey !== previousSource) {
                toPose = [1, 0, 0, 0]
            }
            progress = 1
            if (visible) drawing.requestPaint()
            return
        }
        const next = Array.from(orientation)
        const length = Math.hypot(next[0], next[1], next[2], next[3])
        if (!isFinite(length) || length < 0.00001) return
        const previous = intermediate()
        const sign = next.reduce((s, v, i) => s + v * previous[i], 0) < 0 ? -1 : 1
        interpolation.stop()
        fromPose = previous
        toPose = next.map(v => v * sign / length)
        previousSource = sourceKey
        if (live && visible) {
            progress = 0
            interpolation.start()
        } else {
            progress = 1
            if (visible) drawing.requestPaint()
        }
    }
    onOrientationChanged: updatePose()
    onReadyChanged: updatePose()
    onHasSampleChanged: updatePose()
    onSourceKeyChanged: Qt.callLater(updatePose)
    onVisibleChanged: {
        if (visible) updatePose()
        else { interpolation.stop(); progress = 1 }
    }
    onProgressChanged: if (visible) drawing.requestPaint()
    onDarkChanged: if (visible) drawing.requestPaint()
    NumberAnimation { id: interpolation; target: stage; property: "progress"; to: 1; duration: 32 }

    Canvas {
        id: drawing
        anchors.fill: parent
        antialiasing: true
        readonly property real cubeHalf: 0.44
        readonly property var corners: [
            [-1, -1, -1], [1, -1, -1], [1, 1, -1], [-1, 1, -1],
            [-1, -1, 1], [1, -1, 1], [1, 1, 1], [-1, 1, 1]
        ]
        // Opposite sides share a shade and their vertices wind around the outward normal.
        readonly property var sides: [
            [0, 4, 7, 3], [1, 2, 6, 5],
            [0, 1, 5, 4], [3, 7, 6, 2],
            [0, 3, 2, 1], [4, 5, 6, 7]
        ]
        onWidthChanged: if (available) requestPaint()
        onHeightChanged: if (available) requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            const axisLength = 1.56
            const cx = Math.min(width * 0.46, legendBox.x * 0.64)
            const cy = height * 0.57
            // Leave room for the arrow labels at every rotation, including beside the legend.
            const legendDistance = Math.hypot(legendBox.x - cx, Math.max(0, cy - legendBox.y - legendBox.height))
            const labelRadius = Math.min(cx, height - cy, legendDistance)
            const scale = Math.min(width / 3.65, height / 3.45, (labelRadius - 24) / axisLength)
            if (scale <= 0) return
            const q = stage.intermediate(), w = q[0], x = q[1], y = q[2], z = q[3]
            const dark = stage.dark
            const azimuth = Math.PI / 6
            const elevation = Math.PI / 6
            const sinAzimuth = Math.sin(azimuth), cosAzimuth = Math.cos(azimuth)
            const sinElevation = Math.sin(elevation), cosElevation = Math.cos(elevation)
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            function project(v, rotate) {
                let a = v[0], b = v[1], c = v[2]
                if (rotate) {
                    const u = 2 * (y*c - z*b), t = 2 * (z*a - x*c), s = 2 * (x*b - y*a)
                    a += w*u + y*s - z*t
                    b += w*t + z*u - x*s
                    c += w*s + x*t - y*u
                }
                // Express the world vector in the display frame before the camera rotation.
                const forward = -a
                const left = -b
                const alongView = cosAzimuth * forward + sinAzimuth * left
                const screenRight = sinAzimuth * forward - cosAzimuth * left
                const screenUp = sinElevation * alongView + cosElevation * c
                // Camera right crossed with up points toward the viewer.
                const towardViewer = -cosElevation * alongView + sinElevation * c
                return [cx + scale * screenRight, cy - scale * screenUp, towardViewer]
            }
            function path(points, fill, stroke, weight) {
                ctx.beginPath()
                ctx.moveTo(points[0][0], points[0][1])
                for (let i = 1; i < points.length; ++i) ctx.lineTo(points[i][0], points[i][1])
                if (fill) { ctx.closePath(); ctx.fillStyle = fill; ctx.fill() }
                if (stroke) { ctx.lineWidth = weight; ctx.strokeStyle = stroke; ctx.stroke() }
            }
            function circle(point, radius, fill, stroke, weight) {
                ctx.beginPath()
                ctx.arc(point[0], point[1], radius, 0, Math.PI * 2)
                if (fill) { ctx.fillStyle = fill; ctx.fill() }
                ctx.strokeStyle = stroke
                ctx.lineWidth = weight
                ctx.stroke()
            }
            function sideOfEdge(a, b, point) {
                return (b[0] - a[0]) * (point[1] - a[1]) - (b[1] - a[1]) * (point[0] - a[0])
            }

            // Grid stays in the world frame while the sensor and colored axes turn.
            const grid = dark ? "#213548" : "#d9e5ea"
            const floor = -0.88
            for (let i = -8; i <= 8; ++i) {
                const t = i * 0.55
                path([project([t, -4.4, floor], false), project([t, 4.4, floor], false)], null, grid, 1)
                path([project([-4.4, t, floor], false), project([4.4, t, floor], false)], null, grid, 1)
            }
            // Floor ring marks the fixed rotation center.
            const ring = []
            for (let i = 0; i <= 64; ++i) {
                const angle = i * Math.PI / 32
                ring.push(project([Math.cos(angle) * 1.30, Math.sin(angle) * 1.30, floor], false))
            }
            path(ring, null, dark ? "#3b5268" : "#c4d6de", 1.2)

            const vertices = corners.map(corner => project(corner.map(value => value * cubeHalf), true))
            const shades = ["#2377a5", "#328bb9", "#53a6ce"]
            // Canvas y grows downward, so outward faces toward the viewer have negative area.
            const faces = sides.map((side, i) => ({
                points: side.map(index => vertices[index]),
                color: shades[Math.floor(i / 2)]
            })).filter(({points}) => sideOfEdge(points[0], points[1], points[2]) < 0)

            const origin = project([0, 0, 0], true)
            const halo = dark ? "#13263a" : "#f6faff"
            const axisOpacity = stage.ready ? 1 : 0.8
            const arrows = stage.axes.map(axis => {
                const tip = project(axis.direction.map(value => value * axisLength), true)
                const dx = tip[0] - origin[0], dy = tip[1] - origin[1]
                const length = Math.hypot(dx, dy)
                const rear = tip[2] < 0
                const covered = rear && faces.some(({points}) =>
                    points.every((point, i) => sideOfEdge(point, points[(i + 1) % points.length], tip) <= 0))
                return { axis, tip, dx, dy, length, rear, marker: length < 10 || covered }
            })
            function drawArrow({axis, tip, dx, dy, length}) {
                const ux = dx / length, uy = dy / length
                const start = [origin[0] + dx * cubeHalf / axisLength,
                               origin[1] + dy * cubeHalf / axisLength]
                const headLength = Math.min(10, 0.4 * length)
                const headBase = [tip[0] - ux * headLength, tip[1] - uy * headLength]
                const halfHead = headLength * 0.45
                const head = [tip, [headBase[0] - uy * halfHead, headBase[1] + ux * halfHead],
                                   [headBase[0] + uy * halfHead, headBase[1] - ux * halfHead]]
                path([start, headBase], null, halo, 5)
                path([start, headBase], null, axis.color, 2.7)
                path(head, axis.color, halo, 1.3)
            }

            // The cube hides the rear shafts. An end-on or hidden tip gets a marker above the solid faces.
            ctx.globalAlpha = axisOpacity
            for (const arrow of arrows) {
                if (arrow.rear && !arrow.marker) drawArrow(arrow)
            }
            ctx.globalAlpha = 1
            const edge = dark ? "#79b2d0" : "#25668f"
            for (const face of faces)
                path(face.points, face.color, edge, 1.3)
            ctx.globalAlpha = axisOpacity
            for (const arrow of arrows) {
                if (arrow.marker) {
                    circle(arrow.tip, 4.2, halo, arrow.axis.color, 2)
                    if (!arrow.rear)
                        circle(arrow.tip, 1.1, arrow.axis.color, arrow.axis.color, 1)
                } else if (!arrow.rear) {
                    drawArrow(arrow)
                }
            }

            ctx.font = 'bold 13px "' + (stage.theme.fontFamily || "sans-serif") + '"'
            ctx.textAlign = "center"
            ctx.textBaseline = "middle"
            ctx.strokeStyle = halo
            ctx.lineWidth = 3
            for (const {axis, tip, dx, dy, length, marker} of arrows) {
                const labelX = tip[0] + (marker ? 15 : 14 * dx / length)
                const labelY = tip[1] + (marker ? 10 : 14 * dy / length)
                ctx.strokeText(axis.label, labelX, labelY)
                ctx.fillStyle = axis.color
                ctx.fillText(axis.label, labelX, labelY)
            }
            ctx.globalAlpha = 1
        }
    }

    Rectangle {
        id: legendBox
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: stage.theme.space8
        width: legend.width + 2 * stage.theme.space8
        height: legend.height + 2 * stage.theme.space6
        radius: stage.theme.radiusSmall
        color: stage.theme.surfaceRaised
        border.color: stage.theme.border
        onXChanged: if (drawing.available) drawing.requestPaint()
        onHeightChanged: if (drawing.available) drawing.requestPaint()

        Column {
            id: legend
            anchors.centerIn: parent
            spacing: stage.theme.space2

            Text {
                text: qsTr("零姿态 · 右手系")
                color: stage.theme.textPrimary
                font.family: stage.theme.fontFamily
                font.pixelSize: stage.theme.fontBodySmall
                font.weight: Font.DemiBold
            }

            Repeater {
                model: stage.axes
                delegate: Row {
                    id: axisEntry
                    required property var modelData
                    spacing: stage.theme.space4

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 12
                        height: 3
                        radius: height / 2
                        color: axisEntry.modelData.color
                    }

                    Text {
                        text: axisEntry.modelData.label
                        color: axisEntry.modelData.color
                        font.family: stage.theme.fontFamily
                        font.pixelSize: stage.theme.fontCaption
                        font.weight: Font.Bold
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: axisEntry.modelData.definition
                        color: stage.theme.textSecondary
                        font.family: stage.theme.fontFamily
                        font.pixelSize: stage.theme.fontCaption
                    }
                }
            }
        }
    }
}
