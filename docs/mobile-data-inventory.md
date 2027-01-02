# Mobile data inventory

What my unit actually has, measured, and what the modern tree
already carries. Written 2026-12-27, after the sensors and
camera inventories. Nothing here is flashed or device-proven;
this is the map for the data path, in the same measured-vs-
candidate discipline as the other inventories.

## Measured on my unit

- Modem firmware is a split image in the firmware partition:
  `modem.b00`–`modem.b29` plus `modem.mdt`, with `modem_pr/`
  and the `modemr.jsn` / `modemuw.jsn` service files beside it
  (firmware listing, 2026-12-27). The WLAN firmware
  `wlanmdsp.mbn` sits in the same partition, which matches the
  integrated-modem WLAN this platform uses.
- The stock tree loads the modem through a downstream
  peripheral-loader node; the reserved-memory layout for the
  modem and IPA regions was already compared against my stock
  tree during the DTS port and the IPA firmware/GSI regions
  are described in my board file at their stock addresses.
- My three downstream kernels all build the data path in
  (IPA3 + rmnet in their embedded configs), which confirms
  the hardware path my unit needs but says nothing about the
  modern driver.
- Measured 2026-12-27 (21:21 Cairo): there is no standalone
  IPA firmware file in the firmware partition — the only
  `ipa` substring match is the unrelated `mlipay` trusted
  app. The IPA firmware is therefore most likely carried
  inside the modem image itself, as on other integrated
  platforms, and the `ipa_fws.mbn` name in my DTS is a
  convention placeholder to verify at extraction time, not
  a measured file. If the modem image does not carry it,
  the IPA node name changes to match reality; no file will
  be invented.
- Partitions present by name: `modem`, `modemst1`,
  `modemst2`, `fsg`, `fsc`. Names only were listed. The
  modemst/fsg/fsc set is the EFS/NV storage: read-only,
  never written, never formatted, never backed up into
  anything published — the modem reads its calibration and
  identity from there and corrupting it can permanently
  lose radio function.
- Radio stack measured: dual-SIM DSDS, both SIMs loaded,
  Qualcomm RIL 1.0 with two radio daemon instances running
  (one per slot). Dual-SIM is therefore a requirement of
  the full version, not an extra: both slots registered,
  data on either, voice on either. Carrier identities are
  not recorded here.

## Already in the modern tree

- `CONFIG_QCOM_IPA=y` and `CONFIG_QRTR_SMD=y` are built into
  my device config (the package ships no modules, so anything
  data-path that stayed `=m` would simply not exist).
- My board DTS already names the firmware the modern loaders
  will ask for: `modem.mbn` on the MPSS remoteproc node and
  `ipa_fws.mbn` on the IPA node, under the mainline
  `qcom/sm7150/xiaomi/sweet_k6a/` convention.
- The modern IPA driver is the path, not a port of the
  downstream one: the downstream IPA stack is on the order of
  a hundred thousand lines tied to frameworks that do not
  exist in 7.1, while the mainline driver already speaks to
  this IPA generation and exposes the rmnet-style data path
  through the standard network stack.

## Gaps, named

1. **Firmware extraction and joining.** The modem image is
   split (`.bNN` + `.mdt`); the modern remoteproc loader
   wants one file. Extraction joins the segments into
   `modem.mbn` locally, hashes recorded, nothing published —
   same rule as every other firmware piece. The IPA firmware
   piece has no standalone file on my unit (measured
   2026-12-27); it is expected inside the modem image and
   extraction must confirm that before the DTS `ipa_fws.mbn`
   name is trusted.
2. **Modem services.** Loading the modem is not data: QRTR
   name service, QMI clients, and the modem's own service
   files (`modemr.jsn`, `modemuw.jsn`, `modem_pr/`) have to
   come up in the right order, and the persist/EFS side is
   read-only and never written, exactly as with sensors.
3. **Android side.** RIL / radio HAL and the data-call setup
   are userspace; they arrive with the Android tree input that
   every HAL is waiting on, not with kernel work. The stock
   target is named: Qualcomm RIL 1.0, dual-SIM DSDS, two
   daemon instances. Voice calls additionally ride the
   audio path already inventoried.
4. **Proof.** Success is measured, not declared: both SIMs
   recognised, registration on both networks, a data call
   on each slot with throughput and latency numbers against
   the stock system, and hotspot tethering through SCGKEG on
   top. Until then mobile data is not working, whatever
   builds.

## Measurements done

The three read-only listings were run on my unit on
2026-12-27 (21:21 Cairo) and are recorded above: no
standalone IPA firmware file, modem/EFS partition names
confirmed (names only, EFS never touched), and the radio
stack is Qualcomm RIL 1.0 in dual-SIM DSDS with both SIMs
loaded. Nothing else is needed from the unit for this
inventory; the next step is extraction-time confirmation
that the modem image carries the IPA firmware.

## Correction + data units (2026-12-28, local, unpushed)

- **IPA firmware correction.** The "no standalone IPA firmware"
  reading above is superseded: the full-info collection found the
  split `ipa_fws` set in vendor firmware (five parts plus
  descriptor), and `ipa_fws` is ONLINE among the stock subsystems.
  The DTS name `ipa_fws.mbn` is therefore the joined output of a
  real split set, not a placeholder and not carried inside the
  modem image. `extract-firmware.py` now joins `ipa_fws` with the
  other split sets (synthetic join tested); extraction itself,
  with hashes, still happens locally at trial time.
- **Service units written** in the Android skeleton
  (`init.sweet_k6a.rc` + `sweet-k6a-data-gate.sh`): tqftpserv,
  then `rmtfs -P -r` (EFS by GPT label, read-only; measured
  region 0xf4501000/3 MiB, client-id 1), then a fail-closed gate
  that verifies both daemons, modem+IPA firmware, the rmtfs
  device and unmounted EFS before starting the modem remoteproc
  discovered by firmware name. IPA, QRTR name service and
  pd-mapper are in-kernel (`CONFIG_QCOM_IPA/QRTR/QCOM_PD_MAPPER=y`)
  and deliberately have no daemon. RIL is still absent: dual-SIM
  DSDS, two radio instances, is the named requirement.
- **Config audit found a silent demotion:** final `.config` had
  `CONFIG_RMNET=m` (and QRTR_MHI/TUN=m) in a module-less package,
  so IPA was built in while its MAP mux netdevs would not exist.
  Fragment now pins RMNET=y, QRTR/QMI-helpers/RMTFS-mem/
  remoteproc/GLINK=y and QRTR_MHI/TUN=n; `configs/
  audit-data-config.py` fails any final `.config` that demotes
  them again. A rebuild is required before any Image is claimed
  to carry RMNET; the current Image does not.
- Nothing here is device-proven: no modem start, no registration,
  no data call has run on the modern kernel.

- **ipa_fws extraction confirmed (2026-12-28, local).** The
  split set is in hand locally: `ipa_fws.b00`–`b04` +
  `ipa_fws.mdt` + `ipa_fws.elf` (29,120 B). The mdt header
  (ELF32, DSP6) declares 5 program segments whose offsets/
  sizes match the five b-files exactly; every b-file is
  byte-equal to the corresponding elf slice, and
  reconstructing the joined image from the split set at the
  segment offsets reproduces `ipa_fws.elf` byte-for-byte.
  So the joined `ipa_fws.mbn` the DTS names is mechanically
  sound. Local only, never published; loading it on the
  modern kernel is still unproven.
