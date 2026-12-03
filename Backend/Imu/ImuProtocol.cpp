#include "ImuProtocol.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <limits>
#include <numeric>
#include <sstream>
#include "SOEM_interface/EcatMasterBus.h"

namespace Backend::imu {
namespace {

struct Field {
    soem_interface::PdoDirection direction;
    std::uint16_t mapping;
    std::uint16_t index;
    std::uint8_t subindex;
    std::uint16_t bits;
    std::uint32_t offset;
};

using soem_interface::PdoDirection;
constexpr Field fields[] = {
    {PdoDirection::Rx, 0x1600, 0x6040, 0, 8, 0},
    {PdoDirection::Tx, 0x1a00, 0x2002, 0, 32, 0},
    {PdoDirection::Tx, 0x1a01, 0x6000, 1, 32, 32},
    {PdoDirection::Tx, 0x1a01, 0x6000, 2, 32, 64},
    {PdoDirection::Tx, 0x1a01, 0x6000, 3, 32, 96},
    {PdoDirection::Tx, 0x1a01, 0x6000, 4, 32, 128},
    {PdoDirection::Tx, 0x1a02, 0x6001, 1, 32, 160},
    {PdoDirection::Tx, 0x1a02, 0x6001, 2, 32, 192},
    {PdoDirection::Tx, 0x1a02, 0x6001, 3, 32, 224},
    {PdoDirection::Tx, 0x1a03, 0x6002, 1, 32, 256},
    {PdoDirection::Tx, 0x1a03, 0x6002, 2, 32, 288},
    {PdoDirection::Tx, 0x1a03, 0x6002, 3, 32, 320},
    {PdoDirection::Tx, 0x1a04, 0x6041, 0, 8, 352},
};

double readFloat(const std::uint8_t* data)
{
    static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
    const auto bits = std::uint32_t(data[0]) | (std::uint32_t(data[1]) << 8)
        | (std::uint32_t(data[2]) << 16) | (std::uint32_t(data[3]) << 24);
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

bool finiteAxes(const Vec3& v)
{
    return std::all_of(v.begin(), v.end(), [](double x) { return std::isfinite(x); });
}

std::string fieldDescription(std::uint16_t mapping, std::uint16_t index, std::uint8_t sub,
                             std::uint16_t bits, std::uint32_t offset)
{
    std::ostringstream text;
    text << "0x" << std::hex << mapping << " / 0x" << index << ":" << unsigned(sub)
         << std::dec << "，" << bits << " 位，偏移 " << offset;
    return text.str();
}

} // namespace

bool validateScan(const soem_interface::BusScanResult& scan, std::string& error)
{
    if (!scan.success || !scan.mappingReady || !scan.activePdoComplete) {
        error = scan.error.empty() ? "无法读取完整的在线 PDO 映射" : scan.error;
        return false;
    }
    if (scan.slaveCount != 1 || scan.slaves.size() != 1) {
        error = "需要一个 MPU6050 从站，扫描到 " + std::to_string(scan.slaveCount) + " 个";
        return false;
    }
    const auto& slave = scan.slaves.front();
    if (slave.position != 1 || slave.vendorId != VendorId || slave.productCode != ProductCode || slave.revision != Revision) {
        std::ostringstream details;
        details << "从站 " << slave.position << " 身份不符，期望厂商/产品/修订 0x0/0xAB605/0x1，实际 0x"
                << std::hex << slave.vendorId << "/0x" << slave.productCode << "/0x" << slave.revision;
        error = details.str();
        return false;
    }
    if (slave.inputBits != InputBytes * 8 || slave.outputBits != OutputBytes * 8) {
        error = "PDO 输入/输出长度应为 360/8 位，实际 " + std::to_string(slave.inputBits)
            + "/" + std::to_string(slave.outputBits) + " 位";
        return false;
    }
    if (scan.activePdos.size() != std::size(fields)) {
        error = "PDO 映射应有 13 项，实际 " + std::to_string(scan.activePdos.size()) + " 项";
        return false;
    }
    for (const Field& field : fields) {
        const auto actual = std::find_if(scan.activePdos.begin(), scan.activePdos.end(), [&](const auto& entry) {
            return entry.slave == slave.position && entry.direction == field.direction && entry.bitOffset == field.offset;
        });
        if (actual == scan.activePdos.end() || actual->pdoIndex != field.mapping || actual->index != field.index
            || actual->subindex != field.subindex || actual->bitLength != field.bits) {
            error = field.direction == PdoDirection::Tx ? "TxPDO 期望 " : "RxPDO 期望 ";
            error += fieldDescription(field.mapping, field.index, field.subindex, field.bits, field.offset);
            error += actual == scan.activePdos.end() ? "，该位置无映射" : "，实际 "
                + fieldDescription(actual->pdoIndex, actual->index, actual->subindex, actual->bitLength, actual->bitOffset);
            return false;
        }
    }
    error.clear();
    return true;
}

bool decode(const std::uint8_t* inputs, std::size_t size, ImuSample& out)
{
    if (!inputs || size != InputBytes) return false;
    ImuSample sample;
    sample.temperature = readFloat(inputs);
    for (std::size_t i = 0; i < 4; ++i) sample.orientation[i] = readFloat(&inputs[4 + 4 * i]);
    for (std::size_t i = 0; i < 3; ++i) {
        sample.acceleration[i] = readFloat(&inputs[20 + 4 * i]);
        sample.angularVelocity[i] = readFloat(&inputs[32 + 4 * i]);
    }
    sample.status = inputs[44];
    if (!std::isfinite(sample.temperature) || !finiteAxes(sample.acceleration) || !finiteAxes(sample.angularVelocity))
        return false;
    out = sample;
    return true;
}

bool ImuSample::usable() const
{
    // The firmware can report valid recovered samples together with a latched I²C fault.
    return (status & (Valid | Stale)) == Valid && finiteAxes(acceleration) && finiteAxes(angularVelocity);
}

bool ImuSample::boardOrientationValid() const
{
    const double squaredNorm = std::inner_product(orientation.begin(), orientation.end(), orientation.begin(), 0.0);
    return usable() && squaredNorm >= 0.81 && squaredNorm <= 1.21;
}

bool validAccelRange(int rangeG) { return rangeG == 2 || rangeG == 4 || rangeG == 8 || rangeG == 16; }
bool validGyroRange(int rangeDps) { return rangeDps == 250 || rangeDps == 500 || rangeDps == 1000 || rangeDps == 2000; }

} // namespace Backend::imu
