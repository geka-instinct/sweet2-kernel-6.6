// SPDX-License-Identifier: Apache-2.0
/*
 * IFingerprint side of the skeleton: getSensorProps + createSession.
 *
 * SensorProps honesty: sensorId, type, strength and
 * maxEnrollmentsPerUser are NOT measured for this unit yet.
 *  - type: side-mounted sensor; AIDL enum candidate is
 *    POWER_BUTTON, to confirm against the stock HAL's props.
 *  - strength: STRONG vs CONVENIENCE decides whether authenticate
 *    may return a HAT; claiming STRONG unproven would be a
 *    security claim, so props are withheld (empty list) until the
 *    stock props / CDD class are measured. An empty list means
 *    the framework sees no fingerprint sensor -- which is the
 *    truth while the kernel node is disabled and the TA protocol
 *    is unknown.
 *  - supportsDetectInteraction: false until proven.
 */
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Session.h"
#include "TeeTransport.h"

namespace sweet_k6a::fingerprint {

struct SensorProps {
    int32_t sensorId = 0;
    std::string sensorType;       // TODO measure: expect POWER_BUTTON
    std::string sensorStrength;   // TODO measure: STRONG or CONVENIENCE
    int32_t maxEnrollmentsPerUser = 0;  // TODO measure
    bool supportsDetectInteraction = false;
    bool propsMeasured = false;   // gate: false -> withheld
};

class FingerprintHal {
  public:
    explicit FingerprintHal(TeeTransport* transport) : transport_(transport) {}

    // Empty while props are unmeasured (see header). Never a
    // fabricated STRONG sensor.
    std::vector<SensorProps> getSensorProps() const;

    // One active session per sensor, per AIDL: a second
    // createSession while one is open returns nullopt with the
    // reason in *errorOut, it does not silently replace it.
    std::optional<std::shared_ptr<Session>> createSession(
        int32_t sensorId, int32_t userId, SessionCallback* callback,
        std::string* errorOut);

    void onSessionClosed() { activeSession_.reset(); }

  private:
    TeeTransport* transport_;  // not owned
    SensorProps props_;        // propsMeasured=false for now
    std::weak_ptr<Session> activeSession_;
};

}  // namespace sweet_k6a::fingerprint
