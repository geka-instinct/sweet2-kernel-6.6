# Fingerprint HAL skeleton (sweet_k6a)

Local skeleton, nothing built into an Android tree, nothing
flashed. It wires the AIDL fingerprint surface to the TEE
transport design and refuses, explicitly, everything it cannot
yet do truthfully. Success still means: a finger enrolls and
unlocks on the device. That has not happened.

## Measured ground it stands on

- Side FPC sensor; stock compatible `fpc,fpc1020`, irq gpio57,
  reset gpio58, no bus/reg/supplies in the stock node.
- TA set `fpcswt` (`.mdt` + `.b00`..`.b07`), named by the vendor
  HAL `fingerprint.fpc.sm6150.so`; cmnlib64 already loaded by
  UEFI, so no second firmware entry.
- Supply: shared always-on rail (no regulator flips or gains a
  user across an unlock, measured twice); no `vdd-supply`
  invented, kernel node stays `status = "disabled"`.
- Stock transport (measured 2026-12-28, sandboxed
  strings/symbols of the extracted HAL): userspace QSEECom
  (`QSEECom_start_app/_shutdown_app/_send_cmd/
  _send_modified_cmd`) over an ION shared buffer, host-side
  template DB (`/data/fpc_tpl/` + `/user.db`), IRQ polled
  via sysfs. TA name `fpcswt` is the only TA string in the
  binary. Numeric TA command ids are not in strings/symbols.
- Kernel: `qcom_scm_qseecom_app_start/_app_shutdown/
  _services_image_load` implemented locally; `/dev/fpc_tee`
  driver itself is still the ENOSYS skeleton, node disabled.

## Layers

1. `TeeTransport` — `/dev/fpc_tee` shape from the published
   FPC1540 series (POWER/RESET/CMD/IRQ_CLEAR ioctls, magic 0xBB,
   64-byte TA messages, poll/read irq). Real implementation is
   an honest `-ENOSYS` stub: ioctl numbers/structs and the
   `fpcswt` TA command protocol are both unknown here.
2. `Session` — Android-free enroll/authenticate state machine
   mirroring AIDL `ISession`/`ISessionCallback`, host-tested.
3. `FingerprintHal` — `IFingerprint` side: props + one session.
4. `FingerprintService.cpp` — AIDL binding sketch, guarded by
   `SWEET2_HAVE_ANDROID_AIDL`, not compiled anywhere yet.
5. `Android.bp` / `.rc` / VINTF `.xml` — packaging sketch,
   service `disabled`, library names unverified in-tree.

## Completeness vs the AIDL interface

| AIDL method | Skeleton behaviour |
|---|---|
| `IFingerprint.getSensorProps` | Empty list while type/strength/maxEnrollments unmeasured — framework sees no sensor, which is true today. Claiming STRONG unproven is refused. |
| `IFingerprint.createSession` | Real: one active session enforced, second refused with reason. |
| `ISession.generateChallenge` | Asks the TA; errors explicitly. No locally invented challenge. |
| `ISession.revokeChallenge` | Drops local challenge, always notifies (AIDL contract). TA-side revoke waits on protocol. |
| `ISession.enroll` | HAT challenge must have been issued by this session; then power/reset/TA-command/irq sequence, every step checked; ends `onError`, never progress/success. Cancellation → `onError(CANCELED)`. |
| `ISession.authenticate` | Same sequence; never `onAuthenticationSucceeded`, no fabricated HAT. |
| `ISession.detectInteraction` | `onError(UNABLE_TO_PROCESS)`; props will declare unsupported until proven. |
| `ISession.enumerateEnrollments` | Error, not an empty list (empty would claim none enrolled). |
| `ISession.removeEnrollments` | Error; never claims removal. |
| `ISession.getAuthenticatorId` | Error; neither fabricated id nor false 0. |
| `ISession.invalidateAuthenticatorId` | Error; storage unknown. |
| `ISession.resetLockout` | Error; HAT verification is a TA job. |
| `ISession.close` | Idle → `onSessionClosed`; busy → error, cancel first. |
| `ISession.onPointerDown/Up`, `onUiReady` | No-ops (side sensor, not under-display; AIDL-mandated). |
| `enrollWithContext` / `authenticateWithContext` (newer AIDL) | Not in base surface; delegate to enroll/authenticate in the binding layer when the tree's version is known. |

Callbacks implemented by the adapter must cover all 16
`ISessionCallback` methods; the core only ever emits
`onError`, `onChallengeRevoked` and `onSessionClosed` today.

## Build check (local, 2026-12-28)

No Android tree exists here, so the buildable part is the
Android-free core plus host test:

```
g++ -std=c++17 -Wall -Wextra -Werror Session.cpp TeeTransport.cpp \
  FingerprintHal.cpp host_test.cpp -o /tmp/fingerprint-host-test
/tmp/fingerprint-host-test   # 8/8 passed
```

Tests assert the honesty contract: with the real ENOSYS
transport every operation errors and zero success callbacks
fire; unissued HAT challenge rejected; mock transport still
cannot fake success; cancel mid-command → CANCELED; pointer
callbacks silent; revoke always notifies; closed session
rejects ops; props withheld and single-session enforced.
`FingerprintService.cpp` and `Android.bp` are uncompiled
sketches — that is stated, not hidden.

## Remaining, in order

1. Land the real `/dev/fpc_tee` driver + uapi header (ioctl
   numbers/structs), enable the DTS node only with measured
   values.
2. Get the `fpcswt` TA protocol: published FPC-over-QSEE HAL
   research first; command ids, enroll/auth message formats,
   template storage, HAT signing, lockout persistence.
3. Measure SensorProps from the stock HAL (type, strength,
   maxEnrollmentsPerUser) before declaring any sensor.
4. In-tree AIDL binding + SELinux domain for `/dev/fpc_tee` +
   `/data/vendor_de/<user>/fpdata` storage.
5. Device proof: enroll a finger, unlock with it, wrong finger
   rejected, lockout behaviour — nothing less counts.
