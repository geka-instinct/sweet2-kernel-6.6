# HAL skeleton audit (2026-12-28, local, NOT BUILT)

SKELETON ONLY. Nothing here is built, installed, or device-proven.
`manifest-skeleton.xml` is not wired in BoardConfig.mk, `hal/rc/*`
are not copied by device.mk, sepolicy stubs are comment-only with
zero allow rules. That is deliberate honesty, not an oversight:
shipping declarations for nonexistent HALs breaks boot/VINTF, and
invented sepolicy rules fake enforcing progress.

Measured source: extracted stock VINTF fragments (2026-12-28,
local only, never published), superseding docs/full-info-
analysis-2026-12-28.md where they conflict. Corrections:
radio 1.0/default -> @1.5 slot1/slot2 (+ISap @1.2, config @1.1);
fingerprint/wifi/bluetooth/power/health unmeasured -> measured
below; camera instance default -> legacy/0; GNSS 4.0 resolved
as vendor.qti.gnss; target-level omitted -> 7. Before this audit the
skeleton had only graphics/audio/sensors packages in device.mk,
partial ueventd rules, no manifest, no per-HAL rc, no sepolicy.

| HAL | stock measured | manifest skeleton | stubs | gap / note |
|---|---|---|---|---|
| audio | 7.0 | declared android.hardware.audio@7.0 | rc+sepolicy stub | device.mk targets sibling-pattern 7.1 impl; stock measured 7.0 - mismatch to resolve in sibling tree, not silently |
| camera | provider @2.4 legacy/0 | declared @2.4::ICameraProvider/legacy/0 | rc+sepolicy stub | 5 sensors measured; no open provider; skeleton only, streaming unproven |
| sensors | 1.0 | declared android.hardware.sensors@1.0 | rc+sepolicy stub | 42 hw + 8 sw measured; device.mk targets 2.1 multihal vs stock 1.0 |
| fingerprint | AIDL v4 IFingerprint/default | declared v4 | rc+sepolicy stub | FPC1540 + fpcswt; fragment xml was wrongly v3, fixed; TEE-bound, no open replacement |
| radio | @1.5 IRadio/slot1+slot2, @1.2 ISap/slot1+slot2, config @1.1, DSDS | declared as measured | rc+sepolicy stub | was wrongly @1.0/default; modem/EFS never touched |
| wifi | AIDL v4 IWifi/default (hostapd v3, supplicant v5) | declared v4 | rc+sepolicy stub | ath10k path; board-2 variant unverified |
| bluetooth | HIDL @1.0 IBluetoothHci/default | declared @1.0 | rc+sepolicy stub | cherokee apbtfw11+apnv11; BT audio AIDL v6 also measured, outside this list |
| graphics | composer service 2.4; mapper 3.0/4.0 (not composer) | declared android.hardware.graphics.composer@2.4 | rc+sepolicy stub | allocator@4.0 minigbm + Mesa in device.mk; panel lighting unproven |
| gnss | @1.1+@2.1 IGnss/default | declared both | rc+sepolicy stub | 4.0 is vendor.qti.gnss @4.0, not android.hardware.gnss; not declared here |
| keymint | NOT stock: keymaster 4.1 measured; keymint (AIDL) unmeasured/absent on stock | declared android.hardware.keymaster@4.1 | rc+sepolicy stub | do not rename to keymint without a keymint implementation; TEE-bound |
| gatekeeper | 1.0 | declared android.hardware.gatekeeper@1.0 | rc+sepolicy stub | TEE-bound |
| power | AIDL v7 IPower/default | declared v7 | rc+sepolicy stub | charge-pump policy script exists locally, unwired |
| health | AIDL v5 IHealth/default | declared v5 | rc+sepolicy stub | battery dual-reading contradiction unresolved; no health claim |
| usb | 1.3 dual-role | declared android.hardware.usb@1.3 | rc+sepolicy stub | DWC3 built in; gadget configfs uevent patch still needed |

Also measured on stock, outside this branch list, still missing
entirely: FM, soter, Widevine 1.3, tethering offload declared.
No stubs created for them this round; named here so they are not
forgotten or later claimed covered.

Version mismatches to resolve in the sibling tree (not silently):
audio stock 7.0 vs device.mk 7.1 impl; sensors stock 1.0 vs
device.mk 2.1 multihal. Targeting newer than stock is a sibling-
pattern choice, but it is unproven on this unit either way.

Verify: `python3 hal/check-skeleton.py` (consistency only; proves
files agree with each other, proves nothing on device).
