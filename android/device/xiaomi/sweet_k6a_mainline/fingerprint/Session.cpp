// SPDX-License-Identifier: Apache-2.0
#include "Session.h"

#include <cerrno>
#include <cstdio>

namespace sweet_k6a::fingerprint {

namespace {
void logLine(const char* what, const std::string& why) {
    std::fprintf(stderr, "fingerprint-hal-skeleton: %s: %s\n", what, why.c_str());
}
}  // namespace

bool Session::beginOperation(State next) {
    if (state_ == State::kClosed) {
        callback_->onError(Error::kUnableToProcess, 0);
        logLine("operation", "session already closed");
        return false;
    }
    if (state_ != State::kIdle) {
        // ISession allows one non-interrupting operation at a time.
        callback_->onError(Error::kUnableToProcess, 0);
        logLine("operation", "another operation already in flight");
        return false;
    }
    state_ = next;
    return true;
}

void Session::failOperation(Error error, const std::string& why) {
    logLine("onError", why);
    state_ = State::kIdle;
    activeCancellation_.reset();
    callback_->onError(error, 0);
}

bool Session::runTaOperation(const char* what, Cancellation* cancellation) {
    // The real sequence once the TA protocol exists: open (loads
    // fpcswt), power on, reset, send the enroll/authenticate
    // command, wait for the finger irq, read the TA verdict.
    // Every step is checked; any failure is the operation's error,
    // never a success callback.
    struct Step {
        const char* name;
        TransportResult result;
    };
    auto checkCancel = [&]() {
        if (cancellation != nullptr && cancellation->cancelled()) {
            failOperation(Error::kCanceled, std::string(what) + " canceled");
            return true;
        }
        return false;
    };

    TransportResult r = transport_->open();
    if (!r.ok()) {
        failOperation(Error::kHwUnavailable,
                      std::string(what) + ": open: " + r.reason);
        return false;
    }
    if (checkCancel()) return false;

    r = transport_->power(true);
    if (!r.ok()) {
        failOperation(Error::kHwUnavailable,
                      std::string(what) + ": power: " + r.reason);
        return false;
    }
    if (checkCancel()) return false;

    r = transport_->reset();
    if (!r.ok()) {
        failOperation(Error::kHwUnavailable,
                      std::string(what) + ": reset: " + r.reason);
        return false;
    }
    if (checkCancel()) return false;

    TaMessage message{};  // command bytes: TA protocol unknown, see header
    r = transport_->command(&message);
    if (!r.ok()) {
        failOperation(Error::kUnableToProcess,
                      std::string(what) + ": TA command: " + r.reason);
        return false;
    }
    if (checkCancel()) return false;

    r = transport_->waitForIrq(/*timeoutMs=*/30000);
    if (!r.ok()) {
        failOperation(Error::kTimeout,
                      std::string(what) + ": irq wait: " + r.reason);
        return false;
    }
    return !checkCancel();
}

void Session::generateChallenge() {
    if (!beginOperation(State::kIdle)) return;  // stays idle, not busy
    // Challenge must come from the TA. Ask it; today that fails
    // explicitly instead of inventing a number locally.
    TransportResult r = transport_->open();
    if (!r.ok()) {
        failOperation(Error::kHwUnavailable, "generateChallenge: " + r.reason);
        return;
    }
    TaMessage message{};
    r = transport_->command(&message);
    if (!r.ok()) {
        failOperation(Error::kUnableToProcess,
                      "generateChallenge: TA command: " + r.reason);
        return;
    }
    // Unreachable until the TA protocol is known: parse the
    // challenge out of the reply, remember it, report it.
    failOperation(Error::kUnableToProcess,
                  "generateChallenge: TA reply format unknown");
}

void Session::revokeChallenge(int64_t challenge) {
    challenges_.erase(challenge);
    // AIDL contract: notify even if the challenge did not exist.
    // TA-side revocation joins once the protocol is known; the
    // local set is the only state this skeleton can truthfully drop.
    callback_->onChallengeRevoked(challenge);
}

std::shared_ptr<Cancellation> Session::enroll(const HardwareAuthToken& hat) {
    auto cancellation = std::make_shared<Cancellation>();
    if (!beginOperation(State::kEnrolling)) return cancellation;
    activeCancellation_ = cancellation;
    if (challenges_.count(hat.challenge) == 0) {
        failOperation(Error::kUnableToProcess,
                      "enroll: HAT challenge was never issued by this session");
        return cancellation;
    }
    challenges_.erase(hat.challenge);
    if (!runTaOperation("enroll", cancellation.get())) return cancellation;
    // Unreachable today. Real completion also needs: enrollmentId
    // + remaining from the TA, authenticatorId rotation persisted
    // under /data/vendor_de/<user>/fpdata, then progress callbacks.
    failOperation(Error::kUnableToProcess,
                  "enroll: TA enroll protocol unknown");
    return cancellation;
}

std::shared_ptr<Cancellation> Session::authenticate(int64_t operationId) {
    (void)operationId;  // wrapped into the HAT only on a real success
    auto cancellation = std::make_shared<Cancellation>();
    if (!beginOperation(State::kAuthenticating)) return cancellation;
    activeCancellation_ = cancellation;
    if (!runTaOperation("authenticate", cancellation.get())) return cancellation;
    failOperation(Error::kUnableToProcess,
                  "authenticate: TA authenticate protocol unknown");
    return cancellation;
}

std::shared_ptr<Cancellation> Session::detectInteraction() {
    auto cancellation = std::make_shared<Cancellation>();
    if (!beginOperation(State::kDetecting)) return cancellation;
    activeCancellation_ = cancellation;
    // SensorProps will declare supportsDetectInteraction=false
    // until proven; AIDL then requires exactly this error.
    failOperation(Error::kUnableToProcess,
                  "detectInteraction: not supported by this HAL yet");
    return cancellation;
}

void Session::enumerateEnrollments() {
    if (!beginOperation(State::kIdle)) return;
    // Returning an empty list would claim "no fingers enrolled",
    // which we do not know. Error until TA storage is readable.
    failOperation(Error::kUnableToProcess,
                  "enumerateEnrollments: TA enrollment storage unknown");
}

void Session::removeEnrollments(const std::vector<int32_t>&) {
    if (!beginOperation(State::kIdle)) return;
    failOperation(Error::kUnableToProcess,
                  "removeEnrollments: TA enrollment storage unknown");
}

void Session::getAuthenticatorId() {
    if (!beginOperation(State::kIdle)) return;
    // 0 means "none enrolled" for STRONG sensors; unknown here,
    // so error rather than a fabricated id or a false 0.
    failOperation(Error::kUnableToProcess,
                  "getAuthenticatorId: authenticator id storage unknown");
}

void Session::invalidateAuthenticatorId() {
    if (!beginOperation(State::kIdle)) return;
    failOperation(Error::kUnableToProcess,
                  "invalidateAuthenticatorId: storage unknown");
}

void Session::resetLockout(const HardwareAuthToken&) {
    if (!beginOperation(State::kIdle)) return;
    // HAT verification is a TA job; without it, clearing lockout
    // locally would be a security lie.
    failOperation(Error::kUnableToProcess,
                  "resetLockout: HAT verification needs the TA protocol");
}

void Session::close() {
    if (state_ == State::kClosed) {
        callback_->onSessionClosed();
        return;
    }
    if (state_ != State::kIdle) {
        // AIDL: cancel the in-flight operation first.
        callback_->onError(Error::kUnableToProcess, 0);
        logLine("close", "operation in flight; cancel it first");
        return;
    }
    state_ = State::kClosed;
    transport_->close();
    callback_->onSessionClosed();
}

}  // namespace sweet_k6a::fingerprint
