# Backup gate before any boot test

Nothing from this project gets written to my phone until every item
here is done and checked. This page is preparation only: it backs up
the current system and writes the rollback down on paper. The first
boot test itself still needs a separate, explicit decision after the
backups are verified.

My phone runs crDroid (Android 17) with KernelSU. The partitions that
decide whether it boots and whether I can get back are `boot`,
`recovery`, `dtbo`, `vendor_boot` and `vbmeta`. I never touch
`persist`, EFS or modem partitions. I do not format data because a
test kernel fails to boot; a failed test means restoring `boot` (and
`dtbo`/`vendor_boot` if they were changed), not wiping the phone.

## 1. Inventory first (read-only)

In a root terminal on the phone, short commands:

```
getprop ro.product.device
getprop ro.build.version.release
ls -l /dev/block/by-name/
```

`ro.product.device` must say `sweet2`. The listing must show `boot`,
`recovery`, `dtbo`, `vendor_boot` and `vbmeta` (with `_a`/`_b`
suffixes if this install is A/B — note which slot is active with
`getprop ro.boot.slot_suffix` and back up the active slot's set, plus
the inactive one if unsure). If any expected partition is missing,
stop and re-check the install layout before going further.

## 2. Back up

```
mkdir -p /sdcard/kernel-backup
su -c 'dd if=/dev/block/by-name/boot of=/sdcard/kernel-backup/boot.img'
su -c 'dd if=/dev/block/by-name/recovery of=/sdcard/kernel-backup/recovery.img'
su -c 'dd if=/dev/block/by-name/dtbo of=/sdcard/kernel-backup/dtbo.img'
su -c 'dd if=/dev/block/by-name/vendor_boot of=/sdcard/kernel-backup/vendor_boot.img'
su -c 'dd if=/dev/block/by-name/vbmeta of=/sdcard/kernel-backup/vbmeta.img'
```

With A/B suffixes, use the suffixed names from the inventory and keep
the suffix in the file names. `dd` only reads the partition here; it
writes a plain file on internal storage.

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
   and, only if the test changed them,
   `fastboot flash dtbo dtbo.img` and
   `fastboot flash vendor_boot vendor_boot.img`.
   Use the suffixed partition names if this install is A/B.
3. `fastboot reboot`. The phone must return to the current crDroid
   system with Wi-Fi working; if it does not, restore `recovery` and
   `vbmeta` the same way before trying anything else.
4. Before flashing anything, re-check the SHA-256 of the image being
   flashed against `SHA256SUMS`, and check that any flash script
   names only the partitions it is supposed to write.

## Gate

The gate is passed only when: inventory recorded, all five images
backed up, sizes and hashes verified on the phone and off it, the
matching firmware package is at hand, and the rollback above is
written down. Passing the gate still does not start a boot test —
that takes a new explicit decision, and the first test is never a
full flash on my primary phone without that decision.
