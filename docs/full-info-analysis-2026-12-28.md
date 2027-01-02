# Full-info collection analysis (2026-12-28)

Source: one read-only collector run on the device as root,
23 sections. The raw output stays local and unpublished: it
contains identifier leaks despite redaction (see below), so
only sanitized facts enter this document.

## Confirmed / closed

- Identity: sweet2, sm6150 platform, SM7150, DT model SWEET,
  panel k6_38_0e_0b FHD DSC video in cmdline, Goodix touch
  (exact gt9896 not restated by input section), side
  fingerprint FPC with Ofilm module, NFC NXP present,
  Bluetooth SoC cherokee, Global SKU pro, hardware MP.
- A-only reconfirmed: no vendor_boot, no _a/_b, empty slot
  suffix, dynamic partitions true, virtual A/B empty.
  boot 128 MiB, recovery 128 MiB, dtbo 32 MiB, super 8.5 GiB,
  userdata about 225 GiB F2FS with FBE aes-256-xts/cts v2,
  wrapped key, metadata encryption, inlinecrypt, checkpoint.
  cust 2 GiB, cache 384 MiB, modem 320 MiB, core_nhlos
  170 MiB, persist 64 MiB, dsp 64 MiB, metadata 16 MiB.
- AVB: main vbmeta flags 3 (hashtree and verification
  disabled); vbmeta_system and vbmeta_vendor flags 0. This
  closes the sub-vbmeta flag gap. cmdline verifiedbootstate
  is orange while properties claim green/locked: properties
  are spoofed and must not be trusted for lock state.
- Stock kernel 4.14.357-reforge, monolithic in practice
  (no loaded modules; two stray .ko in vendor), BORE+CASS
  schedulers, WALT off, ThinLTO, no CFI/SCS, PSI+BPF JIT,
  kpti=off, lpm sleep disabled in cmdline, ramoops 4M.
- Regulators: 77 listed, pm6150 + pm6150l; enabled rails and
  voltages match the earlier fingerprint-supply measurement.
  No consumer map or currents in this output.
- Display: DSI 1080x2400 at 120 and 60 Hz only, 440 dpi,
  backlight range to 2047.
- Audio: one card sm6150-idp-snd-card, Primary MI2S RX/TX
  present (candidate path to external amps), fs1815.fsm
  1684 B in vendor firmware, Forte ACDB set complete,
  audio HAL 7.0, internal codec family hint Tavil/Forte
  (chip name not stated). Haptics firmware for two variants
  aw8622x and aw8624; which loads is unmeasured. Amp
  addresses/clock/reset not in this output; earlier measured
  values stand.
- Camera: five sensors and module makers reconfirmed
  (S5KHM2/AAC, OV16A1Q/Sunny, S5K4H7/Sunny, OV02B1B/Sunny,
  GC02M1/OFilm); service sees 9 devices, logical ids
  0,1,3,7,8 for the five physical; provider 2.4. No I2C
  addresses, CSI lanes, clocks or GPIOs: still open.
  Camera provider died and restarted inside the dmesg tail
  (handle-destroy -22, SIGPIPE, kill, restart, ICP firmware
  download OK): stock camera is not fully stable either.
- Fingerprint: HAL fingerprint.fpc.sm6150.so, one sensor,
  enrolled prints present, service healthy. Firmware search
  in the two checked dirs returned nothing and fpcswt does
  not appear in this output; earlier measured fpcswt stands.
- Sensors: 42 hardware handles plus 8 AOSP software sensors
  = 50 list entries. Physical chips ICM4x6xx, QMC6308,
  BU27030, SX932x SAR reconfirmed.
- Wi-Fi up on wlan0, driver and firmware versions recorded,
  p2p0 present down, no second hotspot interface at capture.
  Board calibration filename not proven here (directory
  contents not listed); earlier bd_k6agl measurement stands.
- Bluetooth: cherokee, A2DP offload SBC/AAC/aptX/aptX HD/
  LDAC. Loaded firmware pair not in this output; earlier
  measured apbtfw11.tlv + apnv11.bin stands.
- Modem: DSDS, both SIMs loaded, qcrild + qcrild2, modem
  ONLINE, VoNR off, IPA devices and ipacm running, rmnet
  interfaces up. IPA firmware exists as split ipa_fws in
  vendor firmware (five parts + descriptor) -- earlier
  "no separate IPA firmware" is corrected: it exists.
- Reserved memory sizes: modem about 132 MiB, removed
  region about 73 MiB, ADSP about 38 MiB, CDSP about 30 MiB,
  WLAN MSA about 24 MiB, splash about 23 MiB, QSEECom about
  20 MiB, ramdump about 16 MiB, NPU about 8 MiB, camera and
  video about 5 MiB each. Six regions have no readable reg.
- HALs: audio 7.0, camera provider 2.4, sensors 1.0,
  GNSS 2.1+4.0, graphics composer 3.0+4.0, keymaster 4.1,
  gatekeeper 1.0, USB 1.3 dual-role, FM, soter, Widevine
  1.3, tethering offload declared. Fingerprint signals are
  mixed (FPC library, Xiaomi service, second family in
  manifest): unresolved, FPC measured on unit.
- SELinux enforcing on stock. CPU 6+2 clusters, max
  1.8048/2.304 GHz, governor named reflex (custom kernel),
  Adreno 618v1 max 650 MHz.
- Sleep: freeze+mem only, about 100 wakeup nodes, doze
  config standard; wakeup-source detail file still empty.
- Storage pressure: vendor 100% full (3.1M free), data 95%
  (13G free). Relevant to on-phone backup space.

## Failures and invalid tests

- Toggle tests did NOT execute: Wi-Fi/Bluetooth/settings
  commands failed with service transaction failure; data,
  location, NFC snapshots never changed. Final state equals
  initial because nothing moved, not because restore worked.
  Device was not left modified. Toggle mechanism must be
  fixed (different command route) before it proves anything.
  NFC snapshot reading is broken (empty while service logs
  show enabled).
- remoteproc class empty: no names/states/firmware by that
  route. uio rmtfs remains the measured path.
- lpdump empty: super internal layout not proven here.
- Boot section has no header/kernel/ramdisk/DTB sizes.
- Several dumps truncated (input, display, audio, camera,
  services, manifest, DT list): absence is not evidence.

## Contradictions to resolve before use

- Battery: battery/bms 39%, 3430 mAh full of 5000 design,
  1881 cycles, 39.4 C vs qcom-bms 93%, 4999 mAh, 0 cycles,
  25 C. dumpsys follows the first. No charge limit or
  health claim may be built on either until resolved.
- bluetooth partition 1 MiB vs df 64M for bt_firmware mount.
- conn_therm 94.8 C is an outlier vs rest of device;
  soc 274 C is a sentinel. Neither is a real temperature.
- Two fstab variants differ on userdata flags; active
  first-stage variant unproven.
- DT carries board alternatives (ln8000 + bq25970 nodes,
  labibb panel supplies, two haptics, fingerprint family
  signals): node presence never proves populated hardware.
  Measured unit facts remain dual BQ2597x, FS1815 pair,
  Goodix, k6 panel.

## Redaction leaks in raw output (types only)

Raw file must never be published or shared as-is. Leaked
types despite redaction: device serial in boot-props,
CPU/SoC id, carrier MCC/MNC codes, vbmeta digest, build
UUIDs, fingerprint module id, display unique id, input
descriptors, two MAC addresses in modem properties, ADB
wifi identifier, five camera sensor-info values, app
package/activity names and user/process ids in log tail.
Collector redaction must be extended to every section
(boot-props and getprop paths especially) before any rerun
output leaves the device.

## Still missing after this collection

Camera I2C addresses/CSI lanes/mode tables; amp clock
routing and speaker/earpiece assignment; which haptics
variant loads; super internal layout; boot image internal
sizes from this route; regulator consumers/currents;
remoteproc states; wakeup source names/counters; working
toggle tests; battery truth; off-phone backup copy (gate
still not passed).

## v3 collector run (2026-12-28, 14487 lines)

Raw output stays local/unpublished. Sanitized facts only.

### Toggles: mostly fixed, data still failed

- Wi-Fi 1->0->1, Bluetooth 1->0->1, location 0->3->0,
  NFC 0->1->0: each verified changed and restored via svc
  route; final state identical to original. Sensors 42 hw
  before and after. Airplane untouched by design.
- Mobile data 0->0->0: FAILED all routes; shell-uid routes
  broken by quoting (command arrived as one name), so not
  truly tried. "All toggles restored" is true of final
  state but hides the data test failure. Restore-trivial.
- Bluetooth pair confirmed inside v3 after toggle:
  apbtfw11.tlv + apnv11.bin, twice each; section 13
  pre-toggle search empty, supporting reload on toggle.

### Redaction: leak classes closed, over-redaction cost

- Zero MACs, zero UUIDs, zero 32/40/64-hex strings;
  serial/cpuid/carrier/digest/adb-guid/display/input-uniq
  all redacted or empty; camera names only, no fuse ids.
- One residual: a third-party app package name in two
  error-path lines. Raw file still not publishable as-is.
- Over-redaction: 99 CONFIG lines value-redacted (names
  containing serial/mac/hmac), fingerprint sensor type
  and location redacted though they are hardware facts.

### New measured facts

- Remoteproc class still empty, but msm_subsys gives 7:
  adsp, cdsp, modem, venus, ipa_fws, a615_zap ONLINE;
  npu OFFLINING at capture. No firmware names by this
  route. RMTFS uio 0xf4501000 / 3 MiB reconfirmed.
- Super: lpdump still empty (no groups/extents/metadata);
  logical sizes product 2.395, system 1.103, vendor 1.014,
  system_ext 1.004 GiB, odm 1.8 MiB; sum ~5.52 of 8.5 GiB.
- Battery contradiction persists; battery/bms now 23%,
  3430/5000 mAh, 1882 cycles (was 1881), 35.5 C, charge
  counter consistent; qcom-bms static 93%, 4999, 0 cycles,
  exactly 25.0 C -- looks like uncalibrated dummy profile.
  battery/bms is the working reference; no health claim.
  Charging capture: USB-PD ~9.1 V, master pump enabled,
  slave disabled, battery current ~2.9-3.3 A.
- Haptics narrowed: CONFIG_INPUT_AW862XX_HAPTIC=y built
  in, AW8624 driver not set; live awinic_haptic input on
  i2c-2 addr 0x5a. Both firmware sets present; loaded
  file/chip id still unmeasured.
- Full stock config: ~1790 =y, ~3005 not set, zero =m
  (monolithic confirmed). Exact drivers: gt9896 touch,
  FPC1540 fingerprint, PN80-family NFC, AW862xx haptics,
  both charge pumps compiled. KernelSU cmdline-hiding
  explains empty /proc/cmdline this run.
- DT top-level 459 nodes: CCI masters ac4a000/ac4b000,
  four CSIPHY ace0000-ace6000, CSID + lite, flash x3,
  wcn3990 BT node, FPC node; no sensor/amp/NFC/haptics
  nodes at top level. Camera I2C addrs/lanes still open.
- Regulators: num_users added; consumers/currents still
  absent. Wakeup: 105 nodes, still no names/counters
  (debugfs + PM debug not compiled in stock).
- GPU max conflict: v3 says 800 MHz vs v2 650 MHz --
  unresolved, neither adopted. Composer service 2.4;
  3.0/4.0 are mapper versions (v2 wording corrected).

### Gaps remaining

Data toggle route; camera addrs/lanes/mode tables; amp
clock/speaker assignment; haptics loaded file; super
internal layout; regulator consumers; wakeup names;
firmware partition contents (modem/bt/wifi/dsp); wifi
board file in-run; fingerprint firmware in-run; battery
truth independent measure; off-phone backup gate.
