# Kernel package structure, learned from three sweet2 kernels

I sent myself three kernels built for my device (Nothing, reforge,
Glade) to learn what files a sweet2 kernel package actually needs,
verify compatibility, and apply that structure to my modern kernel.
Any 7.x satisfies my requirement; my tree is 7.1, so no version
change. The three zips were inspected read-only, scripts read and
never executed; no third-party files or firmware are published here,
only the structure facts.

## Required-files manifest

| File | Class | Proven by |
|---|---|---|
| `anykernel.sh` (AnyKernel3 properties + install logic) | required | all three |
| `META-INF/com/google/android/update-binary` | required | all three |
| `META-INF/com/google/android/updater-script` (`#MAGISK`) | required | all three |
| `tools/ak3-core.sh`, `busybox`, `magiskboot`, `magiskpolicy`, `fec`, `httools_static`, `lptools_static`, `snapshotupdater_static` | required | all three |
| `Image.gz` (gzip kernel image) | required | all three |
| `banner`, `LICENSE` | required | all three |
| `dtb.img` + `dtbo.img` | required for downstream kernels | reforge, Glade (Nothing ships neither and preserves stock DTB/overlay) |
| ramdisk in zip | forbidden/absent | none ship one; installer preserves the installed ramdisk (`RAMDISK_COMPRESSION=auto`) |
| `.ko` modules | absent | `do.modules=0` in all three; everything built in (0 modules in Nothing/reforge configs, 2 in Glade) |
| device check | required | reforge/Glade `do.devicecheck=1` (sweet/sweet_k6a/sweet2); Nothing stricter via own scripts (model number + ROM type) |
| partitions written | boot only (Nothing); boot+dtbo (reforge/Glade) | `BLOCK=.../by-name/boot`, `IS_SLOT_DEVICE=0` (A-only, matches my measured layout) |
| `README.md`, extra check scripts | optional | Nothing only |

## Applied to my 7.1 build

I assembled the same structure locally (not published):
`NOT-FOR-FLASHING-sweet2-kernel-7.1.zip`, 18,053,072 bytes, sha256
`ca6e7caa7e0b9443990c33c0809a903c9707d683bfab7f21c1bc8ca09f870c0b`,
21 entries: AnyKernel3 layout, my `Image.gz` (15,077,967 bytes from
the 37,954,048-byte Image, sha256
`5dc3329f23b7029d90c48fcf792d72db60296a8d86c7b656a8d93fc5e44cefca`),
`dtb.img` = my sweet-k6a DTB (93,647 bytes, unchanged), no modules,
ramdisk preserved by design, boot partition only, strict device
check (codename sweet2/sweet_k6a AND model 2209116AG), installer
still aborts before writing anything.

**dtbo decision:** no `dtbo.img` is shipped. My DTS is a full DTB;
the stock dtbo overlay was written against the downstream tree and
conflicts with the modern one (known from every SM7150 mainline
port). Shipping the stock overlay would corrupt the modern tree;
shipping an invented empty overlay is unproven. So the package
states the conflict and the installer aborts before writing
anything: NOT FOR FLASHING until a full-version Android exists, the
off-phone backup is verified, dtbo handling (erase vs replace) is
decided with evidence, and I explicitly approve a first test.

## Compatibility verification vs the three

Config counts: theirs 1,684–1,805 built-in, ~0 modules; mine 2,042
built-in, 655 modules (platform defconfig breadth — boot-critical
drivers are built in, the module tail is non-critical breadth that
a full-version config trim should cut, since the package ships no
modules).

Present in both, built in: DRM/MSM display, UFS, DWC3 USB, binder,
cfg80211, QRTR, SELinux, F2FS/EROFS, evdev touch input.
Mine built in where downstream uses its own stack: Goodix GTX8
touch, ath10k_snoc Wi-Fi + mac80211, QCOM IPA, remoteproc/Q6V5,
QCOM QG fuel gauge.
Theirs built in, absent in mine (downstream ABI, cannot carry
over): ION, ashmem, Spectra camera, KernelSU+susfs (mine: not yet
integrated — shim work), KGSL/qcacld equivalents.
Closed 2026-12-27 (gap #4): overlayfs, dm-verity and the sound SoC
platform core were modules in a module-less package. The device
fragment (`configs/sweet-k6a.config`, applied as
`make defconfig sm7150.config sweet-k6a.config`) now sets
`CONFIG_OVERLAY_FS=y`, `CONFIG_DM_VERITY=y` (+ `DM_BUFIO`) and the
Qualcomm audio chain the built-in codec/amps bind through
(`SND_SOC_QCOM`, `SND_SOC_QDSP6` and its AFE/ADM/ASM/APM/PRM
sub-drivers, LPASS RX/TX/VA/WSA macros, SDM845 machine driver) to
`=y`. Verified in the final `.config` after a clean rebuild with
zero compiler/Kconfig warnings: all named symbols are `=y`, built-in
count 2,012 → 2,042, modules 685 → 655, Image 36,735,488 →
37,954,048 bytes. `SND_SOC` core itself was already `=y`; the gap
was the platform chain under it. The promptless
`SND_SOC_LPASS_CPU/PLATFORM/CDC_DMA` symbols remain `=m` only
because other SoCs' machine drivers (MSM8996/SM8250 class) select
them; the SM7150 QDSP6 route does not use them. Built-in in
`.config` is not device proof: nothing here has booted, and audio,
overlayfs and verity behaviour on my unit remain unproven until a
first boot test I explicitly approve.

DTB values match measured device facts (board-id 46,0; panel
k6-38-0e-0b; Goodix gt9896) and agree with the reforge/Glade
overlays. Header/cmdline facts are recorded in
`docs/first-boot-test.md` (header v2, page 4096, AVB disabled).

## Gap list, boot-criticality order

1. dtbo handling undecided (stock overlay vs modern DTB) — blocks
   any boot test design.
2. No full-version Android yet (device directory + ramdisk) —
   blocks "usable if restore fails", my stated requirement.
3. KernelSU-Next not integrated in my tree yet.
4. ~~overlayfs/dm-verity/sound as modules in a module-less
   package~~ — closed 2026-12-27 by config fragment, verified
   `=y` in the final `.config` (see compatibility section above);
   still not device-proven.
5. Camera, fingerprint, modem data, fast charging, suspend —
   blocked, as recorded in `docs/full-version-compatibility.md`.

Verdict: the package now matches the required structure of a sweet2
kernel zip, with the dtbo gap named and the installer refusing to
flash. Structure is solved; full-version Android is the remaining
work, not packaging.

## Preflight gate: every check before any flash is even proposed

The three reference kernels exist so everything I build is verified
compatible, nothing missing, nothing conflicting. No flash gets
proposed until every box below passes with evidence, not assertion:

- [ ] Package structure matches the manifest above (21 entries,
      AnyKernel3 layout, no modules, no ramdisk in zip).
- [ ] Device check strict: codename sweet2/sweet_k6a AND model
      2209116AG; installer aborts on anything else.
- [ ] Partition layout measured on my unit: A-only, boot 128 MiB,
      dtbo 32 MiB, vbmeta* 128 KiB, no vendor_boot; package writes
      boot only, never persist/EFS/modem or any forbidden partition.
- [ ] Image fits boot partition with margin; header v2, page 4096,
      os_version/patch level measured from my current boot image.
- [ ] DTB values measured: board-id 46,0; panel k6-38-0e-0b;
      Goodix gt9896; reserved memory matches stock layout.
- [ ] dtbo handling decided with evidence (stock overlay conflicts
      with the modern full DTB; erase vs replace not yet decided).
- [ ] Config completeness: every boot-critical driver built in
      (display, touch, UFS, USB, Wi-Fi, charging, binder, SELinux);
      no module the package does not ship is required to boot.
- [ ] Backup verified off-phone: six images, sizes and sha256
      matched on a second device, not only on the phone.
- [ ] Rollback rehearsed on paper: fastboot flash of verified
      boot/dtbo backups, never format data on a failed boot.
- [ ] Fastboot access confirmed working before the test, cable and
      computer ready.
- [ ] Full-version Android exists (usable if restore fails) and I
      explicitly approve the first test.

What these checks eliminate: wrong device, wrong partition, wrong
image format/header, missing files, conflicting DTB values, and
unrecoverable-by-design packages. Hard brick requires writing
forbidden partitions (persist/EFS/modem/bootloader chain); this
package never touches them, so that path is closed by construction.

What checks cannot eliminate: bootloop from driver or HAL
incompatibility in a kernel that has never booted this hardware.
No checklist proves a first boot. That risk is mitigated — verified
backup, paper rollback, fastboot ready, temporary-boot-first where
possible — never guaranteed away. Anyone claiming otherwise is
selling something.
