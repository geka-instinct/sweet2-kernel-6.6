# Backup gate before any boot test

Nothing from this project gets written to my phone until every item
here is done and checked. This page is preparation only: it backs up
the current system and writes the rollback down on paper. The first
boot test itself still needs a separate, explicit decision after the
backups are verified.

My phone runs crDroid (Android 17) with KernelSU, A-only (empty slot
suffix). The partitions that decide whether it boots and whether I
can get back are `boot` (128 MiB), `recovery` (128 MiB), `dtbo`
(32 MiB), `vbmeta`, `vbmeta_system` and `vbmeta_vendor` (128 KiB
each). There is no `vendor_boot` partition on this phone. I never touch
`persist`, EFS or modem partitions. I do not format data because a
test kernel fails to boot; a failed test means restoring `boot` (and
`dtbo` if it was changed), not wiping the phone.

## 1. Inventory first (read-only)

In a root terminal on the phone, short commands:

```
getprop ro.product.device
getprop ro.build.version.release
ls -l /dev/block/by-name/
```

`ro.product.device` must say `sweet2` and `ro.boot.slot_suffix` is
empty on my phone (A-only). The listing shows `boot`, `recovery`,
`dtbo`, `vbmeta`, `vbmeta_system` and `vbmeta_vendor`, and no
`vendor_boot`.

## 2. Back up

```
mkdir -p /sdcard/kernel-backup
su -c 'dd if=/dev/block/by-name/boot of=/sdcard/kernel-backup/boot.img'
su -c 'dd if=/dev/block/by-name/recovery of=/sdcard/kernel-backup/recovery.img'
su -c 'dd if=/dev/block/by-name/dtbo of=/sdcard/kernel-backup/dtbo.img'
su -c 'dd if=/dev/block/by-name/vbmeta of=/sdcard/kernel-backup/vbmeta.img'
su -c 'dd if=/dev/block/by-name/vbmeta_system of=/sdcard/kernel-backup/vbmeta_system.img'
su -c 'dd if=/dev/block/by-name/vbmeta_vendor of=/sdcard/kernel-backup/vbmeta_vendor.img'
```

`dd` only reads the partition here; it writes a plain file on
internal storage. On my phone this produced boot/recovery images of
134,217,728 bytes, a dtbo image of 33,554,432 bytes and three vbmeta
images of 131,072 bytes, with SHA-256 hashes recorded in
`SHA256SUMS` next to them.

## 3. Verify the backups

```
ls -l /sdcard/kernel-backup/
sha256sum /sdcard/kernel-backup/*.img > /sdcard/kernel-backup/SHA256SUMS
cat /sdcard/kernel-backup/SHA256SUMS
```

Every image must be non-empty and its size must match the partition
size from the inventory. Then copy the whole `kernel-backup` folder
off the phone (computer or cloud) and re-run `sha256sum` there; the
hashes must match the phone's list exactly. A backup that only exists
on the phone it protects is not a backup. Keep the exact crDroid
build identity next to it (`ro.build.display.id` output) and the
matching official firmware package for this exact model, so a full
restore does not depend on finding files under pressure.

## 4. Rollback, on paper before any test

If a test kernel does not boot:

1. Hold Power + Volume Down to reach fastboot. Do not format data.
2. From a computer with the verified backups:
   `fastboot flash boot boot.img`
   and, only if the test changed it,
   `fastboot flash dtbo dtbo.img`.
3. `fastboot reboot`. The phone must return to the current crDroid
   system with Wi-Fi working; if it does not, restore `recovery` and
   `vbmeta` the same way before trying anything else.
4. Before flashing anything, re-check the SHA-256 of the image being
   flashed against `SHA256SUMS`, and check that any flash script
   names only the partitions it is supposed to write.

## Gate

The gate is passed only when: inventory recorded, all six images
backed up, sizes and hashes verified on the phone and off it, the
matching firmware package is at hand, and the rollback above is
written down. Passing the gate still does not start a boot test —
that takes a new explicit decision, and the first test is never a
full flash on my primary phone without that decision.
