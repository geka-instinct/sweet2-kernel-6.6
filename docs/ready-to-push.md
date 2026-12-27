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
