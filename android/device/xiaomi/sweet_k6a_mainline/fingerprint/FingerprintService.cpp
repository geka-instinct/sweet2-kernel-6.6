// SPDX-License-Identifier: Apache-2.0
/*
 * AIDL binding layer -- NOT compiled or verified: there is no
 * Android tree on this workstation, so the generated BnFingerprint /
 * BnSession headers, library names and registration calls below are
 * a design sketch against the AIDL surface, guarded out of every
 * local build. It becomes real only inside a tree where
 * android.hardware.biometrics.fingerprint AIDL is available, and
 * the first job there is fixing whatever the compiler says.
 *
 * Mapping (base AIDL; newer enrollWithContext /
 * authenticateWithContext delegate to enroll/authenticate):
 *   IFingerprint::getSensorProps  -> FingerprintHal::getSensorProps
 *     (empty while props unmeasured: framework sees no sensor)
 *   IFingerprint::createSession   -> FingerprintHal::createSession
 *     (second concurrent session: EX_ILLEGAL_STATE, not replaced)
 *   ISession::*                   -> Session::* one-to-one
 *   ICancellationSignal::cancel   -> Session::cancelActive
 *   ISessionCallback::*           -> framework callback, forwarded
 *     verbatim; this layer adds no success of its own.
 *
 * Service name / instance: android.hardware.biometrics.fingerprint
 * .IFingerprint/default, registered with the service manager from
 * main(); init rc + VINTF fragment sit next to this file. SELinux
 * domain for /dev/fpc_tee access does not exist yet and is part of
 * the enforcing-SELinux gap, not invented here.
 */
#ifdef SWEET2_HAVE_ANDROID_AIDL

#include <aidl/android/hardware/biometrics/fingerprint/BnFingerprint.h>
#include <aidl/android/hardware/biometrics/fingerprint/BnSession.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

#include "FingerprintHal.h"

// TODO(in-tree): implement BnFingerprint/BnSession adapters over
// sweet_k6a::fingerprint::{FingerprintHal,Session}, converting
// SensorProps/HardwareAuthToken/Error/AcquiredInfo between the
// AIDL types and the Android-free core, then register
// IFingerprint/default and join the binder thread pool. Until the
// TA protocol exists the core errors every operation explicitly,
// so even a registered service cannot fake an unlock.

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(1);
    // TODO(in-tree): AServiceManager_addService(...)
    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;  // unreachable if registration succeeded
}

#endif  // SWEET2_HAVE_ANDROID_AIDL
