# First boot test: packaging and plan

This page prepares the first boot test. It does not authorize it.
The test runs only after the backup gate is fully passed (backups
verified on the phone **and** off it) and I give a separate,
explicit go-ahead for the test itself.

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
  mkbootimg offsets, command line
  `console=tty0 earlycon loglevel=7 ignore_loglevel panic=10`.

The candidate image is 42,123,264 bytes, well inside the 128 MiB
boot partition, SHA-256
`94c549b27aa516b67dfc061fa4b7b92eec7e9183c1a863307862e1e3dbd28df8`.
It is a local build artifact, not published in this repository.

## The one fact still to confirm from my own boot image

Header version 2 with a dtb field is what this layout (A-only,
separate recovery, no vendor_boot) normally uses, and what the
mainline ports of this platform package. Before the candidate is
used, I confirm it against my backed-up `boot.img` with read-only
commands on the phone:

```
od -An -tu4 -j 36 -N 12 /sdcard/kernel-backup/boot.img
dd if=/sdcard/kernel-backup/boot.img bs=1 skip=64 count=512 2>/dev/null; echo
od -An -tu4 -j 120 -N 4 /sdcard/kernel-backup/vbmeta.img
```

The first line prints page size, header version and OS version
(expected `4096 2 ...`). The second prints the current kernel
command line, which I compare with the test command line. The
third prints the vbmeta flags word: `3` means verification and
verity are disabled, `0` means they are enforced. If the header
version or page size differ from the candidate, the candidate is
repacked with the measured values first — it is not used as-is.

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
- Header version/page size on my `boot.img` differ from the
  candidate and it has not been repacked: no test.
- The bootloader refuses the temporary image: stop, record the
  error, do not flash instead without a new decision.
- Anything unexpected is written or any partition other than the
  agreed `dtbo` erase is touched: stop and restore.
- The phone heats abnormally, or the test state cannot be left
  with a normal power hold: stop, restore, record.
