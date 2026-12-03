#include "Backend/Imu/ImuFusion.h"
#include <QtTest>
#include "SOEM_interface/EcatMasterBus.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

using namespace Backend::imu;

namespace {

constexpr double Pi = 3.14159265358979323846;
constexpr double Gravity = 9.80665;
constexpr std::int64_t Millisecond = 1'000'000;

soem_interface::BusScanResult scanFixture()
{
    using namespace soem_interface;
    BusScanResult scan;
    scan.success = scan.mappingReady = scan.activePdoComplete = true;
    scan.slaveCount = 1;
    auto& slave = scan.slaves.emplace_back();
    slave.position = 1;
    slave.productCode = 0xab605;
    slave.revision = 1;
    slave.outputBits = 8;
    slave.inputBits = 360;
    auto append = [&](PdoDirection direction, int pdo, int index, int sub, int bits, int offset) {
        auto& entry = scan.activePdos.emplace_back();
        entry.slave = 1;
        entry.direction = direction;
        entry.pdoIndex = pdo;
        entry.index = index;
        entry.subindex = sub;
        entry.bitLength = bits;
        entry.bitOffset = offset;
    };
    append(PdoDirection::Rx, 0x1600, 0x6040, 0, 8, 0);
    append(PdoDirection::Tx, 0x1a00, 0x2002, 0, 32, 0);
    int offset = 32;
    for (int group = 0; group < 3; ++group) {
        const int components = group == 0 ? 4 : 3;
        for (int sub = 1; sub <= components; ++sub, offset += 32)
            append(PdoDirection::Tx, 0x1a01 + group, 0x6000 + group, sub, 32, offset);
    }
    append(PdoDirection::Tx, 0x1a04, 0x6041, 0, 8, 352);
    return scan;
}

ImuSample level()
{
    ImuSample sample;
    sample.acceleration = {0, 0, Gravity};
    sample.orientation = {1, 0, 0, 0};
    sample.status = Valid;
    return sample;
}

void writeFloat(std::vector<std::uint8_t>& bytes, unsigned offset, float value)
{
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    for (unsigned i = 0; i < 4; ++i) bytes[offset + i] = std::uint8_t(bits >> (8 * i));
}

bool isClose(double value, double expected, double tolerance = 0.02)
{
    return std::abs(value - expected) <= tolerance;
}

} // namespace

class ImuMathTests : public QObject {
    Q_OBJECT
private slots:
    void identityAndLayout()
    {
        std::string error;
        auto scan = scanFixture();
        std::reverse(scan.activePdos.begin(), scan.activePdos.end());
        QVERIFY(validateScan(scan, error));
        scan.slaveCount = 2;
        QVERIFY(!validateScan(scan, error));
        scan = scanFixture();
        scan.slaves.front().productCode = 0xab123;
        QVERIFY(!validateScan(scan, error));
        scan = scanFixture();
        std::swap(scan.activePdos[2].bitOffset, scan.activePdos[3].bitOffset);
        QVERIFY(!validateScan(scan, error));
        QVERIFY(error.find("0x6000:1") != std::string::npos);
        QVERIFY(error.find("0x6000:2") != std::string::npos);
        scan = scanFixture();
        scan.slaves[0].inputBits = 352;
        QVERIFY(!validateScan(scan, error));
        scan = scanFixture();
        scan.activePdos[2] = scan.activePdos[3]; // same byte count, missing W
        QVERIFY(!validateScan(scan, error));
        scan = scanFixture();
        scan.activePdoComplete = false;
        QVERIFY(!validateScan(scan, error));
        QVERIFY(validAccelRange(2) && validAccelRange(4) && validAccelRange(8) && validAccelRange(16));
        QVERIFY(validGyroRange(250) && validGyroRange(500) && validGyroRange(1000) && validGyroRange(2000));
        QVERIFY(!validAccelRange(3) && !validGyroRange(0));
    }

    void packedFrame()
    {
        std::vector<std::uint8_t> bytes(45);
        const float values[]{-12.5f, 0.5f, -0.5f, 0.5f, -0.5f, -1.5f, 2.75f, 9.5f, -0.125f, 1.25f, -2.5f};
        for (int i = 0; i < 11; ++i) writeFloat(bytes, 4 * i, values[i]);
        bytes[44] = Valid | Converging | Fault;
        ImuSample sample;
        QVERIFY(decode(bytes, sample));
        QCOMPARE(sample.status, bytes[44]);
        QCOMPARE(sample.temperature, -12.5);
        QCOMPARE(sample.orientation, (Quaternion{0.5, -0.5, 0.5, -0.5}));
        QCOMPARE(sample.acceleration, (Vec3{-1.5, 2.75, 9.5}));
        QCOMPARE(sample.angularVelocity, (Vec3{-0.125, 1.25, -2.5}));
        QVERIFY(sample.usable() && sample.boardOrientationValid());
        bytes[44] = Valid | Stale;
        QVERIFY(decode(bytes, sample));
        QVERIFY(!sample.usable());
        bytes[44] = Valid;
        writeFloat(bytes, 4, std::numeric_limits<float>::quiet_NaN());
        QVERIFY(decode(bytes, sample));
        QVERIFY(sample.usable() && !sample.boardOrientationValid());
        writeFloat(bytes, 20, std::numeric_limits<float>::infinity());
        QVERIFY(!decode(bytes, sample));
        QVERIFY(!decode(bytes.data(), 44, sample));
        QVERIFY(!decode(bytes.data(), 46, sample));
    }

    void tiltFromGravityAndRelativeHeading()
    {
        ImuSample sample = level();
        const double roll = 30 * Pi / 180, pitch = -20 * Pi / 180;
        sample.acceleration = { -Gravity * std::sin(pitch), Gravity * std::cos(pitch) * std::sin(roll),
                                Gravity * std::cos(pitch) * std::cos(roll) };
        // The board has an arbitrary initial heading. Hosts initialize entirely from gravity.
        sample.orientation = {std::cos(Pi/4), 0, 0, std::sin(Pi/4)};
        ImuFusion fusion;
        fusion.update(sample, 0);
        QVERIFY(fusion.ready() && fusion.boardReady());
        for (auto q : {fusion.complementary(), fusion.ekf(), fusion.mahony()}) {
            const auto angles = eulerDegrees(q);
            QVERIFY(isClose(angles[0], 30) && isClose(angles[1], -20) && isClose(angles[2], 0));
        }
        QVERIFY(isClose(eulerDegrees(fusion.boardRelative())[2], 0));
        fusion.zeroReference();
        QVERIFY(isClose(eulerDegrees(fusion.ekf())[0], 30));
    }

    void integrateAtActualTimeAndZeroYaw()
    {
        ImuSample sample = level();
        ImuFusion fusion;
        fusion.update(sample, 0);
        sample.angularVelocity[2] = Pi / 2;
        std::int64_t time = 0;
        for (int i = 1; i <= 1000; ++i) {
            time += i % 2 == 0 ? 1'400'000 : 600'000;
            const double halfAngle = time * 1e-9 * Pi / 4;
            sample.orientation = {std::cos(halfAngle), 0, 0, std::sin(halfAngle)};
            fusion.update(sample, time);
        }
        for (auto q : {fusion.complementary(), fusion.ekf(), fusion.mahony(), fusion.boardRelative()})
            QVERIFY(isClose(eulerDegrees(q)[2], 90));
        fusion.zeroReference();
        for (auto q : {fusion.complementary(), fusion.ekf(), fusion.mahony(), fusion.boardRelative()})
            QVERIFY(isClose(eulerDegrees(q)[2], 0));
        fusion.update(sample, time + Millisecond);
        QVERIFY(isClose(eulerDegrees(fusion.ekf())[2], 0.09));
        QVERIFY(isClose(eulerDegrees(fusion.mahony())[2], 0.09));
    }

    void dynamicAccelerationAndMissingSamples()
    {
        ImuSample sample = level();
        ImuFusion fusion;
        fusion.update(sample, 0);
        sample.acceleration = {Gravity, 0, Gravity};
        for (int i = 1; i <= 300; ++i) fusion.update(sample, i * Millisecond);
        QVERIFY(isClose(eulerDegrees(fusion.ekf())[1], 0));
        QVERIFY(isClose(eulerDegrees(fusion.complementary())[1], 0));
        QVERIFY(isClose(eulerDegrees(fusion.mahony())[1], 0));
        sample.angularVelocity = {Pi, 0, 0};
        sample.status = Stale;
        fusion.update(sample, 301 * Millisecond);
        QVERIFY(!fusion.boardReady());
        sample.status = Valid | Fault;
        fusion.update(sample, 310 * Millisecond);
        QVERIFY(isClose(eulerDegrees(fusion.ekf())[0], 0)); // no integration over the stale interval
        fusion.update(sample, 311 * Millisecond);
        QVERIFY(isClose(eulerDegrees(fusion.complementary())[0], 0.18));
        fusion.update(sample, 311 * Millisecond);
        QVERIFY(isClose(eulerDegrees(fusion.ekf())[0], 0.18)); // duplicate time
        QVERIFY(isClose(eulerDegrees(fusion.mahony())[0], 0.18));
        fusion.update(sample, 400 * Millisecond);
        QVERIFY(!fusion.ready()); // gap + high acceleration, wait for gravity
        sample = level();
        fusion.update(sample, 401 * Millisecond);
        QVERIFY(fusion.ready() && isClose(eulerDegrees(fusion.ekf())[0], 0));
        fusion.update(sample, 0);
        QVERIFY(isClose(eulerDegrees(fusion.complementary())[0], 0));
    }

    void lateralShakingDoesNotLeaveHeadingDrift()
    {
        ImuFusion fusion;
        ImuSample sample = level();
        for (int i = 0; i <= 1000; ++i) fusion.update(sample, i * Millisecond);

        // Roll and lateral acceleration change sign together. The acceleration
        // magnitude stays below 1.05 g even though its direction is not gravity.
        double lastRoll = 0;
        for (int i = 1; i <= 6000; ++i) {
            const double time = i * 0.001;
            const double envelope = std::sin(Pi * time / 6);
            const double motion = envelope * envelope * std::sin(2 * Pi * time);
            const double roll = (40 * Pi / 180) * motion;
            sample.acceleration = {Gravity * 0.30 * motion, Gravity * std::sin(roll), Gravity * std::cos(roll)};
            sample.angularVelocity = {(roll - lastRoll) / 0.001, 0, 0};
            fusion.update(sample, (1000 + i) * Millisecond);
            lastRoll = roll;
        }

        sample = level();
        for (int i = 7001; i <= 9000; ++i) fusion.update(sample, i * Millisecond);
        const double ekfYaw = eulerDegrees(fusion.ekf())[2];
        const double mahonyYaw = eulerDegrees(fusion.mahony())[2];
        for (int i = 9001; i <= 13000; ++i) fusion.update(sample, i * Millisecond);

        const double ekfDrift = std::remainder(eulerDegrees(fusion.ekf())[2] - ekfYaw, 360.0);
        const double mahonyDrift = std::remainder(eulerDegrees(fusion.mahony())[2] - mahonyYaw, 360.0);
        QVERIFY2(isClose(ekfDrift, 0, 0.5), qPrintable(QString::number(ekfDrift)));
        QVERIFY2(isClose(mahonyDrift, 0, 0.5), qPrintable(QString::number(mahonyDrift)));
    }

    void stationaryResidualBiasComparison()
    {
        ImuFusion fusion;
        ImuSample sample = level();
        // A stationary, level sensor with a fixed horizontal gyro bias.
        sample.angularVelocity = {0.04, -0.025, 0};
        for (int i = 0; i <= 10000; ++i) fusion.update(sample, i * Millisecond);
        const auto simple = eulerDegrees(fusion.complementary());
        const auto kalman = eulerDegrees(fusion.ekf());
        const auto mahony = eulerDegrees(fusion.mahony());
        QVERIFY(simple[0] > 0.8 && simple[1] < -0.5);
        QVERIFY(isClose(kalman[0], 0, 0.1) && isClose(kalman[1], 0, 0.1));
        QVERIFY(isClose(mahony[0], 0, 0.02) && isClose(mahony[1], 0, 0.02));
    }

    void mahonyRetainsBiasDuringAccelerationAndClearsItOnReset()
    {
        ImuFusion fusion;
        ImuSample sample = level();
        sample.angularVelocity[0] = 0.04; // stationary sensor with residual roll gyro bias
        constexpr auto step = 10 * Millisecond;
        for (int i = 0; i <= 1000; ++i) fusion.update(sample, i * step);
        QVERIFY(isClose(eulerDegrees(fusion.mahony())[0], 0, 0.02));

        sample.acceleration = {0, Gravity, Gravity};
        for (int i = 1001; i <= 1100; ++i) fusion.update(sample, i * step);
        QVERIFY(isClose(eulerDegrees(fusion.mahony())[0], 0, 0.02));

        // Start a new time series. The same gyro-only interval now starts without a learned bias.
        sample.acceleration = {0, 0, Gravity};
        fusion.update(sample, 0);
        sample.acceleration = {0, Gravity, Gravity};
        for (int i = 1; i <= 100; ++i) fusion.update(sample, i * step);
        QVERIFY(isClose(eulerDegrees(fusion.mahony())[0], 0.04 * 180 / Pi));
    }

    void coupledRollAndPitchTrajectory()
    {
        ImuFusion fusion;
        ImuSample sample = level();
        double worstError = 0;
        // R = Ry(pitch) Rx(roll). Its body rates include a Z component even
        // though heading stays zero; integrating Euler angles would fail here.
        for (int i = 0; i <= 5000; ++i) {
            const double t = 0.001 * i;
            const double roll = 0.55 * std::sin(1.4 * t), pitch = 0.38 * std::sin(2.0 * t);
            const double rollRate = 0.55 * 1.4 * std::cos(1.4 * t), pitchRate = 0.76 * std::cos(2.0 * t);
            sample.acceleration = {-Gravity * std::sin(pitch), Gravity * std::cos(pitch) * std::sin(roll),
                                   Gravity * std::cos(pitch) * std::cos(roll)};
            sample.angularVelocity = {rollRate, pitchRate * std::cos(roll), -pitchRate * std::sin(roll)};
            fusion.update(sample, i * Millisecond);
            for (auto q : {fusion.complementary(), fusion.ekf(), fusion.mahony()}) {
                const auto angles = eulerDegrees(q);
                worstError = (std::max)({worstError, std::abs(angles[0] - roll * 180 / Pi),
                                       std::abs(angles[1] - pitch * 180 / Pi), std::abs(angles[2])});
            }
        }
        QVERIFY2(worstError < 0.12, qPrintable(QString::number(worstError)));
    }

    void gravityUpdatePreservesHeadingAfterLongRest()
    {
        ImuFusion fusion;
        ImuSample sample = level();
        // Hold still for a minute, then make a near half-turn while translating
        // the device. The acceleration norm remains within the 1 g acceptance
        // window, although horizontal acceleration is not a heading observation.
        for (int i = 0; i <= 64000; ++i) {
            const double u = std::clamp((i - 60000) / 2000.0, 0.0, 1.0);
            const double phase = u*u*(3 - 2*u);
            const double phaseRate = 3*u*(1-u);
            const double roll = 0.14 * std::sin(Pi*phase), pitch = 0.12 * std::sin(Pi*phase);
            const double rollRate = 0.14 * Pi * std::cos(Pi*phase) * phaseRate;
            const double pitchRate = 0.12 * Pi * std::cos(Pi*phase) * phaseRate;
            const double yawRate = -2.94 * phaseRate;
            sample.angularVelocity = {rollRate - yawRate*std::sin(pitch),
                pitchRate*std::cos(roll) + yawRate*std::sin(roll)*std::cos(pitch),
                -pitchRate*std::sin(roll) + yawRate*std::cos(roll)*std::cos(pitch)};
            const double envelope = std::sin(Pi*u);
            sample.acceleration = {Gravity * (-std::sin(pitch) + 0.12*envelope*std::cos(2*Pi*u)),
                Gravity * (std::cos(pitch)*std::sin(roll) + 0.08*envelope*std::sin(2*Pi*u)),
                Gravity * std::cos(pitch)*std::cos(roll)};
            fusion.update(sample, i * Millisecond);
        }
        const auto angles = eulerDegrees(fusion.ekf());
        QVERIFY(isClose(angles[0], 0, 1) && isClose(angles[1], 0, 1));
        QVERIFY2(isClose(angles[2], -2.94 * 180 / Pi, 1), qPrintable(QString::number(angles[2])));
    }
};

QTEST_APPLESS_MAIN(ImuMathTests)
#include "ImuMathTests.moc"
