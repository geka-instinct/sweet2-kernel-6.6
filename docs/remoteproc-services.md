# Remote-processor services startup order

Written 2026-12-27, local, unpushed. This is the order my full
version brings the coprocessors up in, from the sibling mainline
pattern and what is already built into my 7.1 kernel, with every
unmeasured value named instead of inherited silently.

## What is already in the kernel (verified in final .config)

- `CONFIG_QCOM_PD_MAPPER=y` — protection-domain mapping is
  in-kernel now; no userspace pd-mapper daemon is needed.
- `CONFIG_QRTR=y`, `CONFIG_QRTR_SMD=y`, `CONFIG_QCOM_QMI_HELPERS=y`
  — the QMI/QRTR transport the services speak over.
- `CONFIG_REMOTEPROC=y`, `CONFIG_QCOM_Q6V5_ADSP/MSS/PAS=y`,
  `CONFIG_RPMSG_QCOM_GLINK=y` — ADSP, modem (MSS) and CDSP (PAS)
  remoteprocs with GLINK.
- `CONFIG_QCOM_IPA=y`, `CONFIG_ATH10K_SNOC=y`, `CONFIG_BT_QCA=y` —
  data path, Wi-Fi and Bluetooth sides.
- `CONFIG_QCOM_QSEECOM=y`, `CONFIG_QCOM_TZMEM_MODE_SHMBRIDGE=y` —
  secure-world channel (fingerprint TA, keymaster).

## Startup order

1. **Firmware present first.** Extraction from my unit, split
   `.mdt`/`.bNN` images joined and renamed to the paths in
   `firmware-map.txt`, hashes recorded, nothing published. No
   service starts before its image exists under the exact name
   the DTS asks for.
2. **RMTFS memory + daemon.** The modem's remote filesystem
   needs its shared region described and the `rmtfs` daemon
   running before MSS boots, or the modem cannot read its
   EFS-backed state. My DTS carries `rmtfs_mem` at
   `0xfde01000`, size `0x200000`, inherited from the sibling —
   **unmeasured on my unit**. Stock allocates it dynamically
   at a fixed address; measure before trusting it:
   `cat /sys/class/uio/uio*/maps/map0/addr` and `.../size` on
   the running system. EFS partitions themselves are
   read-only forever, never written or formatted.
3. **tqftpserv.** Serves firmware files to coprocessors over
   QRTR; must be up before ADSP/CDSP request their segments
   and service configs (`adspr.jsn` family, measured names).
4. **ADSP start.** Audio, sensors (SSC) and voice live here.
   Success is not "remoteproc running": it is the sensor list
   matching my measured 42 and audio paths enumerating.
5. **MSS (modem) start.** After rmtfs + tqftpserv. Then IPA,
   then the RIL layer: dual-SIM is a requirement, registration
   + data + calls measured per slot against stock.
6. **CDSP start.** Compute/NN offload; nothing in the daily
   basics blocks on it, so it starts last and its failure
   must not take the phone down.
7. **WCNSS/Wi-Fi + Bluetooth.** Calibration file built locally
   from my board file first (modern board file has no entry
   for my board, measured); hotspot+station concurrency is a
   named success criterion, not an assumption.

## Failure rules

- Any coprocessor failing to start leaves the rest of the
  phone up and says so by name; no silent retry loop draining
  battery.
- Crash recovery (SSR) restarts only the crashed processor;
  modem crash must not reboot the AP.
- Nothing here is proven until it runs on my unit; this order
  is the plan the first boot follows, not a result.

## Still missing by name

- `rmtfs_mem` address/size measurement on my unit (command
  above).
- `rmtfs` and `tqftpserv` binaries/services in the Android
  tree (needs the full tree, the named missing input).
- Exact remoteproc indices for init scripts (only knowable
  booted; init skeleton says so honestly).
- Firmware extraction itself, at trial time, with hashes.
