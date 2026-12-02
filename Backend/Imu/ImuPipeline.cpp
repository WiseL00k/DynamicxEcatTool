#include "ImuPipeline.h"
#include <algorithm>
#include <chrono>

namespace Backend::imu {

ImuPipeline::ImuPipeline() : worker_(&ImuPipeline::run, this) {}
ImuPipeline::~ImuPipeline() { stop(); }

void ImuPipeline::stop()
{
    stopping_.store(true);
    if (worker_.joinable()) worker_.join();
}

void ImuPipeline::zeroReference() { zeroRequested_.store(true); }

void ImuPipeline::pauseInput(bool pause)
{
    const auto epoch = rangeEpoch_.load();
    if (bool(epoch & 1u) != pause) rangeEpoch_.store(epoch + 1);
}

void ImuPipeline::consume(const soem_interface::ApplicationCycle& cycle)
{
    if (stopping_.load(std::memory_order_relaxed)) return;
    const bool valid = cycle.expectedWorkingCounter > 0
        && cycle.workingCounter == cycle.expectedWorkingCounter && cycle.slaves.size() == 1
        && cycle.slaves.front().position == 1 && cycle.slaves.front().inputs.size() == InputBytes;
    if (valid) goodFrames_.fetch_add(1, std::memory_order_relaxed);

    const size_t head = head_.load(std::memory_order_relaxed);
    if (head - tail_.load(std::memory_order_acquire) == Capacity) {
        drops_.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    auto& frame = queue_[head % Capacity];
    frame.rangeEpoch = rangeEpoch_.load();
    frame.sequence = cycle.sequence;
    frame.lossCount = drops_.load(std::memory_order_relaxed);
    frame.valid = valid && !(frame.rangeEpoch & 1u);
    frame.hostTimeNs = cycle.hostTimeNs;
    if (valid) std::copy_n(cycle.slaves.front().inputs.begin(), frame.bytes.size(), frame.bytes.begin());
    head_.store(head + 1, std::memory_order_release);
}

PipelineSnapshot ImuPipeline::snapshot() const
{
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    auto result = latest_;
    result.goodFrames = goodFrames_.load(std::memory_order_relaxed);
    result.queueDrops = drops_.load(std::memory_order_relaxed);
    return result;
}

void ImuPipeline::run()
{
    ImuFusion fusion;
    PipelineSnapshot next;
    uint64_t lastEpoch = 0, lastLossCount = 0, lastSequence = 0;
    int64_t lastHostTimeNs = 0;
    while (true) {
        const bool stopping = stopping_.load();
        size_t tail = tail_.load(std::memory_order_relaxed);
        const size_t head = head_.load(std::memory_order_acquire);
        if (head == tail) {
            if (stopping) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        for (; tail != head; ++tail) {
            const auto& frame = queue_[tail % Capacity];
            const bool rangeChange = !(frame.rangeEpoch & 1u) && frame.rangeEpoch != lastEpoch;
            const bool lostFrames = frame.lossCount != lastLossCount
                || (lastSequence && frame.sequence != lastSequence + 1);
            if (rangeChange || lostFrames || (lastHostTimeNs &&
                (frame.hostTimeNs <= lastHostTimeNs || frame.hostTimeNs - lastHostTimeNs > 20000000))) {
                ++next.discontinuities;
                if (rangeChange) fusion.reset();
                else fusion.update(ImuSample{}, frame.hostTimeNs);
            }
            lastEpoch = frame.rangeEpoch;
            lastLossCount = frame.lossCount;
            lastSequence = frame.sequence;
            lastHostTimeNs = frame.hostTimeNs;
            ImuSample decoded;
            const bool wasValid = next.valid;
            const bool decodedFrame = frame.valid && decode(frame.bytes.data(), frame.bytes.size(), decoded);
            next.valid = decodedFrame && decoded.usable();
            if (wasValid && !next.valid) ++next.discontinuities;
            next.hostTimeNs = frame.hostTimeNs;
            if (!decodedFrame) {
                fusion.update(ImuSample{}, frame.hostTimeNs);
                next.boardReady = false;
                continue;
            }
            next.sample = decoded;
            next.hasSample = true;
            fusion.update(decoded, frame.hostTimeNs);
            if (next.valid && fusion.ready() && zeroRequested_.exchange(false))
                fusion.zeroReference();
            next.poseReady = fusion.ready();
            next.boardReady = fusion.boardReady() && decoded.boardOrientationValid();
            if (next.poseReady) {
                next.complementary = fusion.complementary();
                next.ekf = fusion.ekf();
                next.mahony = fusion.mahony();
            }
            if (next.boardReady) next.board = fusion.boardRelative();
        }
        tail_.store(tail, std::memory_order_release);
        std::lock_guard<std::mutex> lock(snapshotMutex_);
        latest_ = next;
    }
}

} // namespace Backend::imu
