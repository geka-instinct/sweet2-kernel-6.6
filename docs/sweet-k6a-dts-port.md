# sweet_k6a device-tree port, first step

My phone (Redmi Note 12 Pro 4G, 2209116AG, codename sweet_k6a) has no
device tree in the sm7150-mainline tree. The closest sibling is
`sm7150-xiaomi-sweet.dts` (Redmi Note 10 Pro), same SM7150 family, same
1080x2400 120 Hz AMOLED class, same dual speaker amps. I start the port
from that file instead of from scratch.

## What I changed

The patch is `patches/sweet-k6a-dts.patch`. It adds
`arch/arm64/boot/dts/qcom/sm7150-xiaomi-sweet-k6a.dts` and one Makefile
line so the DTB builds with the rest.

- `model` and `compatible` now name this phone:
  `Xiaomi Redmi Note 12 Pro 4G`, `xiaomi,sweet-k6a`, `qcom,sm7150`.
- Firmware names move from `qcom/sm7150/xiaomi/sweet/` to
  `qcom/sm7150/xiaomi/sweet_k6a/`, following the same convention. The
  firmware itself is not in this repository; it gets extracted from my
  own device later, and the exact on-device layout still has to be
  unified with these names.
- `qcom,board-id` was first deliberately omitted rather than inherited,
  then measured on my unit (below) and added as `<46 0>`.

## Panel identification, first read-only check (2026-12-27)

I ran read-only checks on my unit. `ro.product.device` is `sweet2`, and
the downstream panel driver names my panel
`xiaomi k6 38 0e 0b fhd dsc video dsi panel`: FHD class, DSC, video
mode. A follow-up run with root read the live device tree directly:
model is `SWEET`, and `qcom,board-id` raw cells are 46, 0 — the same
value sweet uses, now measured on this device instead of inherited, so
the DTS carries `qcom,board-id = <46 0>`. The same run's kernel log
shows Goodix GTP touch resume/suspend/power lines: my unit has the
Goodix touch, the supported of the two shipping variants. The exact
Goodix chip model is not named in that output, so the inherited
`goodix,gt9896` compatible and wiring stay TODO until the downstream
FDT touch node is compared. The live tree dump is saved on the phone
as `/sdcard/device.dtb` (554,151 bytes), not yet copied off it.

What that settles and what it does not:

- Sweet units commonly report a different downstream panel ID,
  `dsi_k6_38_0c_0a_fhd_dsc_video_display`, and downstream sweet kernels
  added `k6 38 0e 0b` support separately (from MIUI 14.0.3.0 DTS
  updates). So my panel is a different downstream variant from sweet's
  common one, not just the same node renamed.
- The inherited node is `samsung,ams667yr01`: Samsung, 2400x1080 at
  120 Hz, video mode, DSC-only in its mainline driver. Same class as
  my panel, but I found no public source mapping `38 0e 0b` to a
  vendor or driver IC, so I cannot honestly say the inherited node is
  my panel, and I am not changing any panel property or trusting its
  timings/commands until the downstream FDT panel node is compared.
- The DTS comments and the patch now record the confirmed panel name,
  this mismatch risk, the measured board-id, and the confirmed Goodix
  touch.

## What is still unknown, marked TODO in the file

This phone ships with two panel variants and two touch variants. Only
the Goodix touch has a mainline driver today; the other touch has none.
My panel's downstream name is now known (above) but its vendor/IC and
its match to the inherited node are not; my touch is confirmed Goodix
but the exact chip model is not, so the touch compatible/wiring stay
inherited and marked TODO. Board-id is measured. Still unknown: the
reserved-memory layout, the
firmware names/layout, the GPIO/regulator wiring, and the ath10k
calibration variant name (`xiaomi_sweet_k6a` is a guess at the naming
pattern, not a verified value). None of these are claimed working.

The live device tree dump (`/sys/firmware/fdt`, saved on the phone as
`/sdcard/device.dtb`, 554,151 bytes) is the file that settles most of
the rest in one read once copied off the phone: the exact panel node
and its properties, the exact Goodix chip and touch wiring, the
reserved-memory layout, and the firmware/calibration names the
downstream tree actually uses. No partition is written for that.

## Build result

With the patch applied to the cloned tree:

```
make O=out ARCH=arm64 LLVM=1 qcom/sm7150-xiaomi-sweet-k6a.dtb
make O=out ARCH=arm64 LLVM=1 Image dtbs
```

- `sm7150-xiaomi-sweet-k6a.dtb` builds clean: 93,627 bytes after the
  measured board-id was added,
  SHA-256 `d18342a31a4390ce502964d9ce1a42d3a662639d06a4fdf638e3e208dde5c828`.
  Decompiled, it carries the right model and compatible.
- The full `Image dtbs` build passes; DTB count goes from 406 to 407.
  `Image` itself is unchanged (37,626,368 bytes, same hash as the first
  build), because a device tree does not change kernel code.

## Boundaries

This is a compiling device tree, not a booting one. Nothing is flashed,
the phone is untouched, and panel/touch are not claimed to work. Next
steps, in order: compare the downstream FDT panel/touch nodes,
board-id and reserved-memory layout against this file, correct the
TODO nodes from those real values, and only then think about a first
boot test behind the backup gate.
