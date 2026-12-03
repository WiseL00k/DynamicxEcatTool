#pragma once

#include "CanfdProtocol.h"
#include "Backend/Ethercat/ApplicationSession.h"
#include <atomic>
#include <memory>

namespace Backend {

using CanfdSession = ApplicationSession;

struct CanfdConfigResult {
    bool success{false};
    QString error;
    std::vector<canfd::ChannelConfig> configs;
};

std::unique_ptr<CanfdSession> makeCanfdSession();
bool verifyCanfdIdentity(CanfdSession& session, int slave, QString& error, quint32* revision = nullptr);
CanfdConfigResult readCanfdConfiguration(CanfdSession& session, const std::vector<int>& slaves,
                                        const std::atomic<bool>& cancel);
CanfdConfigResult applyCanfdConfiguration(CanfdSession& session,
                                         const std::vector<canfd::ChannelConfig>& configs,
                                         const std::atomic<bool>& cancel);

} // namespace Backend
