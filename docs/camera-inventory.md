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
