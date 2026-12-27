# First local build

I build from the current sm7150-mainline development branch (kernel 7.1), the branch the platform team and the Android integration target. That is the easiest modern base with the most support for this chip, so the project name stays for continuity while the base moves with upstream.

## Configuration

```
make O=out ARCH=arm64 LLVM=1 defconfig sm7150.config
```

The platform fragment sits on top of the arm64 defconfig. The generated `.config` carries 2801 enabled options.

## Build

```
make O=out ARCH=arm64 LLVM=1 -j2 Image dtbs
```

Host tools needed beyond clang/lld: flex, bison, bc, and the LLVM binutils (llvm-nm, llvm-objcopy, llvm-readelf, llvm-strip). The first attempt stopped in the vdso step because those LLVM tools were missing; installing them and rerunning continued from the same output directory.

## Device trees

The tree has no device tree named for sweet2 yet. The closest sibling, `sm7150-xiaomi-sweet.dtb` (92 KB), builds cleanly along with the other SM7150 boards. Porting that tree to sweet2 (panel, touch, firmware names) is the next step, after I identify the exact panel and touch variant on my unit with read-only checks.

## Result

The build completes: `Image` is 36 MB, kernel release `7.1.0-sm7150+`, 406 device-tree blobs, and the sibling `sm7150-xiaomi-sweet.dtb` is 92 KB. One stale artifact from the first failed attempt (an empty vdso offsets header generated while llvm-nm was missing) had to be deleted before the rerun; after that the tree builds end to end with no source changes.

Image SHA-256: `fd6d8a6a301742523a6af94f394f39aa376bbcb9da02a3a56eae0286fd398de5`

## Boundaries

This build runs on the workstation only. Nothing is flashed, and the phone keeps its current system until a documented backup and a separate explicit approval for a first boot test exist.
