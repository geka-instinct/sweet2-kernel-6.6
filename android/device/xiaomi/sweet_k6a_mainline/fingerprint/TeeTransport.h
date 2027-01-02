// SPDX-License-Identifier: Apache-2.0
/*
 * Transport to the FPC sensor through the QSEE trusted application.
 *
 * Measured on this unit (see docs/fast-charge-fingerprint-prep.md in
 * the kernel repo): side FPC sensor, stock compatible fpc,fpc1020,
 * irq gpio57, reset gpio58, no supply named in the stock tree and
 * no rail flips across an unlock (shared always-on rail), TA set
 * fpcswt (.mdt + .b00..b07) named by the vendor HAL
 * fingerprint.fpc.sm6150.so, cmnlib64 already loaded by UEFI.
 *
 * Stock shape measured 2026-12-28 from the extracted vendor
 * HAL (sandboxed strings/symbols only): userspace QSEECom --
 * QSEECom_start_app/_shutdown_app/_send_cmd/
 * _send_modified_cmd over an ION shared buffer (fpc_tac_*
 * layer), TA name fpcswt confirmed as the only TA string,
 * template DB host-side (/data/fpc_tpl/ + /user.db, loaded/
 * stored through the TA), IRQ via a polled sysfs node.
 * Operation names are measurable (get_enrol_challenge,
 * authorize_enrol, begin_enrol, enrol, end_enrol,
 * set_auth_challenge, identify, get_auth_result,
 * load/store_template_db, delete_template, get_finger_ids,
 * set_gid, get_max_number_of_templates, init_hw_auth);
 * numeric TA command ids/layouts are not in strings or
 * symbols and remain unknown.
 *
 * Kernel shape (published FPC1540 series, audited as text): the
 * secure world owns the sensor bus; Linux exposes /dev/fpc_tee
 * with POWER/RESET/CMD/IRQ_CLEAR ioctls (magic 0xBB), loads the TA
 * on first open, passes 64-byte command messages with a tzmem bulk
 * buffer, and reports the finger interrupt via poll()/read().
 * qcom_scm_qseecom_app_start/_app_shutdown/_services_image_load
 * are implemented locally in the kernel tree.
 *
 * What is NOT known, and therefore not invented here:
 *  - the exact ioctl numbers / argument structs (need the uapi
 *    header from the driver series landed in our tree first);
 *  - the fpcswt TA command protocol itself (command ids, enroll /
 *    authenticate message formats, template storage, HAT signing).
 *    That protocol is the real remaining work; it has to come from
 *    a published FPC-over-QSEE HAL or from observing our own HAL,
 *    not from guessing constants.
 *
 * So every operation below returns -ENOSYS with a named reason
 * until those two pieces exist. Nothing in this HAL may report a
 * successful enroll/authenticate on the back of this transport.
 */
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace sweet_k6a::fingerprint {

// 64-byte command message, per the published driver shape.
using TaMessage = std::array<uint8_t, 64>;

struct TransportResult {
    int error = 0;  // 0 or negative errno-style code
    std::string reason;
    bool ok() const { return error == 0; }
};

class TeeTransport {
  public:
    virtual ~TeeTransport() = default;

    // Open /dev/fpc_tee; first open loads the fpcswt TA in kernel.
    virtual TransportResult open() = 0;
    virtual void close() = 0;
    virtual TransportResult power(bool on) = 0;
    virtual TransportResult reset() = 0;
    // Send one TA command message, receive the reply in place.
    virtual TransportResult command(TaMessage* message) = 0;
    // Block until the finger interrupt fires or timeout_ms passes.
    virtual TransportResult waitForIrq(int timeoutMs) = 0;
    virtual TransportResult clearIrq() = 0;

    virtual bool available() const = 0;
};

// Real transport: honest stub until the uapi header + TA protocol
// exist. Fails closed, names why, never fakes a reply.
class FpcTeeTransport : public TeeTransport {
  public:
    static constexpr const char* kDevicePath = "/dev/fpc_tee";
    static constexpr const char* kTaName = "fpcswt";  // measured

    TransportResult open() override;
    void close() override {}
    TransportResult power(bool on) override;
    TransportResult reset() override;
    TransportResult command(TaMessage* message) override;
    TransportResult waitForIrq(int timeoutMs) override;
    TransportResult clearIrq() override;
    bool available() const override { return false; }

  private:
    static TransportResult notImplemented(const char* what);
};

}  // namespace sweet_k6a::fingerprint
