#pragma once

#include <QString>
#include <QVariantMap>

namespace Backend {
class ApplicationSession;

namespace imu {
bool verifyIdentity(ApplicationSession& session, QString& error);
// Each field is independently confirmed. Zero means its actual value is unknown.
bool readRanges(ApplicationSession& session, int& accelG, int& gyroDps, QString& error,
                bool* unsupported = nullptr);
bool writeRanges(ApplicationSession& session, int accelG, int gyroDps, QString& error,
                 int knownAccelG = 0, int knownGyroDps = 0);
QVariantMap readDiagnostics(ApplicationSession& session, QString& error);
}
}
