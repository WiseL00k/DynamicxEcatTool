import QtQuick

QtObject {
    property string state: "idle"
    property bool active: state !== "idle"
    property bool busy: false
    property bool connected: state === "preop" || state === "running"
    property bool running: state === "running"
    property bool canStart: state === "preop"
    property bool rangeSupported: true
    property string statusText: running ? "OP 采集中" : connected ? "PRE-OP" : "未连接"
    property string errorText: ""
    property int accelRange: 0
    property int gyroRange: 0
    property var sample: ({})
    property var diagnostics: ({})
    property var history: []
    property var lastStart: []
    property var lastApply: []
    property int readCalls: 0
    property int zeroCalls: 0
    function connectBus() { state = "preop"; accelRange = 8; gyroRange = 1000 }
    function disconnectBus() { state = "idle"; accelRange = gyroRange = 0 }
    function start(cycle, dc) { lastStart = [cycle,dc]; state = "running" }
    function stop() { state = "preop" }
    function zeroReference() { zeroCalls++ }
    function applyRanges(accel,gyro) { lastApply = [accel,gyro]; accelRange = accel; gyroRange = gyro }
    function readConfiguration() { readCalls++ }
    function populate() {
        sample = {status:1, valid:true, temperature:26.83,
            acceleration:[1.84,-3.43,8.99],angularVelocity:[0.11,0.35,-0.27],
            orientation:[.961,.155,-.076,.215],boardRelative:[.961,.155,-.076,.215],
            complementary:[.96,.165,-.082,.212],ekf:[.96,.16,-.08,.211],mahony:[.962,.16,-.083,.207],
            complementaryEuler:[16.5,-13.3,22.1],ekfEuler:[16.2,-13.1,21.8],boardEuler:[16.0,-12.8,22.3],
            mahonyEuler:[16.7,-13.0,21.9],
            poseReady:true,boardReady:true,historical:false}
        diagnostics = {wkc:3, expectedWkc:3, receivedHz:998, sensorHz:999, dcEnabled:true,dcVerified:true}
        const data = []
        for (let i=0; i<300; ++i) {
            const t = i/30
            data.push({time:t,acceleration:[Math.sin(t*1.7)*2,Math.cos(t*2.3)*4,8.8+Math.sin(t*2)*1.4],
                angularVelocity:[Math.sin(t*2)*.13,Math.cos(t*1.6)*.4,-.2+Math.sin(t)*.3]})
        }
        history = data
    }
}
