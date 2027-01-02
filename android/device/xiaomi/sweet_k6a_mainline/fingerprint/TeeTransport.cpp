// SPDX-License-Identifier: Apache-2.0
#include "TeeTransport.h"

#include <cerrno>

namespace sweet_k6a::fingerprint {

TransportResult FpcTeeTransport::notImplemented(const char* what) {
    return {-ENOSYS,
            std::string(what) +
                ": /dev/fpc_tee uapi (ioctl numbers/structs) and the "
                "fpcswt TA command protocol are not in this tree yet; "
                "kernel node is disabled until then"};
}

TransportResult FpcTeeTransport::open() { return notImplemented("open"); }
TransportResult FpcTeeTransport::power(bool) { return notImplemented("power"); }
TransportResult FpcTeeTransport::reset() { return notImplemented("reset"); }
TransportResult FpcTeeTransport::command(TaMessage*) {
    return notImplemented("command");
}
TransportResult FpcTeeTransport::waitForIrq(int) {
    return notImplemented("waitForIrq");
}
TransportResult FpcTeeTransport::clearIrq() {
    return notImplemented("clearIrq");
}

}  // namespace sweet_k6a::fingerprint
