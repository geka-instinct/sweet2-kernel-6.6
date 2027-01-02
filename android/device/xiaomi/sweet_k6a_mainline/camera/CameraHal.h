// SPDX-License-Identifier: Apache-2.0
/*
 * First real piece of the sweet_k6a camera translator (HAL),
 * built piece by piece and host-tested before any Android tree
 * exists to link it into.
 *
 * Contract modelled on android.hardware.camera.provider@2.4
 * (the version measured on the stock system): a provider
 * enumerates cameras, a client opens one device exclusively,
 * configures one stream from the sensor's measured mode table,
 * starts/stops it. Capture is NOT implemented: requestCapture()
 * always fails explicitly. No path here fabricates a frame.
 *
 * The backend interface is the seam where the real V4L2/CAMSS
 * code will sit. Host tests drive it with a mock; the shipped
 * stub backend refuses every operation with kNotImplemented,
 * because no sensor has streamed on the modern kernel yet.
 */
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace sweet_k6a::camera {

enum class Status {
    kOk = 0,
    kInvalidArgument,
    kNotFound,
    kBusy,            // device already open / stream already running
    kBadState,        // operation not valid in current state
    kNotImplemented,  // honest refusal: piece not built yet
    kBackendError,
};

enum class Facing { kBack, kFront, kUnknown };

struct Mode {
    uint32_t width;
    uint32_t height;
    uint32_t fps_x100;  // measured fps * 100, e.g. 3000 = 30.00
    uint32_t lanes;
    // RAW10 for every measured mode on this unit.
    const char* format;
};

struct CameraInfo {
    std::string id;       // provider id, "0".."4" by slot order
    std::string sensor;   // measured sensor name
    Facing facing;
    uint32_t csiPhy;      // measured CSIPHY index
    std::vector<Mode> modes;  // measured mode table
};

// Seam to the kernel side. Real implementation will open the
// CAMSS video node, set format, queue buffers. Until then the
// stub below refuses; tests inject a mock.
struct Backend {
    virtual ~Backend() = default;
    virtual Status openDevice(const CameraInfo& info) = 0;
    virtual Status configureStream(const CameraInfo& info,
                                   const Mode& mode) = 0;
    virtual Status startStream() = 0;
    virtual Status stopStream() = 0;
    virtual void closeDevice() = 0;
};

// Refuses everything: the honest backend until CAMSS streaming
// is proven on device.
class StubBackend : public Backend {
  public:
    Status openDevice(const CameraInfo&) override {
        return Status::kNotImplemented;
    }
    Status configureStream(const CameraInfo&, const Mode&) override {
        return Status::kNotImplemented;
    }
    Status startStream() override { return Status::kNotImplemented; }
    Status stopStream() override { return Status::kNotImplemented; }
    void closeDevice() override {}
};

class Device {
  public:
    Device(CameraInfo info, std::shared_ptr<Backend> backend,
           std::function<void()> onClose = {});
    ~Device();
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    const CameraInfo& info() const { return info_; }
    bool streaming() const { return streaming_; }
    bool configured() const { return configured_; }

    // Exact measured mode only; anything else is kInvalidArgument
    // and leaves prior configuration untouched.
    Status configure(const Mode& mode);
    Status start();
    Status stop();
    // Always kNotImplemented in this piece: no frame is ever
    // fabricated. Becomes real only with proven CAMSS capture.
    Status requestCapture();

  private:
    CameraInfo info_;
    std::shared_ptr<Backend> backend_;
    bool configured_ = false;
    bool streaming_ = false;
    Mode mode_{};
    std::function<void()> onClose_;
};

class Provider {
  public:
    explicit Provider(std::shared_ptr<Backend> backend)
        : backend_(std::move(backend)) {}

    // The five measured cameras, slot order. Static table: the
    // sensors are soldered down; enumeration needs no probing.
    std::vector<CameraInfo> enumerate() const;

    // Exclusive open: second open of same id is kBusy until the
    // first Device is destroyed. Unknown id is kNotFound.
    // Backend refusal propagates and frees the slot again.
    Status open(const std::string& id, std::unique_ptr<Device>* out);

  private:
    std::shared_ptr<Backend> backend_;
    std::vector<std::string> openIds_;
    void release(const std::string& id);
};

}  // namespace sweet_k6a::camera
