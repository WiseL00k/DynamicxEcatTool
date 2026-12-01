#include "ImuFusion.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace Backend::imu {
namespace {

constexpr double Degrees = 180.0 / 3.14159265358979323846;
constexpr double Gravity = 9.80665;
constexpr std::int64_t MaxGapNs = 20'000'000;

Quaternion normalize(Quaternion q)
{
    const double norm = std::sqrt(std::inner_product(q.begin(), q.end(), q.begin(), 0.0));
    if (!(norm > 0.0) || !std::isfinite(norm)) return {1, 0, 0, 0};
    for (double& value : q) value /= norm;
    return q;
}

Quaternion multiply(const Quaternion& a, const Quaternion& b)
{
    const auto [w, x, y, z] = a;
    const auto [v, i, j, k] = b;
    return {w*v - x*i - y*j - z*k, w*i + x*v + y*k - z*j,
            w*j - x*k + y*v + z*i, w*k + x*j - y*i + z*v};
}

Vec3 scale(Vec3 v, double factor)
{
    for (double& value : v) value *= factor;
    return v;
}

Vec3 cross(const Vec3& a, const Vec3& b)
{
    return {a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0]};
}

using Matrix3 = std::array<Vec3, 3>;
Matrix3 skew(const Vec3& v)
{
    return {{{0, -v[2], v[1]}, {v[2], 0, -v[0]}, {-v[1], v[0], 0}}};
}

// Apply a rotation vector expressed in the instantaneous body frame.
Quaternion rotateBody(const Quaternion& q, const Vec3& delta)
{
    const double angle = std::hypot(delta[0], delta[1], delta[2]);
    const double factor = angle < 1e-8 ? 0.5 : std::sin(0.5 * angle) / angle;
    return normalize(multiply(q, {std::cos(0.5 * angle), factor*delta[0], factor*delta[1], factor*delta[2]}));
}

Vec3 upInBody(const Quaternion& q)
{
    const auto [w, x, y, z] = q;
    return {2*(x*z - w*y), 2*(y*z + w*x), 1 - 2*(x*x + y*y)};
}

using Matrix6 = std::array<std::array<double, 6>, 6>;
Matrix6 transformCovariance(const Matrix6& f, const Matrix6& p)
{
    Matrix6 fp{}, result{};
    for (int i = 0; i < 6; ++i)
        for (int k = 0; k < 6; ++k)
            for (int j = 0; j < 6; ++j)
                fp[i][j] += f[i][k] * p[k][j];
    for (int i = 0; i < 6; ++i) {
        for (int j = 0; j <= i; ++j) {
            result[i][j] = std::inner_product(fp[i].begin(), fp[i].end(), f[j].begin(), 0.0);
            result[j][i] = result[i][j];
        }
    }
    return result;
}

Matrix6 identity6()
{
    Matrix6 matrix{};
    for (int i = 0; i < 6; ++i) matrix[i][i] = 1;
    return matrix;
}

} // namespace

Vec3 eulerDegrees(const Quaternion& orientation)
{
    const auto [w, x, y, z] = normalize(orientation);
    return {Degrees * std::atan2(2*(w*x + y*z), 1 - 2*(x*x + y*y)),
            Degrees * std::asin(std::clamp(2*(w*y - z*x), -1.0, 1.0)),
            Degrees * std::atan2(2*(w*z + x*y), 1 - 2*(y*y + z*z))};
}

Quaternion alignHeading(const Quaternion& orientation, double referenceYawDegrees)
{
    const double halfAngle = -0.5 * referenceYawDegrees / Degrees;
    return normalize(multiply({std::cos(halfAngle), 0, 0, std::sin(halfAngle)}, orientation));
}

void ImuFusion::reset() { *this = ImuFusion{}; }

void ImuFusion::initialize(const Vec3& up)
{
    const double halfRoll = 0.5 * std::atan2(up[1], up[2]);
    const double halfPitch = 0.5 * std::atan2(-up[0], std::hypot(up[1], up[2]));
    comp_ = multiply({std::cos(halfPitch), 0, std::sin(halfPitch), 0},
                     {std::cos(halfRoll), std::sin(halfRoll), 0, 0});
    ekf_ = comp_;
    // Small-angle (rad) and residual gyro-bias (rad/s) uncertainty.
    for (int i = 0; i < 3; ++i) {
        covariance_[i][i] = 0.05 * 0.05;
        covariance_[i + 3][i + 3] = 0.035 * 0.035;
    }
    initialized_ = true;
}

void ImuFusion::updateEkf(const Vec3& gyro, const Vec3& up, double dt, bool correctTilt)
{
    // Right-multiplicative error state [body-angle error, gyro-bias error].
    Vec3 rate;
    for (int i = 0; i < 3; ++i) rate[i] = gyro[i] - gyroBias_[i];
    ekf_ = rotateBody(ekf_, scale(rate, dt));
    const Matrix3 omega = skew(rate);
    auto transition = identity6();
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) transition[i][j] -= omega[i][j] * dt;
        transition[i][i + 3] = -dt;
    }
    covariance_ = transformCovariance(transition, covariance_);
    for (int i = 0; i < 3; ++i) {
        covariance_[i][i] += (0.015 * 0.015) * dt;
        covariance_[i + 3][i + 3] += (0.0002 * 0.0002) * dt;
    }
    if (!correctTilt) return;

    const Vec3 predicted = upInBody(ekf_);
    const Matrix3 h = skew(predicted); // d(R_transpose * world_up)/d(body-angle error)
    std::array<double, 6> correction{};
    // Three scalar measurements with diagonal noise. Keep the linearization
    // fixed and subtract the correction already estimated by preceding rows.
    for (int row = 0; row < 3; ++row) {
        std::array<double, 6> pHt{};
        for (int i = 0; i < 6; ++i)
            pHt[i] = std::inner_product(h[row].begin(), h[row].end(), covariance_[i].begin(), 0.0);
        const double variance = std::inner_product(h[row].begin(), h[row].end(), pHt.begin(), 0.0)
            + (0.012 * 0.012) / dt;
        const double residual = up[row] - predicted[row]
            - std::inner_product(h[row].begin(), h[row].end(), correction.begin(), 0.0);
        // Gravity supplies two tilt axes. Preserve the unobservable rotation
        // about gravity, even after yaw covariance grows during a long rest.
        // Otherwise small hand translations can look like large heading and
        // vertical gyro-bias corrections through the cross-covariance.
        std::array<double, 6> gain{};
        for (int first : {0, 3}) {
            const double vertical = std::inner_product(predicted.begin(), predicted.end(), pHt.begin() + first, 0.0);
            for (int axis = 0; axis < 3; ++axis)
                gain[first + axis] = (pHt[first + axis] - predicted[axis] * vertical) / variance;
        }
        for (int i = 0; i < 6; ++i) {
            correction[i] += gain[i] * residual;
            for (int j = 0; j <= i; ++j) {
                // Joseph covariance update for this constrained gain.
                covariance_[i][j] += gain[i] * variance * gain[j] - gain[i] * pHt[j] - pHt[i] * gain[j];
                covariance_[j][i] = covariance_[i][j];
            }
        }
    }
    const Vec3 angle{correction[0], correction[1], correction[2]};
    ekf_ = rotateBody(ekf_, angle);
    for (int i = 0; i < 3; ++i) gyroBias_[i] += correction[i + 3];
    // Re-express error covariance around the corrected nominal quaternion.
    auto resetJacobian = identity6();
    const Matrix3 delta = skew(angle);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            resetJacobian[i][j] -= 0.5 * delta[i][j];
    covariance_ = transformCovariance(resetJacobian, covariance_);
}

void ImuFusion::update(const ImuSample& sample, std::int64_t timeNs)
{
    if (!sample.usable()) {
        interrupted_ = true;
        boardReady_ = false;
        return;
    }
    if (haveTimestamp_ && timeNs == lastValidNs_) return;
    if (haveTimestamp_ && (timeNs < lastValidNs_ || timeNs - lastValidNs_ > MaxGapNs)) reset();
    const double dt = haveTimestamp_ && !interrupted_ ? double(timeNs - lastValidNs_) * 1e-9 : 0.0;
    haveTimestamp_ = true;
    lastValidNs_ = timeNs;
    interrupted_ = false;

    const auto& acc = sample.acceleration;
    const double magnitude = std::hypot(acc[0], acc[1], acc[2]);
    // A large deviation from 1 g indicates significant linear acceleration.
    // Continue gyro propagation but omit the gravity observation on these frames.
    const bool correctTilt = std::abs(magnitude - Gravity) <= 0.15 * Gravity;
    const Vec3 up = correctTilt ? scale(acc, 1.0 / magnitude) : Vec3{};
    if (!initialized_) {
        if (correctTilt) initialize(up);
    } else if (dt > 0.0) {
        comp_ = rotateBody(comp_, scale(sample.angularVelocity, dt));
        if (correctTilt) {
            const Vec3 tiltError = cross(up, upInBody(comp_));
            comp_ = rotateBody(comp_, scale(tiltError, -std::expm1(-dt / 0.5)));
        }
        updateEkf(sample.angularVelocity, up, dt, correctTilt);
    }

    boardReady_ = sample.boardOrientationValid();
    if (boardReady_) {
        board_ = normalize(sample.orientation);
        if (!haveBoardReference_) {
            boardReference_ = eulerDegrees(board_)[2] - eulerDegrees(complementary())[2];
            haveBoardReference_ = true;
        }
    }
}

void ImuFusion::zeroReference()
{
    compReference_ = eulerDegrees(comp_)[2];
    ekfReference_ = eulerDegrees(ekf_)[2];
    if (boardReady_) boardReference_ = eulerDegrees(board_)[2];
    else haveBoardReference_ = false;
}

Quaternion ImuFusion::complementary() const { return alignHeading(comp_, compReference_); }
Quaternion ImuFusion::ekf() const { return alignHeading(ekf_, ekfReference_); }
Quaternion ImuFusion::boardRelative() const { return alignHeading(board_, boardReference_); }

} // namespace Backend::imu
