#include <QtTest>
#include "Backend/Imu/ImuPipeline.h"

#include <cmath>
#include <cstring>

using namespace Backend::imu;
using soem_interface::ApplicationCycle;

namespace {
constexpr int64_t PeriodNs = 1'000'000;
constexpr double Pi = 3.14159265358979323846;

void field(ApplicationCycle& frame, int offset, float value)
{
    uint32_t word;
    std::memcpy(&word, &value, sizeof(word));
    for (int i = 0; i < 4; ++i)
        frame.slaves.front().inputs[offset + i] = uint8_t(word >> (8 * i));
}

ApplicationCycle levelFrame()
{
    ApplicationCycle frame;
    frame.expectedWorkingCounter = frame.workingCounter = 3;
    frame.slaves.push_back({1, {0}, std::vector<uint8_t>(45)});
    frame.slaves.front().inputs[44] = Valid;
    field(frame, 0, 20.f);
    field(frame, 4, 1.f);
    field(frame, 28, 9.80665f);
    return frame;
}

void send(ImuPipeline& pipe, ApplicationCycle& frame)
{
    ++frame.sequence;
    frame.hostTimeNs += PeriodNs;
    pipe.consume(frame);
}

bool headingIs(const Quaternion& q, double degrees)
{
    return std::abs(eulerDegrees(q)[2] - degrees) < 0.02;
}
} // namespace

class ImuPipelineTests : public QObject {
    Q_OBJECT
private slots:
    void controlledReplayPublishesCurrentFrame()
    {
        ImuPipeline pipe;
        QVERIFY(!pipe.snapshot().hasSample);
        auto frame = levelFrame();
        // Use acquisition times independent of the test runner's wall clock.
        frame.hostTimeNs = 211'000'000'000;
        send(pipe, frame);
        field(frame, 40, float(Pi / 2));
        for (int i = 0; i < 1000; ++i) {
            field(frame, 0, 20.f + i / 1000.f);
            send(pipe, frame);
        }
        pipe.stop(); // drain every queued frame before observing the last one
        const auto result = pipe.snapshot();
        QVERIFY(result.hasSample && result.valid && result.poseReady && result.boardReady);
        QCOMPARE(result.goodFrames, uint64_t(1001));
        QCOMPARE(result.queueDrops, uint64_t(0));
        QCOMPARE(result.discontinuities, uint64_t(0));
        QCOMPARE(result.hostTimeNs, frame.hostTimeNs);
        QCOMPARE(result.sample.temperature, double(20.f + 999 / 1000.f));
        QVERIFY(headingIs(result.complementary, 90) && headingIs(result.ekf, 90));
        QVERIFY(headingIs(result.mahony, 90));
        send(pipe, frame);
        QCOMPARE(pipe.snapshot().hostTimeNs, result.hostTimeNs);
        QCOMPARE(pipe.snapshot().goodFrames, result.goodFrames);
    }

    void invalidWkcAndStaleFreezePose()
    {
        ImuPipeline pipe;
        auto frame = levelFrame();
        send(pipe, frame);
        field(frame, 40, float(Pi));
        send(pipe, frame);
        QTRY_COMPARE_WITH_TIMEOUT(pipe.snapshot().hostTimeNs, frame.hostTimeNs, 3000);
        const auto before = pipe.snapshot();
        frame.workingCounter = 1;
        field(frame, 0, 44.f);
        send(pipe, frame);
        QTRY_COMPARE_WITH_TIMEOUT(pipe.snapshot().hostTimeNs, frame.hostTimeNs, 3000);
        const auto bad = pipe.snapshot();
        QVERIFY(!bad.valid && !bad.boardReady);
        QCOMPARE(bad.goodFrames, before.goodFrames);
        QCOMPARE(bad.sample.temperature, before.sample.temperature);
        QCOMPARE(bad.ekf, before.ekf);
        QCOMPARE(bad.mahony, before.mahony);
        QVERIFY(bad.discontinuities > before.discontinuities);

        frame.workingCounter = 3;
        frame.slaves[0].inputs[44] = Stale;
        send(pipe, frame);
        QTRY_COMPARE_WITH_TIMEOUT(pipe.snapshot().hostTimeNs, frame.hostTimeNs, 3000);
        const auto stale = pipe.snapshot();
        QVERIFY(!stale.valid && !stale.boardReady);
        QCOMPARE(stale.goodFrames, before.goodFrames + 1);
        QCOMPARE(stale.sample.status, uint8_t(Stale)); // good PDO exposes the new status
        QCOMPARE(stale.ekf, before.ekf);
        QCOMPARE(stale.mahony, before.mahony);

        frame.slaves[0].inputs[44] = Valid | Fault;
        send(pipe, frame);
        QTRY_COMPARE_WITH_TIMEOUT(pipe.snapshot().hostTimeNs, frame.hostTimeNs, 3000);
        const auto firstGood = pipe.snapshot();
        QVERIFY(firstGood.valid && firstGood.boardReady);
        QCOMPARE(firstGood.sample.status, uint8_t(Valid | Fault));
        QCOMPARE(firstGood.ekf, before.ekf);
        QCOMPARE(firstGood.mahony, before.mahony);
        send(pipe, frame);
        pipe.stop();
        QVERIFY(headingIs(pipe.snapshot().ekf, 0.36));
        QVERIFY(headingIs(pipe.snapshot().mahony, 0.36));
    }

    void rangeChangeBetweenFrames()
    {
        ImuPipeline pipe;
        auto frame = levelFrame();
        field(frame, 40, float(Pi));
        for (int i = 0; i <= 100; ++i) send(pipe, frame);
        QTRY_COMPARE_WITH_TIMEOUT(pipe.snapshot().hostTimeNs, frame.hostTimeNs, 3000);
        const auto before = pipe.snapshot();
        QVERIFY(headingIs(before.ekf, 18));
        QVERIFY(headingIs(before.mahony, 18));
        // Both epoch changes happen between two exchanges, so the consumer
        // cannot rely on receiving a single frame marked as paused.
        pipe.pauseInput(true);
        pipe.pauseInput(false);
        send(pipe, frame);
        pipe.stop();
        const auto after = pipe.snapshot();
        QVERIFY(after.valid && after.poseReady && after.boardReady);
        QVERIFY(after.discontinuities > before.discontinuities);
        QVERIFY(headingIs(after.complementary, 0) && headingIs(after.ekf, 0));
        QVERIFY(headingIs(after.mahony, 0));
    }

    void longAndSequenceGaps()
    {
        ImuPipeline pipe;
        auto frame = levelFrame();
        field(frame, 40, float(Pi));
        for (int i = 0; i <= 100; ++i) send(pipe, frame);
        const auto beforeGap = frame.sequence;
        // A lost cycle creates a sequence discontinuity below the time threshold.
        ++frame.sequence;
        frame.hostTimeNs += PeriodNs;
        send(pipe, frame);
        QTRY_COMPARE_WITH_TIMEOUT(pipe.snapshot().hostTimeNs, frame.hostTimeNs, 3000);
        auto after = pipe.snapshot();
        QCOMPARE(after.goodFrames, beforeGap + 1);
        QCOMPARE(after.discontinuities, uint64_t(1));
        QVERIFY(headingIs(after.ekf, 18));
        QVERIFY(headingIs(after.mahony, 18));
        frame.hostTimeNs += 100 * PeriodNs;
        send(pipe, frame);
        pipe.stop();
        after = pipe.snapshot();
        QCOMPARE(after.discontinuities, uint64_t(2));
        QVERIFY(after.valid && headingIs(after.complementary, 0) && headingIs(after.ekf, 0));
        QVERIFY(headingIs(after.mahony, 0));
    }

    void saturatedQueueDoesNotIntegrateLostInterval()
    {
        ImuPipeline pipe;
        auto frame = levelFrame();
        // No sleeps or expected wall-time/buffer-size assumptions. Observe a
        // genuine full queue, then synchronize on the last accepted timestamp.
        auto observed = pipe.snapshot();
        for (int i = 0; !observed.queueDrops && i < 1'000'000; ++i) {
            send(pipe, frame);
            observed = pipe.snapshot();
        }
        QCOMPARE(observed.queueDrops, uint64_t(1));
        const int64_t lastAccepted = frame.hostTimeNs - PeriodNs;
        QTRY_COMPARE_WITH_TIMEOUT(pipe.snapshot().hostTimeNs, lastAccepted, 3000);
        const auto before = pipe.snapshot();
        QVERIFY(before.valid && headingIs(before.ekf, 0));
        field(frame, 40, float(Pi));
        send(pipe, frame);
        send(pipe, frame);
        pipe.stop();
        const auto after = pipe.snapshot();
        QCOMPARE(after.queueDrops, uint64_t(1));
        QCOMPARE(after.goodFrames, frame.sequence); // includes valid PDOs the worker missed
        QCOMPARE(after.hostTimeNs, frame.hostTimeNs);
        QVERIFY(after.discontinuities > before.discontinuities);
        QVERIFY(headingIs(after.ekf, 0.18) && headingIs(after.complementary, 0.18));
        QVERIFY(headingIs(after.mahony, 0.18));
    }
};

QTEST_APPLESS_MAIN(ImuPipelineTests)
#include "ImuPipelineTests.moc"
