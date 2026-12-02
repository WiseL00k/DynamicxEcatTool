#include "ApplicationSession.h"

#include <exception>
#include <mutex>
#include <stdexcept>

namespace Backend {
namespace {

class MasterApplicationSession final : public ApplicationSession
{
public:
    soem_interface::BusScanResult connectBus(const std::string& nic) override
    {
        auto bus = std::make_shared<soem_interface::EcatMasterBus>(nic);
        { std::lock_guard<std::mutex> lock(mutex_); bus_ = bus; }
        return bus->scanForSlaves();
    }
    void disconnectBus() override
    {
        std::shared_ptr<soem_interface::EcatMasterBus> bus;
        { std::lock_guard<std::mutex> lock(mutex_); bus = std::move(bus_); }
        std::exception_ptr failure;
        if (bus) {
            try { bus->stopApplication(); } catch (...) { failure = std::current_exception(); }
            try {
                const auto snapshot = bus->applicationSnapshot();
                if (!failure && !snapshot.cleanupWarning.empty()) {
                    failure = std::make_exception_ptr(std::runtime_error(
                        "EtherCAT 停止状态未完全确认：" + snapshot.cleanupWarning));
                }
            } catch (...) { if (!failure) failure = std::current_exception(); }
            // Always close the socket even if the application stop reports a failure.
            try { bus->resetExplorer(); } catch (...) { if (!failure) failure = std::current_exception(); }
        }
        bus.reset();
        if (failure) std::rethrow_exception(failure);
    }
    soem_interface::DcStartResult start(const soem_interface::ApplicationRunOptions& options,
                                       soem_interface::PrepareOutputs prepare,
                                       soem_interface::ConsumeInputs consume) override
    {
        auto bus = current();
        return bus ? bus->startApplication(options, std::move(prepare), std::move(consume))
                   : soem_interface::DcStartResult{false, false, "EtherCAT 会话已断开"};
    }
    void requestStop() override { if (auto bus = current()) bus->requestApplicationStop(); }
    void stop() override { if (auto bus = current()) bus->stopApplication(); }
    soem_interface::DcTestSnapshot snapshot() const override
    { auto bus = current(); return bus ? bus->applicationSnapshot() : soem_interface::DcTestSnapshot{}; }
    soem_interface::SdoTransferResult readSdo(int slave, quint16 index, quint8 subindex, int size, void* data) override
    {
        auto bus = current();
        if (bus) return bus->sdoReadDetailed(quint16(slave), index, subindex, false, size, data);
        soem_interface::SdoTransferResult r; r.error = "EtherCAT 会话已断开"; return r;
    }
    soem_interface::SdoTransferResult writeSdo(int slave, quint16 index, quint8 subindex, const std::vector<quint8>& data) override
    {
        auto bus = current();
        if (bus) return bus->sdoWriteDetailed(quint16(slave), index, subindex, false, int(data.size()), data.data());
        soem_interface::SdoTransferResult r; r.error = "EtherCAT 会话已断开"; return r;
    }
private:
    std::shared_ptr<soem_interface::EcatMasterBus> current() const
    { std::lock_guard<std::mutex> lock(mutex_); return bus_; }
    mutable std::mutex mutex_;
    std::shared_ptr<soem_interface::EcatMasterBus> bus_;
};

} // namespace

std::unique_ptr<ApplicationSession> makeApplicationSession()
{
    return std::make_unique<MasterApplicationSession>();
}

} // namespace Backend
