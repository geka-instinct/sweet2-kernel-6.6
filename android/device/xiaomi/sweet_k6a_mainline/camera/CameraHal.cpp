// SPDX-License-Identifier: Apache-2.0
#include "CameraHal.h"

#include <algorithm>

namespace sweet_k6a::camera {
namespace {

// Measured on GEKA's unit (docs/camera-inventory.md): slot order,
// CSIPHY per slot, mode tables decoded from his sensormodule
// files. Depth/macro facing not modelled in modern-tree terms
// yet, so kUnknown rather than a guess.
std::vector<CameraInfo> measuredCameras() {
    return {
        {"0", "s5khm2", Facing::kBack, 0,
         {{12000, 9000, 501, 3, "RAW10"},
          {4000, 3000, 3000, 3, "RAW10"},
          {4000, 2252, 3000, 3, "RAW10"},
          {4000, 2252, 6005, 3, "RAW10"},
          {1920, 1080, 12008, 3, "RAW10"},
          {1920, 1080, 24008, 3, "RAW10"}}},
        {"1", "ov02b1b", Facing::kUnknown, 3,
         {{1600, 1200, 3000, 1, "RAW10"},
          {1600, 1200, 2403, 1, "RAW10"}}},
        {"2", "ov16a1q", Facing::kFront, 1,
         {{4608, 3456, 3000, 4, "RAW10"},
          {2304, 1728, 3000, 4, "RAW10"},
          {1920, 1080, 12000, 4, "RAW10"}}},
        {"3", "gc02m1", Facing::kUnknown, 3,
         {{1600, 1200, 3020, 1, "RAW10"}}},
        {"4", "s5k4h7", Facing::kBack, 2,
         {{3264, 2448, 3001, 4, "RAW10"},
          {3264, 1836, 3001, 4, "RAW10"}}},
    };
}

bool sameMode(const Mode& a, const Mode& b) {
    return a.width == b.width && a.height == b.height &&
           a.fps_x100 == b.fps_x100 && a.lanes == b.lanes &&
           std::string(a.format) == b.format;
}

}  // namespace

std::vector<CameraInfo> Provider::enumerate() const {
    return measuredCameras();
}

void Provider::release(const std::string& id) {
    openIds_.erase(std::remove(openIds_.begin(), openIds_.end(), id),
                   openIds_.end());
}

Status Provider::open(const std::string& id,
                      std::unique_ptr<Device>* out) {
    if (out == nullptr) return Status::kInvalidArgument;
    *out = nullptr;
    for (const auto& info : measuredCameras()) {
        if (info.id != id) continue;
        if (std::find(openIds_.begin(), openIds_.end(), id) !=
            openIds_.end()) {
            return Status::kBusy;
        }
        Status s = backend_->openDevice(info);
        if (s != Status::kOk) return s;  // slot stays free
        openIds_.push_back(id);
        *out = std::make_unique<Device>(
            info, backend_, [this, id] { release(id); });
        return Status::kOk;
    }
    return Status::kNotFound;
}

Device::Device(CameraInfo info, std::shared_ptr<Backend> backend,
               std::function<void()> onClose)
    : info_(std::move(info)),
      backend_(std::move(backend)),
      onClose_(std::move(onClose)) {}

Device::~Device() {
    if (streaming_) backend_->stopStream();
    backend_->closeDevice();
    if (onClose_) onClose_();
}

Status Device::configure(const Mode& mode) {
    if (streaming_) return Status::kBusy;
    bool known = false;
    for (const auto& m : info_.modes) known |= sameMode(m, mode);
    if (!known) return Status::kInvalidArgument;
    Status s = backend_->configureStream(info_, mode);
    if (s != Status::kOk) return s;  // prior config untouched
    mode_ = mode;
    configured_ = true;
    return Status::kOk;
}

Status Device::start() {
    if (!configured_) return Status::kBadState;
    if (streaming_) return Status::kBusy;
    Status s = backend_->startStream();
    if (s != Status::kOk) return s;
    streaming_ = true;
    return Status::kOk;
}

Status Device::stop() {
    if (!streaming_) return Status::kBadState;
    Status s = backend_->stopStream();
    if (s != Status::kOk) return s;  // still streaming, honestly
    streaming_ = false;
    return Status::kOk;
}

Status Device::requestCapture() {
    if (!streaming_) return Status::kBadState;
    return Status::kNotImplemented;  // never a fabricated frame
}

}  // namespace sweet_k6a::camera
