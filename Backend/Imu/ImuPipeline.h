#pragma once

#include "ImuFusion.h"
#include "SOEM_interface/ApplicationTypes.h"
#include <array>
#include <atomic>
#include <mutex>
#include <thread>

namespace Backend::imu {

struct PipelineSnapshot {
    ImuSample sample{};
    Quaternion complementary{}, ekf{}, mahony{}, board{};
    bool hasSample{false}, valid{false}, poseReady{false}, boardReady{false};
    int64_t hostTimeNs{0};
    uint64_t goodFrames{0}, queueDrops{0}, discontinuities{0};
};

// One PDO producer and one fusion consumer. Only the consumer and UI share
// the snapshot mutex. Neither slow screen drawing nor EKF work blocks a PDO.
class ImuPipeline {
public:
    ImuPipeline();
    ~ImuPipeline();
    void consume(const soem_interface::ApplicationCycle& cycle);
    void zeroReference();
    void pauseInput(bool pause);
    void stop();
    PipelineSnapshot snapshot() const;

private:
    struct Frame {
        std::array<uint8_t, InputBytes> bytes{};
        int64_t hostTimeNs{0};
        uint64_t sequence{0}, rangeEpoch{0}, lossCount{0};
        bool valid{false};
    };
    void run();
    static constexpr size_t Capacity = 2048;
    std::array<Frame, Capacity> queue_;
    std::atomic<size_t> head_{0}, tail_{0};
    std::atomic<uint64_t> goodFrames_{0}, drops_{0};
    std::atomic<bool> stopping_{false}, zeroRequested_{false};
    // Odd epochs suppress input during a range change. A new even epoch
    // resets fusion even if the whole mailbox exchange fits between two PDOs.
    std::atomic<uint64_t> rangeEpoch_{0};
    mutable std::mutex snapshotMutex_;
    PipelineSnapshot latest_;
    std::thread worker_;
};

} // namespace Backend::imu
