# Camera inventory

What the camera hardware on my unit is, what the modern tree already
has for it, and what still has to be measured before any sensor node
is written. Nothing here is boot-proven; no camera works yet.

## Measured on my unit (stock device tree)

My stock tree describes five camera sensors, all generic
`qcom,cam-sensor` nodes. The stock tree does not name a single
sensor chip: identity lives in the closed camera HAL configuration,
not in the tree. What the tree does measure:

- Five sensors, cell-index 0-4, each with its own EEPROM node, all
  `status = "ok"`, MCLK 19.2 MHz on every sensor.
- Sensor 0 is the only one with an actuator (autofocus) and a flash
  source: that is the main rear camera. There is no OIS node
  anywhere in the tree, so the main camera has autofocus and no
  optical stabilisation.
- Sensor 2 is the front camera: its position angles (roll 270,
  yaw 0) are the opposite of the four rear sensors (roll 90,
  yaw 180).
- CSIPHY assignment: sensor 0 on PHY0, sensor 2 (front) on PHY1,
  sensor 4 on PHY2, sensors 1 and 3 share PHY3. Four PHYs, five
  sensors, one shared pair.
- Two CCI masters carry all sensor, EEPROM and actuator traffic.
- Supplies per sensor are measured: 1.8 V I/O, 2.8 V analog, and
  digital 1.05 V on the main sensor, 1.2 V on sensors 2 and 4.
  A `xiaomi,wl2866d` camera regulator chip sits on the board at
  I2C 0x28 and feeds part of this.
- Flash is the PM6150L flash block: two 1000 mA flash channels
  plus a 500 mA torch channel.
- Reset and MCLK GPIOs are recorded per sensor in the stock tree.

## Measured identities (running system, 2026-12-27)

The HAL configuration on my unit names all five sensors, their
module makers, and their tuning files:

- Main/wide: Samsung `s5khm2`, AAC module.
- Front: OmniVision `ov16a1q`, Sunny module.
- Ultrawide: Samsung `s5k4h7`, Sunny module.
- Depth: OmniVision `ov02b1b`, Sunny module.
- Macro: GalaxyCore `gc02m1`, OFilm module.

Sensor libraries, sensor-module binaries and tuned binaries exist
per sensor under those names. Per-unit fuse IDs were read to
confirm the modules and are not recorded here.

## What the modern tree already has

- CAMSS for this SoC is in the tree with dedicated resources
  (`qcom,sm7150-camss`: four CSIPHY, CSID and VFE blocks), and the
  CCI I2C masters are described in the SoC tree at the same
  addresses as stock. The pipeline core is not the gap.
- Config gap closed: CAMSS was a module from the defconfig and
  the package ships no modules, so `CONFIG_VIDEO_QCOM_CAMSS=y`
  is now in the device config fragment.
- None of my five sensors has a driver in the modern tree:
  checked by name, there is no `s5khm2`, `ov16a1q`, `s5k4h7`,
  `ov02b1b` or `gc02m1` driver. The tree has other Samsung and
  OmniVision parts (`s5kjn1`, `ov02a10` class) that serve as
  structural templates, not substitutes.
- Main-sensor driver plan: no upstream driver exists anywhere;
  register tables live in downstream/vendor sources (Xiaomi
  sweet_k6a camera techpack and other HM2 devices). Write a
  V4L2 subdev driver from those published tables read-only:
  chip ID, power sequence from my measured supplies/GPIOs,
  19.2 MHz MCLK, binned preview mode first, full-resolution
  mode after. Then the same pattern per remaining sensor,
  front second. Each driver is proven by raw capture through
  CAMSS against the stock image, lens by lens.
- No camera sensor node exists in my board file yet, deliberately:
  a node needs a measured chip name, I2C address, lane count and
  link frequency, and none of those are measured yet.
- Above the kernel, the closed HAL and per-sensor tuning libraries
  have no open replacement; the open path is CAMSS plus written
  sensor drivers plus an open camera HAL, tuned lens by lens.
  That is the long project the mind map already records.

## Measurements still needed

Sensor I2C addresses, lane counts and link frequencies per
sensor, from the downstream board configuration or by probing
once a driver skeleton exists. Identity measurement is done.

## Main sensor skeleton (integrated locally 2026-12-27 night)

No published S5KHM2 register table exists in downstream kernel
source: Qualcomm settings live in the closed sensormodule binary,
MediaTek tables in a closed imgsensor module. A skeleton driver
(`patches/s5khm2-skeleton/s5khm2.c`) therefore does only what is
measured: power sequence from the stock supplies (1.8/1.05/2.8 V),
reset GPIO26, MCLK GPIO15 at 19.2 MHz, chip-ID read at register
0x0000 logged against the s5khm2sp candidate 0x1ad2 without
enforcing it, binned 4000x3000 preview format shape, and streaming
refused with `-EOPNOTSUPP` until a real mode table is extracted
from the unit's sensormodule data and validated. Integrated into
the tree 2026-12-27 night: `drivers/media/i2c/s5khm2.c`,
`CONFIG_VIDEO_S5KHM2=y` built in via the device fragment (the
package ships no modules), Kconfig selects CCI/fwnode like the
other Samsung sensors. No camera node in the board DTS yet, on
purpose: the node needs a measured I2C address and lane count,
so the driver is built in but probes nothing until those are
measured. Next: extract the mode table, then I2C address/lanes
measurement, then raw capture proof.

## Bus address and lane measurement prep (2026-12-28, local, unpushed)

Re-read the stock CCI nodes. What stock actually measures:
two CCI masters (`cci@ac4a000`, `cci@ac4b000`), five sensor
slots with cell-index/reg 0-4, csiphy indices 0,3,3,1,2 for
slots 0-4 respectively (two slots share csiphy3, as already
recorded), 19.2 MHz MCLK on every slot, rear roll/yaw on
slots 0,1,3,4 and front roll on slot 2. What stock does NOT
carry: the I2C slave address and the CSI lane count/assign
per sensor -- downstream keeps both in the closed sensormodule
binaries, so no address or lane value can be copied from the
tree. Measurement that settles it, read-only on my unit:

```
ls /vendor/lib64/camera/com.qti.sensormodule.sweet_*.bin
dmesg | grep -iE 'cam_sensor|slave|lane' | head -40
strings /vendor/lib64/camera/com.qti.sensormodule.sweet_aac_s5khm2_wide.bin | head -40
```

or sending that one sensormodule file for local parsing (never
published), the same way the amp preset was handled. Until an
address and lane count are measured, no DTS camera node is
written and the built-in s5khm2 driver probes nothing.

## Slot-to-identity mapping measured from stock labels (2026-12-28)

Re-reading the stock sensor nodes, the GPIO labels name each
slot's role, and the two already-known slots anchor the decoding
(slot 0 `CAMW_RESET` is the wide/main s5khm2, slot 2
`CAMF_RESET` is the front ov16a1q). The remaining labels then
measure the rest: slot 1 `CAMD_RESET` is depth (ov02b1b), slot 3
`CAMM_RESET` is macro (gc02m1), slot 4 `CAMU_RESET` is
ultrawide (s5k4h7). Per slot, all measured in the stock tree:

- Slot 0 wide s5khm2: CSIPHY0, MCLK GPIO15, reset GPIO26,
  vio 1.8 / vdig 1.05 / vana 2.8 V, actuator + flash.
- Slot 1 depth ov02b1b: CSIPHY3 (shared with macro), MCLK
  GPIO13 (shared with front), reset GPIO21, vio 1.8 / vana
  2.8 V and **no vdig supply at all**, plus a third GPIO
  `CAMD_CUSTOM1` on GPIO88 shared with macro, function
  unmeasured.
- Slot 2 front ov16a1q: CSIPHY1, MCLK GPIO13, reset GPIO23,
  vio 1.8 / vdig 1.2 / vana 2.8 V.
- Slot 3 macro gc02m1: CSIPHY3, MCLK GPIO16, reset GPIO24,
  vio 1.8 / vana 2.8 V, no vdig, instead a `cam_v_custom1`
  supply at 1.8 V, plus `CAMM_CUSTOM1` on the shared GPIO88.
- Slot 4 ultrawide s5k4h7: CSIPHY2, MCLK GPIO14, reset
  GPIO25, vio 1.8 / vdig 1.2 / vana 2.8 V.

One inconsistency is recorded, not smoothed over: slots 1, 2
and 4 sit under the `cci@ac4b000` node but carry
`cci-master = <0>` / `cci-device = <1>`, while slot 3 carries
`cci-master = <1>` / `cci-device = <0>` and slot 0
`cci-master = <0>` / `cci-device = <0>` under `cci@ac4a000`.
Which CCI master actually carries each sensor's traffic is
therefore not settled by the tree alone; the sensormodule slave
info or a stock probe log has to settle it before DTS nodes
are written. The label decoding itself is strong (it matches
both anchored slots) but is still a reading of labels, not a
per-slot HAL confirmation.

## Remaining four sensor skeletons (integrated locally 2026-12-28)

Same pattern as s5khm2, one file per sensor
(`patches/<name>-skeleton/<name>.c`, integrated into
`drivers/media/i2c/`): ov16a1q (front), s5k4h7 (ultrawide),
ov02b1b (depth), gc02m1 (macro). Each does only what is
measured: power sequence over that slot's measured supplies
(depth/macro have no vddd; macro's 1.8 V custom supply is
`vcustom1`; the shared GPIO88 custom line is not driven
because its function is unmeasured), MCLK 19.2 MHz check,
reset release, and a candidate chip-ID read that is logged
and never enforced, with no expected value claimed. The
candidate registers are family conventions from drivers
already in this tree, explicitly unconfirmed for these parts:
OmniVision CCI_REG16(0x300a) (ov02c10/ov2680 pattern; some
OmniVision parts carry a third ID byte), Samsung
CCI_REG16(0x0000) (s5kjn1/s5khm2 pattern), GalaxyCore
CCI_REG16(0x03f0) (gc05a2/gc08a3 pattern). Supply order and
the 1 ms reset delay are carried over from the s5khm2
skeleton, not measured for these parts, and each file says
so. Unlike s5khm2, whose binned preview shape was recorded,
no mode dimensions are measured for these four, so format
enumeration and `get_fmt`/`set_fmt` refuse with
`-EOPNOTSUPP` exactly like streaming: no dimension, I2C
address or lane count is invented anywhere. Wired in with
`VIDEO_OV16A1Q`/`VIDEO_S5K4H7`/`VIDEO_OV02B1B`/`VIDEO_GC02M1`
Kconfig (CCI/fwnode selects like s5khm2), Makefile lines, and
`=y` built-in in `configs/sweet-k6a.config` (the package
ships no modules). Still no DTS camera node for any sensor:
without a measured I2C address and lane count these drivers
probe nothing, which is deliberate. Build verification is
recorded in `docs/ready-to-push.md`.

## Mode-table extraction design (from my sensormodule files)

Goal: turn each sensor's closed sensormodule binary into a
validated mode table (slave address, lane count/assign,
power sequence, per-mode register arrays, stream on/off)
without inventing a single value, and without publishing the
raw files. Input is the five
`/vendor/lib64/camera/com.qti.sensormodule.sweet_*.bin` files
from my unit (exact names from `ls` first; only the s5khm2
name is recorded so far), handled local-only and
hash-recorded like the amp preset, never published.

Expected contents, to be verified against the files rather
than assumed: Qualcomm sensormodule binaries normally carry
the slave info (I2C address, register/data widths), CSI lane
configuration, power-up/down sequences, and per-resolution
register setting arrays including stream on/off and chip-ID
expectation. If a file turns out encrypted or in a format
version that does not parse, that is a recorded result, not
a reason to guess: the fallback is a stock CCI/probe log
capture, then downstream tables for the same sensor on other
devices if any exist (none was found for s5khm2; check per
sensor before spending extraction effort).

Extraction steps, in order:

1. Inventory: list, hash and size all five files locally;
   `strings` each one. Sensor/module names inside must match
   the measured identities before anything else is trusted.
2. Structure: diff the five files against each other. The
   common header/sections identify the container format; the
   per-sensor sections are where slave info and register
   arrays live. Locate register arrays by their shape
   (repeated address/value pairs at a consistent width, with
   delay markers), not by assuming offsets.
3. Decode one sensor first (main s5khm2, whose slot data is
   best measured) into a plain local table: slave address,
   lanes, power sequence, modes with dimensions, stream
   on/off, chip-ID register/value. Only then repeat for the
   other four, front second.
4. Keep per-unit data out: EEPROM/OTP calibration content, if
   present, is module-specific and never enters a driver.

Validation gates, all of which must pass before any value
enters a driver or a DTS node:

- Two-source agreement: extracted I2C address and lane count
  must match an independent measurement (stock `dmesg`
  cam_sensor probe lines or CCI traffic), and extracted
  supplies/GPIOs must match the stock-tree values already
  measured above. Any mismatch stops that sensor.
- Internal consistency: register widths uniform per sensor,
  stream-on and stream-off arrays both present, mode
  dimensions matching the sizes the stock camera service
  advertises, line/frame-length registers consistent with
  those dimensions.
- Chip-ID closure: once a DTS node exists for a sensor, the
  skeleton's logged candidate chip ID must match the
  extracted register/value; only then does the read become
  enforced. A mismatch means the extraction or the candidate
  register is wrong, and streaming stays refused.
- Power-sequence replacement: the extracted supply/GPIO
  order and delays (including what GPIO88 custom1 actually
  does for depth/macro, and which CCI master each sensor is
  really on) replace the carried-over s5khm2 order; until
  then the skeleton order is a placeholder that probes
  nothing.
- Proof per sensor, one at a time, preview/binned mode
  first: raw capture through CAMSS compared against the
  stock image of the same scene, with frame counters moving.
  The shared-CSIPHY3 depth/macro pair is proven last, and
  together, because they contend for one PHY. No sensor is
  called working on a table that merely parses.

Publication decision left open for me: register tables
derived from my unit's closed binaries are vendor data.
Raw files stay local regardless; whether derived tables may
be pushed in the drivers at all is my explicit decision
before any push, the same gate as the amp preset.

Build verification for the four skeletons (2026-12-28):
checkpatch clean, incremental build zero warnings, probe/
power/stream symbols for all four in System.map, refusal
strings in the Image, all five sensors plus CAMSS `=y` in
the final .config. Image/DTB sizes and the unexplained
Image-size delta against the 2026-12-27 record are in
`docs/ready-to-push.md`. Nothing here is device-proven: no
sensor has probed, powered or streamed on the unit.

## Sensormodule extraction measured (2026-12-28, local, unpushed)

My five sensormodule binaries and five sensor libraries were
parsed locally (sandboxed, never published). The binaries are
QTI Chromatix Parameter Parser V1.3.1 containers: a node table
of 72-byte records plus a data section, where each
`regSetting` entry carries a register address and references
to its value and delay leaves. The extractor is
`patches/camera-extract/extract-sensormodule.py` (code only);
the derived register tables stay in my local extracted-files
tree and are not in this repo. It validates node ids, section
bounds, every register entry's child references, and that the
lane count in every mode matches `laneAssign`; a truncated
file is rejected. What it measured, per sensor:

- s5khm2 wide: 6 modes, all RAW10, 3 lanes
  (`laneAssign 0x210`): 12000x9000 at 5.01 fps, 4000x3000 at
  30, 4000x2252 at 30 and 60.05, 1920x1080 at 120.08 and
  240.08; 1316-1317 register writes per mode, 1740 in
  initSettings, 9674 writes total. Modes 1-3 carry a second
  PDAF stream. MCLK 19.2 MHz in the power sequence.
- ov16a1q front: 3 modes, RAW10, 4 lanes (`0x3210`):
  4608x3456 at 30, 2304x1728 at 30, 1920x1080 at 120;
  95-98 writes per mode, 555 init, 851 total. MCLK 19.2 MHz.
- s5k4h7 ultrawide: 2 modes, RAW10, 4 lanes (`0x3210`):
  3264x2448 at 30.01 and 3264x1836 (y-offset 306) at 30.01;
  50 writes per mode, 34 init, 141 total. Its power sequence
  says MCLK 24 MHz, which contradicts the 19.2 MHz measured
  in my stock tree for every slot; recorded, not resolved.
- ov02b1b depth: 2 modes, RAW10, 1 lane (`laneAssign 0`):
  1600x1200 at 30 and at 24.03; only 3 writes per mode,
  101 init, 131 total. MCLK 19.2 MHz.
- gc02m1 macro: 1 mode, RAW10, 1 lane (`laneAssign 0`):
  1600x1200 at 30.2; 1 write in the mode setting, 200 init,
  227 total. MCLK 19.2 MHz.

Power sequences are (type, on/off-or-Hz, delay) triples with
no voltages: type 0 is MCLK, 8 is reset, 1/2/3 are the
supply rails in the usual CamX order (tentative naming), and
depth/macro also toggle custom types 10 (and 6 for macro),
which is a candidate for the shared GPIO88 custom line but
not proof of it. Supply voltages still come only from the
stock tree.

The honest gap: **no sensor I2C slave address is in these
files.** `sensorSlaveAddress` is empty in all five binaries,
every sensor register write has an empty slave leaf meaning
"use the sensor address", and the five sensor libraries only
fill exposure/gain callbacks -- no slave info. The only slave
addresses present belong to the EEPROM settings (0xa2 wide
and front, 0xa0 ultrawide, 0x78 depth, 0xa4 macro, as stored
8-bit values), which must not be mistaken for sensor
addresses. So lane counts are now measured and mode tables
exist locally, but a DTS camera node still needs the sensor
slave address from a stock probe/CCI log or a bus scan once
a skeleton can power a sensor. Nothing here is
device-proven; no sensor has probed or streamed.

## Main sensor slave address measured (2027-01-02, seventh gap archive)

Manual GCam open (camera ID 0) with the script verifying foreground;
the saved camera-log segment carries the stock kernel line
`CAM_START_DEV Success, sensor_id:0x1ad2,sensor_slave_addr:0x20`
(and the matching CAM_ACQUIRE_DEV line). 0x1ad2 is the s5khm2sp
candidate already recorded for the main sensor, so this measures
the main/wide s5khm2 on this unit: stored 8-bit slave address 0x20,
i.e. 7-bit I2C address 0x10 for a DTS `reg`. Lanes already measured
(3). No DTS node written yet: the board DTS has no CAMSS/CCI node to
attach it to, and the other four sensors' addresses are still
unmeasured. The system-extract script (logcat all buffers +
dmesg + dumpsys media.camera, ideally shortly after reboot when the
HAL probes every sensor) is the route for the remaining four;
uiautomator dump returns rc=0 with no file on every path in this
terminal environment (same activity-service transaction barrier
that blocks scripted launches), so UI lens switching is not a
reliable measurement route here.

## All five slave addresses measured from the system itself (2027-01-02)

System-only extract (no camera launch): logcat 1155 lines and
dmesg 80 lines carry the same 64 stock kernel lines
`CAM_*_DEV Success, sensor_id:<id>,sensor_slave_addr:<addr>`,
repeated per sensor. Chip ids map to the measured identities
(0x1641 is the ov16a1q name itself; 0x487b/0x2b/0x2e0 match the
s5k4h7/ov02b1b/gc02m1 ids recorded for those parts elsewhere;
0x1ad2 already anchored to the main sensor above). Stored
addresses are 8-bit; DTS `reg` is the 7-bit half:

- Slot 0 wide s5khm2: id 0x1ad2, stored 0x20, reg 0x10, 24 lines.
- Slot 2 front ov16a1q: id 0x1641, stored 0x20, reg 0x10, 16 lines.
- Slot 4 ultrawide s5k4h7: id 0x487b, stored 0x5a, reg 0x2d, 12 lines.
- Slot 1 depth ov02b1b: id 0x2b, stored 0x78, reg 0x3c, 4 lines.
  (Coincidence recorded: the depth EEPROM stored value is also
  0x78; this line is the sensor's own, from CAM-SENSOR, not the
  EEPROM settings.)
- Slot 3 macro gc02m1: id 0x2e0, stored 0x6e, reg 0x37, 8 lines.

Bus assignment from the same archive's stock device-tree dump:
slot 0 under cci@ac4a000 master 0, slot 3 under cci@ac4a000
master 1, slots 1/2/4 under cci@ac4b000 master 0 -- i.e.
mainline cci0_i2c0 (wide), cci0_i2c1 (macro), cci1_i2c0
(depth, front, ultrawide). The two reg 0x10 sensors sit on
different buses, so no address conflict. CCI0/CCI1 and CAMSS
are already enabled in sm7150-xiaomi-common.dtsi.

Library strings corroborate identities only (chi.override
carries all five sensor names; camera.qcom carries sweet_*
names); no address constant was found in strings, and none is
needed -- the kernel log on this unit is the measurement.

No DTS camera node written yet, deliberately: addresses and
lanes are now measured, but the regulator phandles for each
slot's cam_vio/vdig/vana rails, the CAMCC MCLK assignment per
slot, and link frequencies are not mapped in the modern tree.
A node with guessed supplies would probe on dummy regulators.
Next: map stock rail names to PMIC LDO labels and MCLK GPIOs
13-16 to CAMCC_MCLKx, then write all five nodes disabled-first
and rebuild-verify. Nothing is device-proven; no sensor has
probed or streamed on the modern kernel.

## Supply/clock mapping and disabled DTS nodes (2027-01-02, local)

Stock phandles resolved one by one. The rails are mostly
GPIO-gated fixed regulators, not PMIC LDOs: cam_vio 1.8 V
gated by pm6150l gpio8 (macro own 1.8 V rail pm6150l gpio11),
cam_vana 2.8 V gated by pm6150l gpio11 (depth/front/macro/
ultrawide) and tlmm gpio30 (wide), front+ultrawide cam_vdig
1.2 V gated by tlmm gpio3 from pm6150 S5 (stock points both
slots at the "front" regulator; the "ultra" regulator on
tlmm gpio11 is unreferenced by any stock sensor node), wide
cam_vdig is pm6150 L6 (init 1.096 V). All fixed rails take
vin from pm6150l BOB except cam_vdig. MCLK stock clock ids
80/82/84/86 = CAMCC_MCLK0..3_CLK_SRC, pins gpio13..16,
19.2 MHz every slot (ultrawide sensormodule says 24 MHz;
recorded, unresolved). Link frequencies derived (max pixel
clock x10/lanes/2): wide 1605.12, front 726.4, ultrawide
336, depth 332.8, macro 336 MHz -- derived, not measured.

Five camera nodes written DISABLED in the board DTS (both
copies) with measured reg/lanes/reset/MCLK/supplies and
CAMSS ports 0-3 (depth+macro share CSIPHY3, two endpoints).
DTB rebuilt clean (97,293 B), decompiled and verified: all
five camera nodes disabled, five fixed regulators present.
Package refreshed NOT-FOR-FLASHING (installer still aborts
before writing). Remaining before enable: streaming mode
tables in drivers, GPIO88 custom1 function, ultrawide MCLK
contradiction, orientation/rotation unmodelled, raw capture
proof per sensor, shared-PHY pair last. Nothing device-proven.

## Streaming tables implemented locally (2027-01-02, local only)

The five drivers in the local kernel tree now stream from the
locally derived sensormodule tables (init + per-mode +
stream on/off, identified by node name/position in
sensorDriverData fields 56/58; EEPROM/actuator slave writes
excluded). The derived tables live only as generated headers
in the local tree (`<sensor>-local-modes.h`, generator in
`~/workspace/sweet2-camera-stream-local/`); they are vendor
data and are NOT in this repo and must not be pushed without
my explicit decision. The repo skeleton copies therefore
still refuse streaming. Mode counts: s5khm2 6 (default
4000x3000), ov16a1q 3, s5k4h7 2, ov02b1b 2, gc02m1 1.
Register/data widths from the tables: s5khm2 reg16/data16,
ov16a1q+s5k4h7 reg16/data8, ov02b1b+gc02m1 reg8/data8
(paged). Build clean, all five `=y` in final .config (no
silent demotion), s_stream/probe symbols in vmlinux, Image
rebuilt. Nothing device-proven.

GPIO88 resolved from the stock tree: it is the shared
CSIPHY3 MIPI switch select (`cam_sensor_mipi_switch_sel_*`
pinctrl). Stock default state drives it output-low for macro
and releases it (input, no output) for depth; the drivers
now do exactly that in power on/off via a shared
`mipi-switch-gpios` (nonexclusive request, both nodes).
Shipped DTS nodes remain disabled; a local test DTB variant
(all five okay + mipi-switch) builds and decompiles verified
in `~/workspace/sweet2-camera-stream-local/test-dtb/`.

Ultrawide MCLK: stock DT clock-rates are 19.2 MHz on every
slot including ultrawide; only its sensormodule power
sequence says 24 MHz. No log evidence either way. Decision:
keep 19.2 MHz (board evidence over module file), flagged
unresolved; if ultrawide raw capture fails while others
work, 24 MHz is the first variable to flip.

Remaining to raw capture: a bootable test (backup gate +
dtbo decision + my explicit approval, unchanged), CAMSS
media graph / libcamera or v4l2-ctl capture per sensor,
orientation/rotation modelling, PDAF extra stream ignored,
actuator/flash not driven, exposure/gain controls absent
(fixed table values only). Remaining to Android camera:
camera HAL on the modern stack (skeleton only), which is
the Android-tree bottleneck, plus tuning/3A entirely.
