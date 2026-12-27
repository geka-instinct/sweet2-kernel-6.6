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
Goodix touch, the supported of the two shipping variants; the FDT
comparison below then confirmed the exact chip and wiring. The live
tree dump was saved on the phone as `/sdcard/device.dtb`
(554,151 bytes) and copied off it for that comparison.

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

## Compared against my unit's live FDT (2026-12-27)

I copied the live tree off the phone (554,151 bytes) and decompiled it
locally. The raw dump and decompiled stock tree stay off this public
repository; only the values and facts land here and in the DTS.

What matches the inherited port exactly:

- Touch: `goodix,gt9896` at `0x5d` on i2c7, IRQ gpio9, reset gpio8,
  vdd gpio90. The stock tree also carries a focaltech node for the
  other touch variant; my unit is the Goodix one.
- Reserved memory: adsp, tz/removed, wlan, npu, ipa fw/gsi and gpu
  regions are byte-for-byte the inherited values.
- Panel wiring: reset on pm6150l gpio9, TE on tlmm gpio10.
- Panel timings: 1080x2400 at 120 Hz (dfps 120/60 porch-mode),
  hfp/hbp 120, hpw 28, vbp 10, vfp 20, vpw 2 — the same mode the
  AMS667YR01 mainline driver carries. DSC 1.1, slice width 540,
  8 bpc / 8 bpp also match.

What differs, and matters:

- Stock DSC slice height is 40; the AMS667YR01 driver uses 20.
- The stock panel init sequence differs from that driver's: different
  unlock register and extra commands, though the long `0x9e` payload
  is the same. So the inherited compatible is the closest mainline
  match, not a confirmed identity, and a driver variant (slice height
  and init) is likely needed before this panel lights up. I am not
  copying the stock command blobs into this repository.
- Stock ESD irq is tlmm gpio32; the mainline driver does not use ESD.
- Stock panel supplies are vddio 1.9 V and vdda-3p3 3.0 V plus PMIC
  lab/ibb, where the port inherits fixed 6 V vsn/vsp regulators.
- Stock firmware names are bare (`adsp`, `cdsp`, `modem`, `venus`,
  `npu`, `ipa_fws`, `a615_zap`). The `qcom/sm7150/xiaomi/sweet_k6a/`
  paths in the DTS are the mainline convention; the extracted layout
  still has to be unified with them.
- The stock tree has no ath10k calibration reference (integrated
  modem WLAN), so `xiaomi_sweet_k6a` stays a naming-pattern guess.
- Stock model/compatible are `SWEET` / `qcom,sdmmagpie-qrd` family;
  the port keeps its own mainline naming. Stock-only machinery
  (dispparam/HBM/doze command sets, Xiaomi touch game parameters,
  cont-splash and dfps data regions) has no mainline carry-over and
  is not ported.

## What is still unknown, marked TODO in the file

This phone ships with two panel variants and two touch variants. Only
the Goodix touch has a mainline driver today; the other touch has none.
Board-id, touch chip and wiring, reserved-memory layout and panel
timings are now measured from my own unit (above). Still unknown: the
panel vendor/IC identity and whether the AMS667YR01 driver with a
slice-height/init variant actually drives it, the firmware file
layout behind the mainline-style paths, the panel supply modelling,
and the ath10k calibration variant name. None of these are claimed
working, and nothing here is boot-proven.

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
steps, in order: extract the firmware layout from my own device and
unify the names, prepare the panel driver variant the FDT comparison
points at, finish the backup gate, and only then think about a first
boot test behind it.
