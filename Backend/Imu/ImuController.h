#pragma once

#include "Backend/Ethercat/ApplicationSession.h"
#include "Backend/Ethercat/BusSessionCoordinator.h"
#include <QElapsedTimer>
#include <QObject>
#include <QThreadPool>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

namespace Backend {
namespace imu { class ImuPipeline; }

class ImuController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(bool active READ active NOTIFY stateChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY stateChanged)
    Q_PROPERTY(bool running READ running NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(bool canStart READ canStart NOTIFY stateChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY resultsChanged)
    Q_PROPERTY(bool rangeSupported READ rangeSupported NOTIFY resultsChanged)
    Q_PROPERTY(int accelRange READ accelRange NOTIFY resultsChanged)
    Q_PROPERTY(int gyroRange READ gyroRange NOTIFY resultsChanged)
    Q_PROPERTY(QVariantMap sample READ sample NOTIFY resultsChanged)
    Q_PROPERTY(QVariantMap diagnostics READ diagnostics NOTIFY resultsChanged)
    Q_PROPERTY(QVariantList history READ history NOTIFY resultsChanged)
public:
    explicit ImuController(BusSessionCoordinator& coordinator, QObject* parent = nullptr);
    ImuController(BusSessionCoordinator& coordinator, std::unique_ptr<ApplicationSession> session,
                  QObject* parent = nullptr);
    ~ImuController() override;

    QString state() const { return state_; }
    QString statusText() const;
    bool active() const { return ownsSession_; }
    bool connected() const { return connected_; }
    bool running() const { return state_ == QStringLiteral("running"); }
    bool busy() const { return busy_; }
    bool canStart() const;
    QString errorText() const { return errorText_; }
    bool rangeSupported() const { return rangeSupported_; }
    int accelRange() const { return accelRange_; }
    int gyroRange() const { return gyroRange_; }
    QVariantMap sample() const { return sample_; }
    QVariantMap diagnostics() const { return diagnostics_; }
    QVariantList history() const { return history_; }

    void setNicName(const std::string& nic);
    Q_INVOKABLE void connectBus();
    Q_INVOKABLE void disconnectBus();
    Q_INVOKABLE void start(int cycleUs = 1000, bool dcEnabled = false);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void readConfiguration();
    Q_INVOKABLE void applyRanges(int accelG, int gyroDps);
    Q_INVOKABLE void zeroReference();
signals:
    void stateChanged();
    void resultsChanged();
    void logAppended(const QString& line);
    void errorOccurred(const QString& message);
    void sessionConnected(int slaveCount);
    void sessionReleased();
private:
    void refresh();
    void pollDiagnostics();
    void configureRanges(bool write, int accelG, int gyroDps);
    void finishDisconnect(const QString& error);
    void setState(const QString& state, bool busy);
    void fail(const QString& error);
    void post(quint64 generation, std::function<void()> complete);
    void markHistorical();

    BusSessionCoordinator& coordinator_;
    std::unique_ptr<ApplicationSession> session_;
    std::shared_ptr<imu::ImuPipeline> pipeline_;
    QThreadPool workers_;
    QTimer refreshTimer_;
    std::string nicName_;
    QString state_{QStringLiteral("idle")}, errorText_;
    bool ownsSession_{false}, connected_{false}, busy_{false}, rangeSupported_{true};
    bool diagnosticsPending_{false}, dcEnabled_{false};
    int accelRange_{0}, gyroRange_{0};
    quint64 generation_{0};
    QVariantMap sample_, diagnostics_;
    QVariantList history_;
    QElapsedTimer streamClock_;
    qint64 lastDiagnosticsMs_{-1000}, lastRateMs_{0}, lastSequenceMs_{-1};
    qint64 historyEpochNs_{-1}, lastHistoryNs_{-1};
    quint64 lastGoodFrames_{0}, lastHistoryBreak_{0};
    quint32 lastSequence_{0};
};

} // namespace Backend
