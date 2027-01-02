# Ready-to-push queue (pushed 2026-12-27 night)

Updated 2026-12-27 night. Everything below is finished locally
and verified as stated; I was present and approved the card; this queue was pushed
on top of verified head `83fcf17d`.

- `docs/mind-map-remaining-work.md` — remaining-work mind map,
  every item with how/input/proof.
- `docs/remoteproc-services.md` — coprocessor startup order,
  in-kernel pd-mapper verified, rmtfs address flagged
  unmeasured with its measurement command.
- `docs/selinux-enforcing-gap.md` — permissive-to-enforcing
  gap list and transition plan.
- `docs/fast-charge-fingerprint-prep.md` — supply/reserved
  measurement section (qseecom_mem measured both sides,
  cmnlib64 already UEFI-loaded, vdd still unmeasured).
- DTS fingerprint node `memory-region = <&qseecom_mem>;`
  (both DTS copies identical; DTB rebuilt 93,768 bytes and
  verified in the compiled DTB; node still disabled).
- Charge-pump policy script + amp volume/routing work from
  the same evening session, as recorded in their docs.
- `patches/qseecom-app-start.patch` — the three QSEE
  app-manager calls (start/shutdown/services-load) with the
  below-4-GiB guard; `qcom_scm.o` build-checked clean,
  symbols exported. Doc section in
  `docs/fast-charge-fingerprint-prep.md`.
- `patches/firmware-extract/extract-firmware.py` — firmware
  extraction manifest script, dry-run default, hash-recorded,
  remoteproc split-image reconstruction at p_offset, TA sets
  copied whole; synthetic-tested. Same doc section.
- `docs/dtbo-decision.md` — dtbo options with risks
  (stock overlay ruled out; minimal/empty dtbo format
  verified locally as a table header, bootloader acceptance
  unproven and named as the proof step) plus the final
  package integration plan/order/gate for every skeleton.
- Amp integration gate (2026-12-27 night, local): fs16xx
  driver wired into the tree (sound/soc/codecs/fs16xx.c,
  SND_SOC_FS16XX=y built-in), sm8250 multi-codec format
  patch applied, Image rebuilt 48,417,280 bytes and DTB
  93,768 bytes, zero warnings; both amp nodes and the
  disabled fingerprint node verified inside the compiled
  DTB. Two silent config defects found and fixed on the
  way: a later `CONFIG_SND_SOC_SM8250=n` line overrode
  the machine driver, and `CONFIG_QCOM_APR=m` capped it
  at =m; final .config shows FS16XX/SM8250/CAMSS/KSU/
  BQ25980 all =y. Package rebuilt locally and re-marked
  NOT-FOR-FLASHING (zip 19,975,016 bytes). Config fragment
  in `configs/sweet-k6a.config` carries the fixes.
  Note: ARM64_MTE flips on under this toolchain's
  olddefconfig despite the fragment; recorded, not hidden.
- Charge-pump policy wiring design section in
  `docs/fast-charge-fingerprint-prep.md` (standard
  power-supply writes, engage/disengage order,
  fail-closed; service itself waits on the Android tree).
- Main camera sensor integration gate (2026-12-27 night, local):
  s5khm2 skeleton wired into the tree
  (drivers/media/i2c/s5khm2.c, VIDEO_S5KHM2 Kconfig/Makefile,
  CONFIG_VIDEO_S5KHM2=y in configs/sweet-k6a.config), streaming
  still refuses with -EOPNOTSUPP and that exact error string is
  verified inside the built Image; probe/power/stream symbols
  verified in System.map. Full rebuild clean, zero warnings,
  Image 48,417,280 bytes sha256
  b0bf453ae827dfa33465fa3461cc4109215317c73c78b2ed9e452804a83cfd54,
  DTB unchanged 93,768 bytes. Final .config: S5KHM2/CAMSS/
  FS16XX/KSU/BQ25980 all =y, ARM64_MTE now off as the fragment
  intends (the earlier flip is gone; that flip-off is what made
  this a near-full rebuild). No DTS camera node yet: I2C
  address and lane count are still unmeasured, so the built-in
  driver probes nothing until they are. Two stale-generated-file
  traps hit and fixed on the way: empty vdso-offsets.h from an
  earlier tool-missing build, and bc/llvm tools needing the
  hosttools PATH.
- `docs/android-tree-input.md` — smallest realistic Android
  tree input re-measured tonight: 137 GB free, 7.8 GB RAM,
  4 cores; partial clone saves about 30% and still does not
  fit a 250-400 GB tree; smallest inputs are sibling build
  environment HAL-only, or shallow partial sync on bigger
  storage. No sync started.

## New local queue (2026-12-28, unpushed)

- Fingerprint supply measurement prep section in
  `docs/fast-charge-fingerprint-prep.md`: 3.3 V-capable LDO
  candidates measured from the stock regulator tree
  (pm6150_l19, pm6150l_l7/l9/l10/l11), none claimed as the
  rail; exact read-only regulator commands recorded.
- Camera bus/lane measurement prep section in
  `docs/camera-inventory.md`: stock CCI slots/csiphy/MCLK
  re-measured; slave address and lane count proven absent
  from the tree (closed sensormodule binaries), measurement
  commands / file-send path recorded.
- `patches/wifi-calibration/encode-board2.py` — ath10k
  board-2.bin encoder from the local source format,
  synthetic round-trip tested byte-equal (3,331 -> 3,392
  bytes, name `xiaomi_sweet_k6a`); real encode waits on
  extracting `bd_k6agl.bin`, output stays local.
- Fingerprint supply cross-check section in
  `docs/fast-charge-fingerprint-prep.md`: enabled ~3.3 V
  rails (l7/l10/bob/l18) all have named non-fingerprint
  consumers in the stock tree; l11 is the only
  consumer-less candidate, disabled at idle; exact
  before/after-unlock measurement recorded.
- Fingerprint supply before/after-unlock measurement section
  in `docs/fast-charge-fingerprint-prep.md` (2026-12-28):
  l19 enabled 2.95 V users=1, l7 enabled 3.2 V users=1,
  l9 disabled, l10 enabled 3.312 V users=2, l11 disabled;
  identical before and after unlock (twice after). No rail
  flips, so the sensor shares an always-on rail; node stays
  disabled with no supply written.
- RMTFS address measurement prep section in
  `docs/remoteproc-services.md` (2026-12-28): stock node
  re-read -- address cell is zero (dynamic allocation, no
  reserved-memory entry, nothing to copy), client-id 1
  matches, guard-memory explains the `...01000` shape, and
  a real size discrepancy found (stock requests 3 MiB,
  inherited node maps 2 MiB). Exact uio/iomem/dmesg
  measurement and the replace-verbatim decision rule
  recorded; no DTS value changed before the measurement.
- Bluetooth file-pair measurement prep section in
  `docs/wifi-bt-inventory.md` (2026-12-28): stock node is
  `qca,wcn3990` with all four supplies resolved by name
  (pm6150_l10, pm6150l_l2, pm6150l_l10, pm6150l_l1);
  modern DTS has no Bluetooth node yet, named as a gap.
  Sanitized filename-only extraction commands (toggle BT,
  then dmesg/logcat/vendor-library grep) and the
  log-named-pair decision rule recorded; no pair chosen
  before the measurement.
- RMTFS measured (2026-12-28): uio `rmtfs` at 0xf4501000 size
  0x300000 (3 MiB, settles 2-vs-3 conflict); DTS reg updated to
  measured values; section in `docs/remoteproc-services.md`.
- Bluetooth pair measured (2026-12-28): logcat names
  apbtfw11.tlv + apnv11.bin twice after toggle; other pairs not
  shipped; BT node prep with measured supplies recorded in
  `docs/wifi-bt-inventory.md`.
- `patches/collect/kernel-full-info.sh` (2026-12-28): one
  read-only collector, 22 sections, raw output to
  /sdcard/kernel-full-info.txt, identifier redaction, per-command
  timeout, continue-on-error; syntax + shellcheck clean, local
  dry-run completed all sections.
- `docs/full-info-analysis-2026-12-28.md` (2026-12-28):
  sanitized analysis of the 23-section collector run.
  Closed: sub-vbmeta flags 0, IPA split firmware exists
  (corrects earlier absence), sensors 42 hw + 8 sw,
  camera logical ids, F2FS/FBE userdata, stock SELinux
  enforcing, CPU/GPU ceilings. Toggle tests invalid
  (service transaction failures, nothing moved, device
  unmodified). Battery dual-reading contradiction and
  redaction leak types recorded; raw output local only.
- v3 collector analysis (2026-12-28): toggles verified
  wifi/bt/location/nfc changed+restored, data FAILED all
  routes (shell routes quoting-broken); redaction leak
  classes closed, one app-package residual, 99 CONFIG
  lines over-redacted; msm_subsys 7 subsystems ONLINE
  except npu OFFLINING; super logical sizes, lpdump still
  empty; battery/bms working reference vs dummy qcom-bms;
  haptics AW862XX built-in + live 0x5a, loaded file open;
  BT pair apbtfw11/apnv11 confirmed in-run. Section in
  `docs/full-info-analysis-2026-12-28.md`. Raw local only.
- Android HALs skeleton audit (2026-12-28, local, unpushed):
  docs/android-hals-skeleton-audit.md + skeleton hal/ stubs.
  14 HALs vs measured stock versions (audio 7.0, camera 2.4,
  sensors 1.0, radio RIL 1.0 DSDS, composer 2.4, gnss 2.1,
  keymaster 4.1 not keymint, gatekeeper 1.0, usb 1.3 declared in
  unwired manifest-skeleton.xml; fingerprint/wifi/bluetooth/
  power/health versions unmeasured and NOT declared). Per-HAL
  disabled rc + comment-only sepolicy stubs, all NOT BUILT.
  check-skeleton.py ALL PASS + negative test. Smallest input:
  sibling-env HAL-only steps; local partial-sync project list
  sized 36-72 GB disk estimate (fits), RAM wall unproven.
  No sync, no push, no flashing. Skeleton files live in
  ~/workspace/sweet2-android-device (not in this repo).
- Fingerprint HAL skeleton (2026-12-28, local android device
  tree, unpushed): `sweet_k6a_mainline/fingerprint/` -- AIDL
  ISession/IFingerprint state machine over a TEE transport
  stub (fpcswt, /dev/fpc_tee shape), explicit errors, no fake
  success, props withheld while unmeasured; host-compiled
  -Wall -Wextra -Werror, host test 8/8; AIDL binding/Android.bp
  uncompiled sketches, package line commented in device.mk.
  Section in `docs/fast-charge-fingerprint-prep.md`.
- Data branch units (2026-12-28, local, unpushed): Android
  skeleton init units tqftpserv -> `rmtfs -P -r` (EFS read-only,
  measured 0xf4501000/3 MiB) -> fail-closed data gate (firmware,
  rmtfs device, unmounted EFS, modem remoteproc by firmware name;
  blind remoteproc0 start removed). IPA/QRTR-name-service/
  pd-mapper are in-kernel, no daemon declared; RIL/DSDS absent by
  name. `tools/verify-data-units.py` passes + 7 negative mutations
  rejected; gate shellcheck-clean, 6/6 mock runs pass. fstab:
  persist read-only, EFS deliberately unmounted. device.mk
  packages rmtfs/tqftpserv (names only, not built).
- Data config audit (2026-12-28): final `.config` had
  CONFIG_RMNET=m + QRTR_MHI/TUN=m in the module-less package
  (silent demotion); fragment pins data symbols =y / MHI/TUN=n,
  `configs/audit-data-config.py` gates the final `.config` and
  correctly fails the current build output on those three.
  Rebuild required before claiming RMNET in any Image.
- IPA firmware correction + extraction (2026-12-28): split
  ipa_fws set exists (five parts + descriptor); extract-firmware
  joins it to ipa_fws.mbn (synthetic join tested). DTS patch
  rmtfs node synced to measured 0xf4501000/0x300000. Sections in
  `docs/mobile-data-inventory.md` and
  `docs/remoteproc-services.md`. Nothing device-proven, no push,
  no flashing.
- Sound clock/assignment audit (2026-12-28, local, unpushed):
  measured single stock card sm6150-idp-snd-card with Primary
  MI2S RX/TX present makes PRIMARY_MI2S_RX the supported
  candidate amp path, clock routing and speaker/earpiece
  assignment still unmeasured. Fixes: sm8250 startup now
  propagates MI2S clock/format errors (tolerating only codec
  -ENOTSUPP) and sets codec sysclk explicitly to the
  programmed BCLK; fs16xx hw_params validates+stores only
  (no register writes before the explicit -ENOSYS, rate/format
  applied in DAPM PRE_PMU after the .fsm tables whose reset
  would erase them); probe releases reset before the ID read
  and re-asserts it idle; neutral amp_34/amp_35 + Amp34/Amp35
  prefixes + Output widget (was speaker_amp/mic_amp/
  Microphone/Speaker claiming an unmeasured assignment).
  fs16xx.o + sm8250.o built clean, DTB 93,764 bytes with both
  amp phandles and neutral prefixes verified by decompile;
  skeleton copy synced, sm8250 patch regenerated. Section in
  `docs/speaker-amp-fs16xx-port.md` with the read-only stock
  measurement commands and decision rule. Playback still
  -ENOSYS, no push, no flashing.
- Camera branch (2026-12-28, local, unpushed): four remaining
  sensor skeletons written in the s5khm2 pattern and integrated
  into the tree -- `drivers/media/i2c/ov16a1q.c` (front),
  `s5k4h7.c` (ultrawide), `ov02b1b.c` (depth), `gc02m1.c`
  (macro), copies in `patches/<name>-skeleton/`; Kconfig
  `VIDEO_OV16A1Q/S5K4H7/OV02B1B/GC02M1` + Makefile lines +
  `=y` built-in in `configs/sweet-k6a.config`. Measured slot
  data per sensor from the stock tree (labels CAMF/CAMU/CAMD/
  CAMM anchor slot-to-identity: depth slot 1, macro slot 3,
  ultrawide slot 4; supplies/GPIOs/CSIPHY per slot, depth and
  macro have no vdig, macro has a 1.8 V custom supply, shared
  GPIO88 custom line not driven, function unmeasured).
  Candidate chip-ID registers are family conventions from
  in-tree drivers, logged never enforced, no expected value;
  format enumeration and streaming refuse with -EOPNOTSUPP;
  no I2C address, lane count or mode dimension invented; no
  DTS camera node, so all five sensor drivers probe nothing.
  checkpatch clean on all four files. Incremental build clean,
  zero warnings (log `logs/build-cam4.log` in the build dir),
  all four probe/power/stream symbols verified in System.map,
  each "no validated <sensor> mode table" string verified in
  the Image, final .config shows all five sensors + CAMSS
  =y. Image now 41,601,536 bytes sha256
  2ae0caabbe208d3afa3aa0dee10c238d96c51a59ee970395fc68b7a067d39260,
  DTB 93,764 bytes. Honest note: that Image is smaller than
  the 48,417,280 recorded 2026-12-27, which adding four
  drivers cannot explain; the incremental build also picked
  up other 2026-12-28 local tree edits (sm8250.c,
  bq25980_charger.c recompiled, DTB rebuilt), so the size
  delta belongs to the accumulated tree/config state, not to
  this branch, and is recorded rather than hidden.
  Mode-table extraction design section added to
  `docs/camera-inventory.md` (sensormodule input local-only,
  structure-diff decode, two-source/chip-ID/power-sequence
  validation gates, per-sensor raw-capture proof, derived-
  table publication left as my explicit decision).
- Deep-sleep driver audit (2026-12-28, local, unpushed):
  suspend/resume + wakeup audit of every board driver in
  `docs/power-sleep-inventory.md`. Panel/touch/amps/
  camera/PMIC wakeup sources have real paths; Wi-Fi WoW
  suspend returns -EPERM (device never marked
  wakeup-capable, PDC routing unmeasured — named, not
  patched), BT has no host-wake, fingerprint has no
  driver. Charge-pump fix in tree +
  `patches/bq25980-watchdog-wakeirq.patch` (apply-
  verified): per-chip watchdog register/field/disable
  (BQ25970 REG_0B per vendor header; old code wrote an
  unshifted index through a mask excluding the disable
  bit, into a fault-status register on this chip),
  default disabled matching vendor policy, plus wake IRQ
  marking like SMB2. Object rebuilt clean, symbol
  verified. Suspend config symbols pinned in
  `configs/sweet-k6a.config` (both copies). No device
  sleep proof, no push, no flashing.

- Bluetooth node + data rebuild (2026-12-28, local, unpushed):
  k6a DTS now overrides the inherited wcn3998 bluetooth node
  with the measured WCN3990 wiring -- compatible
  qcom,wcn3990-bt, vddio/vddxo/vddrf/vddch0 straight from
  pm6150_l10 / pm6150l_l1 / pm6150l_l2 / pm6150l_l10 (stock
  bt_wcn3990 supplies), firmware-name apnv11.bin +
  apbtfw11.tlv in hci_qca NVM/rampatch order. Both DTS copies
  identical; tree copy also restored to the measured rmtfs
  0xf4501000/3 MiB (it had regressed to the inherited
  0xfde01000/2 MiB); patches/sweet-k6a-dts.patch regenerated.
  Fragment synced tree<->repo and CONFIG_ATH11K=n added: its
  inherited =m selected QRTR_MHI, silently resurrecting
  QRTR_MHI=m past the fragment =n. Full config merge +
  olddefconfig + Image/dtbs rebuild clean, zero warnings
  (log build-bt-rmnet-2026-12-28.log in the build dir):
  RMNET/QRTR/QCOM_IPA/BT_QCA all =y, QRTR_MHI/TUN off,
  audit-data-config.py PASS, no fragment =y symbol demoted.
  Image 41,597,440 bytes sha256
  ba969c51c62bd8552c1fa6b0727c4f37b8cf720c18c988819707498b96abdd49,
  DTB 93,784 bytes; decompiled DTB shows the wcn3990 node
  with supplies resolving to ldo10 (pm6150), ldo1/ldo2/ldo10
  (pm6150l) and both firmware names; 80 rmnet symbols in
  System.map. BT still not device-proven: firmware files
  must be extracted and a device trial run. Package not
  rebuilt (no trivial package script; stays
  NOT-FOR-FLASHING), no push, no flashing.

## Six-branch local session (2026-12-28, unpushed)
Sound amp clock/error-propagation fixes; 4 camera skeletons
integrated built-in + mode-table extraction design; fingerprint
HAL skeleton host-tested 8/8 explicit-refusal; data service units
fail-closed + RMNET=m silent defect found/fixed in fragment
(rebuild required, current Image lacks RMNET); deep-sleep audit +
bq25980 watchdog/wake-IRQ fix; HAL skeleton completeness 14 HALs
consistency-checked. Nothing device-proven, nothing pushed.

- Sensormodule extraction (2026-12-28, local, unpushed):
  `patches/camera-extract/extract-sensormodule.py` parses my
  five local sensormodule binaries (Chromatix Parameter
  Parser V1.3.1 node table + data section) sandboxed and
  writes derived register tables only to my local
  extracted-files tree, never this repo. Validated: node
  ids, section bounds, every regSetting entry's
  slave/value/delay child references, mode lane count vs
  laneAssign; truncated input rejected. Measured: s5khm2
  6 modes RAW10 3 lanes (12000x9000@5.01 to
  1920x1080@240.08, 9674 writes), ov16a1q 3 modes 4 lanes
  (4608x3456@30 max, 851 writes), s5k4h7 2 modes 4 lanes
  (3264x2448@30.01, 141 writes, power sequence MCLK 24 MHz
  contradicting stock-tree 19.2 MHz, unresolved), ov02b1b
  2 modes 1 lane (1600x1200@30/24.03, 131 writes), gc02m1
  1 mode 1 lane (1600x1200@30.2, 227 writes). Sensor I2C
  slave address is absent from all five binaries
  (sensorSlaveAddress empty) and from the sensor libraries;
  only EEPROM slave values are present. Section in
  `docs/camera-inventory.md`. No DTS node yet, nothing
  device-proven, no push, no flashing.

- Gap extract round (2026-12-29, local, unpushed): self-driving
  script archive verified (SHA256SUMS all OK). Screen PASS,
  Bluetooth disable/enable PASS with apbtfw11+apnv11 seen in log
  and state restored; both firmware files now extracted locally
  (never publish). Camera launch FAIL: foreground was the app
  resolver/chooser, so no per-lens PASS/FAIL exists -- lens test
  stopped honestly, camera I2C addresses still unmeasured (CCI
  sensors do not appear in the i2c inventory; dmesg sample was
  500/500 haptics lines). Amp addresses re-confirmed 0x34/0x35
  bound fs16xx; assignment/clock still unmeasured (clk_summary
  unreadable). Haptics resolved: awinic_haptic bound at 0x5a,
  aw8622x driver playing effects; stock reset tlmm gpio4, irq
  pm6150l gpio cell 10. DTS haptics@5a node added (both copies
  identical, status disabled -- no AW8622x/24 driver in tree),
  DTB rebuilt clean 93,920 bytes and decompile-verified.
  Next camera attempt must launch a named camera package, not
  the generic intent that opened the resolver.

- Gap extract round 2 (2026-12-29, local, unpushed): archive
  verified SHA256SUMS all OK. Screen PASS unlocked; Bluetooth
  disable/enable PASS, apbtfw11+apnv11 in log, state restored,
  pair re-extracted locally (never publish). Camera FAIL again,
  explicit: 15 candidates discovered but ALL skipped as
  "package not installed" by the pm-list gate, including ones
  query-activities returned -- pm under root gave nothing usable,
  so no launch was even attempted and no per-lens result exists.
  No camera sensor addresses (dmesg sample again haptics-only,
  CCI sensors absent from i2c inventory; amps 0x34/0x35 and
  haptics 0x5a re-confirmed). Fix applied to gap script: pm list
  captured once with --user 0 + CR strip, empty list no longer
  skips launches, foreground check remains the verification.
  No camera DTS node written (addresses unmeasured), no rebuild
  justified, nothing device-proven, no push, no flashing.

- Gap extract round 3 (2026-12-29, local, unpushed): archive
  verified SHA256SUMS all OK. Screen PASS unlocked; Bluetooth
  disable/enable PASS, apbtfw11+apnv11 in log, state restored,
  pair re-extracted locally (never publish). Camera FAIL explicit
  third time, new cause: pm list now works (953 lines) and 12
  named candidates were actually attempted, but plain root
  `am start -n` silently did nothing -- foreground never left the
  terminal app for any candidate, output had been discarded.
  No per-lens result, camera sensor addresses still unmeasured
  (dmesg sample 500/500 haptics, CCI sensors absent from i2c
  inventory; amps 0x34/0x35, haptics 0x5a re-confirmed).
  Fix applied to gap script: four launch routes per candidate
  (am --user 0, cmd activity start, shell-uid am, monkey
  launcher), each route output captured to the test log,
  foreground check remains the only verification; syntax +
  shellcheck clean, route-loop mock PASS (first route fails,
  second reaches foreground, loop stops). No camera DTS node
  written (addresses unmeasured), no rebuild justified,
  nothing device-proven, no push, no flashing.

- Camera system extract (2027-01-02, local, unpushed): all five
  sensor slave addresses measured from stock kernel log lines
  in logcat+dmesg (64 lines, repeated): s5khm2 reg 0x10,
  ov16a1q reg 0x10 (different CCI bus), s5k4h7 reg 0x2d,
  ov02b1b reg 0x3c, gc02m1 reg 0x37; bus map cci0_i2c0 wide,
  cci0_i2c1 macro, cci1_i2c0 depth/front/ultrawide. Archive
  hashes OK except inventory.txt (appended after hashing).
  Summary grep bug fixed in the extract script (counts by
  sensor_id now). No DTS node yet: regulator phandle mapping,
  CAMCC MCLK assignment and link frequencies unmapped; guessed
  supplies would probe on dummy regulators. Vendor libraries
  local only, never publish. Nothing device-proven, no push,
  no flashing.
