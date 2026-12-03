#pragma once

#include "ImuProtocol.h"

namespace Backend::imu {

// Right-handed body to NWU, intrinsic ZYX rotation, returned as roll, pitch, yaw.
Vec3 eulerDegrees(const Quaternion& orientation);
Quaternion alignHeading(const Quaternion& orientation, double referenceYawDegrees);

class ImuFusion {
public:
    void reset();
    void update(const ImuSample& sample, std::int64_t timeNs);
    void zeroReference();

    bool ready() const { return initialized_; }
    bool boardReady() const { return boardReady_; }
    Quaternion complementary() const;
    Quaternion ekf() const;
    Quaternion mahony() const;
    Quaternion boardRelative() const;

private:
    void initialize(const Vec3& up);
    bool updateStationarity(const Vec3& gyro, const Vec3& up, double magnitude, double dt);
    void updateEkf(const Vec3& gyro, const Vec3& up, double dt, bool stationary);
    void updateMahony(const Vec3& gyro, const Vec3& up, double dt, bool stationary);
    using Covariance = std::array<std::array<double, 6>, 6>;
    Covariance covariance_{};
    Vec3 gyroBias_{};
    Vec3 mahonyBias_{};
    Vec3 stationaryUp_{};
    double stationarySeconds_{};
    Quaternion comp_{1, 0, 0, 0};
    Quaternion ekf_{1, 0, 0, 0};
    Quaternion mahony_{1, 0, 0, 0};
    Quaternion board_{1, 0, 0, 0};
    double compReference_{}, ekfReference_{}, mahonyReference_{}, boardReference_{};
    std::int64_t lastValidNs_{};
    bool initialized_{}, haveTimestamp_{}, interrupted_{};
    bool boardReady_{}, haveBoardReference_{};
};

} // namespace Backend::imu
