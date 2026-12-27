# Fast charge and fingerprint preparation

## Fast-charge chip identification

My board description already records both candidate charge-pump chips on
i2c9: `lionsemi,ln8000` at 0x51 and `ti,bq2597x` at 0x66. Only one is
populated on a given unit, and the driver port starts from the populated
one, so the first step is measuring which chip answers on my unit. The
read-only checks on the running system are the bound driver names under
`/sys/bus/i2c/devices/` for bus 9 and the power-supply entries under
`/sys/class/power_supply/`. Whichever address has a bound driver and a
live power-supply node is my chip; the other node stays absent from the
device tree rather than disabled-but-present.

Measured on my unit on 2026-12-27: `/sys/class/power_supply/` lists
`battery bms dc main pc_port qcom-bms usb bq2597x-master
bq2597x-slave`, and the registered I2C drivers include both
`bq2597x-charger`/`bq2597x-charger_2` and
`ln8000_charger`/`ln8000_charger_2`. The populated chip is the TI
BQ2597x in a dual master+slave arrangement: both of its power-supply
nodes are live. The LN8000 driver is registered but has no
power-supply instance, so that chip is not populated on my unit and
gets no node in my device tree. My stock tree matches this: a
`ti,bq2597x-master` node at 0x66 on one bus and a `ti,bq2597x-slave`
node at 0x66 on another, with the LN8000 nodes present only as the
unpopulated alternative.

## BQ2597x port audit

The downstream driver is published in Xiaomi's `sweet_k6a-r-oss`
source as `drivers/power/supply/ti/bq2597x_charger.c` (2,700 lines)
plus `bq25970_reg.h` (827 lines), GPL v2, Texas Instruments author.
Porting it as-is is the wrong shape: it exposes vendor-only
`POWER_SUPPLY_PROP_TI_*` properties that do not exist in the current
power-supply framework, carries debugfs register access and a
`hardware_info`/`socinfo` dependency, and its charge policy lives in
separate QC3/PD policy files that coordinate with the SMB5 charger
through downstream-only interfaces.

The better path is already in my tree: the mainline `bq25980`
driver (1,297 lines) covers the BQ25980/BQ25975/BQ25960 members of
the same switched-capacitor family, and its register map matches the
BQ25970 header address-for-address over the protection and control
registers (BAT OVP/OCP at 0x00-0x04, bus OVP/OCP at 0x06-0x09,
temperature control at 0x0A). So the port is an extension, not a
rewrite: add a BQ25970 chip-info entry with limits taken from the
downstream register header, a `ti,bq25970` compatible, and DTS nodes
for my master and slave at their measured addresses and interrupts.
First enablement runs clamped: bus OCP and battery OCP defaults at
the conservative end of the downstream range, charge-pump enable
only after the main charger path is proven, and the success
criterion is measured charge current and temperature against the
stock system at the same battery level, not a driver that merely
probes. What this does not solve by itself is policy: deciding when
the pump engages (QC3/PD negotiation, step charging, thermal
voting) was downstream policy code, and on the modern tree that
decision has to be rebuilt on standard power-supply properties and
the SMBx/QG drivers already built in. Until that policy exists the
pump stays a probed, clamped, manually enabled device.

A skeleton of that extension exists locally: a BQ25970 chip-info
entry cloned from the BQ25975 parameters with bus OCP default
clamped to 2 A and battery OCP default clamped to 4 A, plus the
`ti,bq25970` compatible. It compile-checks clean as a single object
against my 7.1 tree with `CONFIG_CHARGER_BQ25980=y`; the tree and
build config were restored afterwards, so nothing is enabled yet.
The cloned parameters still need verification against the BQ25970
register header thresholds before the patch lands for real, and the
DTS nodes wait on the same verification.

## Fingerprint node preparation

My unit's downstream tree carries one fingerprint node:
`fingerprint_fpc`, compatible `fpc,fpc1020`, interrupt on GPIO 57 and
reset on GPIO 58, status ok. Those pin numbers are measured from my own
device tree, so the mainline node uses them directly. The kernel side
is the smaller half: the trusted application from my firmware and the
Android fingerprint HAL are the real remaining work, and enrollment
only counts as done when a finger enrolls and unlocks on the device.

Checked against the stock tree on 2026-12-27, the SPI question has an
honest answer and it is not the one I expected: the stock tree does
not state the sensor's SPI bus at all. `fingerprint_fpc` is a
platform node under `/soc`, not a child of any SPI controller, and it
carries no `reg` (chip-select), no `spi-max-frequency`, no SPI mode
flags and no supplies -- only the interrupt, `fpc,gpio_rst` /
`fpc,gpio_irq`, and three pinctrl states (gpio58 output-low,
gpio58 output-high, gpio57 pull-down). That shape means the
downstream kernel driver only owns reset/irq/wakeup and the actual
sensor traffic is not described in the device tree, consistent with
the trusted-application side owning the bus. What can be narrowed
down by elimination: of all the QUP serial engines in the stock
tree, exactly one SPI controller is enabled, `qupv3_se0_spi`
(spi@0x880000, pins gpio49-52, controller `spi-max-frequency`
50 MHz, alias `spi0`), and its only child is the IR blaster
`spi_ir@1` on chip-select 1. So if the sensor is on a kernel-visible
SPI bus at all, se0 chip-select 0 is the only candidate the stock
tree leaves open -- but that is inference by elimination, not a
measured fact, and a secure-world-owned bus would look exactly the
same in this tree. I am not writing chip-select 0 into the DTS as if
it were measured.

The modern tree settles the other half: there is no FPC fingerprint
driver and no fingerprint binding in it. Searching drivers and
`Documentation/devicetree/bindings` for `fpc1020` / fingerprint
finds only an unrelated TI FPC202 power controller and a comment in
the SDM845 Google common file. So there is no binding to write a
node against yet -- supply names, reset/irq property names, SPI mode
and clock are all undefined because the driver that would define
them does not exist here. The gap is a driver (or a port of the
downstream platform driver) plus the trusted application and HAL;
until at least the driver exists, adding a fingerprint node would
describe hardware nothing can drive, so the DTS intentionally has
none. Measured and ready to use when that changes: compatible
`fpc,fpc1020`, irq gpio57, reset gpio58, pinctrl shapes above, and
se0/CS0 as the unproven bus candidate.

## BQ25970 expansion applied locally (2026-12-27)

Verification against Xiaomi's published `bq25970_reg.h` showed the
cloned BQ25975 parameters were wrong in ways that matter, so they
were corrected before landing, not copied:

- BAT OVP encoding is base 3.475 V, step 25 mV, mask 0x3F (range
  3.475-5.05 V), not the BQ25975 3.5 V/10 mV. Entry now uses the
  stock threshold 4.575 V as default.
- BAT OCP encoding is base 2 A, step 100 mA. The mainline formula
  had no offset, so a cloned 4 A default would have programmed
  6 A. The driver now carries per-chip BAT OCP step/offset; the
  clamped 4 A default programs code 20 and really means 4 A.
  Stock disables BAT OCP, so the cap is a conservative 6 A.
- BUS OVP encoding is base 5.95 V, step 50 mV, mask 0x7F (max
  12.3 V), not 7 V offset. Default is the stock 12.0 V threshold.
- BUS OCP is base 1 A, step 250 mA, mask 0x0F: maximum 4.75 A, so
  the cloned 5.75 A ceiling would have written bits outside the
  mask. Ceiling is now 4.75 A and the clamped default stays 2 A.
  The cloned `busocp_sc_min` also equalled the ceiling, which
  would have made probe reject the 2 A default outright.

Applied to the local 7.1 tree: BQ25970 chip-info entry,
`ti,bq25970` compatible and binding entry, DTS nodes for master
(i2c9, 0x66, IRQ gpio55) and slave (i2c4, 0x66, IRQ gpio56) at
their measured addresses with explicit 2 A / 12.0 V limits and a
conservative monitored-battery node (4 A / 4.4 V), and
`CONFIG_CHARGER_BQ25980=y` in the device config fragment.
Rebuilt Image (43,561,472 bytes) and sweet-k6a DTB (94,016
bytes); final `.config` keeps the driver built-in with no silent
demotion, and both charger nodes are present in the compiled DTB.
Nothing is pushed or flashed; charge policy (when the pump engages)
is still the remaining work, and success is still measured current
and temperature against stock, not a probing driver.

## gpio56 conflict resolved (2026-12-27)

The flagged conflict -- gpio56 as both slave-pump interrupt and
inherited mic-amp `irq-gpio` -- is resolved from the stock tree, and
the amp side was wrong in a bigger way than one pin. Stock assigns
gpio56 to the slave pump alone: `bq25970_charger@66`
(`ti,bq2597x-slave`, i2c4) has `interrupts = <56 ...>` and references
the `bq2597x_2_int_default`/`suspend` pinctrl states on gpio56.
The stock speaker amps are not Awinic at all: `fs1815@34` and
`fs1815@35`, compatible `foursemi,fs16xx`, on the same i2c4 bus,
with only `fsm,rst-gpio` (gpio64 and gpio72 -- the reset pins the
inherited nodes already had right) and no interrupt GPIO on either
node. Stock pinctrl does still define `smartpa_int_*` and
`bot_smartpa_int_*` states on gpio56 (and `top_smartpa_int_*` on
gpio93, the other inherited amp irq), but no stock node references
any of them; they are dead definitions carried in the pinctrl
table, not a shared pin. There is no muxing or state sharing to
model.

Fix applied locally to the DTS (both the tree copy and the port
copy, kept identical): both amp nodes now describe the measured
hardware -- `foursemi,fs16xx` at 0x34/0x35, reset gpio64/gpio72, no
irq-gpio, no amp pinctrl states -- with the stock evidence in the
comment. This loses nothing that worked: the inherited
`awinic,aw88263s` compatible also has no driver in this tree (only
`awinic,aw88261`), and neither does `foursemi,fs16xx` (only
`foursemi,fs2105s`, a different chip with its own binding requiring
supplies and a firmware name I cannot invent for the FS1815). The
nodes are truthful placeholders until an fs16xx driver exists;
which amp is speaker vs earpiece remains inherited, not measured.
The config fragment's `CONFIG_SND_SOC_AW88261=y` "Speaker amps"
line was replaced with a comment recording this, in both config
copies, and the tree fragment also gained the
`CONFIG_CHARGER_BQ25980=y` block the repo copy already had, so the
fragment now reproduces the built `.config`. The repo patch
`patches/sweet-k6a-dts.patch` was regenerated from the local tree
(same four files it covered before: DTS, DTS Makefile, config
fragment, panel driver) and reverse-apply-checks clean; the older
copy in the port directory was already stale and is untouched.

Rebuilt the DTB the same way as before (`make ARCH=arm64 LLVM=1
qcom/sm7150-xiaomi-sweet-k6a.dtb` into the existing out dir):
93,542 bytes, down from 94,016. Verified in the compiled DTB, not
just the source: both `foursemi,fs16xx` nodes present with reset
0x40/0x48, no `aw88263` anywhere, no `irq-gpio` property anywhere,
slave charger interrupt gpio56 (0x38) and master gpio55 (0x37)
unchanged. The Image was not rebuilt -- a DTS-only change does not
touch it -- and stays 43,561,472 bytes. Still nothing pushed,
nothing flashed, no device proof claimed; the push still waits for
my approval card when I am present.

## FPC1540 QSEE driver audit and skeleton (2026-12-27)

The modern driver now exists as a published series, read
textually only (no external script executed): "[PATCH 0/4] Add
FPC1540 fingerprint sensor support through QSEE" (Armandas
Kvietkus, 2026-11-24, linux-arm-msm). Patch 4/4 is
`drivers/misc/fpc1540-tee.c` (512 lines, GPL-2.0-only) plus a
20-line uapi header (ioctls POWER/RESET/CMD/IRQ_CLEAR, magic
0xBB) exposing `/dev/fpc_tee`; patch 3/4 is the binding
`fpc,fpc1540-tee.yaml` (74 lines); patch 1/4 adds
`qcom_scm_qseecom_app_start` / `_app_shutdown` /
`_services_image_load` to qcom_scm (83 + 23 lines).

The shape matches my stock tree exactly, which settles the
earlier bus question: the sensor sits on a QUP serial engine
owned by the secure world, a QSEE trusted application drives
it, and Linux only powers/resets it, takes the finger
interrupt (poll/read, handler ignores edges where the line is
already low), loads the TA on first open (split `.mdt`/`.bNN`
image, optional cmnlib64 services image first), and passes
64-byte command messages with a tzmem bulk buffer. That is
why stock `fingerprint_fpc` has no bus, no `reg`, no supplies.
No SPI bus is invented; se0/CS0 stays an unproven candidate
that this design does not need.

Gaps before anything can run on my unit, none papered over:

- Chip identity: my stock compatible is `fpc,fpc1020`; the
  published driver targets the FPC1540. Same TA family is
  plausible, not proven, until the TA from my own firmware
  files is identified.
- Binding-required properties I cannot measure yet:
  `firmware-name` (TA + cmnlib64 paths, pending my firmware),
  `vdd-supply` (stock names none), and `memory-region` (a
  reserved region bridged whole to QSEE because QSEE reads
  past the image end; no dedicated region in my stock tree).
- My 7.1 tree has `qcom_scm_qseecom_app_get_id`/`_app_send`
  and `CONFIG_QCOM_QSEECOM=y` + tzmem shmbridge already, but
  not patch 1/4's app-start/shutdown/services-load calls, so
  TA loading cannot work until those land.
- Polarity/edge: stock gpio flags are 0 (active-high) and
  interrupt type 0 (unspecified); the series' alioth example
  uses `GPIO_ACTIVE_LOW` reset and `IRQ_TYPE_EDGE_RISING`.
  My node follows the measured flags; edge-rising is
  driver-derived, not measured.
- Userspace: enrollment still needs the TA plus an Android
  fingerprint HAL speaking this ioctl protocol; the kernel
  side alone enrolls nothing.

Applied locally, nothing pushed or flashed: a skeleton at
`patches/fpc1540-skeleton/fpc1540-tee.c` (163 lines) that
parses the measured pins, logs the missing pieces, and fails
probe with `-ENOSYS` rather than pretending; it compile-checks
clean as `drivers/misc/fpc1540-tee.o` against the local 7.1
tree (temporary copy removed afterwards, no config enabled).
DTS node added to both DTS copies (tree and port, kept
identical) with only measured values -- compatible
`fpc,fpc1540-tee`, reset gpio58 active-high, irq gpio57
active-high/edge-rising -- and `status = "disabled"` until
firmware-name, vdd and memory-region are measured. Rebuilt
DTB 93,696 bytes (was 93,542); verified in the compiled DTB:
reset 0x3a (58), irq 0x39 (57), disabled. Image untouched.
Next step waits on my firmware files (TA identity/names),
then patch 1/4's scm calls, then a device enrollment test --
success is a finger enrolling and unlocking, not a probing
driver.

## Fingerprint TA names measured (2026-12-27 20:35)

Measured on my unit in `/vendor/firmware_mnt/image/`:
three complete split TA sets, each `.b00`..`.b07` + `.mdt`:
`fpcswe`, `fpcswt`, `fpctuc`. (The earlier full listing also
showed a fourth set `fsswe`; this grep pattern `fpc|fpct`
would not match it, so its presence is from that listing, not
re-measured here.) So the TA identity gap narrows from
"unknown" to "one of these named sets"; which one the HAL
actually loads on my unit is still unmeasured. Naming guess,
labelled as such: `swe`/`swt` look like sensor-variant
builds and `tuc` a different function, but no name is chosen
until measured.

Extraction/joining plan: no joining. QSEE app loading takes
the split image as-is (`.mdt` header + `.bNN` segments), so
extraction copies each set whole, plus `cmnlib64` set, into
the local firmware tree under the same names, hashes recorded,
nothing published. The DTS `firmware-name` then points at
the measured-active set only. To measure which is active,
read-only on the running system: fingerprint HAL library
name under `/vendor/lib64/hw/`, `getprop | grep -i finger`,
and `dmesg | grep -iE 'fpc|qseecom'` after one unlock.
Until that returns, the node stays disabled and no TA name
is written into the DTS as fact.

## Fingerprint HAL measured (2026-12-27 20:59)

Measured on my unit: `/vendor/lib64/hw/` carries
`fingerprint.fpc.sm6150.so`. That confirms the FPC stack
end to end -- FPC sensor, FPC TA sets in firmware, FPC HAL
-- and the sm6150 suffix is the platform family name the
vendor HAL was built under, not a different sensor. What
it does not settle is which of the three measured TA sets
(`fpcswe`, `fpcswt`, `fpctuc`) this HAL loads on my unit.

Read-only measurement to settle it, cheapest first. The
HAL binary itself names the TA it loads, so extract just
the candidate strings instead of dumping the whole file:

```
grep -a -o -E 'fpc(swe|swt|tuc)|fsswe' /vendor/lib64/hw/fingerprint.fpc.sm6150.so | sort | uniq -c
```

If that returns nothing (name built at runtime or stored
differently), fall back to the log after one unlock:

```
dmesg | grep -iE 'fpc|qseecom' | tail -20
```

and `getprop | grep -i finger` for any variant property.
Until one of these returns, no TA name goes into the DTS
and the node stays disabled. Nothing pushed or flashed.

## Active TA measured: fpcswt (2026-12-27 21:01)

Measured on my unit: `grep -a -o -E 'fpc(swe|swt|tuc)|fsswe'`
on `/vendor/lib64/hw/fingerprint.fpc.sm6150.so` returns
exactly one match, `fpcswt`; the dmesg fallback returned
nothing. So the HAL loads the `fpcswt` TA set
(`fpcswt.mdt` + `fpcswt.b00`..`.b07`, already measured in
`/vendor/firmware_mnt/image/`), not `fpcswe` or `fpctuc`.
That closes the TA-name gap by measurement, not naming
guesswork.

Applied locally: the DTS fingerprint node (both copies,
kept identical) now carries `firmware-name = "fpcswt";`
-- the measured TA name only, no invented path suffix --
and its comment records the measurement. The node stays
`status = "disabled"`: vdd supply and the reserved
memory-region are still unmeasured, the cmnlib64 second
firmware entry the binding expects is not yet confirmed
in the property format, and the qcom_scm app-start calls
are still absent from my tree. Enabling waits on those
plus a finger enrolling and unlocking on the device.
Nothing pushed or flashed.

## Charge-pump policy (2026-12-27, local, unpushed)

Policy now exists as `patches/charge-policy/charge-pump-policy.sh`,
standard power-supply properties only, fail-closed on any missing
property: pumps engage only when a source is online, the battery
reports Charging and Good health, bus voltage is a negotiated
high voltage (>= 8.5 V, never plain 5 V), capacity is below the
80% taper zone, and temperature is within 15-40 C. Mock-tested
against six cases (fast source on; 5 V, hot, taper, unplugged and
bad health all off with named reasons). Wiring it to actually
toggle the pumps waits on the Android tree service that will own
it; success stays measured current/temperature against stock.

## Supply and reserved memory measured from stock tree (2026-12-27, local, unpushed)

Re-read my stock tree for the two binding-required properties
that were still called unmeasured. Result, split honestly:

- **Reserved memory: measured, both sides.** Stock carries
  `qseecom_region@9e400000`, `shared-dma-pool`, `no-map`,
  `reg = <0x0 0x9e400000 0x0 0x1400000>` (20 MiB), and the
  stock `qseecom@86d00000` node points its `memory-region`
  at exactly that region. My modern `sm7150.dtsi` already
  describes the identical region as `qseecom_mem` at the same
  address and size. So the fingerprint node now carries
  `memory-region = <&qseecom_mem>;` — a measured value, not
  an invented `fpc_ta_mem` carve-out like the alioth example.
- **cmnlib64: no second firmware-name entry.** Stock qseecom
  carries `qcom,commonlib64-loaded-by-uefi`, i.e. the common
  library is already loaded by UEFI before Linux. The binding's
  optional second `firmware-name` entry (services image) is
  therefore omitted on my unit; loading it again would be
  wrong. `firmware-name = "fpcswt"` stays the only entry.
- **vdd supply: still unmeasured, and stock says why.** The
  stock `fingerprint_fpc` node has no supply property at all,
  so downstream never switches the sensor rail from Linux —
  it is an always-on rail as far as the tree describes. The
  binding requires `vdd-supply`; the alioth example uses a
  3.3 V LDO, but copying that rail name to my board would be
  invention. Measurement that settles it, read-only on the
  running system: `cat /sys/kernel/debug/regulator/regulator_summary`
  and look for the rail whose consumer or voltage matches a
  fingerprint sensor, cross-checked against
  `ls /sys/class/regulator/`. Until then the node stays
  disabled with no supply written as fact.
- **TEE start interface: researched, exact shape known.**
  Patch 1/4 of the published series adds
  `qcom_scm_qseecom_app_start(image_pa, mdt_len, img_len,
  &app_id)`, `_app_shutdown(app_id)` and
  `_services_image_load(...)` over the app-manager SCM service
  (owner QSEE_OS, cmds start=1, shutdown=2, services=7).
  My tree has only `app_get_id`/`app_send`, so TA loading
  cannot work until those three calls land — they are small,
  self-contained, and the next code step. The driver loads
  the split image by concatenating `.mdt` + `.bNN` segments
  (phnum-driven), bridges the whole reserved region because
  QSEE reads past the image end, and loads on first open.

Applied locally: DTS fingerprint node (both copies, identical)
gained `memory-region = <&qseecom_mem>;` and the comment now
records the measurement and the cmnlib64 reasoning. Rebuilt
DTB 93,768 bytes; verified in the compiled DTB: fingerprint
node present, `memory-region` phandle present, still
`status = "disabled"`. Nothing pushed or flashed; enabling
still waits on the vdd measurement, the scm app-start calls,
the HAL, and a finger enrolling and unlocking.

## TEE start functions implemented locally (2026-12-27, unpushed)

The three missing app-manager calls now exist in my local 7.1
tree, implemented from the published interface (patch 1/4 of
the FPC1540 series: owner QSEE_OS, service APP_MGR, cmds
start=1, shutdown=2, services=7, image-call args
mdt_len/img_len/image) plus the below-4-GiB image guard from
the independent RFC series, because QTEE reads the image
address as 32-bit even under the 64-bit SMC convention:
`qcom_scm_qseecom_app_start`, `_app_shutdown` and
`_services_image_load`, with header declarations and
disabled-config stubs. Validation rejects empty images,
mdt_len > img_len, and any image crossing 4 GiB before the
SMC is issued. Build-checked: `qcom_scm.o` compiles clean
with `CONFIG_QCOM_QSEECOM=y` and all three symbols are
exported in the object. Saved as
`patches/qseecom-app-start.patch` for the push queue; the
tree keeps the change locally. This is interface only: no TA
has been loaded, the fingerprint node stays disabled until
the vdd measurement and the HAL, and cmnlib64 must not be
loaded again on my unit because UEFI already loaded it.
Success stays a finger enrolling and unlocking.

## Firmware extraction script (2026-12-27, local, unpushed)

`patches/firmware-extract/extract-firmware.py`: dry-run by
default, `--apply` to write. Input is a directory copied
read-only from my unit; it hashes every measured file
(SHA-256 into a local MANIFEST.json), reconstructs the
remoteproc split images (adsp/cdsp/modem/venus) into single
`.mbn` files by placing each `.bNN` segment at its program
header's p_offset -- reconstruction, not concatenation --
copies QSEE TA sets whole and unjoined, and copies the loose
measured files (wlanmdsp, widevine, bd_k6agl board
calibration, fs1815.fsm, Bluetooth pairs). Missing measured
names are reported by name and fail the run. Tested on
synthetic split files: dry run wrote nothing, apply joined
at the right offsets with matching hashes. No firmware has
been extracted yet and none is published; persist/EFS is
never an input.

## Charge-pump policy wiring design (2026-12-27, local, unpushed)

The policy script decides; this is how its decision reaches
the pumps, designed against the in-tree driver's real
writable interface (read 2026-12-27, not assumed):

- `bq25980_set_charger_property()` accepts writes to
  `status` (maps to the CHG_EN bit via
  `bq25980_set_chg_en()`), `input_current_limit`,
  `input_voltage_limit`, `constant_charge_current`,
  `constant_charge_voltage` and `charge_type` (bypass).
  So no new kernel ABI is needed: the userspace service
  from the Android tree owns the policy loop and writes
  standard power-supply properties only.
- Service loop: poll the decision inputs (usb online,
  voltage_now, battery capacity/temp/health/status) on
  power-supply uevents plus a slow timer; run the same
  fail-closed decision as `charge-pump-policy.sh`.
- Engage order, both pumps or neither: write the
  conservative limits first (`input_current_limit` 2 A,
  `constant_charge_current` 4 A, matching the verified
  DTS/driver defaults), read them back, then write
  `status` = Charging to slave and master. Any write or
  readback failure writes `status` = Not charging to
  both and latches off until the source is replugged.
- Disengage is the reverse and unconditional: any
  decision change to off, any fault in pump `health`,
  service exit, or suspend entry writes Not charging to
  both pumps first, before anything else. The pumps are
  never left enabled by a dead service: the service
  holds them on only while it is alive and re-asserting,
  and the watchdog/fault path in the driver remains the
  hardware backstop.
- The main charger keeps owning taper, termination and
  the battery profile; the pumps only add current inside
  the policy window (negotiated >= 8.5 V, capacity < 80%,
  15-40 C, health Good). Plain 5 V never engages them.
- Proof stays measured: bus/battery current and skin
  temperature against stock at the same source, capacity
  and ambient; a policy that merely toggles CHG_EN is
  not fast charging until those numbers say so.

Not done: the service itself (needs the Android tree),
SELinux domain for its sysfs writes, and any on-device
current measurement. Nothing pushed or flashed.
