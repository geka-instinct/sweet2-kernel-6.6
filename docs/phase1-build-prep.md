# Phase 1 build prep — 2026-12-27

Owner decision: easiest modern kernel with most support, not strict 6.6.
Repository name stays `sweet2-kernel-6.6`; version target moved.

## Target identified (live, 2026-12-27)
- `sm7150-mainline/linux` default branch: `v7.2`, head `fd78d17954a86ea6ceb0c535e618ea129e09f8dd`, Makefile VERSION 7 PATCHLEVEL 1.
- Closest sibling DTS present: `sm7150-xiaomi-sweet.dts` (Redmi Note 10 Pro),
  plus `sm7150-xiaomi-common.dtsi`, `sm7150.dtsi`, davinci/surya/toco/tucana.
  No `sweet_k6a` DTS exists — adaptation is port work, not reuse.
- Config: `arch/arm64/configs/defconfig` + `sm7150.config` fragment.

## Toolchain on this VM
Present: gcc 13.3, clang 23.1.8 (host).
Missing: aarch64 cross-gcc, dtc, mkbootimg, pahole, flex, bison, bc (checked PATH).
Clang can cross-compile arm64 with LLVM=1 if lld present; verify before build.

## Gates
No flashing, no phone writes. Backup gate + explicit new owner approval
required before any first-boot test. Build success != flashable.
