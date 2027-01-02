// SPDX-License-Identifier: Apache-2.0
/*
 * Host test for the fingerprint HAL skeleton state machine.
 * Build: g++ -std=c++17 -Wall -Wextra -Werror \
 *   Session.cpp TeeTransport.cpp FingerprintHal.cpp host_test.cpp \
 *   -o /tmp/fingerprint-host-test && /tmp/fingerprint-host-test
 *
 * The point of these tests is the honesty contract: with the real
 * (ENOSYS) transport, no path may emit a success callback, an
 * empty enrollment list, a fabricated challenge, or a cleared
 * lockout. A mock transport additionally checks cancellation and
 * busy-state handling.
 */
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

#include "FingerprintHal.h"

using namespace sweet_k6a::fingerprint;

namespace {

struct Recorder : SessionCallback {
    std::vector<std::string> events;
    void onChallengeGenerated(int64_t c) override {
        events.push_back("challengeGenerated:" + std::to_string(c));
    }
    void onChallengeRevoked(int64_t c) override {
        events.push_back("challengeRevoked:" + std::to_string(c));
    }
    void onAcquired(int32_t, int32_t) override { events.push_back("acquired"); }
    void onError(Error e, int32_t) override {
        events.push_back("error:" + std::to_string(static_cast<int>(e)));
    }
    void onEnrollmentProgress(int32_t id, int32_t remaining) override {
        events.push_back("enrollProgress:" + std::to_string(id) + ":" +
                         std::to_string(remaining));
    }
    void onAuthenticationSucceeded(int32_t, const HardwareAuthToken&) override {
        events.push_back("authSucceeded");
    }
    void onAuthenticationFailed() override { events.push_back("authFailed"); }
    void onLockoutTimed(int64_t) override { events.push_back("lockoutTimed"); }
    void onLockoutPermanent() override { events.push_back("lockoutPermanent"); }
    void onLockoutCleared() override { events.push_back("lockoutCleared"); }
    void onInteractionDetected() override { events.push_back("interaction"); }
    void onEnrollmentsEnumerated(const std::vector<int32_t>&) override {
        events.push_back("enumerated");
    }
    void onEnrollmentsRemoved(const std::vector<int32_t>&) override {
        events.push_back("removed");
    }
    void onAuthenticatorIdRetrieved(int64_t) override {
        events.push_back("authenticatorId");
    }
    void onAuthenticatorIdInvalidated(int64_t) override {
        events.push_back("authenticatorIdInvalidated");
    }
    void onSessionClosed() override { events.push_back("sessionClosed"); }

    bool has(const std::string& prefix) const {
        for (const auto& e : events)
            if (e.rfind(prefix, 0) == 0) return true;
        return false;
    }
    void assertNoSuccess() const {
        assert(!has("authSucceeded"));
        assert(!has("enrollProgress"));
        assert(!has("enumerated"));
        assert(!has("removed"));
        assert(!has("lockoutCleared"));
        assert(!has("challengeGenerated"));
        assert(!has("authenticatorId"));
        assert(!has("interaction"));
    }
};

// Transport whose steps succeed, to exercise state handling past
// the open() gate. Still must not produce a success callback:
// the TA reply format is unknown, so enroll/auth end in error.
struct MockTransport : TeeTransport {
    Session* cancelSessionOnCommand = nullptr;
    TransportResult open() override { return {}; }
    void close() override {}
    TransportResult power(bool) override { return {}; }
    TransportResult reset() override { return {}; }
    TransportResult command(TaMessage*) override {
        if (cancelSessionOnCommand) cancelSessionOnCommand->cancelActive();
        return {};
    }
    TransportResult waitForIrq(int) override { return {}; }
    TransportResult clearIrq() override { return {}; }
    bool available() const override { return true; }
};

int passed = 0;
void ok(const char* name) { std::printf("ok %d - %s\n", ++passed, name); }

}  // namespace

int main() {
    // 1. Real transport: every operation errors, none succeeds.
    {
        FpcTeeTransport transport;
        Recorder rec;
        Session session(0, 0, &rec, &transport);
        session.generateChallenge();
        HardwareAuthToken hat;
        hat.challenge = 12345;
        session.enroll(hat);
        session.authenticate(999);
        session.detectInteraction();
        session.enumerateEnrollments();
        session.removeEnrollments({1});
        session.getAuthenticatorId();
        session.invalidateAuthenticatorId();
        session.resetLockout(hat);
        rec.assertNoSuccess();
        assert(rec.has("error:"));
        assert(session.state() == State::kIdle);
        ok("real ENOSYS transport: all ops error, zero success callbacks");
    }
    // 2. Enroll with a never-issued challenge is rejected even
    //    with a working mock transport.
    {
        MockTransport transport;
        Recorder rec;
        Session session(0, 0, &rec, &transport);
        HardwareAuthToken hat;
        hat.challenge = 42;
        session.enroll(hat);
        rec.assertNoSuccess();
        assert(rec.has("error:2"));  // UNABLE_TO_PROCESS
        ok("enroll rejects unissued HAT challenge");
    }
    // 3. Mock transport: authenticate reaches the TA command and
    //    still ends in error (reply format unknown), never success.
    {
        MockTransport transport;
        Recorder rec;
        Session session(0, 0, &rec, &transport);
        session.authenticate(7);
        rec.assertNoSuccess();
        assert(rec.has("error:2"));
        assert(session.state() == State::kIdle);
        ok("authenticate with mock transport still cannot fake success");
    }
    // 4. Cancellation during the TA command -> onError(CANCELED).
    {
        MockTransport transport;
        Recorder rec;
        Session session(0, 0, &rec, &transport);
        transport.cancelSessionOnCommand = &session;
        session.authenticate(7);
        rec.assertNoSuccess();
        assert(rec.has("error:5"));  // CANCELED
        assert(session.state() == State::kIdle);
        ok("cancel during TA command ends with CANCELED, back to idle");
    }
    // 5. Pointer/UI callbacks are no-ops (side sensor).
    {
        FpcTeeTransport transport;
        Recorder rec;
        Session session(0, 0, &rec, &transport);
        session.onPointerDown(0, 0, 0, 0.0f, 0.0f);
        session.onPointerUp(0);
        session.onUiReady();
        assert(rec.events.empty());
        ok("onPointerDown/Up/onUiReady are silent no-ops");
    }
    // 6. revokeChallenge always notifies, even for unknown ids.
    {
        FpcTeeTransport transport;
        Recorder rec;
        Session session(0, 0, &rec, &transport);
        session.revokeChallenge(31337);
        assert(rec.has("challengeRevoked:31337"));
        ok("revokeChallenge notifies for unknown challenge");
    }
    // 7. Close: idle closes once; operations after close error.
    {
        FpcTeeTransport transport;
        Recorder rec;
        Session session(0, 0, &rec, &transport);
        session.close();
        assert(rec.has("sessionClosed"));
        rec.events.clear();
        session.authenticate(1);
        assert(rec.has("error:"));
        rec.assertNoSuccess();
        ok("closed session rejects operations");
    }
    // 8. HAL: props withheld while unmeasured; one active session.
    {
        FpcTeeTransport transport;
        FingerprintHal hal(&transport);
        assert(hal.getSensorProps().empty());
        Recorder rec;
        std::string error;
        auto first = hal.createSession(0, 0, &rec, &error);
        assert(first.has_value());
        auto second = hal.createSession(0, 0, &rec, &error);
        assert(!second.has_value());
        assert(!error.empty());
        (*first)->close();
        auto third = hal.createSession(0, 0, &rec, &error);
        assert(third.has_value());
        ok("props withheld unmeasured; single active session enforced");
    }
    std::printf("all %d host tests passed\n", passed);
    return 0;
}
