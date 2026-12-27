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
- Stock panel supplies are vddio 1.9 V and vdda-3p3 3.0 V, with no
  lab/ibb entries (corrected 2026-12-27, see the supplies audit
  below); the port's fixed 6 V vsn/vsp regulators are dummy rails.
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

## Panel driver variant (2026-12-27)

The variant the FDT comparison pointed at now exists. In
`panel-samsung-ams667yr01.c` the new compatible `xiaomi,k6-38-0e-0b`
selects, for this panel only:

- DSC slice height 40 (downstream value), instead of 20.
- The downstream init sequence transcribed command for command,
  including its per-command delays: first stage, then DSC PPS and
  compression mode, then the second stage ending in display-on —
  the same split downstream uses. The downstream off sequence is
  transcribed too.
- Everything else (timings, DSC version/width/bpc/bpp, brightness
  range) was already identical between the two panels.

The DTS panel node now lists `xiaomi,k6-38-0e-0b` first and
`samsung,ams667yr01` as fallback. The vendor/IC identity behind
`38 0e 0b` is still unproven — the compatible names the downstream
panel ID, not a guessed vendor. This is build-proven only; whether
the panel actually lights up is a boot-test question, behind the
backup gate.

Build with the variant: `Image` 34,284,032 bytes, SHA-256
`d4fae10d7bf74b7e7693d537bbc6d7ddfbc4b7e6219e342a04c32bc623fca727`
(size differs from the first build because this link used the
versioned LLVM 18 tools); `sm7150-xiaomi-sweet-k6a.dtb` 93,647 bytes,
SHA-256
`47e878cbe8a8968c81d79dccf3a7d1bfdb96670517ea900fcb90fc424c735712`;
407 DTBs total.

## Firmware name mapping

Every firmware reference in the port, against the bare stock name.
No firmware is in this repository; these paths are what the
extracted layout from my own device has to be unified with.

| Stock name | Mainline path in this DTS | Node |
|---|---|---|
| `a615_zap` | `qcom/sm7150/xiaomi/sweet_k6a/a615_zap.mbn` | GPU zap shader |
| `ipa_fws` | `qcom/sm7150/xiaomi/sweet_k6a/ipa_fws.mbn` | IPA |
| `adsp` | `qcom/sm7150/xiaomi/sweet_k6a/adsp.mbn` | ADSP remoteproc |
| `cdsp` | `qcom/sm7150/xiaomi/sweet_k6a/cdsp.mbn` | CDSP remoteproc |
| `modem` | `qcom/sm7150/xiaomi/sweet_k6a/modem.mbn` | MPSS remoteproc |
| `venus` | `qcom/sm7150/xiaomi/sweet_k6a/venus.mbn` | Venus |
| `npu` | — no node: no mainline SM7150 NPU driver/binding exists — | Hexagon NPU, stock PAS id 23; reserved memory already described |
| (none in stock) | `xiaomi_sweet_k6a` ath10k calibration variant | **guess**: stock WLAN is integrated modem WLAN with no calibration reference, so this name follows the naming pattern only and is unverified |

## Seventh firmware name, panel supplies, config audit (2026-12-27)

The seventh stock firmware name is `npu`: the stock tree loads it
through a downstream `pil-tz-generic` node (PAS id 23) for the
Hexagon NPU block, and its reserved-memory region is already
described in this port. Mainline has no SM7150 NPU remoteproc driver
or binding, so there is nothing to attach a node to; adding one
would describe hardware nothing can drive. It stays out, documented
in the DTS, until a driver exists. Nothing needed for a first boot
depends on it.

Panel supplies, checked entry by entry against my unit's stock
tree: this panel's stock supply set has exactly two entries —
`vddio` at 1.9 V and `vdda-3p3` at 3.0 V — and no lab/ibb entries
at all, despite the set's name. So the panel does not use the PMIC
lab/ibb rails and the fixed vsn/vsp regulators in the DTS are dummy
rails that only satisfy the driver, which is the correct model, not
a guess. The inherited vdd3p3 rail is already pinned at exactly
3.0 V; the inherited vddio rail's range includes 1.9 V and the DTS
now pins it there (the panel is its only consumer). Which physical
LDOs these are remains inherited from sweet, not measured.

Config audit: panel variant driver, Goodix GTX8 touch, DSC helper,
WLED backlight, UFS and DWC3 USB were already built in. But ath10k
SNOC, the SMB2 charger, the QG fuel gauge, the Q6V5 PAS/ADSP/MSS
remoteprocs, IPA, Venus, the AW88261 speaker amps and evdev were
modules — useless in an Image-only first boot test with no module
tree deployed. `arch/arm64/configs/sweet-k6a.config` (in the patch)
now builds those in, including the dependencies that capped them at
`=m` (rfkill, media/sound cores, rproc-common, sysmon, glink-smem):

```
make O=out ARCH=arm64 LLVM=1 defconfig sm7150.config sweet-k6a.config
make O=out ARCH=arm64 LLVM=1 -j2 Image dtbs
```

Build result: `Image` 42,019,328 bytes, SHA-256
`36321012506c3ee67306b48588becb075fdd82e35c412052f2dd0aed1f5f3d52`
(bigger than the previous build because the drivers above are now
inside it); `sm7150-xiaomi-sweet-k6a.dtb` 93,647 bytes, SHA-256
`7a62346ccd8ed29c15efaab8aceb93e2c89d2c495f7826f68d669da157f5a687`;
407 DTBs. Still enabled but unusable on this phone, inherited from
the platform fragment and left alone for now: other phones' panel
drivers (sunfish, davinci), ath11k and wcn36xx Wi-Fi, and hundreds
of HID/gamepad modules. Trimming those is a size cleanup, not a
boot blocker.

The backup gate checklist is written down in `docs/backup-gate.md`.
Passing it still does not start a boot test; that needs its own
explicit decision.
