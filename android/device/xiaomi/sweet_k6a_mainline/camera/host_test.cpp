// SPDX-License-Identifier: Apache-2.0
/*
 * Host test: pieces connect end to end against a mock backend,
 * and the stub backend refuses honestly. Build:
 * g++ -std=c++17 -Wall -Wextra -Werror CameraHal.cpp \
 *   host_test.cpp -o /tmp/camera-host-test && /tmp/camera-host-test
 */
#include <cassert>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "CameraHal.h"

using namespace sweet_k6a::camera;

namespace {

struct MockBackend : Backend {
    std::vector<std::string> calls;
    Status failNext = Status::kOk;
    Status gate(const char* name) {
        calls.push_back(name);
        Status s = failNext;
        failNext = Status::kOk;
        return s;
    }
    Status openDevice(const CameraInfo& i) override {
        return gate(("open:" + i.sensor).c_str());
    }
    Status configureStream(const CameraInfo&, const Mode& m) override {
        calls.push_back("configure:" + std::to_string(m.width) + "x" +
                        std::to_string(m.height));
        Status s = failNext;
        failNext = Status::kOk;
        return s;
    }
    Status startStream() override { return gate("start"); }
    Status stopStream() override { return gate("stop"); }
    void closeDevice() override { calls.push_back("close"); }
};

int passed = 0;
void check(bool ok, const char* name) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    assert(ok);
    ++passed;
}

}  // namespace

int main() {
    auto mock = std::make_shared<MockBackend>();
    Provider provider(mock);

    auto cams = provider.enumerate();
    check(cams.size() == 5, "enumerate five measured cameras");
    check(cams[0].sensor == "s5khm2" && cams[0].modes.size() == 6,
          "main s5khm2 six modes");
    check(cams[2].sensor == "ov16a1q" &&
              cams[2].facing == Facing::kFront,
          "front ov16a1q");
    check(cams[1].csiPhy == 3 && cams[3].csiPhy == 3,
          "depth+macro share CSIPHY3");

    std::unique_ptr<Device> dev;
    check(provider.open("9", &dev) == Status::kNotFound && !dev,
          "unknown id refused");
    check(provider.open("0", &dev) == Status::kOk && dev,
          "open main");
    std::unique_ptr<Device> second;
    check(provider.open("0", &second) == Status::kBusy && !second,
          "exclusive open");
    std::unique_ptr<Device> front;
    check(provider.open("2", &front) == Status::kOk,
          "different camera opens alongside");
    front.reset();

    check(dev->start() == Status::kBadState,
          "start before configure refused");
    Mode bogus{9999, 9999, 3000, 3, "RAW10"};
    check(dev->configure(bogus) == Status::kInvalidArgument &&
              !dev->configured(),
          "unmeasured mode refused, state untouched");
    check(dev->configure(cams[0].modes[1]) == Status::kOk &&
              dev->configured(),
          "measured 4000x3000@30 configures");
    check(dev->requestCapture() == Status::kBadState,
          "capture before start refused");
    check(dev->start() == Status::kOk && dev->streaming(), "start");
    check(dev->start() == Status::kBusy, "double start refused");
    check(dev->configure(cams[0].modes[2]) == Status::kBusy,
          "reconfigure while streaming refused");
    check(dev->requestCapture() == Status::kNotImplemented,
          "capture explicit not-implemented, no fake frame");
    check(dev->stop() == Status::kOk && !dev->streaming(), "stop");
    check(dev->stop() == Status::kBadState, "double stop refused");
    dev.reset();
    check(provider.open("0", &dev) == Status::kOk,
          "slot freed after close, reopen works");
    dev.reset();

    // Backend failure propagates and leaves honest state.
    mock->failNext = Status::kBackendError;
    check(provider.open("4", &dev) == Status::kBackendError && !dev,
          "backend open failure propagates");
    check(provider.open("4", &dev) == Status::kOk,
          "failed open did not leak the slot");
    mock->failNext = Status::kBackendError;
    check(dev->configure(cams[4].modes[0]) ==
                  Status::kBackendError &&
              !dev->configured(),
          "backend configure failure, not configured");
    dev.reset();

    // Stub backend: enumeration works, everything else refuses.
    Provider stub(std::make_shared<StubBackend>());
    check(stub.enumerate().size() == 5, "stub enumerates");
    check(stub.open("0", &dev) == Status::kNotImplemented && !dev,
          "stub open refuses explicitly");

    std::printf("camera host test: %d/%d passed\n", passed, passed);
    return 0;
}
