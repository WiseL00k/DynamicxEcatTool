#include <QtTest>
#include <chrono>

#include "Backend/Ethercat/ApplicationSession.h"
#include "Backend/Ethercat/BusSessionCoordinator.h"
#include "Backend/Imu/ImuController.h"
#include "Backend/Imu/ImuMailbox.h"

#include <QtEndian>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

using namespace Backend;
namespace {
soem_interface::BusScanResult imuScan()
{
    using namespace soem_interface;
    BusScanResult scan;
    scan.success = scan.mappingReady = scan.activePdoComplete = true;
    scan.slaveCount = 1;
    scan.expectedWorkingCounter = 3;
    scan.ioMapSize = 46;
    SlaveIdentitySnapshot id;
    id.position = 1;
    id.name = "IMU MPU6050";
    id.productCode = 0x000ab605;
    id.revision = 1;
    id.inputBits = 360;
    id.outputBits = 8;
    id.state = EC_STATE_PRE_OP;
    scan.slaves.push_back(id);
    const auto field = [&](PdoDirection direction, quint16 pdo, quint16 index,
                           quint8 sub, quint16 bits, quint32 offset) {
        ActivePdoEntry entry;
        entry.direction = direction;
        entry.slave = 1;
        entry.pdoIndex = pdo;
        entry.index = index;
        entry.subindex = sub;
        entry.bitLength = bits;
        entry.bitOffset = offset;
        scan.activePdos.push_back(entry);
    };
    field(PdoDirection::Rx, 0x1600, 0x6040, 0, 8, 0);
    field(PdoDirection::Tx, 0x1A00, 0x2002, 0, 32, 0);
    quint32 offset = 32;
    for (quint16 record = 0; record < 3; ++record) {
        const int count = record == 0 ? 4 : 3;
        for (quint8 sub = 1; sub <= count; ++sub, offset += 32)
            field(PdoDirection::Tx, 0x1A01 + record, 0x6000 + record, sub, 32, offset);
    }
    field(PdoDirection::Tx, 0x1A04, 0x6041, 0, 8, 352);
    return scan;
}

class ImuTestSession final : public ApplicationSession
{
public:
    soem_interface::BusScanResult scan = imuScan();
    bool wrongOnlineId = false;
    std::atomic<bool> noRangeObject{false}, rejectGyroWrite{false};
    std::atomic<int> starts{0}, writes{0}, lastPeriod{0};
    std::atomic<bool> lastDc{false};

    soem_interface::BusScanResult connectBus(const std::string&) override { return scan; }
    void disconnectBus() override { stop(); }
    soem_interface::DcStartResult start(const soem_interface::ApplicationRunOptions& options,
        soem_interface::PrepareOutputs, soem_interface::ConsumeInputs consume) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++starts;
        lastDc = options.dcEnabled;
        lastPeriod = int(options.cycleUs);
        inputs_ = std::move(consume);
        snapshot_ = {};
        snapshot_.operational = snapshot_.configured = true;
        snapshot_.actualCycleNs = snapshot_.cycleNs = 1000000;
        snapshot_.wkc = snapshot_.expectedWkc = 3;
        soem_interface::DcSlaveSnapshot slave;
        slave.address = 1;
        slave.hasDc = true;
        slave.sync0Requested = slave.sync0Verified = options.dcEnabled;
        slave.shutdownAttempted = slave.shutdownVerified = !options.dcEnabled;
        slave.state = EC_STATE_OPERATIONAL;
        snapshot_.slaves.push_back(slave);
        return {true, false, {}};
    }
    void requestStop() override {}
    void stop() override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        inputs_ = {};
        snapshot_.operational = false;
        snapshot_.finished = true;
    }
    soem_interface::DcTestSnapshot snapshot() const override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return snapshot_;
    }
    void send(float temperature, int wkc, quint8 status)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!inputs_) return;
        soem_interface::ApplicationCycle cycle;
        cycle.sequence = ++sequence_;
        cycle.hostTimeNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        cycle.workingCounter = wkc;
        cycle.expectedWorkingCounter = 3;
        cycle.slaves.push_back({1, {0}, std::vector<uint8_t>(45)});
        auto& image = cycle.slaves[0].inputs;
        const auto set = [&](int offset, float value) {
            quint32 word;
            std::memcpy(&word, &value, sizeof(word));
            qToLittleEndian(word, image.data() + offset);
        };
        set(0, temperature);
        set(4, 1.f);
        // Resting at +90 degrees roll puts gravity on the sensor's Y axis.
        set(24, 9.80665f);
        image[44] = status;
        inputs_(cycle);
        ++snapshot_.cycleCount;
        snapshot_.wkc = wkc;
    }
    soem_interface::SdoTransferResult readSdo(int, quint16 index, quint8 sub, int size, void* data) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        quint32 value;
        const std::array<quint32, 4> identity{3, 0, wrongOnlineId ? 0xab123u : 0xab605u, 1};
        if (index == 0x1018 && sub < identity.size() && size == 4) value = identity[sub];
        else if (index == 0x2005 && !noRangeObject && sub >= 1 && sub <= 2 && size == 2)
            value = ranges_[sub - 1];
        else if (index >= 0x2010 && index <= 0x2014 && sub == 0 && size == 4) {
            const std::array<quint32, 5> diagnostics{quint32(sequence_), UINT32_MAX, 2, 3, 49};
            value = diagnostics[index - 0x2010];
        } else if (index == 0x2004 && sub == 0 && size == 1) value = 6;
        else return {false, 0, 0, 0x06020000, "Object does not exist"};
        std::array<quint8, 4> bytes{};
        qToLittleEndian(value, bytes.data());
        std::memcpy(data, bytes.data(), size_t(size));
        return {true, 1, size, 0, {}};
    }
    soem_interface::SdoTransferResult writeSdo(int, quint16 index, quint8 sub,
                                               const std::vector<quint8>& bytes) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++writes;
        if (index != 0x2005 || sub < 1 || sub > 2 || bytes.size() != 2 ||
            noRangeObject || (sub == 2 && rejectGyroWrite))
            return {false, 0, 0, 0x06060000, "Hardware error"};
        ranges_[sub - 1] = qFromLittleEndian<quint16>(bytes.data());
        return {true, 1, 2, 0, {}};
    }
private:
    mutable std::mutex mutex_;
    soem_interface::ConsumeInputs inputs_;
    soem_interface::DcTestSnapshot snapshot_;
    quint64 sequence_ = 0;
    std::array<quint16, 2> ranges_{16, 2000};
};
}

class ImuControllerTests : public QObject
{
    Q_OBJECT
private slots:
    void onlineCaptureAndPartialRangeFailure()
    {
        BusSessionCoordinator coordinator;
        auto session = std::make_unique<ImuTestSession>();
        auto* device = session.get();
        ImuController imu(coordinator, std::move(session));
        imu.setNicName("test");
        imu.connectBus();
        QTRY_VERIFY(imu.connected() && !imu.busy());
        QCOMPARE(coordinator.mode(), BusSessionCoordinator::Mode::Imu);
        QCOMPARE(imu.accelRange(), 16);
        QCOMPARE(imu.gyroRange(), 2000);
        for (bool dc : {false, true}) {
            imu.start(1000, dc);
            QTRY_VERIFY(imu.running() && !imu.busy());
            QCOMPARE(device->lastPeriod.load(), 1000);
            QCOMPARE(device->lastDc.load(), dc);
            device->send(26.5f, 3, 5); // Valid measurement with a latched historical fault.
            QTRY_COMPARE(imu.sample().value("temperature").toDouble(), 26.5);
            QVERIFY(imu.sample().value("poseReady").toBool());
            const auto q = imu.sample().value("mahony").toList();
            QCOMPARE(q.size(), 4);
            QVERIFY(std::abs(q[0].toDouble() - std::sqrt(0.5)) < 1e-6);
            QVERIFY(std::abs(q[1].toDouble() - std::sqrt(0.5)) < 1e-6);
            const auto angles = imu.sample().value("mahonyEuler").toList();
            QCOMPARE(angles.size(), 3);
            QVERIFY(std::abs(angles[0].toDouble() - 90.0) < 1e-6);
            device->send(99.f, 1, 1);
            QTest::qWait(80);
            QCOMPARE(imu.sample().value("temperature").toDouble(), 26.5);
            if (!dc) {
                device->rejectGyroWrite = true;
                imu.applyRanges(4, 500);
                QTRY_VERIFY(!imu.busy() && imu.accelRange() == 4);
                QCOMPARE(imu.gyroRange(), 2000);
                QVERIFY(!imu.errorText().isEmpty());
                QVERIFY(imu.running());
                device->rejectGyroWrite = false;
                imu.applyRanges(4, 500);
                QTRY_VERIFY(!imu.busy() && imu.gyroRange() == 500);
            }
            imu.stop();
            QTRY_VERIFY(!imu.running() && !imu.busy());
            QVERIFY(imu.connected());
        }
        imu.disconnectBus();
        QTRY_COMPARE(coordinator.mode(), BusSessionCoordinator::Mode::Idle);
        QVERIFY(!imu.connected());
    }

    void rejectIdentityAndRecover()
    {
        BusSessionCoordinator coordinator;
        auto session = std::make_unique<ImuTestSession>();
        auto* device = session.get();
        device->wrongOnlineId = true;
        ImuController imu(coordinator, std::move(session));
        imu.setNicName("test");
        imu.connectBus();
        QTRY_VERIFY(!imu.busy() && !imu.errorText().isEmpty());
        QCOMPARE(coordinator.mode(), BusSessionCoordinator::Mode::Idle);
        QCOMPARE(device->starts.load(), 0);
        QCOMPARE(device->writes.load(), 0);
        device->wrongOnlineId = false;
        device->noRangeObject = true;
        imu.connectBus();
        QTRY_VERIFY(imu.connected() && imu.canStart());
        QCOMPARE(imu.accelRange(), 0);
        QCOMPARE(imu.gyroRange(), 0);
        imu.start(1000, false);
        QTRY_VERIFY(imu.running());
        imu.disconnectBus();
        QTRY_COMPARE(coordinator.mode(), BusSessionCoordinator::Mode::Idle);
    }

    void missingRangesAndUnavailableAge()
    {
        ImuTestSession device;
        QString error;
        bool unsupported = false;
        int accel = 0, gyro = 0;
        device.noRangeObject = true;
        QVERIFY(!imu::readRanges(device, accel, gyro, error, &unsupported));
        QVERIFY(unsupported);
        QVERIFY(!error.isEmpty());
        const auto values = imu::readDiagnostics(device, error);
        QVERIFY(error.isEmpty());
        QVERIFY(!values.contains("ageUs"));
        QCOMPARE(values.value("i2cErrors").toUInt(), 3u);
        QCOMPARE(values.value("maxLatencyUs").toUInt(), 49u);
    }
};
QTEST_GUILESS_MAIN(ImuControllerTests)
#include "ImuControllerTests.moc"
