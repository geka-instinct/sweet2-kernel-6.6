# First boot test: packaging and plan

This page prepares the first boot test. It does not authorize it.
The test runs only after the backup gate is fully passed (backups
verified on the phone **and** off it) and I give a separate,
explicit go-ahead for the test itself.

**On hold (2026-12-27):** I rejected testing this incomplete
candidate. A minimal initramfs that only prints a heartbeat is not
something I will boot on my phone; what I want first is a full
version that runs the device fully enough to keep using it
temporarily if restoring the original system fails. Until that
full-version direction is settled, this page is a record of the
packaging and the measured facts, not a test waiting for a go.

My phone is A-only (empty slot suffix), Android 17, with `boot`
(128 MiB), `recovery`, `dtbo` (32 MiB), `vbmeta`, `vbmeta_system`
and `vbmeta_vendor` (128 KiB each), and no `vendor_boot` partition.

## What is packaged

A candidate boot image is built locally from the current tree:

- kernel `Image`, 42,019,328 bytes, drivers built in (no modules
  are needed to reach the test state);
- a minimal initramfs (1,506 bytes gzipped) whose PID 1 mounts
  proc/sys/dev, prints a banner with the kernel release and
  command line on the framebuffer console, then prints an
  `alive Ns` heartbeat every five seconds. It writes nothing to
  storage and starts no shell;
- the `sm7150-xiaomi-sweet-k6a` DTB, 93,647 bytes, in the boot
  image header's dtb field (not appended to the kernel, not in
  `dtbo`);
- Android boot header version 2, page size 4096, standard
  mkbootimg offsets, OS version field copied from my own boot
  image (below), command line
  `console=tty0 loglevel=7 ignore_loglevel panic=10 fbcon=rotate:0`.

The candidate image is 42,123,264 bytes, well inside the 128 MiB
boot partition, SHA-256
`f91a0bb41ce53a78a2295eaddfcbb7eff59e48a5ce50e27f07b11443359a77fb`.
It is a local build artifact, not published in this repository.

## Measured on my own boot image (2026-12-27)

Read-only checks against my backed-up `boot.img`/`vbmeta.img`:

```
od -An -tu4 -j 36 -N 12 /sdcard/kernel-backup/boot.img
dd if=/sdcard/kernel-backup/boot.img bs=1 skip=64 count=512 2>/dev/null; echo
od -An -tu4 -j 120 -N 4 /sdcard/kernel-backup/vbmeta.img
```

Results: page size `4096`, header version `2` — exactly what the
candidate already used, so no repack was needed for the header
layout. The OS version field is `570425771`, which decodes as
Android 17.0.0 with patch level 2026-11; the candidate originally
carried `0` there and was repacked with the measured value, which
is the only header change (same size, new hash above).

The stock command line is:

```
console=ttyMSM0,115200n8 earlycon=msm_geni_serial,0x880000
androidboot.hardware=qcom androidboot.console=ttyMSM0
service_locator.enable=1 kpti=off
BOARD_KERNEL_CMDLINE += lpm_levels.sleep_disabled=1 loop.max_part=7
```

(the literal `BOARD_KERNEL_CMDLINE +=` text is in the shipped
image). Piece by piece against the mainline tree, none of it is
adopted into the test command line:

- `console=ttyMSM0` / `earlycon=msm_geni_serial,0x880000`: the
  debug-UART serial engine runs in SPI mode on this board — the
  device tree deletes `stdout-path` and disables `uart8` for
  exactly that reason — so there is no usable serial console to
  point at, and the downstream earlycon name does not exist in
  mainline. The panel framebuffer console (`console=tty0`) is
  the only console, by design. An earlier candidate carried a
  bare `earlycon`, which is a no-op without `stdout-path`; it was
  removed in the same repack rather than left as decoration.
- `androidboot.*` and `service_locator.enable=1`: Android/downstream
  parameters the mainline kernel and the test initramfs ignore.
- `kpti=off`: valid on mainline arm64, but it is a downstream
  performance choice, not something this platform needs to boot;
  the test keeps the mainline default instead of adding a
  variable.
- `lpm_levels.sleep_disabled=1`: downstream-only name. Nothing in
  the test initramfs suspends, so no mainline equivalent is
  needed to keep the heartbeat running.
- `loop.max_part=7`: valid mainline, irrelevant to a test that
  mounts no loop devices.

The vbmeta flags word at offset 120 read back as `50331648`
through a little-endian `od`; vbmeta fields are big-endian, so
the stored bytes are `00 00 00 03` and the flags value is `3`:
hashtree disabled (1) and verification disabled (2). That is the
top-level `vbmeta` partition only — `vbmeta_system` and
`vbmeta_vendor` were backed up but their flags were not read.
For a temporary fastboot boot on an unlocked bootloader this
changes nothing about the method, but it is now a measured fact
instead of an assumption: verified boot is not enforcing on this
install.

## Method: temporary boot, with the dtbo problem named

The safest method is a temporary fastboot boot, which writes no
partition:

```
fastboot boot boot-test-candidate.img
```

A reboot returns to the untouched Android system. Verified boot
is not modified by this: nothing is flashed, so `vbmeta` still
describes the installed system, and an unlocked bootloader
accepting a temporary image does not change what it verifies on
the next normal boot. If the bootloader refuses the temporary
image, that refusal is itself the result — I stop there instead
of escalating to flashing in the same session.

One problem is known in advance from every mainline port of this
platform: the bootloader overlays the stock `dtbo` partition onto
whatever device tree it boots, and stock overlays corrupt a
mainline tree. A temporary boot does not avoid that overlay. So
the honest options, in order, are:

1. Temporary boot with `dtbo` untouched. Zero writes. It may
   fail or misbehave because of the overlay, and a failure here
   proves nothing about the kernel itself.
2. Only with a separate explicit decision: erase `dtbo`, then
   temporary-boot the candidate, then restore the verified
   `dtbo` backup from fastboot before booting Android again.
   Android must not be booted with `dtbo` erased. This is one
   partition write, fully covered by the verified backup, and it
   is the method the platform's mainline ports actually use
   (there, combined with flashing `boot`; here the boot image
   itself stays temporary).

Flashing the candidate to `boot` is not part of the first test.

## Observation checklist

Success is a known, observable state, in this order:

1. The bootloader accepts the image (no fastboot error).
2. The panel lights with kernel console text (framebuffer console
   and logo are built in). A black screen after the bootloader
   logo means the display path failed or the console never came
   up; note how long before giving up.
3. The banner `sweet2 mainline kernel boot test` appears with the
   kernel release line — this proves kernel, DTB, panel, console
   and initramfs all worked.
4. `alive Ns` heartbeat lines keep appearing every five seconds
   for at least two minutes without a panic or reboot loop.
5. Photograph the screen; the text is the test record.

Failure observations to record exactly: fastboot error text,
immediate return to fastboot, frozen bootloader logo, black
screen, panic text (last lines), or a reboot loop and its period.
No adb is expected: USB gadget configfs is a module in this
config, so the screen is the only channel, by design.

## Rollback

1. First move is always a plain reboot (hold Power). With method
   1 nothing was written, so Android boots as before.
2. With method 2, go to fastboot (Power + Volume Down) and
   restore `dtbo` from the verified backup before any Android
   boot: check its SHA-256 against the recorded list, then
   `fastboot flash dtbo dtbo.img`, then `fastboot reboot`.
3. Only if Android still does not boot: restore `boot` (and
   `vbmeta`/`vbmeta_system`/`vbmeta_vendor` if they were ever
   changed) from the verified backups the same way.
4. Never format data because a test kernel failed. A failed test
   is a boot-image problem, not a data problem.

## Stop conditions

- Backup gate not fully passed, including the off-phone copy and
  matching hashes: no test.
- The candidate on disk does not match the recorded size and
  SHA-256 above (it was repacked without updating this page):
  no test.
- The bootloader refuses the temporary image: stop, record the
  error, do not flash instead without a new decision.
- Anything unexpected is written or any partition other than the
  agreed `dtbo` erase is touched: stop and restore.
- The phone heats abnormally, or the test state cannot be left
  with a normal power hold: stop, restore, record.
