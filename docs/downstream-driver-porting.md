# Can I take the closed-subsystem drivers from the old kernels?

My idea was simple: the three 4.14 kernels I collected (Nothing,
reforge, Glade) clearly contain working camera, fingerprint, fast
charge, deep sleep and mobile data on this exact phone, so why not
take those drivers and adapt them to my 7.1 tree? This page records
what I found when I checked that idea properly, subsystem by
subsystem. Short answer: the drivers are not in the zips, their
source is public, and porting them is real work whose size differs
enormously per subsystem — one of them is a realistic first port,
two are effectively whole subsystems, and two are better served by
modern drivers that already exist.

## What the three zips actually contain

I listed every file in all three packages. Each one contains a
compiled `Image.gz`, an AnyKernel installer, installer tools, a
license file, and (reforge and Glade) `dtb.img`/`dtbo.img`. There is
no source code in any of them — no `.c` files at all. A compiled
kernel image cannot be turned back into adaptable driver source in
any practical sense; the drivers inside it are machine code welded
to the 4.14 kernel's internal interfaces, which changed completely
between 4.14 and 7.1. So nothing can be lifted out of the zips
themselves. What the zips do give me is proof of which drivers my
unit needs, from their embedded configs: `CONFIG_SPECTRA_CAMERA`,
`CONFIG_FINGERPRINT_FPC_1540`, `CONFIG_CHARGER_LN8000`,
`CONFIG_BQ2597X_CHARGE_PUMP`, `CONFIG_QPNP_SMB5`, `CONFIG_QPNP_QG`,
`CONFIG_IPA3` with `CONFIG_RMNET_IPA3`, and the downstream power
stack (`CONFIG_MSM_PM`, WALT scheduling in Glade).

## Where the source actually is

The source those kernels were built from is public. Xiaomi
published this phone's kernel source as the `sweet_k6a-r-oss` branch
of `MiCode/Xiaomi_Kernel_OpenSource` (Android 11 base,
LA.UM.9.1.r1), and the data-path part separately as
`MiCode/vendor_qcom_opensource_data-kernel` on the same branch
name. Community trees for the SM6150/SM7150 family (for example
`itsshashanksp/kernel_xiaomi_sm6150`, which ships sweet_k6a builds
and documents its LN8000 rework) carry newer merges of the same
downstream code. The vendor drivers live in the usual downstream
locations:

- Camera: `drivers/media/platform/msm/camera/` (Spectra stack:
  `cam_req_mgr`, `cam_isp`, `cam_icp`, `cam_sensor_module`,
  `cam_cpas`, `cam_smmu`, `cam_cdm`, `cam_jpeg`) — in newer
  generations this moved to `techpack/camera/`, same code family.
- Fingerprint: `drivers/input/fingerprint/` (FPC1540 driver).
- Fast charge: `drivers/power/supply/` (`ln8000` charger,
  `bq2597x` charge pump, plus `qpnp-smb5` main charger and
  `qpnp-qg` fuel gauge).
- Mobile data: `drivers/platform/msm/ipa/` (IPA v3: `ipa_v3/ipa.c`,
  `ipa_dp.c`, `rmnet_ipa.c`, QMI service, NAT, filtering, tethering
  bridge) plus the `rmnet` network driver.
- Power/sleep: spread across `drivers/soc/qcom/` (RPMH, LPM levels,
  glink, subsystem restart), `drivers/cpuidle/`, the WALT scheduler
  in `kernel/sched/`, and PMIC drivers — there is no single
  "deep sleep driver" to take.

License note, checked before any copying: downstream kernel code
is GPL-2.0 (the zips themselves carry the GPL text), so reusing it
in this GPL kernel is legally fine as long as copyright notices
stay intact. The closed parts are not in the kernel source at all:
camera tuning libraries, the fingerprint trusted application, modem
firmware and the Android HALs are proprietary binaries that no
kernel port replaces.

## Per subsystem: size, dependencies, honest effort

### Fast charge (LN8000 + BQ2597x) — the realistic first port

Each chip driver is a few thousand lines of I2C register code in
`drivers/power/supply/`. They talk to the standard power-supply
framework, which still exists in 7.1 with a changed but recognisable
API, and to the SMB5 charger for coordination. My tree already has
the modern side of that partnership: `qcom_smbx` (SMB2/SMB5) and
`qcom_qg` are built in. The port is: adapt probe/property APIs,
replace downstream voting helpers (PMIC voter framework does not
exist upstream) with direct power-supply properties, wire the DTS
nodes from my measured stock tree, and test with current limits
clamped low first, because a mistake here stresses the battery.
Effort: days to a few weeks for one chip, and it is testable in
isolation. This is the smallest realistic first port.

### Fingerprint (FPC1540) — smaller than I feared, still TEE-bound

The downstream driver is a few thousand lines, but it only powers
the sensor and forwards commands; enrolment and matching happen in
a trusted application inside QSEE, driven from Android by a closed
HAL. Porting the downstream driver alone gives a device node, not a
working fingerprint. The better news: a modern driver for exactly
this sensor was posted upstream in November 2026
(`drivers/misc/fpc1540-tee.c`, about 512 lines, plus QSEE app-load
support in `qcom_scm`), and my tree already builds `QCOM_QSEECOM`.
So the kernel side is largely solved by others; what remains mine
is the DTS node, loading my unit's trusted app from its own
firmware, and an Android fingerprint HAL that speaks to it — the
HAL is the real remaining work, not the driver. Effort: kernel side
days once that series is in my tree; usable Android fingerprint
weeks to months, mostly HAL.

### Mobile data (IPA3 + rmnet) — do not port the downstream driver

The downstream IPA stack is on the order of a hundred thousand
lines with its own QMI service, NAT, filtering, tethering and
Wi-Fi offload clients, tied to downstream glink/QRTR, subsystem
restart and modem-loading interfaces that do not exist in that form
in 7.1. Porting it would mean re-creating its whole support
framework. It is also unnecessary: mainline has its own IPA driver
(`drivers/net/ipa/`, derived from Qualcomm's code and maintained
upstream), and it is already built into my kernel
(`CONFIG_QCOM_IPA=y`), along with the upstream rmnet driver. What
is missing is not the driver but platform data for SM7150's IPA
version, the modem firmware load path, and the Android RIL side.
Effort if I insisted on the downstream port: many months, high
risk, worse result than finishing the mainline path. Verdict: use
mainline IPA, spend effort on DTS/config/RIL.

### Camera (Spectra) — a whole subsystem, not a driver

The Spectra stack is several hundred thousand lines across request
manager, ISP, image coprocessor, sensor modules, SMMU and CDM,
built on downstream ION memory, downstream SMMU bindings and a
private ioctl ABI that only the closed CamX HAL speaks. Even a
perfect kernel port would still need that closed HAL and per-sensor
tuning libraries, which cannot be rebuilt. The modern path is
CAMSS (`drivers/media/platform/qcom/camss`, present in my tree as a
module) plus sensor drivers written per sensor and an open camera
HAL — also large, but it is the direction that can ever be
maintained. Effort for downstream port: many months to years for
one person, ending in an unmaintainable fork. Verdict: not a port
candidate; camera stays a long-term CAMSS project.

### Deep sleep / power — no single driver exists to take

Downstream sleep is an emergent property of RPMH voting, LPM
levels, glink to the always-on processor, subsystem power
collapses, WALT scheduling and dozens of drivers voting correctly.
None of that ports as a unit, and WALT in particular conflicts with
the modern scheduler. My tree already has the modern equivalents
(RPMH, cpuidle, PSCI-based suspend); what remains is the unglamorous
work of making every driver suspend/resume correctly and measuring
where the current actually goes on my unit. Effort: incremental,
measured on device, after the phone boots Android at all. Verdict:
not portable, not first.

## Order I will actually follow

1. Fast charge chip driver (whichever of LN8000/BQ2597x my unit
   actually uses — to be measured, not guessed), clamped limits,
   isolated test. Smallest real win.
2. Fingerprint kernel side from the upstream FPC1540 series when it
   reaches my tree; HAL afterwards.
3. Mobile data via mainline IPA platform data + RIL, not the
   downstream stack.
4. Camera via CAMSS long-term; downstream Spectra never.
5. Sleep by measurement and per-driver fixes once Android boots.

Nothing was copied yet. When I do take code, it will come from the
public source trees above with notices intact, never from the
compiled zips.
