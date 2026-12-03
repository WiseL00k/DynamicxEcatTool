#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace soem_interface { struct BusScanResult; }

namespace Backend::imu {

using Vec3 = std::array<double, 3>;
using Quaternion = std::array<double, 4>; // w, x, y, z

constexpr std::uint32_t VendorId = 0;
constexpr std::uint32_t ProductCode = 0x000ab605;
constexpr std::uint32_t Revision = 1;
constexpr int InputBytes = 45;
constexpr int OutputBytes = 1;
enum StatusBit : std::uint8_t { Valid = 1, Stale = 2, Fault = 4, Converging = 8 };

struct ImuSample {
    double temperature{};      // degrees Celsius
    Quaternion orientation{};  // firmware orientation, sensor to NWU
    Vec3 acceleration{};       // sensor axes, m/s² including gravity
    Vec3 angularVelocity{};    // sensor axes, rad/s after firmware bias adjustment
    std::uint8_t status{};
    bool usable() const;
    bool boardOrientationValid() const;
};

bool validateScan(const soem_interface::BusScanResult& scan, std::string& error);
bool decode(const std::uint8_t* inputs, std::size_t size, ImuSample& out);
inline bool decode(const std::vector<std::uint8_t>& inputs, ImuSample& out)
{
    return decode(inputs.data(), inputs.size(), out);
}
bool validAccelRange(int rangeG);
bool validGyroRange(int rangeDps);

} // namespace Backend::imu
