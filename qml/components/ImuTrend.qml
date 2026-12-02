pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

PanelCard {
    id: card
    required property string title
    required property string unit
    required property string field
    property var history: []
    property var values: []
    property bool showingHistory: false
    readonly property var axisColors: theme.dark ? ["#ffab98", "#73d9bf", "#94baff"] : ["#ab482d", "#16745e", "#296cae"]

    ColumnLayout {
        anchors.fill: parent
        spacing: card.theme.space8
        RowLayout {
            Layout.fillWidth: true
            Text { text: card.title; color: card.theme.textPrimary; font.pixelSize: card.theme.fontSubtitle; font.weight: Font.DemiBold }
            Text { text: card.unit; color: card.theme.textSecondary; font.pixelSize: card.theme.fontBodySmall }
            Item { Layout.fillWidth: true }
            Text {
                text: card.showingHistory ? qsTr("历史") : qsTr("近 10 秒")
                color: card.theme.textMuted; font.pixelSize: card.theme.fontCaption
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Repeater {
                model: ["X", "Y", "Z"]
                delegate: Rectangle {
                    id: readout
                    required property string modelData
                    required property int index
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1; implicitHeight: 25
                    radius: card.theme.radiusSmall; color: card.theme.surfaceMuted
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6
                        Text { text: readout.modelData; color: card.axisColors[readout.index]; font.pixelSize: card.theme.fontBodySmall; font.bold: true }
                        Text {
                            objectName: card.field + "Value" + readout.index
                            Layout.fillWidth: true; horizontalAlignment: Text.AlignRight
                            readonly property var value: card.values && card.values.length === 3 ? card.values[readout.index] : undefined
                            text: typeof value === "number" && isFinite(value) ? Number(value).toFixed(3) : "—"
                            font.pixelSize: card.theme.fontBody; color: card.theme.textPrimary
                        }
                    }
                }
            }
        }
        Canvas {
            id: plot
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.minimumHeight: 70
            antialiasing: true
            onPaint: {
                const ctx = getContext("2d")
                ctx.clearRect(0,0,width,height)
                const left = 33, right = width - 2, top = 8, bottom = height - 16
                if (right <= left || bottom <= top) return
                const rows = card.history || [], count = rows.length
                const end = count ? Number(rows[count-1].time) : 0
                const start = end - 10
                let peak = 0
                for (const row of rows) {
                    if (row.time < start || !row[card.field]) continue
                    for (const v of row[card.field]) if (isFinite(v)) peak = Math.max(peak,Math.abs(v))
                }
                const raw = Math.max(card.field === "acceleration" ? 1 : .1,peak)
                const power = Math.pow(10,Math.floor(Math.log(raw)/Math.LN10))
                const step = raw/power
                const limit = (step <= 1 ? 1 : step <= 2 ? 2 : step <= 5 ? 5 : 10) * power
                const ypos = value => top + (1-value/limit)*(bottom-top)/2
                ctx.font = '10px "' + (card.theme.fontFamily || "sans-serif") + '"'
                ctx.fillStyle = card.theme.textMuted; ctx.textAlign = "right"
                for (const value of [limit,0,-limit]) {
                    const y = ypos(value)
                    ctx.fillText(String(Number(value.toPrecision(3))),left-5,y+3)
                    ctx.strokeStyle = value === 0 ? card.theme.borderStrong : card.theme.divider
                    ctx.lineWidth = 1
                    ctx.beginPath(); ctx.moveTo(left,y); ctx.lineTo(right,y); ctx.stroke()
                }
                ctx.textAlign = "left"; ctx.fillText("−10 s",left,height-1)
                ctx.textAlign = "center"; ctx.fillText("−5 s",(left+right)/2,height-1)
                ctx.textAlign = "right"; ctx.fillText("0 s",right,height-1)
                for (let axis=0; axis<3; ++axis) {
                    ctx.strokeStyle = card.axisColors[axis]; ctx.lineWidth = 1.7
                    ctx.beginPath()
                    let previous = NaN
                    for (const row of rows) {
                        if (row.time < start) continue
                        const value = row[card.field] ? row[card.field][axis] : undefined
                        if (typeof value !== "number" || !isFinite(value)) { previous=NaN; continue }
                        const x = left + (row.time-start)/10*(right-left)
                        if (!isFinite(previous) || row.time-previous > .18 || row.time < previous) ctx.moveTo(x,ypos(value))
                        else ctx.lineTo(x,ypos(value))
                        previous = row.time
                    }
                    ctx.stroke()
                }
            }
        }
    }
    onHistoryChanged: if (visible) plot.requestPaint()
    onAxisColorsChanged: if (visible) plot.requestPaint()
    onVisibleChanged: if (visible) plot.requestPaint()
}
