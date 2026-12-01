#include "ImuMailbox.h"

#include "Backend/Ethercat/ApplicationSession.h"
#include "ImuProtocol.h"

#include <QStringList>
#include <QtEndian>
#include <array>
#include <limits>

namespace Backend::imu {
namespace {
constexpr quint16 rangeIndex = 0x2005;

QString failure(quint16 index, quint8 sub, const soem_interface::SdoTransferResult& result)
{
    return QStringLiteral("SDO 0x%1:%2（WKC %3，终止码 0x%4）%5")
        .arg(index, 4, 16, QLatin1Char('0')).arg(sub, 2, 16, QLatin1Char('0'))
        .arg(result.wkc).arg(result.abortCode, 8, 16, QLatin1Char('0'))
        .arg(QString::fromStdString(result.error));
}

bool readUnsigned(ApplicationSession& session, quint16 index, quint8 sub, int size,
                  quint32& value, QString& error, bool* missing = nullptr)
{
    std::array<quint8, 4> bytes{};
    const auto result = session.readSdo(1, index, sub, size, bytes.data());
    if (!result.success || result.actualSize != size) {
        if (missing) *missing = result.abortCode == 0x06020000 || result.abortCode == 0x06090011;
        error = failure(index, sub, result);
        if (result.success)
            error += QStringLiteral("，预期 %1 字节，实际 %2").arg(size).arg(result.actualSize);
        return false;
    }
    value = qFromLittleEndian<quint32>(bytes.data());
    return true;
}
}

bool verifyIdentity(ApplicationSession& session, QString& error)
{
    error.clear();
    constexpr std::array<quint32, 3> expected{VendorId, ProductCode, Revision};
    for (quint8 sub = 1; sub <= expected.size(); ++sub) {
        quint32 actual = 0;
        if (!readUnsigned(session, 0x1018, sub, 4, actual, error)) return false;
        if (actual != expected[sub - 1]) {
            error = QStringLiteral("MPU6050 在线身份 0x1018:%1 不符（期望 0x%2，读回 0x%3）")
                .arg(sub, 2, 16, QLatin1Char('0')).arg(expected[sub - 1], 0, 16).arg(actual, 0, 16);
            return false;
        }
    }
    return true;
}

bool readRanges(ApplicationSession& session, int& accelG, int& gyroDps, QString& error,
                bool* unsupported)
{
    accelG = gyroDps = 0;
    if (unsupported) *unsupported = false;
    QStringList errors;
    for (quint8 sub = 1; sub <= 2; ++sub) {
        quint32 actual = 0;
        QString detail;
        bool missing = false;
        if (!readUnsigned(session, rangeIndex, sub, 2, actual, detail, &missing)) {
            if (missing && unsupported) *unsupported = true;
            errors.append(detail);
        } else if (sub == 1 && validAccelRange(int(actual))) {
            accelG = int(actual);
        } else if (sub == 2 && validGyroRange(int(actual))) {
            gyroDps = int(actual);
        } else {
            errors.append(QStringLiteral("量程 0x2005:%1 回读值 %2 超出固件定义")
                          .arg(sub, 2, 16, QLatin1Char('0')).arg(actual));
        }
    }
    error = errors.join(QStringLiteral("；"));
    return errors.isEmpty();
}

bool writeRanges(ApplicationSession& session, int accelG, int gyroDps, QString& error,
                 int knownAccelG, int knownGyroDps)
{
    error.clear();
    if (!validAccelRange(accelG) || !validGyroRange(gyroDps)) {
        error = QStringLiteral("量程超出 MPU6050 支持范围");
        return false;
    }
    const std::array<int, 2> requested{accelG, gyroDps}, known{knownAccelG, knownGyroDps};
    for (size_t i = 0; i < requested.size(); ++i) {
        if (requested[i] == known[i]) continue;
        std::vector<quint8> bytes(sizeof(quint16));
        qToLittleEndian<quint16>(quint16(requested[i]), bytes.data());
        const auto sub = quint8(i + 1);
        const auto result = session.writeSdo(1, rangeIndex, sub, bytes);
        if (!result.success) {
            error = failure(rangeIndex, sub, result);
            return false;
        }
    }
    return true;
}

QVariantMap readDiagnostics(ApplicationSession& session, QString& error)
{
    constexpr std::array<const char*, 5> keys{
        "sequence", "ageUs", "droppedSamples", "i2cErrors", "maxLatencyUs"
    };
    QVariantMap values;
    QStringList errors;
    for (size_t i = 0; i < keys.size(); ++i) {
        quint32 value = 0;
        QString detail;
        if (!readUnsigned(session, quint16(0x2010 + i), 0, 4, value, detail)) {
            errors.append(detail);
            continue;
        }
        // The firmware uses UINT32_MAX while the DRDY age is unavailable.
        if (i != 1 || value != std::numeric_limits<quint32>::max())
            values.insert(QLatin1String(keys[i]), value);
    }
    error = errors.join(QStringLiteral("；"));
    return values;
}
}
