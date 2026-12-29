pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Rectangle {
    id: page
    required property var controller
    required property var sessionUi
    required property var theme
    color: theme.pageBackground
    property int viewIndex: 0
    property int sourceIndex: 0
    property bool dcEnabled: false
    property int accelDraft: -1
    property int gyroDraft: -1
    readonly property var accelRanges: [2, 4, 8, 16]
    readonly property var gyroRanges: [250, 500, 1000, 2000]
    readonly property var sources: [
        { label: qsTr("互补滤波"), pose: "complementary", euler: "complementaryEuler", ready: "poseReady" },
        { label: qsTr("主机 EKF"), pose: "ekf", euler: "ekfEuler", ready: "poseReady" },
        { label: qsTr("板载融合"), pose: "boardRelative", euler: "boardEuler", ready: "boardReady" },
        { label: qsTr("主机 Mahony"), pose: "mahony", euler: "mahonyEuler", ready: "poseReady" }
    ]
    readonly property var sample: visible && controller ? controller.sample : ({})
    readonly property var diagnostics: visible && controller ? controller.diagnostics : ({})
    readonly property var traces: visible && viewIndex === 0 && controller ? controller.history : []
    readonly property int confirmedAccel: controller ? controller.accelRange : 0
    readonly property int confirmedGyro: controller ? controller.gyroRange : 0
    readonly property bool connected: controller ? controller.connected : false
    readonly property bool running: controller ? controller.running : false
    readonly property bool busy: controller ? controller.busy : false
    readonly property bool occupied: sessionUi && sessionUi.sessionActive && sessionUi.modeKey !== "imu"
    readonly property bool editable: connected && !busy && controller.rangeSupported
    readonly property bool hasSample: sample.status !== undefined
    readonly property bool live: running && sample.valid === true && !sample.historical
    readonly property bool historical: sample.historical === true || (hasSample && !running)
    readonly property bool wideLayout: workspace.width >= 730
    readonly property var selectedSource: sources[sourceIndex]
    readonly property var selectedPose: sample[selectedSource.pose] || []
    readonly property bool selectedReady: sample[selectedSource.ready] === true && selectedPose.length === 4
    onConfirmedAccelChanged: accelDraft = accelRanges.indexOf(confirmedAccel)
    onConfirmedGyroChanged: gyroDraft = gyroRanges.indexOf(confirmedGyro)
    onViewIndexChanged: workspace.contentY = 0

    function decimal(value, places) {
        return typeof value === "number" && isFinite(value) ? value.toFixed(places) : "—"
    }
    function rawStatus() {
        if (!hasSample) return "—"
        const status = Number(sample.status)
        const flags = []
        if (status & 1) flags.push(qsTr("有效"))
        if (status & 2) flags.push(qsTr("陈旧"))
        if (status & 4) flags.push(qsTr("故障"))
        if (status & 8) flags.push(qsTr("收敛中"))
        return "0x" + status.toString(16).toUpperCase().padStart(2,"0") + (flags.length ? " · " + flags.join(" / ") : "")
    }
    function rate(key) {
        return diagnostics[key] === undefined ? "—" : decimal(diagnostics[key], 0) + " Hz"
    }
    function diagnostic(key, suffix) {
        return diagnostics[key] === undefined ? "—" : String(diagnostics[key]) + (suffix || "")
    }
    function resetDrafts() {
        accelDraft = accelRanges.indexOf(confirmedAccel)
        gyroDraft = gyroRanges.indexOf(confirmedGyro)
    }

    component Heading: Text {
        color: page.theme.textPrimary; font.pixelSize: page.theme.fontSubtitle; font.weight: Font.DemiBold
    }
    component Caption: Text {
        color: page.theme.textSecondary; font.pixelSize: page.theme.fontBodySmall
    }
    component DataRow: RowLayout {
        id: dataRow
        required property string label
        required property string value
        Layout.fillWidth: true
        Caption { text: dataRow.label }
        Item { Layout.fillWidth: true }
        Text {
            text: dataRow.value; color: page.theme.textPrimary; font.pixelSize: page.theme.fontBody
            horizontalAlignment: Text.AlignRight; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere
        }
    }
    component TelemetryMetric: ColumnLayout {
        id: metric
        required property string label
        required property string value
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.alignment: Qt.AlignTop
        spacing: page.theme.space2
        Caption { text: metric.label }
        Text {
            Layout.fillWidth: true
            text: metric.value
            color: page.theme.textPrimary
            font.pixelSize: page.theme.fontBody
            wrapMode: Text.Wrap
        }
    }
    component ViewGrid: GridLayout {
        id: grid
        transform: Translate { id: offset }
        onVisibleChanged: if (visible) reveal.restart()
        ParallelAnimation {
            id: reveal
            NumberAnimation { target: grid; property: "opacity"; from: 0.4; to: 1; duration: page.theme.animationNormal }
            NumberAnimation { target: offset; property: "y"; from: 6; to: 0; duration: page.theme.animationNormal; easing.type: Easing.OutCubic }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: page.theme.space8
        PanelCard {
            theme: page.theme; Layout.fillWidth: true; padding: page.theme.space10
            RowLayout {
                anchors.fill: parent
                spacing: page.theme.space8
                StatusBadge {
                    objectName: "imuSessionStatus"; theme: page.theme
                    text: page.occupied ? qsTr("总线已占用") : page.controller ? page.controller.statusText : qsTr("不可用")
                    tone: page.occupied ? "warning" : page.controller && page.controller.state === "faulted" ? "danger"
                            : page.busy ? "warning" : page.running ? "success" : page.connected ? "info" : "neutral"
                }
                Caption {
                    objectName: "imuSingleSlaveNotice"
                    Layout.fillWidth: true
                    text: qsTr("总线只能连接一个 IMU 从站（MPU6050）")
                    wrapMode: Text.Wrap
                }
                AppButton {
                    objectName: "imuConnectButton"; theme: page.theme
                    text: !page.controller || !page.controller.active ? qsTr("连接")
                        : page.controller.state === "connecting" ? qsTr("取消连接") : qsTr("断开")
                    actionEnabled: page.controller && (page.controller.active ? page.controller.state !== "disconnecting"
                        : !page.busy && !page.occupied && page.sessionUi && page.sessionUi.nicReady)
                    onClicked: page.controller.active ? page.controller.disconnectBus() : page.controller.connectBus()
                }
                AppButton {
                    objectName: "imuStartButton"; theme: page.theme
                    text: page.controller && page.controller.state === "starting" ? qsTr("取消启动") : page.running ? qsTr("停止采集") : qsTr("开始采集")
                    variant: page.running ? "danger" : "primary"
                    actionEnabled: page.controller && (page.running || page.controller.state === "starting" || (!page.busy && page.controller.canStart))
                    onClicked: page.running || page.controller.state === "starting" ? page.controller.stop() : page.controller.start(1000,page.dcEnabled)
                }
            }
        }
        Rectangle {
            visible: page.controller && page.controller.errorText.length > 0
            Layout.fillWidth: true; implicitHeight: errorText.implicitHeight + 12; radius: page.theme.radiusSmall
            color: page.theme.dangerBackground
            Text {
                id: errorText; objectName: "imuErrorText"
                anchors.verticalCenter: parent.verticalCenter; x: 10; width: parent.width-20
                color: page.theme.dangerText; wrapMode: Text.Wrap; text: page.controller ? page.controller.errorText : ""
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: page.theme.space4
            Repeater {
                model: [qsTr("实时监视"),qsTr("量程与同步"),qsTr("诊断")]
                delegate: AppButton {
                    required property int index
                    required property string modelData
                    objectName: "imuTab" + index
                    text: modelData; theme: page.theme; implicitHeight: page.theme.controlHeightSmall
                    variant: page.viewIndex === index ? "primary" : "ghost"
                    onClicked: page.viewIndex = index
                }
            }
            Item { Layout.fillWidth: true }
            Caption {
                visible: page.width >= 620
                text: qsTr("1 kHz 周期") + "  ·  " + (page.dcEnabled ? "DC SYNC0" : "FreeRun")
            }
        }
        Flickable {
            id: workspace; objectName: "imuWorkspace"
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true; boundsBehavior: Flickable.StopAtBounds; flickableDirection: Flickable.VerticalFlick
            contentWidth: width
            contentHeight: page.viewIndex === 0 ? overview.implicitHeight : page.viewIndex === 1 ? settings.implicitHeight : details.implicitHeight
            ScrollBar.vertical: ScrollBar {}
            ViewGrid {
                id: overview
                visible: page.viewIndex === 0
                width: parent.width-10
                columns: page.wideLayout ? 2 : 1
                columnSpacing: page.theme.space8; rowSpacing: page.theme.space8
                ColumnLayout {
                    Layout.fillWidth: true; Layout.preferredWidth: 3; Layout.minimumWidth: 0
                    Layout.alignment: Qt.AlignTop
                    spacing: page.theme.space8
                    PanelCard {
                        theme: page.theme; Layout.fillWidth: true; padding: page.theme.space12
                        Layout.minimumWidth: 0
                        Layout.preferredHeight: page.wideLayout
                            ? Math.max(270, Math.min(480, workspace.height - comparison.implicitHeight - page.theme.space8))
                            : 322
                        ColumnLayout {
                            anchors.fill: parent; spacing: page.theme.space8
                            RowLayout {
                                Layout.fillWidth: true
                                Heading { text: qsTr("传感器姿态") }
                                Item { Layout.fillWidth: true }
                                AppComboBox {
                                    objectName: "imuSource"; theme: page.theme; model: page.sources.map(source => source.label)
                                    Accessible.name: qsTr("姿态显示来源")
                                    currentIndex: page.sourceIndex; onActivated: index => page.sourceIndex = index
                                    implicitHeight: page.theme.controlHeightSmall
                                }
                            }
                            ImuOrientation {
                                objectName: "imuOrientation"; theme: page.theme
                                Layout.fillWidth: true; Layout.fillHeight: true
                                orientation: page.selectedPose; ready: page.selectedReady; live: page.live
                                hasSample: page.hasSample; sourceKey: page.sourceIndex
                                StatusBadge {
                                    anchors.top: parent.top; anchors.left: parent.left; anchors.margins: 6
                                    theme: page.theme; compact: true
                                    text: page.historical ? qsTr("历史快照") : !page.hasSample ? qsTr("等待采样")
                                         : !page.live ? qsTr("数据无效") : !page.selectedReady ? qsTr("等待姿态") : qsTr("实时")
                                    tone: page.historical || !page.hasSample ? "neutral" : !page.live || !page.selectedReady ? "warning" : "success"
                                }
                            }
                        }
                    }
                    PanelCard {
                        id: comparison
                        theme: page.theme; Layout.fillWidth: true; padding: page.theme.space8
                        Layout.minimumWidth: 0
                        ColumnLayout {
                            anchors.fill: parent; spacing: page.theme.space2
                            RowLayout {
                                Heading { text: qsTr("姿态对照") }
                                Item { Layout.fillWidth: true }
                                AppButton {
                                    objectName: "imuZeroButton"; theme: page.theme; variant: "secondary"
                                    implicitHeight: page.theme.controlHeightSmall; text: qsTr("航向归零")
                                    actionEnabled: page.live && page.sample.poseReady
                                    onClicked: page.controller.zeroReference()
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Caption { Layout.fillWidth: true; Layout.preferredWidth: 72; text: qsTr("来源") }
                                Repeater {
                                    model: [qsTr("横滚"),qsTr("俯仰"),qsTr("相对航向")]
                                    delegate: Caption {
                                        required property string modelData
                                        Layout.fillWidth: true; Layout.preferredWidth: 52
                                        text: modelData; horizontalAlignment: Text.AlignRight
                                    }
                                }
                            }
                            Repeater {
                                model: page.sources
                                delegate: Rectangle {
                                    id: poseRow
                                    required property int index
                                    required property var modelData
                                    readonly property var angles: page.sample[modelData.euler] || []
                                    readonly property bool ready: page.sample[modelData.ready] === true && angles.length === 3
                                    Layout.fillWidth: true; implicitHeight: 24
                                    color: index === page.sourceIndex ? page.theme.selectedBackground : page.theme.surfaceMuted
                                    radius: page.theme.radiusSmall
                                    Behavior on color { ColorAnimation { duration: page.theme.animationNormal } }
                                    RowLayout {
                                        anchors.fill: parent; anchors.margins: 4
                                        Text {
                                            Layout.fillWidth: true; Layout.preferredWidth: 72; text: poseRow.modelData.label
                                            color: poseRow.index === page.sourceIndex ? page.theme.accentText : page.theme.textSecondary
                                            font.pixelSize: page.theme.fontBodySmall; font.weight: Font.DemiBold
                                        }
                                        Repeater {
                                            model: 3
                                            delegate: Text {
                                                required property int index
                                                objectName: "imuEuler" + poseRow.index + "_" + index
                                                Layout.fillWidth: true; Layout.preferredWidth: 52; horizontalAlignment: Text.AlignRight
                                                text: poseRow.ready ? page.decimal(poseRow.angles[index],1)+"°" : "—"
                                                font.features: { "tnum": 1 }
                                                color: page.theme.textPrimary; font.pixelSize: page.theme.fontBody
                                            }
                                        }
                                    }
                                }
                            }
                            Caption { text: qsTr("横滚、俯仰以重力为参考。相对航向会随时间漂移。"); Layout.fillWidth: true; wrapMode: Text.Wrap }
                        }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.preferredWidth: 2; Layout.minimumWidth: 0
                    Layout.alignment: Qt.AlignTop
                    spacing: page.theme.space8
                    ImuTrend {
                        objectName: "imuAngularVelocityTrend"
                        theme: page.theme; title: qsTr("角速度"); unit: "rad/s"; field: "angularVelocity"
                        Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredHeight: 168
                        values: page.sample.angularVelocity || []; history: page.traces; showingHistory: page.historical
                    }
                    ImuTrend {
                        objectName: "imuAccelerationTrend"
                        theme: page.theme; title: qsTr("加速度"); unit: "m/s²"; field: "acceleration"
                        Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredHeight: 168
                        values: page.sample.acceleration || []; history: page.traces; showingHistory: page.historical
                    }
                    PanelCard {
                        objectName: "imuTelemetry"
                        Layout.fillWidth: true; Layout.minimumWidth: 0
                        theme: page.theme; padding: page.theme.space12
                        GridLayout {
                            anchors.fill: parent
                            columns: 2
                            columnSpacing: page.theme.space12; rowSpacing: page.theme.space8
                            TelemetryMetric {
                                label: qsTr("温度")
                                value: page.hasSample ? page.decimal(page.sample.temperature, 2) + " °C" : "—"
                            }
                            TelemetryMetric { label: qsTr("固件状态"); value: page.rawStatus() }
                            TelemetryMetric { label: qsTr("PDO 接收"); value: page.rate("receivedHz") }
                            TelemetryMetric { label: qsTr("传感器更新"); value: page.rate("sensorHz") }
                        }
                    }
                }
            }
            ViewGrid {
                id: settings; visible: page.viewIndex === 1; width: parent.width-10
                columns: page.wideLayout ? 2 : 1; columnSpacing: page.theme.space8; rowSpacing: page.theme.space8
                PanelCard {
                    theme: page.theme; Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.alignment: Qt.AlignTop
                    ColumnLayout {
                        anchors.fill: parent; spacing: page.theme.space12
                        Heading { text: qsTr("传感器量程") }
                        GridLayout {
                            Layout.fillWidth: true; columns: 2; columnSpacing: 16
                            Caption { text: qsTr("加速度") }
                            AppComboBox {
                                objectName: "imuAccelRange"; theme: page.theme; Layout.fillWidth: true
                                model: page.accelRanges.map(v => "±"+v+" g"); currentIndex: page.accelDraft; enabled: page.editable
                                displayText: currentIndex < 0 ? qsTr("未读取") : currentText
                                onActivated: index => page.accelDraft = index
                            }
                            Caption { text: qsTr("角速度") }
                            AppComboBox {
                                objectName: "imuGyroRange"; theme: page.theme; Layout.fillWidth: true
                                model: page.gyroRanges.map(v => "±"+v+" °/s"); currentIndex: page.gyroDraft; enabled: page.editable
                                displayText: currentIndex < 0 ? qsTr("未读取") : currentText
                                onActivated: index => page.gyroDraft = index
                            }
                        }
                        Caption {
                            objectName: "imuRangeReadback"; Layout.fillWidth: true; wrapMode: Text.Wrap
                            text: !page.connected ? qsTr("连接后读取当前量程。") : !page.controller.rangeSupported ? qsTr("从站未提供量程配置。")
                                : qsTr("设备回读  %1  /  %2").arg(page.confirmedAccel ? "±"+page.confirmedAccel+" g" : "—").arg(page.confirmedGyro ? "±"+page.confirmedGyro+" °/s" : "—")
                        }
                        RowLayout {
                            AppButton {
                                objectName: "imuReadButton"; theme: page.theme; text: qsTr("读取量程"); actionEnabled: page.editable
                                onClicked: { page.resetDrafts(); page.controller.readConfiguration() }
                            }
                            AppButton {
                                objectName: "imuApplyButton"; theme: page.theme; variant: "primary"; text: qsTr("应用量程")
                                actionEnabled: page.editable && page.accelDraft >= 0 && page.gyroDraft >= 0
                                    && (page.accelRanges[page.accelDraft] !== page.confirmedAccel || page.gyroRanges[page.gyroDraft] !== page.confirmedGyro)
                                onClicked: page.controller.applyRanges(page.accelRanges[page.accelDraft],page.gyroRanges[page.gyroDraft])
                            }
                        }
                    }
                }
                PanelCard {
                    theme: page.theme; Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.alignment: Qt.AlignTop
                    ColumnLayout {
                        anchors.fill: parent; spacing: page.theme.space12
                        Heading { text: qsTr("时钟与同步") }
                        DataRow { label: qsTr("EtherCAT 周期"); value: "1 ms  /  1 kHz" }
                        DataRow { label: qsTr("目标传感器采样率"); value: "1 kHz" }
                        AppSwitch {
                            objectName: "imuDcSwitch"; theme: page.theme; text: qsTr("启用 DC SYNC0")
                            checked: page.dcEnabled; enabled: !page.running && !page.busy
                            onToggled: page.dcEnabled = checked
                        }
                        Caption {
                            Layout.fillWidth: true; wrapMode: Text.Wrap
                            text: page.dcEnabled ? qsTr("采集使用 1 ms SYNC0，启动后可在诊断中查看同步状态。") : qsTr("FreeRun 模式由主站每 1 ms 交换一次过程数据。")
                        }
                    }
                }
            }
            ViewGrid {
                id: details; visible: page.viewIndex === 2; width: parent.width-10
                columns: page.wideLayout ? 2 : 1; rowSpacing: page.theme.space8; columnSpacing: page.theme.space8
                PanelCard {
                    theme: page.theme; Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.alignment: Qt.AlignTop
                    ColumnLayout {
                        anchors.fill: parent; spacing: page.theme.space10
                        Heading { text: qsTr("总线与同步") }
                        DataRow { label: qsTr("PDO 接收频率"); value: page.rate("receivedHz") }
                        DataRow { label: qsTr("实际总线周期"); value: page.diagnostics.actualCycleUs === undefined ? "—" : page.decimal(page.diagnostics.actualCycleUs,1) + " μs" }
                        DataRow { label: qsTr("WKC / 期望"); value: page.diagnostic("wkc")+" / "+page.diagnostic("expectedWkc") }
                        DataRow { label: qsTr("WKC 异常 / 错过周期"); value: page.diagnostic("wkcErrors")+" / "+page.diagnostic("missedCycles") }
                        DataRow { label: qsTr("接收队列丢弃"); value: page.diagnostic("queueDrops") }
                        DataRow {
                            objectName: "imuDcState"; label: qsTr("实际同步状态")
                            value: !page.running || page.diagnostics.dcEnabled === undefined ? "—" : !page.diagnostics.dcEnabled ? "FreeRun" : page.diagnostics.dcVerified ? qsTr("SYNC0 已验证") : qsTr("SYNC0 未确认")
                        }
                        DataRow { label: qsTr("DC 相位误差"); value: page.running && page.diagnostics.dcEnabled ? page.diagnostic("phaseErrorNs"," ns") : "—" }
                    }
                }
                PanelCard {
                    theme: page.theme; Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.alignment: Qt.AlignTop
                    ColumnLayout {
                        anchors.fill: parent; spacing: page.theme.space10
                        Heading { text: qsTr("传感器与 PDO") }
                        DataRow { label: qsTr("传感器更新频率"); value: page.rate("sensorHz") }
                        DataRow { label: qsTr("样本序号"); value: page.diagnostic("sequence") }
                        DataRow { label: qsTr("距数据就绪"); value: page.diagnostic("ageUs"," μs") }
                        DataRow { label: qsTr("丢样 / I²C 错误"); value: page.diagnostic("droppedSamples")+" / "+page.diagnostic("i2cErrors") }
                        DataRow { label: qsTr("最大发布延迟"); value: page.diagnostic("maxLatencyUs"," μs") }
                        DataRow {
                            visible: !!page.diagnostics.sdoError; label: qsTr("SDO 诊断")
                            value: page.diagnostics.sdoError || ""
                        }
                        DataRow { label: qsTr("温度 / 状态"); value: page.decimal(page.sample.temperature,2)+" °C / "+page.rawStatus() }
                        DataRow {
                            label: qsTr("板载原始四元数") + " (w, x, y, z)"
                            value: page.sample.orientation && page.sample.orientation.length === 4 ? Array.from(page.sample.orientation, n => page.decimal(n,3)).join("   ") : "—"
                        }
                    }
                }
            }
        }
    }
}
