# Android HALs skeleton audit + smallest-input execution prep (2026-12-28)

Local only. No push, no flashing, no sync started. Nothing here is
built or device-proven; every new file is a skeleton marked
NOT BUILT and deliberately unwired (manifest not in BoardConfig,
rc stubs not copied by device.mk, sepolicy comment-only, services
disabled). Wiring declarations for nonexistent HALs would break
VINTF/boot and fake progress.

## Audit vs measured stock versions

Source: docs/full-info-analysis-2026-12-28.md; radio from
docs/mobile-data-inventory.md. Before: skeleton had only
graphics/audio/sensors packages, partial ueventd, no manifest,
no per-HAL rc, no sepolicy (8 files, 197 lines).
After: 14 HALs each with rc + sepolicy stub, one manifest
skeleton, audit table in the skeleton's hal/README.md.

| HAL | stock measured | manifest skeleton |
|---|---|---|
| audio | 7.0 | declared @7.0 (device.mk targets 7.1 impl: mismatch flagged) |
| camera | provider 2.4 | declared @2.4 |
| sensors | 1.0 | declared @1.0 (device.mk targets 2.1 multihal: flagged) |
| fingerprint | version UNMEASURED, FPC lib, mixed signals | NOT declared |
| radio | Qualcomm RIL 1.0, DSDS, qcrild x2 | declared @1.0, instance placeholder |
| wifi | version UNMEASURED, wlan0/bd_k6agl | NOT declared |
| bluetooth | version UNMEASURED, cherokee, apbtfw11+apnv11 | NOT declared |
| graphics | composer service 2.4, mapper 3.0/4.0 | declared composer @2.4 |
| gnss | 2.1 + 4.0 recorded, 4.0 owner unresolved | declared @2.1 only |
| keymint | NOT stock; keymaster 4.1 measured | declared keymaster @4.1, keymint absent |
| gatekeeper | 1.0 | declared @1.0 |
| power | UNMEASURED | NOT declared |
| health | UNMEASURED, battery readings conflict | NOT declared |
| usb | 1.3 dual-role | declared @1.3 |

Also measured, still no stub: FM, soter, Widevine 1.3, tethering
offload. Named so they are never claimed covered.

Consistency script (skeleton hal/check-skeleton.py): 14 HALs,
rc disabled, sepolicy zero allow rules, manifest parses and
declares exactly the measured set, unwired state asserted.
Result 2026-12-28: ALL PASS; negative test (injected allow rule)
correctly FAILs, then restored. Consistency only, not proof.

## Smallest input, execution-ready

Measured here today: 138 GB free, 7.8 GB RAM (docs said 137 GB;
re-measured). Full tree still does not fit (250-400 GB, 16 GB+
RAM; see android-tree-input.md). Two smaller routes:

### Route 1 (smallest): sibling build environment, HAL-only
Input from us is the device skeleton folder only (about 200 KB). Steps, in order, none started:
1. Confirm sibling tree/branch (recorded: LineageOS
   mi7150-mainline, branch lineage-24.0, davinci_mainline only)
   and that its maintainer/CI accepts an external device folder,
   or find any reachable SM7150-mainline build host.
2. Drop device/xiaomi/sweet_k6a_mainline beside davinci_mainline;
   read real package names for the 11 missing HALs from
   device/mainline/qcom-common there; fill device.mk from those
   names only, resolving audio 7.0-vs-7.1 and sensors 1.0-vs-2.1.
3. Build HAL packages only first (graphics, audio, sensors in
   dependency order), not a full image: `m <packages>` per
   sibling instructions; record exact commands that worked.
4. Wire manifest/rc/sepolicy one HAL at a time as each binary
   exists; delete 'disabled'/SKELETON marks only then.
5. Only after HALs build: full image build in that environment,
   then backup gate + explicit approval before any device write.
Blocker is access to such an environment, not local disk/RAM.

### Route 2: local partial sync, HAL-source only (sized, not run)
Exact project list to sync (AOSP/Lineage paths; sibling-specific
projects marked CONFIRM must be read from the sibling manifest
first - minigbm/tinyhal/qcom-common locations are not guessed):
- build/make, build/soong, build/blueprint
- prebuilts/build-tools, prebuilts/clang/host/linux-x86
- hardware/interfaces, hardware/libhardware
- system/core, system/libhidl, system/libhwbinder
- frameworks/native, frameworks/hardware/interfaces
- bionic, external/libcxx, external/libcxxabi, external/fmt
- external/mesa3d (graphics)
- device/mainline/qcom-common (CONFIRM), device/xiaomi/sweet_k6a_mainline (ours, local)
Command shape (DO NOT RUN until storage/RAM decision):
  repo init -u <sibling manifest URL: CONFIRM> -b lineage-24.0 \
    --depth=1 --partial-clone --clone-filter=blob:limit=10M
  repo sync -c --no-tags --no-clone-bundle -j4 <projects above>
Sizes are ESTIMATES from published tree figures, not measured:
build+clang prebuilts 8-15 GB, interfaces/libhardware 1-3 GB,
system/frameworks/bionic/external deps 5-11 GB, mesa 1-2 GB,
sibling device/common <1 GB; checkout total roughly 16-32 GB,
HAL-only out/ 10-30 GB, optional ccache 10 GB. Disk total
roughly 36-72 GB: fits 138 GB free on disk. RAM is the wall:
7.8 GB total vs soong analysis/linking; expect swap, -j2, possible
OOM, multi-hour builds. Unproven until tried on bigger RAM or
accepted as slow. Verify sizes with du after any sync; if the
checkout exceeds estimate by >2x, stop and reassess before out/.

Verdict: Route 1 is the smallest honest input. Route 2 is
disk-plausible but RAM-unproven. Full local tree remains no.

## VINTF manifests extracted and read (2026-12-28, local, unpushed)

Vendor + odm manifests and 23 vendor fragments extracted
locally. This supersedes every UNMEASURED above. Stock:
manifest 9.0, target-level 7, sepolicy 202604. Measured
versions (HIDL @x.y / AIDL vN; fragments with no version
element noted as such):

- audio 7.0 + effect 7.0; camera provider 2.4 instance
  `legacy/0`; sensors 1.0; gatekeeper 1.0; keymaster 4.1
  (no keymint); composer 2.4 + vendor.display.config 2.0;
  mapper 3.0+4.0; allocator 3.0+4.0; usb 1.3 + usb.gadget
  AIDL (no version element); gnss 1.1+2.1 `default`, vendor
  gnss 1.2/2.1/3.0/4.0 `gnss_vendor` — the 4.0 owner is the
  vendor interface, question closed.
- Previously unmeasured, now measured: fingerprint AIDL
  v4 (+ Goodix daemon 2.1, Xiaomi extension 1.0); wifi AIDL
  v4, hostapd v3, supplicant v5; bluetooth HIDL 1.0 (+ bt
  audio AIDL v6, vendor bluetooth_audio 2.1, bluetooth_sar
  1.1, btconfigstore 2.0); power AIDL v7; health AIDL v5
  (+ lineage health v2 charging/fast-charge); vibrator
  AIDL v2; thermal, nfc (+NXP), ir, memtrack AIDL with no
  version element; cas 1.2; drm clearkey AIDL v2 + Widevine
  1.3; radio IRadio 1.5 slot1/slot2 + ISap 1.2 +
  radio.config 1.1 (plus the full qti radio/IMS/data set);
  tetheroffload config 1.0 / control 1.1; FM 1.0; soter
  1.0; odm wifidisplay 1.0.

Skeleton deltas this exposes (fix before any wiring):
fingerprint fragment declares AIDL v3, stock is v4 — wrong;
radio declares @1.0 `default`, stock is 1.5 slot1/slot2 —
wrong version and instances; camera instance `default`,
stock `legacy/0`; wifi/bluetooth/power/health now have
measured versions and can be declared when binaries exist;
vibrator/thermal/nfc/ir/memtrack/cas/drm have no skeleton
stub at all. Nothing was wired or changed in the skeleton
by this reading; declarations still wait for real binaries.

## Vibrator chip: still not settled by firmware or VINTF

Extracted locally: both `aw8622x_*` (haptic 1,503 B, rtp,
plus an osc_rtp file only the 8622x set has) and `aw8624_*`
(haptic 5,414 B, rtp) firmware. The two rtp files are
byte-identical (same sha256) — one waveform set shipped
under both names. VINTF says only `android.hardware.
vibrator` AIDL v2, no chip identity. The stock DTS node is
one `awinic,awinic_haptic` at reg 0x5a with an
`aw8622x_i2c_addr` 0x58 property and BOTH parameter sets —
a dual-source driver probing either chip. Honest verdict:
which chip is populated on my unit is UNMEASURED; presence
of both firmware sets proves vendor dual-sourcing, not
population. Settling it needs a device read (driver
chip-id/sysfs or dmesg probe line), not more file reading.
The modern DTS comment naming aw8624 @0x5a is a guess
until then.
