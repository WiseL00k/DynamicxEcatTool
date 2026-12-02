pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import "../../qml/pages" as Pages
import "../../qml/theme" as Theme

TestCase {
    id: tests
    name: "ImuPage"
    when: windowShown
    width: 1280; height: 900; visible: true
    property var page
    property var controller
    property var session
    property var theme
    Component { id: fakeController; FakeImuController {} }
    Component { id: fakeSession; FakeSessionUi {} }
    Component { id: themeComponent; Theme.DesignTokens { themeMode: "light"; fontFamily: "Microsoft YaHei UI" } }
    Component { id: pageComponent; Pages.ImuPage {} }
    Component { id: captureComponent; ScreenshotCapture { outputDirectory: DcUiCaptureDirectory } }
    function init() {
        controller = createTemporaryObject(fakeController,tests)
        session = createTemporaryObject(fakeSession,tests)
        theme = createTemporaryObject(themeComponent,tests)
        page = createTemporaryObject(pageComponent,tests,{width:1024,height:620,controller:controller,theme:theme,sessionUi:session})
        verify(page !== null)
    }
    function child(name) {
        const item = findChild(page,name)
        verify(item !== null,name)
        return item
    }
    function cleanup() {
        if (page) page.destroy()
        page = null
        wait(0)
    }
    function test_connectAndAcquire() {
        session.sessionActive = true; session.sessionMode = "DC测试"
        verify(!child("imuConnectButton").enabled)
        session.sessionActive = false
        session.nicReady = false
        verify(!child("imuConnectButton").enabled)
        session.nicReady = true
        mouseClick(child("imuConnectButton"))
        mouseClick(child("imuStartButton"))
        compare(controller.lastStart,[1000,false])
        mouseClick(child("imuStartButton"))
        mouseClick(child("imuTab1"))
        mouseClick(child("imuDcSwitch"))
        mouseClick(child("imuStartButton"))
        compare(controller.lastStart,[1000,true])
        verify(!child("imuDcSwitch").enabled)
        mouseClick(child("imuConnectButton"))
        compare(controller.state,"idle")
    }
    function test_syncSwitchDragAndKeyboard() {
        mouseClick(child("imuTab1"))
        const toggle = child("imuDcSwitch")
        tryVerify(() => toggle.visible && toggle.width > toggle.indicator.width)
        const track = toggle.indicator
        const left = track.x + 10
        const right = track.x + track.width - 10
        const centerY = track.y + track.height / 2
        mouseDrag(toggle, left, centerY, right - left, 0)
        compare(page.dcEnabled, true)
        mouseDrag(toggle, right, centerY, left - right, 0)
        compare(page.dcEnabled, false)

        toggle.forceActiveFocus()
        keyClick(Qt.Key_Space)
        compare(page.dcEnabled, true)
        mouseClick(toggle, toggle.width - 2, centerY)
        compare(page.dcEnabled, false)
    }
    function test_rangeReadbackAndOnlineApply() {
        controller.connectBus(); controller.start(1000,false)
        mouseClick(child("imuTab1"))
        compare(child("imuAccelRange").currentIndex,2)
        verify(!child("imuApplyButton").enabled)
        child("imuAccelRange").activated(0); child("imuGyroRange").activated(3)
        compare(controller.accelRange,8)
        mouseClick(child("imuApplyButton"))
        compare(controller.lastApply,[2,2000])
        verify(child("imuRangeReadback").text.indexOf("2000") >= 0)
        mouseClick(child("imuReadButton")); compare(controller.readCalls,1)
        controller.rangeSupported = false
        verify(!child("imuAccelRange").enabled)
        verify(!child("imuApplyButton").enabled)
        controller.rangeSupported = true; controller.busy = true
        verify(!child("imuReadButton").enabled)
    }
    function test_attitudeSourcesAndHistory() {
        compare(child("imuEuler0_0").text,"—")
        compare(child("imuEuler3_0").text,"—")
        compare(child("accelerationValue0").text,"—")
        controller.start(1000,false); controller.populate()
        compare(child("imuEuler0_0").text,"16.5°")
        compare(child("accelerationValue0").text,"1.840")
        child("imuSource").activated(1)
        compare(page.selectedPose,controller.sample.ekf)
        child("imuSource").activated(2)
        compare(page.selectedPose,controller.sample.boardRelative)
        const source = child("imuSource")
        mouseClick(source)
        tryCompare(source.popup,"opened",true)
        const option = source.popup.contentItem.itemAtIndex(3)
        compare(option.text, "主机 Mahony")
        mouseClick(option)
        compare(source.currentIndex,3)
        compare(child("imuOrientation").orientation,controller.sample.mahony)
        verify(child("imuOrientation").ready)
        compare(child("imuEuler3_0").text,"16.7°")
        compare(child("imuEuler3_1").text,"-13.0°")
        compare(child("imuEuler3_2").text,"21.9°")
        const headingReset = child("imuZeroButton")
        verify(headingReset.enabled)
        compare(headingReset.variant, "secondary")
        verify(headingReset.background.border.width > 0)
        compare(headingReset.background.border.color, theme.borderStrong)
        mouseClick(headingReset); compare(controller.zeroCalls,1)
        controller.stop()
        verify(page.historical); verify(!headingReset.enabled)
        compare(child("imuEuler0_0").text,"16.5°")
        compare(child("imuEuler3_0").text,"16.7°")
        mouseClick(child("imuTab2"))
        compare(child("imuDcState").value,"—")
    }
    function test_realtimeLayout_data() {
        return [
            { tag: "wide", width: 1024, wide: true },
            { tag: "compact", width: 700, wide: false }
        ]
    }
    function test_realtimeLayout(data) {
        page.width = data.width
        tryCompare(page, "wideLayout", data.wide)
        const attitude = child("imuOrientation")
        const gyro = child("imuAngularVelocityTrend")
        const acceleration = child("imuAccelerationTrend")
        const telemetry = child("imuTelemetry")
        const notice = child("imuSingleSlaveNotice")
        verify(notice.visible)
        verify(notice.text.includes("总线只能连接一个 IMU 从站"))
        tryVerify(() => {
            const gyroStart = gyro.mapToItem(page, 0, 0)
            const accelerationStart = acceleration.mapToItem(page, 0, 0)
            const telemetryStart = telemetry.mapToItem(page, 0, 0)
            return gyro.height > 0 && acceleration.height > 0 && telemetry.height > 0
                && gyro.mapToItem(page, 0, gyro.height).y < accelerationStart.y
                && acceleration.mapToItem(page, 0, acceleration.height).y < telemetryStart.y
                && gyroStart.x === accelerationStart.x && gyroStart.x === telemetryStart.x
        })
        if (data.wide) {
            tryVerify(() => attitude.height > 250
                && attitude.mapToItem(page, attitude.width, 0).x < gyro.mapToItem(page, 0, 0).x)
            page.height = 582
            const lastAngle = child("imuEuler3_2")
            tryVerify(() => lastAngle.mapToItem(page, 0, lastAngle.height).y <= page.height)
        } else {
            const gyroStart = gyro.mapToItem(page, 0, 0)
            const poseBottom = attitude.mapToItem(page, 0, attitude.height)
            const gyroRight = gyro.mapToItem(page, gyro.width, 0).x
            verify(gyroStart.y > poseBottom.y)
            const headingReset = child("imuZeroButton")
            verify(gyroStart.y > headingReset.mapToItem(page, 0, headingReset.height).y)
            verify(gyroStart.x <= poseBottom.x)
            verify(gyroRight >= attitude.mapToItem(page, attitude.width, 0).x)
        }
    }
    function test_captureLayouts() {
        if (!DcUiCaptureEnabled) skip("Set DC_UI_CAPTURE_SCREENSHOTS=1 to capture layouts")
        controller.connectBus(); controller.start(1000,true); controller.populate()
        const capture = createTemporaryObject(captureComponent,tests)
        for (const dark of [false,true]) for (const width of [700,868,1116]) {
            theme.themeMode = dark ? "dark" : "light"
            page.width=width; page.height=582
            for (const tab of [0,1,2]) {
                page.dcEnabled = tab !== 1 || dark
                if (tab === 1)
                    controller.stop()
                else
                    controller.start(1000, true)
                page.viewIndex=tab; wait(220)
                const revision = capture.revision+1
                capture.save(page,"imu-"+(dark ? "dark":"light")+"-"+width+"-"+tab+"-"+DcUiCaptureScale)
                tryCompare(capture,"revision",revision,3000)
                verify(capture.lastSuccess,capture.lastPath)
            }
        }
    }
}
