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

## RMTFS address measurement prep (2026-12-28, local, unpushed)

Re-reading my unit's stock tree narrows this to one measurement
instead of an open question:

- The stock node is `qcom,rmtfs_sharedmem@0`,
  `compatible = "qcom,sharedmem-uio"`, `reg = <0x00 0x300000>`,
  `qcom,client-id = <1>`, `qcom,guard-memory`. The address cell
  is literally zero: downstream allocates the region dynamically
  and the modem firmware expects whatever fixed address that
  allocation lands on every boot. There is no rmtfs entry at all
  in the stock reserved-memory list, so no address can be copied
  from the tree -- it only exists on the running system.
- The client-id 1 in my DTS matches stock exactly, and
  `qcom,guard-memory` explains the inherited address shape:
  the vendor driver guards the region with 4 KiB above and
  below, so a page-aligned allocation base shows up as
  `...01000` (inherited `0xfde01000`, allocation base
  `0xfde00000`). That shape is consistent, not proof.
- One real discrepancy: stock requests `0x300000` (3 MiB) while
  the inherited sibling node maps `0x200000` (2 MiB). Either the
  vendor allocation really is 3 MiB and my node is undersized,
  or 2 MiB is the usable map inside a 3 MiB request. Only the
  running system's map size settles it; guessing either way
  risks the modem writing past the described region.
- The inherited region `0xfde01000` + 3 MiB ends at
  `0xfe101000`, inside my first memory bank
  (`0x80000000`, 4 GiB, measured in the stock memory node) and
  overlapping no reserved region in my DTS, so growing the
  size is safe if the measurement says 3 MiB.

Exact read-only measurement on my unit (short lines, Termux):

```
for u in /sys/class/uio/uio*; do echo "$u $(cat $u/name) $(cat $u/maps/map0/addr) $(cat $u/maps/map0/size)"; done
grep -i rmtfs /proc/iomem
dmesg | grep -iE 'rmtfs|sharedmem' | head -20
```

Decision rule, written before the measurement: the uio map
addr/size replace the inherited values verbatim in both DTS
copies, the DTB is rebuilt and the node verified inside it.
If no uio device exists, the address stays flagged unmeasured
and the modem branch does not start on a guessed region.
EFS partitions stay read-only regardless of the outcome.

## RMTFS measured on my unit (2026-12-28, local, unpushed)

uio map on the running system: `rmtfs` at `0xf4501000`, size
`0x300000` (3 MiB). That settles the 2-vs-3 MiB conflict: the
stock 3 MiB request is the real map, the inherited 2 MiB node was
undersized, and the address is not the sibling's `0xfde01000`.
DTS updated to the measured `reg = <0 0xf4501000 0 0x300000>`
(guard-page shape preserved: allocation base `0xf4500000`).
`/proc/iomem` grep returned nothing (restricted), the uio map is
the measurement. DTB rebuild/verify follows the next build gate.

## Data units written (2026-12-28, local, unpushed)

The plan above is now concrete units in the Android skeleton
(`device/xiaomi/sweet_k6a_mainline/`), replacing the blind
`write remoteproc0/state start` placeholder:

1. `vendor.tqftpserv` (`/vendor/bin/tqftpserv`), then
   `vendor.rmtfs` (`/vendor/bin/rmtfs -P -r`: EFS partitions by
   GPT label, read-only; no `-s`, so rmtfs never starts the modem
   itself), then oneshot `vendor.data_gate`. All three are
   `disabled` and started explicitly in that order on
   `post-fs-data`; Android init has no dependency graph, so the
   gate polls `init.svc.*` and re-checks both daemons at the last
   moment before the modem write.
2. The gate (`rootdir/bin/sweet-k6a-data-gate.sh`) is fail-closed:
   daemons running, `modem.mbn` + `ipa_fws.mbn` present (split
   ipa_fws set measured, joined at extraction),
   `/dev/qcom_rmtfs_mem1` present (measured 0xf4501000/3 MiB,
   client-id 1; DTS patch copy synced to the measured values),
   EFS present and mounted nowhere, exactly one modem remoteproc
   found by firmware name and still offline. Any failure: modem
   not started, daemons stopped, reason in `vendor.data.state`.
   After a modem start that does not reach `running`, or with no
   IPA netdev, state is `degraded-*` and rmtfs is left running
   under the modem. EFS has no fstab entry and persist now mounts
   read-only.
3. IPA / QRTR / pd-mapper have **no daemon**: `CONFIG_QCOM_IPA=y`,
   `CONFIG_QRTR=y` (name service in-kernel, `net/qrtr/ns.c`) and
   `CONFIG_QCOM_PD_MAPPER=y`. `device.mk` packages only `rmtfs`
   and `tqftpserv` (names only, none built yet). RIL remains
   absent; dual-SIM DSDS with two radio instances is the measured
   requirement, recorded in `vendor.data.ril_state`.
4. Config audit: final `.config` had `CONFIG_RMNET=m` plus
   QRTR_MHI/TUN=m in a module-less package -- IPA built in, its
   MAP mux netdevs absent. Fragment pins the data symbols `=y`
   (RMNET, QRTR, QMI helpers, RMTFS-mem, remoteproc, GLINK) and
   MHI/TUN `=n`; `configs/audit-data-config.py` rejects a final
   `.config` that demotes any of them. It correctly FAILS the
   current build output on exactly those three symbols; a rebuild
   is required, none was run in this step.
5. Verification, local only: `tools/verify-data-units.py` passes
   (syntax, order, `-P -r`, no pd-mapper/qrtr-ns daemon, no EFS
   mount, no guessed index) and rejects seven mutated variants;
   gate script is `sh -n`/shellcheck clean and passes six mock
   runs (pass, daemon down, firmware missing, EFS mounted, modem
   already running, IPA unseen) with the modem never written on
   fail-closed paths.

Still unproven / missing by name: the `rmtfs`/`tqftpserv`
binaries and their firmware search path in a real Android tree,
SELinux domains (root + permissive is skeleton-only), ADSP/CDSP
auto_boot at probe before tqftpserv exists (their PD ordering is
not solved by init), IPA netdev naming/timing after modem start,
SSR behaviour, and the whole RIL/DSDS layer. No modem start has
run on the modern kernel.
