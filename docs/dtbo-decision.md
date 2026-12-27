# dtbo decision preparation and final package integration

Written 2026-12-27 night, local only. Nothing here is flashed,
erased, or pushed; the decision itself is mine to make with
this evidence in front of me.

## What is measured on my unit

- A-only layout, `dtbo` partition 32 MiB (`sde45`), no
  `vendor_boot`. Boot header v2, page size 4096.
- My DTS is a complete board DTB (`sm7150-xiaomi-sweet-k6a`,
  board-id <46 0> measured), not a base-plus-overlay pair.
- The stock dtbo overlay was written against the downstream
  4.14 tree: its fragments target downstream node paths and
  properties. Applied over the modern tree it corrupts nodes
  it was never written for. Shipping it is ruled out.
- The two downstream packages that write dtbo (reforge,
  Glade) ship overlays matching their own downstream base;
  Nothing writes boot only and preserves stock DTB/overlay.
  None of them proves anything about a modern full DTB.
- vbmeta flags read back as 3: hashtree and verification
  disabled in the main vbmeta, so a replaced dtbo is not
  blocked by verified boot on this unit as measured.
  Sub-vbmeta flags were not read; that stays a named gap.

## Options, with risks

1. **Leave stock dtbo, temporary boot first.** Zero writes.
   The bootloader will still apply the stock overlay over
   the modern DTB, so a failure proves little and a success
   would be luck. Useful only as a no-write smoke test.
2. **Erase dtbo, temporary boot, restore before Android.**
   Removes the corrupt overlay for the trial. Risk: Android
   must never boot with dtbo erased; restore depends on the
   verified off-phone backup and fastboot access. This is
   a separate explicit decision, never bundled silently.
3. **Ship a minimal/empty dtbo image in the package.**
   The Android dtbo table format (magic `0xd7b7ab1e`,
   header + entries, page size field) allows an image
   whose single overlay carries only loader identification
   properties (board-id) and no fragments that change the
   tree, or in the limit zero entries. I built the
   zero-entry header locally (32 bytes, page size 4096
   matching my measured boot page size) and verified its
   fields parse as a valid table header. What is **not**
   proven: whether this unit's bootloader accepts a
   zero-entry table, a board-id-only overlay, or rejects
   both and refuses to boot. Qualcomm bootloaders select
   overlays by board identification inside the overlay;
   an overlay with no matching board-id may simply be
   skipped, which is exactly the outcome wanted, but
   "may be skipped" is not evidence. This option becomes
   real only after a temporary-boot trial proves the
   bootloader's behaviour, with the verified backup and
   fastboot restore path in hand.
4. **Ship a real modern overlay.** Split my board DTB into
   SoC base + board overlay. No benefit today: the full
   DTB already carries every measured value, and splitting
   adds a second artifact that can drift. Rejected unless
   a future multi-board need appears.

## Recommendation recorded, not decided

Option 3 is the only one that makes the final package
self-contained (boot + dtbo written together, stock
overlay neutralised, restore = reflash both backups).
Its proof step is option 2's trial shape with the minimal
image instead of an erase: temporary boot, observe,
restore stock dtbo from verified backup before Android.
Until that proof exists the package stays NOT-FOR-FLASHING
and writes boot only in design.

## Final package integration plan for the skeletons

Everything built as a skeleton this week gets integrated
in this order, each step build-checked and config-verified
built-in (the package ships no modules):

1. `patches/fs16xx-skeleton/fs16xx.c` — speaker amps.
   Needs: Kconfig/Makefile wiring in the sound SoC codec
   directory, DTS nodes already measured (0x34/0x35, reset
   64/72, no IRQ), firmware name `fs1815.fsm` extracted
   locally at trial time, never published.
2. `patches/fpc1540-skeleton/` — fingerprint. Node stays
   disabled until supply is measured and the TEE start
   calls (`patches/qseecom-app-start.patch`) are in-tree;
   enabling is a separate measured step.
3. `patches/s5khm2-skeleton/s5khm2.c` — main camera.
   Streaming stays an explicit error until mode tables are
   extracted from my unit's sensor-module file and
   verified; integration must not turn the error into a
   silent fake stream.
4. `patches/bq25970-expansion.patch` +
   `patches/charge-policy/` — fast charge. Driver built-in
   with conservative limits; policy runs as a userspace
   service from the Android tree, fail-closed.
5. `patches/sm8250-multi-codec-fmt.patch` — machine-driver
   format for both amps; applies with the amp integration.
6. `patches/firmware-extract/` — extraction manifest runs
   on my unit at trial preparation, hash-recorded, output
   stays local.

Integration gate per item: applies cleanly on the exact
tree, builds with no warnings, final `.config` shows it
built-in with no silent demotion, DTB rebuilt and the
node verified inside the compiled DTB, package rebuilt
and re-marked NOT-FOR-FLASHING until the full-version,
backup, dtbo-proof and explicit-approval gates all pass.
