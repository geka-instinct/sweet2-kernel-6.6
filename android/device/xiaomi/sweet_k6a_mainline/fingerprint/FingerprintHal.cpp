// SPDX-License-Identifier: Apache-2.0
#include "FingerprintHal.h"

namespace sweet_k6a::fingerprint {

std::vector<SensorProps> FingerprintHal::getSensorProps() const {
    if (!props_.propsMeasured) return {};
    return {props_};
}

std::optional<std::shared_ptr<Session>> FingerprintHal::createSession(
    int32_t sensorId, int32_t userId, SessionCallback* callback,
    std::string* errorOut) {
    if (callback == nullptr) {
        if (errorOut) *errorOut = "createSession: null callback";
        return std::nullopt;
    }
    if (auto active = activeSession_.lock();
        active && active->state() != State::kClosed) {
        if (errorOut)
            *errorOut = "createSession: a session is already active; "
                        "close it first";
        return std::nullopt;
    }
    auto session =
        std::make_shared<Session>(sensorId, userId, callback, transport_);
    activeSession_ = session;
    return session;
}

}  // namespace sweet_k6a::fingerprint
