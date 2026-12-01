#pragma once

#include "SOEM_interface/EcatMasterBus.h"
#include <QtGlobal>
#include <memory>

namespace Backend {

class ApplicationSession
{
public:
    virtual ~ApplicationSession() = default;
    virtual soem_interface::BusScanResult connectBus(const std::string& nic) = 0;
    virtual void disconnectBus() = 0;
    virtual soem_interface::DcStartResult start(const soem_interface::ApplicationRunOptions& options,
                                               soem_interface::PrepareOutputs prepare,
                                               soem_interface::ConsumeInputs consume) = 0;
    virtual void requestStop() = 0;
    virtual void stop() = 0;
    virtual soem_interface::DcTestSnapshot snapshot() const = 0;
    virtual soem_interface::SdoTransferResult readSdo(int slave, quint16 index, quint8 subindex,
                                                    int size, void* data) = 0;
    virtual soem_interface::SdoTransferResult writeSdo(int slave, quint16 index, quint8 subindex,
                                                     const std::vector<quint8>& data) = 0;
};

std::unique_ptr<ApplicationSession> makeApplicationSession();

} // namespace Backend
