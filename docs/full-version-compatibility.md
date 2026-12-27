# Full version: what compatibility I have to build myself

I rejected testing the minimal candidate. It prints on the panel and
nothing else; if I could not get back to my system I could not live on
it for an hour. What I want is a full version: my phone booting
Android on the modern kernel, usable enough to continue on temporarily
if restoring the original fails. This page is the honest inventory of
what that takes, subsystem by subsystem, before I write compatibility
code. Nothing here is claimed working; every line is sourced from the
deep audit (`docs/deep-audit.md`), the driver matrix, and the DTS port
measured against my own unit.

## Two different meanings of "full", only one is buildable

**Route A — modern kernel under my current crDroid system as-is.**
My installed Android and its vendor partition were built against the
4.14 downstream kernel ABI: KGSL GPU ioctls, SDE display, ION memory,
qcacld Wi-Fi, Spectra camera, downstream IPA, TEE-bound fingerprint.
None of those interfaces exist in the modern tree, and the closed
vendor binaries cannot be recompiled. Making them run would mean
re-implementing each downstream ABI as a shim inside a modern kernel —
several of them (ION, KGSL, camera techpack) are effectively whole
downstream subsystems. I judge this route not buildable by one person
in reasonable time, and I will not pretend otherwise.

**Route B — modern kernel with an Android adapted to it.**
This is the LineageOS mi7150-mainline pattern that already exists for
davinci (same SM7150 family): mainline kernel, open HALs (Mesa
freedreno graphics, minigbm, tinyhal audio, mainline sensors), vendor
firmware extracted from my own device, a new `sweet_k6a_mainline`
device directory mirroring `davinci_mainline`. This route is real
work, not a shim fantasy — but "full" on this route still has named
holes (camera, fingerprint, fast charging, enforcing SELinux,
suspend), listed below. Whether the result is usable enough to live
on temporarily is my call once the holes are in front of me, not a
promise made here.

## Compatibility inventory

Status key: **exists** = mainline driver/integration already there;
**shim** = I can plausibly write the missing glue myself;
**blocked** = closed blob or missing driver, no honest path today;
**unknown** = depends on inspecting a kernel image made for my device.

| Subsystem | Status | What it needs / what blocks it |
|---|---|---|
| Init / ramdisk | shim | My boot image is header v2, page 4096, AVB verification disabled (measured). Route B needs its own ramdisk/init layout (remoteproc start, pd-mapper/rmtfs/tqftpserv, firmware symlinks) following the davinci pattern; reusing my crDroid ramdisk belongs to Route A and drags its module/vendor assumptions with it. |
| SELinux policy | blocked (enforcing) / shim (permissive) | The existing mainline Android pattern runs SELinux permissive with connectivity BPF/SELinux patches. Enforcing policy against a modern kernel + open HALs is unwritten work with no template for this device. A temporarily-usable build would run permissive; that is a security downgrade I have to accept explicitly, not discover later. |
| Vendor HAL interfaces | blocked (Route A) / exists-pattern (Route B) | Closed HALs expect downstream kernel ABI (ION, KGSL, SDE, qcacld). Route B replaces them with open HALs; each replacement is integration work, and some (camera, fingerprint) have no open replacement at all. |
| Graphics / display | exists + shim | DRM/MSM + freedreno + Mesa + minigbm exist in the pattern. My panel variant driver (`xiaomi,k6-38-0e-0b`, DSC slice height 40, downstream init sequence) is written and builds; panel actually lighting up is still unproven. Android composer integration is davinci-pattern work. |
| Touch | exists | My unit is Goodix gt9896 (measured), the supported variant; GTX8 driver built in, wiring measured from my live FDT. The other shipping touch variant has no driver — irrelevant for my unit, fatal for a general release. |
| Wi-Fi | shim, biggest risk | ath10k_snoc exists; needs board/calibration firmware (my calibration variant name is still a naming-pattern guess), wlanmdsp from my device, QMI userspace, and Android Wi-Fi HAL/hostapd reconciliation. AP+STA concurrency unverified. This is the subsystem most likely to eat weeks. |
| Modem / RIL / cellular data | blocked-to-unknown | Kernel side (QRTR/QMI, upstream IPA basic transport, remoteproc) exists; Android RIL assumes downstream ABI, cellular data under Android userspace on upstream IPA is unproven in every port I audited. Voice/SMS/data on Route B is an open research problem, not a porting task. |
| Audio | shim | Mainline ASoC (q6asm/q6afe, AW88261 amps, WCD937x) + tinyhal exist in the pattern; UCM/ACDB calibration from my device, ADSP crash reports in existing ports. Speakers/mic plausibly reachable; call audio depends on modem path above. |
| Camera | blocked | CAMSS core exists, no sensor nodes for this device class, vendor HAL + Spectra techpack + tuning blobs have no mainline equivalent. Writing sensor drivers + libcamera-style pipeline is a project of its own. Full version = no camera, unless that project gets done separately. |
| Fingerprint | blocked | Vendor driver + TEE-bound HAL; no mainline driver, no open path. Full version = PIN/password only. |
| Sensors | shim | Chips identified from firmware config names (ICM-4x6xx IMU, BU27030 light, QMC6308 magnetometer, SX932x SAR); mainline IIO drivers + sensors HAL pattern exist; per-chip DTS + registry config from my device still to write. ADSP sensor path has crash reports. |
| Charging / battery | exists (basic) / blocked (fast) | PMIC SMB2 charger + QG fuel gauge built in; LN8000/BQ2597x fast-charge chips have no mainline driver, so charging caps around basic rates. Battery profile for my board still to confirm. Usable, slower. |
| UFS storage | exists | Mainline UFS for the platform, built in; board-level verification still owed. My userdata encryption tied to the old system is a Route B install question, not a kernel one — a full version means its own install, not booting my current data untouched. |
| USB | exists + shim | DWC3 built in; Android gadget configfs needs the uevent patch from the pattern. ADB/file transfer plausibly reachable. |
| KernelSU-Next | shim | Built-in integration (`CONFIG_KSU=y`, kprobe hooks preferred) is documented for modern non-GKI kernels; needs audit against this exact tree and manager/ksud version match. Root is the least of the problems. |
| Suspend / battery life | blocked (today) | The existing pattern ships suspend off by default. A temporarily-usable phone with no deep sleep drains fast; fixing suspend on this platform is upstream-grade work. |
| Thermal | shim | Basic thermal zones exist; downstream LMH/BCL mitigation has no full mainline equivalent. Needs measurement before any daily-use claim. |
| NFC | unknown | NFC hardware described in common DTS; secure-element GPIO path blocked in audit; basic NFC untested on this board. |
| NPU | blocked, irrelevant | No mainline SM7150 NPU driver; nothing in a full Android depends on it. Stays out. |

## Reverse-engineering plan for a kernel made for my device

I offered to send a kernel built for my device (boot image or kernel
zip) so its contents can be inspected. Here is exactly what I will
extract from it, in a sandboxed parser, and what each artifact can
and cannot teach. The raw image and anything decompiled from it stay
off this public repository; only facts and values land here. No
firmware blobs get published.

1. **Container first.** If it is a zip: list entries, read the install
   script to learn which partitions it writes (boot only? dtbo?
   vbmeta?) and whether it is AnyKernel-style (ramdisk-preserving) or
   a full boot image. That alone tells me how its author expects it
   to coexist with my system. If it is a boot image: header version,
   page size, kernel/ramdisk/DTB sizes and offsets, cmdline, os
   version/patch level — compared against my measured values
   (header v2, page 4096, AVB disabled).
2. **Kernel config.** Look for IKCONFIG (`/proc/config.gz` payload
   embedded in the Image). If present: the exact defconfig the author
   used — which downstream drivers, which Android options, whether
   KernelSU is built in. If absent: config stays unknown and I say so.
3. **Ramdisk.** Unpack and inventory: init scripts, module list and
   load order (`modules.load`), firmware paths it expects, SELinux
   policy presence. This teaches how the downstream system brings up
   remoteprocs and HALs — the sequence Route B init has to reproduce
   with open parts. It does not give me code I can reuse in the
   modern tree.
4. **Device tree.** Decompile the DTB/DTBO and diff against my live
   FDT values and my ported DTS: panel/touch nodes, reserved memory,
   firmware names, charger/battery profile, sensor wiring. Values and
   facts only; the decompiled tree is not published.
5. **Kernel image itself.** Version string, build metadata, and —
   only if symbols are present — symbol names to confirm which
   downstream subsystems are compiled in (KGSL, ION, qcacld, Spectra).
   No disassembly-based reimplementation is planned: a downstream
   binary cannot teach me how to write mainline drivers, and copying
   its behavior blob-for-blob is neither feasible nor the goal.
6. **Modules.** If the package carries `.ko` files: names, vermagic,
   and which subsystems they cover. They cannot load on the modern
   kernel (different ABI/KMI); their value is purely as an inventory
   of what the downstream system considers modular.

What this inspection settles: exact downstream configuration and
bring-up sequence for my device, confirmation of firmware layout and
names, and which of my "unknown" rows above become facts. What it
cannot settle: any blocked row. Camera, fingerprint, modem RIL and
enforcing SELinux stay blocked no matter what the image contains,
because the missing piece is open driver/HAL code, not information
about my hardware.

## What the sent kernel actually contained (inspected 2026-12-27)

I sent a kernel built for my device and it was inspected sandboxed —
scripts read, never executed. It is `Nothing-kernel-sweet2-AOSP-NORMAL
v3 TEST`, and the first fact is a warning label, not a detail: its own
README says this base has **never been booted**, v2 is the booted
fallback, and no device/root/performance claim is made for v3. So it
teaches me the downstream configuration for my exact model, but it is
not evidence that even this downstream build boots my phone.

Container: AnyKernel3 zip carrying `Image.gz` only (17,305,493 B).
No ramdisk, no DTB/DTBO, no `.ko` modules, no firmware. The installer
writes **only the boot partition** (`BLOCK=.../by-name/boot`,
`IS_SLOT_DEVICE=0` — matching my A-only layout), preserves the
installed ramdisk, DTB, DTBO and cmdline, and `write_boot`'s
vendor_boot/vendor_dlkm/dtbo flashes are no-ops because those files
are absent from the zip. `PATCH_VBMETA_FLAG=auto` resolves to not
patching vbmeta flags unless a Magisk-patched image is detected — my
vbmeta already has verification disabled (measured), so nothing
needed patching anyway. Device checks are strict and fail-closed:
exact model `2209116AG` plus sweet2/sweet_k6a identity, Note 10 Pro
explicitly rejected, plus an AOSP-vs-OEM framework gate. The
cmdline-patching helper it ships is defined but never called by
`anykernel.sh` in this package.

Kernel image: `4.14.357-Nothing-sweet2`, Android Clang 14.0.6,
44,593,168 B uncompressed, **no appended DTB** (zero FDT magic), and
IKCONFIG is embedded and extracted: 1,701 options built in, **zero
modules** — everything downstream is monolithic, which is exactly
why my modern fragment forces built-ins too. Kallsyms are present
(`CONFIG_KALLSYMS_ALL=y`).

What the config proves about my device/system:

- Touch: both variants compiled in — `TOUCHSCREEN_GOODIX_GTX9896_K6`
  and `TOUCHSCREEN_FTS_K6` — with firmware names
  `goodix_gt9896_fw_k6a.bin` / `goodix_gt9896_cfg_k6a.bin` in the
  image, matching my measured gt9896 unit.
- Fingerprint: `FINGERPRINT_FPC_1540=y` — the chip is now named
  (FPC1540); still no mainline driver, so the blocked row stands,
  but it is blocked by name now, not by guess.
- Fast charging: `CHARGER_LN8000=y` + `BQ2597X_CHARGE_PUMP=y` +
  `FUEL_GAUGE_BQ27Z561=y` confirm the exact chips the audit named;
  no mainline drivers, basic SMB2/QG charging remains the route.
- The Route A blockers are all compiled in, confirming the verdict:
  `QCOM_KGSL`, `ION`, `DRM_MSM` with SDE staging, `QCA_CLD_WLAN`
  (qcacld-3.0 paths in the image), `IPA3`, `SPECTRA_CAMERA`. My
  current vendor stack really does sit on those downstream ABIs.
- KernelSU is built in with SUSFS (`CONFIG_KSU=y`,
  `CONFIG_KSU_SUSFS=y` and its feature set), pinned per the README
  at a v3.3.1-advertising build with UAPI 6 — a downstream,
  syscall-table-tampering integration, not a template for the
  modern tree's built-in hooks.
- Android basics I can mirror: `ANDROID_BINDERFS=y`, binder devices
  `binder,hwbinder,vndbinder`, `SECURITY_SELINUX=y` + DEVELOP,
  `NFC_NQ_PN80T=y`, UFS with QTI crypto, DWC3, QRTR/GLINK remoteproc
  plumbing, WCD9xxx audio codec class, module signing off.

What it does **not** give me: no DTB/DTBO to diff (my live FDT
measurements remain the device-tree source of truth — panel, touch,
board-id `<46 0>`, reserved memory), no ramdisk/init sequence to
copy, no module inventory (there are none), and no firmware. The
"unknown" rows it settles are fingerprint/fast-charge chip identity
and the exact downstream config; camera, fingerprint, modem RIL,
enforcing SELinux and suspend stay blocked exactly as inventoried.

First build step taken from these findings: my `sweet-k6a.config`
fragment was aligned to the downstream inventory where a mainline
equivalent exists — NFC (NXP NCI I2C, was `=m`), WCD937x codec
(was `=m`), binderfs (was off), and SELinux present-but-permissive
(was absent entirely) are now built in, with their dependencies.
That closes config gaps the downstream image exposed; it does not
make any blocked subsystem work. The aligned fragment builds:
Image 36,735,488 B, sweet_k6a DTB unchanged at 93,647 B, with
touch/Wi-Fi/charging/audio/IPA/Venus still built in.

## Three downstream kernels compared (2026-12-27)

I sent two more kernels made for my device — the reforge build my
phone actually runs (`4.14.357-reforge`) and Glade v1.1-susfs — and
both were inspected the same sandboxed way. All three are the same
downstream 4.14.357 base family; the hardware config is effectively
identical across them (both touch variants, FPC1540 fingerprint,
LN8000+BQ2597x fast charging, PN80T NFC, Spectra, qcacld, IPA3,
KGSL, ION all `=y` in all three). The differences are installer
discipline, tuning, and KernelSU flavor — not hardware coverage.

| | Nothing v3 TEST | reforge (running on my phone) | Glade v1.1-susfs |
|---|---|---|---|
| Installer | AnyKernel3, Image.gz only | AnyKernel3, Image.gz + dtb.img + dtbo.img | AnyKernel3, Image.gz + dtb.img + dtbo.img |
| Partitions written | boot only; ramdisk/DTB/DTBO/cmdline preserved | boot + dtbo; ramdisk preserved, DTB repacked into boot | boot + dtbo; ramdisk preserved, DTB repacked into boot |
| Device check | exact model 2209116AG + ROM-base gate, fail-closed | generic sweet/sweet_k6a/sweet2 names | generic sweet/sweet_k6a/sweet2 names |
| Kernel | 4.14.357-Nothing-sweet2, Clang 14, **never booted** per its README | 4.14.357-reforge, Neutron Clang 24, built 2026-11-20 | 4.14.357-glade (dirty tree), Clang 23 |
| Config | 1,701 built-in, 0 modules; performance governor default | 1,684 built-in, 0 modules; schedutil default, zen I/O scheduler | 1,805 built-in, 2 stray modules (USB GSPCA, MMC test); schedutil + custom moonbeam governor, WALT, maple I/O, module signing on |
| KernelSU | built-in + SUSFS v2.4.0, version 32731, syscall-table tampering | built-in + SUSFS v2.4.0, version 32737 | built-in + SUSFS v2.3.0, try-umount feature |
| Ramdisk/modules | none shipped, installed ramdisk kept | none shipped, installed ramdisk kept | none shipped, installed ramdisk kept |
| DTB/DTBO | none shipped | base SDMMAGPIE DTB + SWEET overlay, board-id `<46 0>` | same structure, board-id `<46 0>` |

The reforge and Glade overlays both carry model `SWEET`, board-id
`<0x2e 0>` = `<46 0>` — exactly my measured value — and both panel
variants including my `xiaomi k6 38 0e 0b`, plus both touch nodes
(gt9896 and focaltech fts_K6). That independently confirms the
values my port measured from my own unit; nothing in either overlay
contradicts them. Their base DTBs are SoC-level SDMMAGPIE trees, so
the board identity lives in the overlay — which is also why the
bootloader overlay behavior matters for any modern-kernel test.

Which is most correct/complete for my device: **reforge**, by
evidence rather than by feature list — it is the one actually
running my phone today, its config is the leanest of the three, and
its KernelSU/SUSFS versions are the newest measured. Nothing has
the strictest installer but its base has never booted. Glade is the
most feature-loaded (WALT, custom governor, module signing) and
the largest image, built from a dirty tree, with the oldest SUSFS
of the three. For the modern-kernel work, all three teach the same
hardware facts; none of them changes a blocked row.

## Honest verdict

A full version in the Route B sense is buildable as a long project:
display, touch, storage, USB, basic charging, audio, sensors and
root are exists/shim work following an existing pattern; Wi-Fi is the
biggest risk; modem data, camera, fingerprint, fast charging,
enforcing SELinux and suspend are blocked or unproven today, so the
result would be a phone I could use temporarily for basics — not a
replacement for my current system, and not something I should flash
expecting everything to work. Route A (modern kernel under my
current crDroid untouched) is not buildable by me and I will not
claim it.

Order of work if I go Route B: inspect the sent kernel image first
(facts before code), then Android device directory + ramdisk/init,
then display/touch bring-up behind the backup gate, then Wi-Fi, then
the rest in inventory order. The minimal candidate stays on hold;
nothing gets written to my phone until the backup gate passes
(off-phone copy verified) and I give a separate explicit decision.

## Android device directory + ramdisk skeleton (2026-12-27)

I started the `sweet_k6a_mainline` device directory locally, mirroring
the davinci_mainline pattern: BoardConfig (A-only, no vendor_boot,
boot 128 MiB, header v2, page 4096 — all measured on my unit),
kernel cmdline from measured facts (panel console only, SELinux
permissive per the sibling pattern), fstab from my measured
partition layout, init/ueventd skeletons, firmware path map from
the earlier table, empty modules.load (boot drivers are built in).
Every value is marked measured or TODO; the super/dynamic
partition layout inside `super` is still uninventoried, no HALs are
built, and no firmware or blobs are in the tree.

From that skeleton I packed a local boot image candidate: our 7.1
Image (37,954,048 B) + sweet-k6a DTB (93,647 B) + Android-layout
ramdisk, header v2 / page 4096 / measured os_version, total
38,060,032 B, fits the 128 MiB boot partition, sha256
`096d5a451711d4b80bbc35287591c8055eb270ce45ed05820537c4aa72cf28fd`.
It is marked NOT-FOR-FLASHING: the ramdisk is a skeleton (init
scripts, fstab, props), not a full Android userspace, and no boot
trial happens before the full version exists, the backup gate
passes with an off-phone copy verified, and I approve explicitly.

Gaps by name: super layout inventory, HAL builds (graphics/audio/
sensors), pd-mapper/rmtfs/tqftpserv services, firmware extraction
layout, Wi-Fi calibration variant (still a guess), camera/
fingerprint/fast-charge/suspend (blocked, as before).

## Super inventory preparation + open HAL skeleton plan (2026-12-27)

The `super` partition exists on my unit (measured in the by-name
listing) but its logical layout is not inventoried, and first-stage
init cannot mount system/vendor/product until it is. Read-only
commands I run on the phone (root terminal, short lines):

```
ls -l /dev/block/mapper/
cat /proc/mounts | grep -E 'system|vendor|product|odm'
getprop ro.boot.dynamic_partitions
su -c 'lpdump --slot=0' | head -n 60
```

`lpdump` may not exist on the installed system; the mapper listing
plus mounts still name every logical partition actually in use, and
sizes come from `blockdev --getsize64` on each mapper device. Until
that output exists, the fstab logical entries stay commented out as
TODO — measured names/sizes/filesystems replace them, never guesses.
Route B does not reuse my crDroid logical partitions as-is (closed
HALs, Route A), but the inventory still decides super size, group
layout and whether a Route B system fits beside a rollback path.

Open HAL skeleton plan, in dependency order, all pattern-based on the
sibling mainline Android integration and none built yet:

1. Graphics: Mesa freedreno (Turnip) + minigbm + hwcomposer for the
   Adreno 618-class GPU; needs DRM/MSM + panel variant already in
   tree, gralloc buffer sharing reconciled with SurfaceFlinger.
   First observable: boot animation / launcher on panel.
2. Audio: tinyhal over mainline ASoC (q6asm/q6afe, AW88261 amps,
   WCD937x codec); needs ADSP remoteproc + pd-mapper/rmtfs/tqftpserv
   services and ACDB/UCM calibration extracted from my device.
   First observable: speaker tone, then mic capture.
3. Sensors: mainline IIO drivers (ICM-4x6xx IMU, BU27030 light,
   QMC6308 magnetometer, SX932x SAR) + sensors HAL; per-chip DTS
   nodes and registry config from my device still to write.
   First observable: accelerometer values changing in a test app.

Each HAL is integration work against the modern kernel, not a copy
of the closed vendor HAL. Camera and fingerprint stay blocked with
no open replacement; Wi-Fi remains the biggest risk. Nothing here
changes the gates: no boot trial before the full version exists,
the backup gate passes with an off-phone copy verified, and I
approve explicitly.

## Super layout measured + graphics HAL skeleton (2026-12-27)

I ran the read-only inventory on my unit. Dynamic partitions are
on, group `qti_dynamic_partitions`, super 9,126,805,504 B, group
maximum 9,122,611,200 B. The logical partitions, all readonly
ext4 and mounted, with sizes computed from lpdump sectors:
system 1,184,624,640 B, vendor 1,088,413,696 B, product
2,571,268,096 B, odm 1,851,392 B, system_ext 1,078,075,392 B.
Mounts also show the firmware partitions as installed:
firmware_mnt (modem, vfat), dsp (ext4), bt_firmware (vfat), and
persist mounted at /mnt/vendor/persist. APEX dm devices are
present as expected on Android 17.

The fstab and BoardConfig now carry these measured values: the
five logical entries are active first-stage mounts instead of
commented placeholders, the super/group sizes are recorded, and
the firmware mounts match my unit. Route B still builds its own
contents for those partitions; the measured layout fixes names,
sizes and filesystems so nothing is guessed. Persist stays
read-only use only and is never written by this project.

First open-HAL step (graphics, first in dependency order): the
ueventd skeleton no longer lists downstream /dev/kgsl-3d0 and
/dev/ion, which do not exist on the modern kernel; it grants the
DRM card/render nodes and dma-heap that Mesa freedreno/minigbm
use, and device.mk names the allocator/composer/Mesa packages
from the sibling pattern. None of those packages is built in
this tree yet. First observable remains boot animation reaching
the panel once a userspace exists.

Rebuilt candidate boot image with the measured fstab: same
38,060,032 B total (ramdisk grew, page alignment absorbed it),
fits the 128 MiB boot partition, sha256
`d01b61969d8a6bbef3023264c119504fa16bb9891ec23e09fb920fbe6d0d14fc`.
Still NOT-FOR-FLASHING: skeleton ramdisk, no full userspace, no
boot trial before the full version, the backup gate with an
off-phone copy verified, and my explicit approval.

Gaps by name: HAL packages actually built (graphics first, then
audio, then sensors), pd-mapper/rmtfs/tqftpserv services,
firmware extraction layout, Wi-Fi calibration variant (still a
guess), camera/fingerprint/fast-charge/suspend (blocked).

## Root, firmware extraction, HAL skeletons (2026-12-27)

Root integration research: KernelSU-Next integrates built-in, not
as an external module. Its setup script was read line by line
before anything ran: it clones the project, symlinks
`drivers/kernelsu` into the tree, and appends one line each to
`drivers/Makefile` and `drivers/Kconfig`. No privilege, no writes
outside the tree, network only to the project repository. The
current driver Kconfig requires `CONFIG_KPROBES` and
`CONFIG_EXT4_FS`, tristate, default y; hooks are kprobe-based on
this branch (the legacy branch documents manual hooks for older
kernels). My current config has EXT4_FS and MODULES built in but
KPROBES is not enabled yet, so the config fragment needs
KPROBES/KPROBE_EVENTS/KSU added at integration time.

Blocker, named: the freshly cloned KernelSU-Next tree was flagged
by execution-risk screening, the same gate as the kernel tree
before. I do not build from a flagged external tree without my
explicit approval recorded first. Integration and rebuild wait
for that approval; nothing was copied into the kernel tree.

Firmware extraction layout is now concrete in firmware-map.txt:
modem/venus/ipa/a615_zap from the modem firmware mount, adsp/cdsp
from the dsp mount, Bluetooth from bt_firmware, persist strictly
read-only. Exact filenames get confirmed on my unit first with
read-only listing commands:

```
ls /vendor/firmware_mnt/image/ | head -n 40
ls /vendor/dsp/ /vendor/bt_firmware/
ls /mnt/vendor/persist/ | head -n 20
ls /vendor/etc/acdbdata/ 2>/dev/null
```

Only after that listing matches the map does anything get copied
off the phone, and firmware never enters this repository. The
ath10k calibration variant `xiaomi_sweet_k6a` follows the exact
sibling convention already in-tree (`xiaomi_davinci`,
`xiaomi_surya`, `xiaomi_sweet`), so the name is sourced by
pattern; whether a board-2.bin entry carries that variant is
still unverified and stays flagged.

HAL skeletons advanced: device.mk now names audio and sensors
packages after graphics, and ueventd grants the ASoC snd nodes
and IIO devices those HALs use. None is built: building them
needs an AOSP/LineageOS tree, which is the exact missing input,
not a naming problem. First observables stay: boot animation,
speaker tone, accelerometer values.

Gaps by name: root integration approval + KPROBES config,
firmware filename listing from my unit, AOSP tree for HAL
packages, pd-mapper/rmtfs/tqftpserv, board-2.bin variant entry,
camera/fingerprint/fast-charge/suspend (blocked). Package stays
NOT-FOR-FLASHING; no boot trial before the full version, the
backup gate with an off-phone copy verified, and my explicit
approval.

## Firmware names measured on my unit (2026-12-27)

The listing commands ran on my unit. What is actually there:

- `/vendor/firmware_mnt/image/` (first 40 names, truncated by
  `head`): the ADSP image is split, `adsp.b00`..`adsp.b26` plus
  `adsp.mdt`, not one `adsp.mbn`; ADSP service configs
  `adspr.jsn`, `adsps.jsn`, `adspua.jsn`; and the WLAN board-data
  files `bd_f10.bin`, `bd_f10in.bin`, `bd_f4cn.bin`, `bd_f4gl.bin`,
  `bd_k6agl.bin`, `bd_k6ain.bin`, `bd_k6gl.bin`, `bd_k6in.bin`,
  `bdwlan.102`. Modem/venus/ipa/a615_zap names sit past the
  truncation and are not confirmed by this listing yet.
- `/vendor/bt_firmware/` holds only `image/`; its contents are
  not listed yet. `/vendor/dsp/` holds `adsp/` and `cdsp/`;
  contents not listed yet.
- `/mnt/vendor/persist/`: `alarm audio camera data display fpc
  goodix hvdcp_opti sensors time vpp`. By subsystem: audio/camera/
  display calibration, `fpc` fingerprint and `goodix` touch state,
  sensor registry under `sensors`, fast-charge tuning under
  `hvdcp_opti`, RTC/time state, vendor data and video
  post-processing state. Persist stays strictly read-only; this
  project never writes it.
- `/vendor/etc/acdbdata/`: `Forte/` and `adsp_avs_config.acdb`,
  so the ACDB source for audio calibration is confirmed present.

Wi-Fi board calibration, identified by name: the `bd_*.bin`
files are per-board, per-region WLAN board data, named
`bd_<board><region>`. `k6a` is this device (sweet_k6a), `k6` the
sibling, `f4`/`f10` other boards; `gl`/`in`/`cn` are
global/India/China suffixes. My unit is model 2209116AG, the
global variant, so `bd_k6agl.bin` is my board file and
`bd_k6ain.bin` is the India variant of the same board, not mine.
That settles the stock source file. It does not prove an
upstream board-2.bin entry named `xiaomi_sweet_k6a` exists, so
the ath10k calibration-variant name stays flagged until that
entry is checked; the extraction source is no longer a guess.

Still missing names, because the first listing was truncated and
two directories were not opened. Exact next listing, read-only:

```
ls /vendor/firmware_mnt/image/ | tail -n +41
ls /vendor/bt_firmware/image/
ls /vendor/dsp/adsp/ /vendor/dsp/cdsp/
ls /vendor/etc/acdbdata/Forte/
```

Root integration is unchanged: still blocked on my explicit
approval sentence for building from the cloned KernelSU-Next
tree; nothing was built from it. No firmware was copied or
published, and the phone was not written to.

Gaps by name: root approval, truncated firmware names above,
board-2.bin variant entry, AOSP tree for HAL packages,
pd-mapper/rmtfs/tqftpserv, camera/fingerprint/fast-charge/
suspend (blocked). Package stays NOT-FOR-FLASHING.

## Root integrated, firmware listing completed (2026-12-27)

I approved building from the audited cloned KernelSU-Next tree
(local build only; the phone is untouched and this is not
boot-test approval). Integration was done by hand from the
already-cloned, already-audited tree — symlink
`drivers/kernelsu`, one line each in `drivers/Makefile` and
`drivers/Kconfig`, no setup script run, no network. The device
config fragment gained `CONFIG_KPROBES=y`,
`CONFIG_KPROBE_EVENTS=y`, `CONFIG_KSU=y`; the final `.config`
carries all three plus `CONFIG_EXT4_FS=y` built in, no silent
demotion. The build completed: KernelSU-Next v3.4.2 (version
33772) compiled into `drivers/kernelsu/built-in.a`, Image is
44,577,280 bytes, sha256
76575048eec842662be466f779f3a0b2d426eb5ec75416b2b22d8cfec23988ae,
device DTB unchanged at 93,647 bytes. The growth from the
pre-root Image is the kprobes infrastructure the hooks need.
The local package was rebuilt with the new Image.gz and stays
NOT-FOR-FLASHING; the installer still aborts before writing.
Root in the kernel is not root proven on the device: that
waits for the full version, the backup gate with an off-phone
copy verified, and my explicit boot-test approval.

The truncated firmware listing is now completed on my unit.
`firmware_mnt/image` remainder: many `bdwlan.*` board-data
variants, `cardapp`, split CDSP `cdsp.b00`..`cdsp.b11` +
`cdsp.mdt`, `cmnlib`/`cmnlib64`, `cpe_9340`, `eseservi`, FPC
fingerprint trustlets `fpcswe`/`fpcswt`/`fpctuc`/`fsswe`,
Goodix fingerprint trustlets `gfdav`/`gfpho`/`gftuc`,
`gpeid`/`gpqese`/`gptest`, `haventkn`, HDCP
`hdcp1`/`hdcp2p2`/`hdcpsrm`, `mfido`, `miriskm`, `mldapta`,
`mlipay`, split modem `modem.b00`..`modem.b29` + `modem.mdt` +
`modem_pr` + `modemr.jsn`/`modemuw.jsn`, `npu`, `otrpapp`,
`qdsp6m.qdb`, `regdb.bin`, `rtic.mbn`, `secauth`, `securemm`,
`smplap32`/`smplap64`, `soter64`, split video
`venus.b00`..`venus.b04` + `venus.mdt`, `vsimapp`,
`widevine.mbn`, `wlanmdsp.mbn`. So modem/venus/cdsp/adsp are
split `.bNN`+`.mdt` images on this unit, not single `.mbn`
files. Bluetooth: `bt_firmware/image` holds
`apbtfw10/11.tlv`, `apnv10/11.bin`, `crbtfw11/20/21.tlv`,
`crnv11/20/21.bin`. DSP: `dsp/adsp` holds audio modules,
CHRE/sensor libraries and `fastrpc_shell_0`; `dsp/cdsp` holds
`fastrpc_shell_3` and related. ACDB: `acdbdata/Forte` holds
Bluetooth/Codec/General/Global/Handset/Hdmi/Headset/Speaker
calibration plus workspace. Names only; no firmware was
copied or published, and persist stays read-only.

Gaps by name now: board-2.bin variant entry check, AOSP tree
for HAL packages, pd-mapper/rmtfs/tqftpserv,
camera/fingerprint/fast-charge/suspend (blocked), off-phone
backup copy. Package stays NOT-FOR-FLASHING.

## Wi-Fi calibration, coprocessors, HAL input (2026-12-27)

Wi-Fi board entry checked against upstream linux-firmware
`ath10k/WCN3990/hw1.0/board-2.bin` (893,528 bytes, entry names
extracted): there is no `xiaomi_sweet` or `xiaomi_sweet_k6a`
variant entry. Existing SNOC entries are generic
(`qmi-board-id=67`, `qmi-board-id=ff`) and other vendors'
variants. So my `qcom,ath10k-calibration-variant =
"xiaomi_sweet_k6a"` currently matches nothing and ath10k would
fall back to the generic entry for whatever qmi-board-id the
chip reports — generic calibration, not my board's. The exact
mechanism to fix it later: take my own `bd_k6agl.bin` from my
device extraction and encode it into a local board-2.bin with
ath10k-bdencoder under the name
`bus=snoc,qmi-board-id=ff,qmi-chip-id=<id>,variant=xiaomi_sweet_k6a`
(chip-id is only known once QMI reports it at runtime, or from
the sibling's known value if proven identical). That file is
built from my firmware, stays local, and is never published.

Coprocessor services: DTS firmware paths
(`qcom/sm7150/xiaomi/sweet_k6a/{adsp,cdsp,modem,venus}.mbn`)
follow the mainline convention; my unit's stock images are
split `.bNN`+`.mdt`, so extraction must reassemble/rename to
the `.mbn` names or the paths must change — decided at
extraction time, not guessed now. Config: remoteproc PAS/ADSP/
MSS, IPA, QRTR, GLINK, QMI helpers and sysmon were already
built in; QRTR_SMD, RPMSG_CHAR and RPMSG_CTRL were modules and
are now built in via the device fragment (userspace
pd-mapper/rmtfs/tqftpserv need them in a module-less package).
Rebuilt locally: Image 40,710,656 bytes, sha256
7c90768f0e1cff9d2678c2b76a444bfb1f2bbf2b64d9a524fc173776a3cc7feb,
KSU still built in, DTB unchanged. WCNSS_PIL stays a module:
SM7150 WLAN loads through the modem remoteproc + ath10k SNOC,
not the legacy WCNSS PIL path.

HAL build input, honestly: building Android HAL packages needs
a full AOSP/LineageOS-mainline tree. That is roughly
150-250 GB for source plus build output and wants 16 GB+ RAM;
this workstation has 138 GB free, 7 GB RAM and 4 cores, so a
full tree does not fit and a build would take days even if it
did. Smallest realistic input is the LineageOS mainline
manifest for the SM7150 sibling with a shallow/partial sync on
bigger storage, or building only the HAL packages inside an
existing sibling build environment. Until then HALs stay
skeletons. Package stays NOT-FOR-FLASHING; no flashing, no
phone writes, no firmware published.

## Android-basics config audit (2026-12-27)

I audited the final `.config` against what an Android userspace
actually needs from the kernel, in a package that ships no modules.
Already correct and built in: binder + binderfs with
`binder,hwbinder,vndbinder`, memfd, BPF syscall/JIT/cgroup-BPF,
dm-verity/overlay/dm-crypt, F2FS and EROFS themselves, and UFS
inline crypto (`SCSI_UFS_CRYPTO`, `BLK_INLINE_ENCRYPTION`,
`QCOM_INLINE_CRYPTO_ENGINE`, fscrypt inline-crypt). ION does not
exist in this tree and never will; the replacement is dma-heap
(system + CMA + TEE heaps, now all built in) under minigbm/Mesa.
Ashmem likewise does not exist in mainline anymore: modern Android
uses memfd, and anything still asking for `/dev/ashmem` needs a
userspace shim, not a kernel option I can flip.

The real gaps were silent ones. SELinux was `=y` but missing from
the `CONFIG_LSM` list, so it never actually ran — the config looked
right and was not. It is in the list now (permissive via cmdline on
this route, bootparam switch enabled). USB gadget configfs and
every function (FunctionFS for ADB, RNDIS/NCM/ECM tethering, mass
storage, ACM, HID) were modules, meaning no ADB at all in a
module-less package; built in now (mainline has no MTP function —
MTP goes through FunctionFS). Bluetooth (QCA UART), UHID, TUN,
bridge/veth, WireGuard, IPsec/XFRM, the iptables legacy tables and
nftables core with the matches/targets netd uses, BPF classifier
and fq_codel were modules or off; built in now. F2FS had no
SELinux label support and no compression, EROFS lacked
deflate/zstd; fixed, plus fs-verity, verity FEC, dm-integrity,
Adiantum/HCTR2 fscrypt fallbacks, pd-mapper/FastRPC kernel sides,
the PM8XXX vibrator and the Qualcomm watchdog, all previously
modules or off. Other SoCs' ASoC machine drivers were modules and
silently capped the promptless LPASS symbols at `=m`; they are off
now, and those LPASS symbols stay off honestly — SM7150 audio runs
through QDSP6, they were never built in.

Verified, not assumed: every `=y`/`=n`/string in
`configs/sweet-k6a.config` matches the final `.config` exactly, no
silent demotion. Rebuilt locally: Image 47,690,240 bytes, sha256
924c8102a24d1d54453421271dc45defc766137bad7ee271cb0f46ebe998384c,
sweet_k6a DTB unchanged at 93,647 bytes. The growth is the
netfilter/Bluetooth/USB-gadget code moving from unshipped modules
into the Image, which is where a module-less package needs it.
Package stays NOT-FOR-FLASHING; no flashing, no phone writes, no
firmware published, backup gate (off-phone copy) still pending.

Gaps by name after this audit: ashmem userspace shim if anything
still needs it, BPF programs themselves (netd's eBPF objects are
userspace, and their verifier/SELinux interaction is unproven
here), AOSP tree for HAL packages, pd-mapper/rmtfs/tqftpserv
services, board-2.bin variant entry, camera/fingerprint/
fast-charge/suspend (blocked), off-phone backup copy.
