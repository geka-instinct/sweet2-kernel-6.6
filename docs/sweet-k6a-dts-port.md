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
- `qcom,board-id` is deliberately omitted. Sweet uses 46; I do not know
  this phone's value yet, and inheriting a wrong board-id is worse than
  having none. It gets read from the downstream FDT before any boot test.

## What is still unknown, marked TODO in the file

This phone ships with two panel variants and two touch variants. Only
the Goodix touch has a mainline driver today; the other touch has none.
I have not identified which variants my unit has, so the panel node
(`samsung,ams667yr01`) and the touch node (`goodix,gt9896`) are inherited
from sweet and marked TODO. Same for the reserved-memory layout, the
GPIO/regulator wiring, and the ath10k calibration variant name
(`xiaomi_sweet_k6a` is a guess at the naming pattern, not a verified
value). None of these are claimed working.

Identifying my unit is a read-only job on the phone: dump the live
device tree and the input/display identifiers, then compare against
these nodes. No partition is written for that.

## Build result

With the patch applied to the cloned tree:

```
make O=out ARCH=arm64 LLVM=1 qcom/sm7150-xiaomi-sweet-k6a.dtb
make O=out ARCH=arm64 LLVM=1 Image dtbs
```

- `sm7150-xiaomi-sweet-k6a.dtb` builds clean: 93,593 bytes,
  SHA-256 `9d43f2e7f59f419ceb13fc497e0bdc1a49a72f5b84ebc48e1b798a016cab6200`.
  Decompiled, it carries the right model and compatible.
- The full `Image dtbs` build passes; DTB count goes from 406 to 407.
  `Image` itself is unchanged (37,626,368 bytes, same hash as the first
  build), because a device tree does not change kernel code.

## Boundaries

This is a compiling device tree, not a booting one. Nothing is flashed,
the phone is untouched, and panel/touch are not claimed to work. Next
steps, in order: identify my panel/touch variant read-only, read the
board-id and reserved-memory layout from the downstream FDT, correct
the TODO nodes, and only then think about a first boot test behind the
backup gate.
