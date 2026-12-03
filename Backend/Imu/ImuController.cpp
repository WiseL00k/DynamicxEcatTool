#include "ImuController.h"
#include "ImuMailbox.h"
#include "ImuPipeline.h"

#include <QMetaObject>
#include <chrono>
#include <exception>

namespace Backend {
namespace {

constexpr auto Owner = BusSessionCoordinator::Mode::Imu;
constexpr int DiagnosticsPeriodMs = 1000;

QString exceptionMessage()
{
    try { throw; }
    catch (const std::exception& e) { return QStringLiteral("IMU 通信异常：%1").arg(QString::fromUtf8(e.what())); }
    catch (...) { return QStringLiteral("IMU 通信发生未知异常"); }
}

void appendError(QString& error, const QString& extra)
{
    if (extra.isEmpty()) return;
    if (!error.isEmpty()) error += QLatin1Char('\n');
    error += extra;
}

template <size_t N>
QVariantList values(const std::array<double, N>& items)
{
    QVariantList result;
    result.reserve(N);
    for (double value : items) result.append(value);
    return result;
}

} // namespace

ImuController::ImuController(BusSessionCoordinator& coordinator, QObject* parent)
    : ImuController(coordinator, makeApplicationSession(), parent) {}

ImuController::ImuController(BusSessionCoordinator& coordinator, std::unique_ptr<ApplicationSession> session,
                             QObject* parent)
    : QObject(parent), coordinator_(coordinator), session_(std::move(session))
{
    Q_ASSERT(session_);
    workers_.setMaxThreadCount(1);
    refreshTimer_.setInterval(33);
    connect(&refreshTimer_, &QTimer::timeout, this, &ImuController::refresh);
}

ImuController::~ImuController()
{
    refreshTimer_.stop();
    ++generation_;
    if (ownsSession_) {
        try { session_->requestStop(); } catch (...) {}
        workers_.start([this] { try { session_->disconnectBus(); } catch (...) {} });
    }
    workers_.waitForDone();
    if (pipeline_) pipeline_->stop();
    if (ownsSession_) coordinator_.release(Owner);
}

QString ImuController::statusText() const
{
    if (state_ == "connecting") return QStringLiteral("正在识别从站");
    if (state_ == "starting") return QStringLiteral("正在进入 OP");
    if (state_ == "stopping") return QStringLiteral("正在返回 PRE-OP");
    if (state_ == "disconnecting") return QStringLiteral("正在断开");
    if (state_ == "faulted") return QStringLiteral("故障 · 请重新连接");
    if (running()) return busy_ ? QStringLiteral("OP · 正在配置") : QStringLiteral("OP · 采集中");
    if (connected_) return busy_ ? QStringLiteral("PRE-OP · 正在配置") : QStringLiteral("PRE-OP · 已连接");
    return QStringLiteral("未连接");
}

bool ImuController::canStart() const
{
    return connected_ && !busy_ && state_ == "preop"
        && (!rangeSupported_ || (accelRange_ > 0 && gyroRange_ > 0));
}

void ImuController::setNicName(const std::string& nic)
{
    if (!ownsSession_) nicName_ = nic;
}

void ImuController::setState(const QString& state, bool busy)
{
    state_ = state;
    busy_ = busy;
    emit stateChanged();
}

void ImuController::fail(const QString& error)
{
    if (error.isEmpty()) return;
    errorText_ = error;
    emit resultsChanged();
    emit logAppended(error);
    emit errorOccurred(error);
}

// All operations are serialized on workers_. Destruction joins the pool before
// QObject teardown; stale queued completions cannot reopen a stopped session.
void ImuController::post(quint64 generation, std::function<void()> complete)
{
    QMetaObject::invokeMethod(this, [this, generation, complete = std::move(complete)] {
        if (generation == generation_) complete();
    }, Qt::QueuedConnection);
}

void ImuController::connectBus()
{
    if (active() || busy_) return;
    if (nicName_.empty()) { fail(QStringLiteral("请选择用于 IMU 的网卡")); return; }
    QString error;
    if (!coordinator_.tryAcquire(Owner, error)) { fail(error); return; }
    ownsSession_ = true;
    rangeSupported_ = true;
    accelRange_ = gyroRange_ = 0;
    sample_.clear(); diagnostics_.clear(); history_.clear(); errorText_.clear();
    const auto generation = ++generation_;
    setState(QStringLiteral("connecting"), true);
    emit resultsChanged();
    workers_.start([this, generation, nic = nicName_] {
        bool verified = false, unsupported = false;
        int accel = 0, gyro = 0;
        QString error;
        try {
            const auto scan = session_->connectBus(nic);
            std::string mismatch;
            if (!imu::validateScan(scan, mismatch)) error = QString::fromStdString(mismatch);
            else if (imu::verifyIdentity(*session_, error)) {
                verified = true;
                imu::readRanges(*session_, accel, gyro, error, &unsupported);
            }
        } catch (...) { appendError(error, exceptionMessage()); }
        if (!verified) {
            try { session_->disconnectBus(); } catch (...) { appendError(error, exceptionMessage()); }
        }
        post(generation, [this, verified, unsupported, accel, gyro, error] {
            if (!verified) { finishDisconnect(error); return; }
            connected_ = true;
            rangeSupported_ = !unsupported;
            accelRange_ = accel; gyroRange_ = gyro;
            setState(QStringLiteral("preop"), false);
            emit sessionConnected(1);
            emit logAppended(QStringLiteral("已核对单个 IMU 从站的身份与 PDO 映射"));
            if (unsupported) emit logAppended(QStringLiteral("固件未提供量程对象，可继续采集"));
            else fail(error);
            emit resultsChanged();
        });
    });
}

void ImuController::finishDisconnect(const QString& error)
{
    connected_ = false;
    if (ownsSession_) coordinator_.release(Owner);
    ownsSession_ = false;
    markHistorical();
    setState(QStringLiteral("idle"), false);
    emit sessionReleased();
    emit resultsChanged();
    if (!error.isEmpty()) fail(error);
}

void ImuController::disconnectBus()
{
    if (!ownsSession_ || state_ == "disconnecting") return;
    const auto generation = ++generation_;
    refreshTimer_.stop();
    setState(QStringLiteral("disconnecting"), true);
    try { session_->requestStop(); } catch (...) {}
    workers_.start([this, generation, pipeline = pipeline_] {
        QString error;
        try { session_->disconnectBus(); } catch (...) { error = exceptionMessage(); }
        if (pipeline) pipeline->stop();
        post(generation, [this, error] {
            pipeline_.reset();
            finishDisconnect(error);
        });
    });
}

void ImuController::start(int cycleUs, bool dcEnabled)
{
    if (!canStart()) { fail(QStringLiteral("请先连接 IMU，并确认量程读取状态")); return; }
    if (cycleUs != 1000) { fail(QStringLiteral("IMU 采集周期为 1000 µs")); return; }
    const auto generation = ++generation_;
    dcEnabled_ = dcEnabled;
    sample_.clear(); history_.clear(); diagnostics_.clear(); errorText_.clear();
    lastGoodFrames_ = lastHistoryBreak_ = 0; lastRateMs_ = 0; lastSequenceMs_ = -1;
    lastHistoryNs_ = historyEpochNs_ = -1;
    lastDiagnosticsMs_ = -DiagnosticsPeriodMs; diagnosticsPending_ = false;
    streamClock_.start();
    try { pipeline_ = std::make_shared<imu::ImuPipeline>(); }
    catch (...) { fail(exceptionMessage()); return; }
    setState(QStringLiteral("starting"), true);
    emit resultsChanged();
    workers_.start([this, generation, cycleUs, dcEnabled, pipeline = pipeline_] {
        soem_interface::DcStartResult result;
        QString cleanup;
        try {
            result = session_->start({cycleUs, dcEnabled, 0}, {},
                [pipeline](const auto& cycle) { pipeline->consume(cycle); });
        } catch (...) { result.error = exceptionMessage().toStdString(); }
        if (!result.success) {
            try {
                session_->stop();
                cleanup = QString::fromStdString(session_->snapshot().cleanupWarning);
            } catch (...) { cleanup = exceptionMessage(); }
            pipeline->stop();
        }
        post(generation, [this, result, cleanup] {
            if (!result.success) {
                pipeline_.reset();
                setState(cleanup.isEmpty() ? QStringLiteral("preop") : QStringLiteral("faulted"), false);
                QString error = QString::fromStdString(result.error);
                appendError(error, cleanup);
                fail(error);
                return;
            }
            streamClock_.restart();
            setState(QStringLiteral("running"), false);
            emit logAppended(dcEnabled_ ? QStringLiteral("IMU 已进入 OP，启用 1 kHz SYNC0")
                                        : QStringLiteral("IMU 已进入 OP，采用 1 kHz 自由运行"));
            refreshTimer_.start();
            refresh();
        });
    });
}

void ImuController::stop()
{
    if (!running() && state_ != "starting") return;
    // A stop can supersede the queued UI result of an in-flight range change.
    // The mailbox job still completes before stop on the serialized worker.
    const bool reconcileRanges = running() && busy_;
    const auto generation = ++generation_;
    refreshTimer_.stop();
    setState(QStringLiteral("stopping"), true);
    try { session_->requestStop(); } catch (...) {}
    workers_.start([this, generation, pipeline = pipeline_, reconcileRanges] {
        QString error, cleanup;
        int accel = 0, gyro = 0;
        bool unsupported = false;
        try {
            session_->stop();
            const auto snapshot = session_->snapshot();
            error = QString::fromStdString(snapshot.error);
            cleanup = QString::fromStdString(snapshot.cleanupWarning);
        } catch (...) { cleanup = exceptionMessage(); }
        if (pipeline) pipeline->stop();
        if (reconcileRanges && cleanup.isEmpty()) {
            QString readError;
            try { imu::readRanges(*session_, accel, gyro, readError, &unsupported); }
            catch (...) { readError = exceptionMessage(); }
            appendError(error, readError);
        }
        post(generation, [this, error, cleanup, reconcileRanges, accel, gyro, unsupported] {
            pipeline_.reset();
            markHistorical();
            if (reconcileRanges) {
                accelRange_ = accel; gyroRange_ = gyro; rangeSupported_ = !unsupported;
            }
            setState(cleanup.isEmpty() ? QStringLiteral("preop") : QStringLiteral("faulted"), false);
            QString message = error;
            appendError(message, cleanup);
            if (!message.isEmpty()) fail(message);
            else emit logAppended(QStringLiteral("已停止采集，从站返回 PRE-OP"));
            emit resultsChanged();
        });
    });
}

void ImuController::markHistorical()
{
    if (!sample_.isEmpty()) {
        sample_["historical"] = true;
        sample_["valid"] = false;
    }
    if (!diagnostics_.isEmpty()) {
        diagnostics_["dcVerified"] = false;
        diagnostics_.remove("phaseErrorNs");
    }
}

void ImuController::readConfiguration() { configureRanges(false, 0, 0); }
void ImuController::applyRanges(int accelG, int gyroDps) { configureRanges(true, accelG, gyroDps); }

void ImuController::configureRanges(bool write, int accelG, int gyroDps)
{
    if (!connected_ || busy_ || (state_ != "preop" && !running())) return;
    if (write && (!rangeSupported_ || !imu::validAccelRange(accelG) || !imu::validGyroRange(gyroDps))) {
        fail(QStringLiteral("当前固件或所选量程不支持写入")); return;
    }
    if (pipeline_ && write) pipeline_->pauseInput(true);
    errorText_.clear();
    const auto generation = generation_;
    setState(state_, true);
    workers_.start([this, generation, write, accelG, gyroDps, knownAccel = accelRange_, knownGyro = gyroRange_] {
        int accel = 0, gyro = 0;
        bool unsupported = false;
        QString error, readError;
        if (write) {
            try { imu::writeRanges(*session_, accelG, gyroDps, error, knownAccel, knownGyro); }
            catch (...) { error = exceptionMessage(); }
        }
        try {
            if (imu::readRanges(*session_, accel, gyro, readError, &unsupported) && write
                && (accel != accelG || gyro != gyroDps) && error.isEmpty())
                error = QStringLiteral("量程回读与请求不一致，请核对实际值");
        } catch (...) { readError = exceptionMessage(); }
        appendError(error, readError);
        post(generation, [this, write, accel, gyro, unsupported, error] {
            accelRange_ = accel; gyroRange_ = gyro; rangeSupported_ = !unsupported;
            if (pipeline_ && write) pipeline_->pauseInput(false);
            setState(state_, false);
            if (!error.isEmpty()) fail(error);
            else emit logAppended(QStringLiteral("量程回读：±%1 g，±%2 °/s").arg(accel).arg(gyro));
            emit resultsChanged();
        });
    });
}

void ImuController::zeroReference()
{
    if (running() && !busy_ && pipeline_) pipeline_->zeroReference();
}

void ImuController::refresh()
{
    if (!running() || !pipeline_) return;
    soem_interface::DcTestSnapshot bus;
    try { bus = session_->snapshot(); }
    catch (...) { fail(exceptionMessage()); stop(); return; }
    if (bus.finished) { stop(); return; }
    const auto data = pipeline_->snapshot();
    const auto nowNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    const auto elapsed = streamClock_.elapsed();
    diagnostics_["wkc"] = bus.wkc;
    diagnostics_["expectedWkc"] = bus.expectedWkc;
    diagnostics_["missedCycles"] = qulonglong(bus.missedCycles);
    diagnostics_["wkcErrors"] = qulonglong(bus.wkcErrorCount);
    diagnostics_["actualCycleUs"] = bus.actualCycleNs / 1000.0;
    diagnostics_["dcEnabled"] = dcEnabled_;
    diagnostics_["dcVerified"] = dcEnabled_ && !bus.slaves.empty() && bus.slaves.front().sync0Verified;
    if (dcEnabled_ && bus.phaseValid) diagnostics_["phaseErrorNs"] = qlonglong(bus.phaseErrorNs);
    else diagnostics_.remove("phaseErrorNs");
    diagnostics_["queueDrops"] = qulonglong(data.queueDrops);
    diagnostics_["goodFrames"] = qulonglong(data.goodFrames);
    if (elapsed - lastRateMs_ >= 500) {
        diagnostics_["receivedHz"] = 1000.0 * (data.goodFrames - lastGoodFrames_) / (elapsed - lastRateMs_);
        lastRateMs_ = elapsed; lastGoodFrames_ = data.goodFrames;
    }
    if (data.hasSample) {
        const bool valid = data.valid && nowNs - data.hostTimeNs < 100000000;
        const auto acceleration = values(data.sample.acceleration);
        const auto angularVelocity = values(data.sample.angularVelocity);
        sample_ = {{"temperature",data.sample.temperature},{"status",int(data.sample.status)},
                   {"acceleration",acceleration},{"angularVelocity",angularVelocity},
                   {"orientation",values(data.sample.orientation)},{"complementary",values(data.complementary)},
                   {"ekf",values(data.ekf)},{"mahony",values(data.mahony)},{"boardRelative",values(data.board)},
                   {"complementaryEuler",values(imu::eulerDegrees(data.complementary))},
                   {"ekfEuler",values(imu::eulerDegrees(data.ekf))},{"mahonyEuler",values(imu::eulerDegrees(data.mahony))},
                   {"boardEuler",values(imu::eulerDegrees(data.board))},
                   {"poseReady",data.poseReady},{"boardReady",data.boardReady},{"valid",valid},{"historical",false}};
        if (valid && data.hostTimeNs != lastHistoryNs_) {
            if (historyEpochNs_ < 0) historyEpochNs_ = data.hostTimeNs;
            const double time = (data.hostTimeNs - historyEpochNs_) / 1e9;
            if (lastHistoryBreak_ != data.discontinuities && !history_.isEmpty())
                history_.append(QVariantMap{{"time",time}});
            lastHistoryBreak_ = data.discontinuities;
            history_.append(QVariantMap{{"time",time},{"acceleration",acceleration},{"angularVelocity",angularVelocity}});
            lastHistoryNs_ = data.hostTimeNs;
            while (history_.size() > 320 || history_.front().toMap().value("time").toDouble() < time - 10.0)
                history_.removeFirst();
        }
    }
    if (!busy_ && !diagnosticsPending_ && elapsed - lastDiagnosticsMs_ >= DiagnosticsPeriodMs)
        pollDiagnostics();
    emit resultsChanged();
}

void ImuController::pollDiagnostics()
{
    const auto generation = generation_;
    lastDiagnosticsMs_ = streamClock_.elapsed();
    diagnosticsPending_ = true;
    workers_.start([this, generation] {
        QVariantMap result;
        QString error;
        try { result = imu::readDiagnostics(*session_, error); }
        catch (...) { error = exceptionMessage(); }
        post(generation, [this, result, error] {
            diagnosticsPending_ = false;
            for (const auto* key : {"sequence","ageUs","droppedSamples","i2cErrors","maxLatencyUs","sensorHz"})
                diagnostics_.remove(key);
            for (auto it = result.cbegin(); it != result.cend(); ++it)
                diagnostics_.insert(it.key(), it.value());
            const auto elapsed = streamClock_.elapsed();
            if (result.contains("sequence")) {
                const auto sequence = result.value("sequence").toUInt();
                const auto duration = elapsed - lastSequenceMs_;
                // Unsigned subtraction supports one 32-bit wrap. A sensor reset
                // gives an implausibly large delta for the fixed 1 kHz device.
                const quint32 count = sequence - lastSequence_;
                if (lastSequenceMs_ >= 0 && duration > 0 && count <= 2.0 * duration)
                    diagnostics_["sensorHz"] = count * 1000.0 / duration;
                lastSequence_ = sequence; lastSequenceMs_ = elapsed;
            } else lastSequenceMs_ = -1;
            if (!error.isEmpty()) diagnostics_["sdoError"] = error;
            else diagnostics_.remove("sdoError");
            emit resultsChanged();
        });
    });
}

} // namespace Backend
