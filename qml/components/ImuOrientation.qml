pragma ComponentBehavior: Bound
import QtQuick

// Orthographic view of the sensor frame. The world Z axis points up.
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
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            const scale = Math.min(width / 4.4, height / 2.8)
            const cx = width * 0.50, cy = height * 0.54
            const q = stage.intermediate(), w = q[0], x = q[1], y = q[2], z = q[3]
            const dark = stage.dark
            function project(v, rotate) {
                let a = v[0], b = v[1], c = v[2]
                if (rotate) {
                    const u = 2 * (y*c - z*b), t = 2 * (z*a - x*c), s = 2 * (x*b - y*a)
                    a += w*u + y*s - z*t
                    b += w*t + z*u - x*s
                    c += w*s + x*t - y*u
                }
                return [cx + scale * (.8*a - .6*b),
                        cy + scale * (.406*a + .541*b - .736*c),
                        .442*a + .589*b + .677*c]
            }
            function path(points, fill, stroke, weight) {
                ctx.beginPath()
                ctx.moveTo(points[0][0], points[0][1])
                for (let i = 1; i < points.length; ++i) ctx.lineTo(points[i][0], points[i][1])
                if (fill) { ctx.closePath(); ctx.fillStyle = fill; ctx.fill() }
                if (stroke) { ctx.lineWidth = weight; ctx.strokeStyle = stroke; ctx.stroke() }
            }
            // Grid stays in the world frame while the sensor and colored axes turn.
            const grid = dark ? "#213548" : "#d9e5ea"
            for (let i = -8; i <= 8; ++i) {
                const t = i * .55
                path([project([t,-4.4,-.73],false),project([t,4.4,-.73],false)],null,grid,1)
                path([project([-4.4,t,-.73],false),project([4.4,t,-.73],false)],null,grid,1)
            }
            // Floor ring anchors the board visually without implying measured position.
            const ring = []
            for (let i = 0; i <= 64; ++i) {
                const angle = i*Math.PI/32
                ring.push(project([Math.cos(angle)*1.30,Math.sin(angle)*1.30,-.73],false))
            }
            path(ring,null,dark ? "#3b5268" : "#c4d6de",1.2)
            const outline = [[-1,-.50],[-.85,-.65],[.85,-.65],[1,-.50],[1,.50],[.85,.65],[-.85,.65],[-1,.50]]
            const high = outline.map(p => project([p[0],p[1],.07],true))
            const low = outline.map(p => project([p[0],p[1],-.07],true))
            const faces = [{points:high,color:dark ? "#379b96" : "#338d89", top:true},
                           {points:low,color:dark ? "#225b66" : "#44717a"}]
            for (let i=0; i<high.length; ++i) {
                const j=(i+1)%high.length
                faces.push({points:[high[i],high[j],low[j],low[i]],color:dark ? "#2a5962" : "#395f68"})
            }
            faces.forEach(f => f.depth = f.points.reduce((sum,p) => sum+p[2],0)/f.points.length)
            faces.sort((a,b) => a.depth - b.depth)
            ctx.globalAlpha = stage.ready ? 1 : .48
            for (const face of faces) {
                path(face.points,face.color,dark ? "#72aea7" : "#5a9994",1)
                if (!face.top) continue
                // The top-side arrow denotes +X, the sensor package marks the center.
                const upper = (a,b) => project([a,b,.073],true)
                path([upper(-.32,-.24),upper(.16,-.24),upper(.16,.24),upper(-.32,.24)],"#20353f","#8ea8ac",1)
                path([upper(.40,-.12),upper(.72,0),upper(.40,.12)],"#d6e9de",null,0)
                for (const a of [-.76,.76]) for (const b of [-.43,.43]) {
                    const hole = []
                    for (let i=0; i<16; ++i) hole.push(upper(a+.065*Math.cos(i*Math.PI/8),b+.065*Math.sin(i*Math.PI/8)))
                    path(hole,"#355965","#d8c294",1.3)
                }
            }
            ctx.globalAlpha = stage.ready ? 1 : .55
            ctx.font = 'bold 12px "' + (stage.theme.fontFamily || "sans-serif") + '"'
            const origin = project([0,0,.14],true)
            const axes = [[1.43,0,.14,"X",dark ? "#ff9a88" : "#b84f35"],
                          [0,1.30,.14,"Y",dark ? "#71d8bf" : "#187b68"],
                          [0,0,1.12,"Z",dark ? "#92bfff" : "#326cae"]]
            for (const axis of axes) {
                const tip = project(axis,true)
                path([origin,tip],null,axis[4],2)
                ctx.beginPath(); ctx.arc(tip[0],tip[1],2.6,0,Math.PI*2); ctx.fillStyle=axis[4]; ctx.fill()
                ctx.fillText(axis[3],tip[0]+4,tip[1]-3)
            }
            ctx.globalAlpha = 1
        }
    }
}
