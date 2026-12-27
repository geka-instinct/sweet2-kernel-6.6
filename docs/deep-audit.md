# Repository Deep Audit — 2026-12-27

Evidence from GitHub read tools on the named repos at their heads on this date.
No firmware blobs copied (names only), phone untouched, nothing built/flashed.

## Headline verdict

There is **no sweet_k6a device tree** in sm7150-mainline/linux on any probed
branch and **no sweet_k6a target** in LineageOS mi7150-mainline (davinci only).
What exists: a mature SM7150 SoC + Xiaomi-common + **sweet** (Redmi Note 10 Pro)
DTS to clone from, a 2024 sweet_k6a firmware-blob repo (nonfree, no license),
and a LineageOS mainline Android tree for davinci. This is a **port-from-sweet**
job, not reuse-as-is.

Base decision (two honest tracks):
- **Boot/Android experiment track (recommended):** sm7150-mainline `v7.2`
  branch (contains 7.1, actively maintained, last commits 2026-06-27) +
  LineageOS mi7150-mainline pattern. All current Android integration targets it.
- **Strict 6.6 track:** `v6.6` branch exists (older DTS set) — suitable for a
  postmarketOS-style boot experiment only. Android on 6.6 would mean ACK
  `android15-6.6` built monolithic non-GKI with SM7150 DTS/drivers backported
  (SM7150 enablement postdates 6.6; neither ACK nor vanilla 6.6 has
  `sm7150.dtsi`), redoing ashmem/BPF/config work on an old base. Possible,
  not recommended. GKI contract is void: no SM7150 vendor modules exist for
  the 6.6 KMI and 4.14 .ko files cannot load on 6.6.

## 1. sm7150-mainline/linux

- Default branch `v7.2` (Makefile 7.1.0), head fd78d179; branches v6.6, v6.10,
  v6.14-v6.19, v7.0-v7.2, main.
- DTS (`arch/arm64/boot/dts/qcom/`): `sm7150.dtsi` (~131 KB),
  `sm7150-xiaomi-common.dtsi` (enables mdss/dsi, camss/cci, ipa, wifi,
  adsp/cdsp/mpss remoteproc, venus, pm6150 charger/qgauge/typec/rtc, ufs,
  usb dwc3, NFC, WCN3998 BT), `sm7150-xiaomi-sweet.dts` (clone template:
  board-id 46, samsung ams667yr01 panel, Goodix gt9896 touch, dual aw88263s
  amps, firmware-names `qcom/sm7150/xiaomi/sweet/*.mbn`,
  ath10k calibration variant xiaomi_sweet; LN8000/BQ2597x/wl2866d/aw8624
  present only as comments), davinci/surya/toco/tucana/sunfish DTS.
  **No sweet_k6a DTS anywhere.**
- Config: arm64 `defconfig` + `efi.config` + `sm7150.config` fragment
  (per-device sections incl. Sweet panel/amp; no sweet_k6a section;
  GOODIX_GTX8, ATH10K SNOC, DRM_MSM, QRTR, BATTERY_QCOM_QG, CHARGER_QCOM_SMB2,
  ANDROID_BINDER_IPC, ASHMEM, NET_SCH_HTB=y).
- Drivers: display/GPU yes (DRM/MSM, freedreno, a615_zap); touch Goodix only
  (other sweet_k6a touch ICs: no driver); WiFi/BT ath10k_snoc + WCN3998
  (needs board/calibration firmware from separate ath10k repo + wlanmdsp);
  audio partial/churny (q6asm/q6afe, aw88261, WCD937x; UCM/ACDB needed);
  camera CAMSS core only, no sensor nodes for sweet-class; modem/IPA kernel
  side complete (`drivers/net/ipa/`, QCOM_IPA, qcom,sm7150-ipa) + userspace
  pd-mapper/rmtfs/tqftpserv; charging PMIC basic only (LN8000/BQ2597x
  fast-charge: no driver, ~1.5 A cap).

## 2. firmware-xiaomi-sweet_k6a (inventory, names only)

Head e3780886, last commit 2024-06-27, blobs from OS1.0.5.0.THGMIXM.
**No README, no LICENSE** — redistribution not granted; extract from own
device. Layout `lib/firmware/qcom/sm7150/sweet_k6a/`: a615_zap, adsp, cdsp,
modem, venus, ipa_fws, wlanmdsp (.mbn), PD .jsn files, modem_pr mcfg tree;
ACDB audio calibration; ADSP/CDSP dsp libraries; sensors config/registry
identifying ICM-4x6xx IMU, BU27030 light, QMC6308 magnetometer, SX932x SAR;
socinfo files. Absent: ath10k board firmware, touch/panel/camera/NFC/
fingerprint firmware. Path convention differs from sweet DTS firmware-names
— new DTS + packaging must unify. Blobs are stale vs current HyperOS:
re-extract from device.

## 3. Xiaomi SM6150 4.14 tree (hardware reference only)

SM7150 is SM6150/sdmmagpie/atoll family for BSP; 4.14 is the newest vendor
kernel ever shipped for it. Fork head 446974f0, commits Oct 2025,
`sweet_defconfig` shared by sweet2 (no sweet_k6a defconfig), atoll*.dtsi DTS.
Dependency map (exact paths): audio techpack only (`techpack/audio/`, Q6 DSP);
camera `drivers/media/platform/msm/camera{,_v2}` Spectra (no mainline
equivalent, camss RDI-only); display SDE `drivers/gpu/drm/msm/sde`;
GPU KGSL `drivers/gpu/msm/kgsl.c` (blob ABI != freedreno); WiFi CNSS2 +
`drivers/staging/qcacld-3.0` (mainline: ath10k_snoc WCN3990 + QMI userspace);
IPA downstream `drivers/platform/msm/ipa` (tethering/NAT/WLAN offload —
the upload-policing escape; upstream IPA does none of it); ION
`drivers/staging/android/ion` (gone in 6.6/Android 17, dma-buf heaps only);
fingerprint `drivers/input/fingerprint/{fpc,goodix}_*` TEE-bound (lost);
charging `drivers/power/supply/qcom/qpnp-smb5/qg` (mainline SMB2/QG thinner);
thermal LMH/BCL (no full mainline equivalent).
Value: DTS values, panel timings, GPIO/regulator maps, firmware names.
Not a code donor.

## 4. LineageOS mi7150-mainline (Android integration pattern)

Branch lineage-24.0, common tree + `davinci_mainline/` only. Boot: erase
dtbo, U-Boot to boot, kernel sm7150-mainline v7.2, vendor blobs extracted
from stock device, non-A/B, boot header v4. Config layering
`defconfig efi.config sm7150.config` + android-base fragments + local
`kconfigs/fixups.config` (re-enables IFB, NET_ACT_MIRRED). Required kernel
patches: usb-gadget-configfs uevent, memfd-ashmem-shim, connectivity
BPF/SELinux. HALs via device/mainline/qcom-common: Mesa freedreno, minigbm,
tinyhal/mainline audio (UCM sm8250, manual step or ADSP crashes), sensors,
timekeep. Init: modules.load, start_all_remoteproc, pd-mapper/rmtfs/
tqftpserv, hexagonrpcd-root layout, firmware symlinked from own vendor.
**SELinux permissive, suspend off by default** — experimental only.
Port = new `sweet_k6a_mainline/` mirroring davinci_mainline.

## 5. KernelSU-Next

Built-in integration, `CONFIG_KSU=y`, legacy/non-GKI setup script.
Not LKM (needs matching genuine GKI KMI; custom monolithic breaks it) and
not GKI image (no vendor modules). Prefer kprobe route
(KPROBES/KPROBE_EVENTS/KSU_KPROBE_HOOKS; already in gki_defconfig), manual
hooks (fs/exec, open, read_write, stat, kernel/reboot) as fallback with
6.6 signature adaptation. Verify OVERLAY_FS, SELinux interplay, manager/
ksud version match. Fully compatible with SCGKEG as KernelSU module.

## 6. IPA + SCGKEG networking feasibility

SM7150 = IPA v4.2 (SC7180 fallback compatible; `qcom,sm7150-ipa` binding
added Apr 2025, absent in 6.6 — declare sc7180 compatible for bring-up).
Upstream IPA: basic modem<->AP transport only; **no routing/NAT/tethering/
WLAN offload**. GSI firmware via PAS; exact sweet_k6a filename/loader mode
to confirm from own firmware; wrong mode risks probe failure/cold-reset
loops seen on other ports — discrete milestone with ramoops capture.
Cellular data under Android userspace on upstream IPA: unproven (vendor
RIL assumes downstream ABI); Linux userspace path known.

SCGKEG net/sched needs all exist in 6.6: HTB, fq_codel, u32, act_police,
ingress, IFB — set `=y` explicitly in fragment, verify /proc/config.gz +
tc smoke tests. **Hotspot verdict: feasible and architecturally better for
SCGKEG** — no tethering offload to escape through, ath10k AP frames hit
mac80211/netdev, forwarding/NAT in AP kernel, so tc sees every packet and
upload limits bind by construction (closes the 4.14 upload gap). Costs:
software forwarding CPU/battery/throughput. Prerequisites: WCN3990 WiFi
bring-up (modem DSP + QMI userspace + board-2.bin + Android WiFi HAL/hostapd
reconciliation — biggest risk), netd BPF tethering offload disabled/verified
not bypassing tc, AP+STA concurrency unverified if upstream is WiFi.

## Reuse / port / blocked

Reusable as-is: sm7150.dtsi, sm7150-xiaomi-common.dtsi, sm7150.config,
DRM/MSM+freedreno, ath10k_snoc, IPA, CAMSS/Venus core, SMB2+QG, Goodix GTX8
(if unit has Goodix), AW88261; firmware inventory as extraction checklist;
LineageOS integration pattern as template.

Port work: new sm7150-xiaomi-sweet_k6a.dts from sweet (compatible/board-id,
reserved-memory from downstream DTB, panel variant, touch variant,
firmware paths, ath10k calibration variant, battery profile, GPIOs);
sweet_k6a config section; firmware re-extraction + packaging decision
(.mbn vs split .mdt); Android sweet_k6a_mainline device dir.

Blocked/absent: in-tree sweet_k6a DTS/Android target; non-Goodix touch;
camera sensors; LN8000/BQ2597x fast charge; fingerprint; NFC secure GPIO;
enforcing SELinux; suspend; firmware redistribution rights.

## Next phase gate

Phase 1 (build without device) only after: panel/touch variant of GEKA's
unit identified read-only, track chosen (v7.2 experiment recommended vs
strict 6.6), backup gate satisfied before any write. No support claimed
for any subsystem without real-device test with date + build hash.
