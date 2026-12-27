# Driver matrix — sweet2 on 6.6-class mainline

Status key: proven (boots/works in documented ports), plausible (partial work
exists), blocked (no Android-usable path known). Update only with evidence.

| Subsystem | Status | Notes |
|---|---|---|
| SoC / clocks / regulators | plausible | sm7150-mainline + upstream series; not merged |
| Display | plausible | MSM DRM in mainline ports; panel variant matters (2 panels) |
| Touch | variant-dependent | 2 controllers; Goodix path documented, other has no mainline driver yet — identify exact variant first |
| GPU | plausible | Freedreno/Mesa under Linux; Android vendor composer cannot use it |
| WiFi | plausible | ath10k-class work in ports; Android WiFi HAL integration unproven |
| Camera | blocked | Vendor HAL + techpack + tuning blobs; mainline SM7150 camera is stills experiment only |
| Modem / telephony / IPA | blocked | QRTR/QMI + IPA data path; mainline IPA for SM7150 at DT-binding stage; SCGKEG hotspot depends on this stack |
| Fingerprint | blocked | Vendor driver + HAL |
| Charging / thermal | plausible | Partial mainline support; verify per board |
| Sensors / ADSP | plausible | Partial; known ADSP crash reports in some ports |
| Audio | plausible | Mainline ASoC work; Android audio HAL integration separate |
| Storage (UFS) | plausible | Mainline UFS for platform; verify sweet2 board |
| Memory (ION -> dma-buf heaps) | blocked for vendor stacks | Vendor camera/display allocate via ION ioctls absent in 6.6 |
| Root (KernelSU-Next) | plausible | Supports modern kernels; integration depends on chosen base, audit first |
| Deep sleep / battery | unproven | Expect worse than current Android until measured |

Rule: no subsystem is claimed supported for this device without a real-device
test recorded with date and build hash.

## Deep-audit updates 2026-12-27

- Touch: Goodix GTX8 only; non-Goodix sweet_k6a variant = no driver.
- Charging: PMIC SMB2+QG basic only; LN8000/BQ2597x fast-charge blocked.
- Camera: CAMSS core present, no sweet-class sensor nodes — unimplemented.
- IPA: upstream basic transport only, no tethering offload — good for
  SCGKEG tc enforcement both directions, bad for throughput/battery.
- Sensors identified from firmware config names: ICM-4x6xx, BU27030,
  QMC6308, SX932x.
- Android: SELinux permissive, suspend off in LineageOS mainline pattern.
