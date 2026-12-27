# Sensors inventory — measured on this unit

Stock-tree facts checked 2026-12-27; unit measurement 2026-12-27 21:14
(sensor config listing + `dumpsys sensorservice`).

## The headline fact

The stock tree contains **no sensor nodes on the application processor at
all**. Every non-Qualcomm compatible is accounted for — touch, fingerprint,
speaker amps, fast-charge chips, battery gauge, haptics, NFC/Wi-Fi — and
none is a motion/environment sensor. The sensors sit on a bus owned by the
ADSP sensor core (SSC); the AP never touches the chips directly, and bus
wiring/addresses/interrupts are not described on the AP side. Adding AP
IIO nodes would mean taking the bus from the DSP with no wiring data.

## Measured chips on this unit

Config files shipped: `bu27030_0.json`, `icm4x6xx_0.json`,
`sm7150_bu27030_0.json`, `sm7150_icm4x6xx_0.json`, `sm7150_qmc6308_0.json`,
`sm7150_sx932x_0.json`, `sx932x_0.json`, `sm7150_power_0.json`, plus the
`sns_*` algorithm configs (amd, aod, basic_gestures, bring_to_ear, ccd,
cm, dae, device_orient, distance_bound, dpc, facing, fmv, geomag_rv,
gyro_cal, mag_cal, multishake, nonui, pedometer, rmd, rotv, sar_algo,
smd, tilt, tilt_to_wake, diag_filter, …).

`dumpsys sensorservice`: **42 hardware sensors, 42 running**. Physical
chips visible to Android:

| Chip | Vendor | Android type seen |
|---|---|---|
| ICM-4x6xx | TDK-InvenSense | accelerometer_uncalibrated (400 Hz max) |
| BU27030 | Rohm | ambient light (factory type) |
| QMC6308 | QST | magnetic_field + uncalibrated (100 Hz) |
| SX932x | Semtech | SAR proximity (Xiaomi type) |

The remaining ~38 entries are virtual/algorithmic sensors computed in the
SSC: tilt, pedometer/step, stationary, significant motion, rotation
vector, orientation, pickup, NonUi, HAR, SAR algorithms, light SMD, etc.
No separate gyroscope/proximity Android entry appeared in the captured
head of the list; the IMU config covers accel+gyro in the SSC regardless.

Mainline note: only the IMU family has a driver in our 7.1 tree
(`inv_icm42600`, not enabled) and it is unusable from the AP without bus
wiring. BU27030/QMC6308/SX932x have no mainline driver found. None of
that blocks the SSC path below.

## Extraction list (local only, nothing published)

1. Sensor config JSONs: `/vendor/etc/sensors/config/*.json` (all above).
2. ADSP firmware: split image `adsp.b00`–`b26` + `adsp.mdt` (+ jsn) from
   `firmware_mnt/image/`, joined/renamed per remoteproc convention.
3. DSP libraries: `/vendor/dsp/adsp/` sensor/CHRE libs as shipped.
4. Persist registry: `/mnt/vendor/persist/sensors/` — **read-only,
   never written**, consumed as-is; calibration stays on-device.

## HAL path

Same pattern as the rest of the DSP stack: load extracted ADSP firmware,
bring up remoteproc services (pd-mapper/rmtfs/tqftpserv class), Android
sensor HAL talks to SSC over the DSP channel (LineageOS mainline sibling
pattern). Kernel side mostly in place (QRTR/QMI built in, remoteproc
audited). Missing: extraction itself, userspace services, sensor HAL —
the same Android-tree input gating other HALs, not a kernel driver gap.
Success proof is the same 42-sensor list (physical four at minimum with
correct rates) on the new system vs stock, not a driver probing.
