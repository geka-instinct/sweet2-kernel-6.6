# Wi-Fi and Bluetooth inventory

Measured firmware names from my unit, what the modern
tree already carries, and what remains. Written
2026-12-27. Nothing flashed or device-proven.

## Measured on my unit

- WLAN firmware in `firmware_mnt/image`: `wlanmdsp.mbn`
  plus board files `bd_k6agl.bin` (my global variant,
  2209116AG), `bd_k6ain.bin`, `bd_k6gl.bin`,
  `bd_k6in.bin`, other-region `bd_f*` files, and the
  `bdwlan.*` set. The stock ini overlay module on my
  Android must never be disabled; that is stock-system
  state, not something this tree touches.
- Bluetooth firmware in `bt_firmware/image`:
  `crbtfw11/20/21.tlv` + `crnv11/20/21.bin` (WCN3998
  family) and `apbtfw10/11.tlv` + `apnv10/11.bin`.
  Which pair my unit loads is not yet measured.

## Already in the modern tree

Config fragment, all built in: `ATH10K` +
`ATH10K_SNOC`, `CFG80211`, `MAC80211`, `QRTR_SMD`,
`RPMSG_CHAR/CTRL`, Bluetooth core + RFCOMM/BNEP/HIDP +
`BT_HCIUART` + `BT_QCA`. WLAN loads through the modem
remoteproc + ath10k SNOC path, not legacy WCNSS PIL.

Calibration status is settled and negative: upstream
`board-2.bin` (893,528 bytes, entries extracted) has
no `xiaomi_sweet_k6a` variant, so ath10k would fall
back to generic calibration. The fix is mechanical and
local: encode my own `bd_k6agl.bin` from device
extraction into a local board-2.bin with ath10k-bdencoder
under my variant name. The encoded file is built from
my firmware and stays local, never published.

## Gaps, named

1. **Extraction.** `wlanmdsp.mbn`, `bd_k6agl.bin`, the
   loaded BT pair, and modem image joining, copied
   locally with hashes; nothing published.
2. **Services.** Modem/WLAN remoteproc load order,
   pd-mapper/rmtfs/tqftpserv, QMI userspace for WLAN.
3. **Android HALs.** Wi-Fi HAL + hostapd/wpa_supplicant
   reconciliation and Bluetooth HAL come with the
   Android tree every HAL waits on. AP+STA concurrency
   (hotspot while connected) is unverified and is a
   named success criterion, since SCGKEG lives there.
4. **Proof.** Association, throughput and hotspot
   client traffic measured against stock; Bluetooth
   pairing/audio measured, not assumed.

## Measurements still needed from the unit (read-only)

```
dmesg | grep -iE 'wlan|ath10k|bluetooth|hci' | head -30
ls /vendor/etc/wifi/ 2>/dev/null
getprop | grep -iE 'wifi|bluetooth' | head -20
```

Which BT firmware pair loads, and the stock Wi-Fi
configuration surface, as baseline. Changes nothing.

## Measured baseline on my unit (2026-12-27 21:25)

- Kernel log (sanitized; no addresses recorded): the
  stock vendor WLAN driver is active — EAPOL handshake
  exchanges, DHCP traffic, and scans completing with
  found networks. This is the downstream driver, not
  ath10k; no ath10k or Bluetooth/HCI lines appeared in
  the sampled head of the log, so the BT firmware pair
  question above is still open.
- Baseline to beat: association, roaming handshake,
  DHCP and scan behaviour at least equal to stock,
  plus AP+STA concurrency, measured on the modern
  tree once it boots. Nothing here proves the modern
  path; it only fixes the stock behaviour in writing.

## Calibration encoder tested locally (2026-12-28, unpushed)

Wrote `patches/wifi-calibration/encode-board2.py` from the
local 7.1 ath10k source format (hw.h/core.c): magic
`QCA-ATH10K-BOARD`, one BOARD IE containing BOARD_NAME +
BOARD_DATA sub-IEs, le32 id/len, 4-byte padding, exact name
match against the DTS `qcom,ath10k-calibration-variant`
(`xiaomi_sweet_k6a`). Synthetic test: a 3,331-byte synthetic
board file encoded to 3,392 bytes and decoded back byte-equal
with the name intact, using a decoder mirroring
`ath10k_core_search_bd`. The real run waits on extracting my
`bd_k6agl.bin`; the encoded board-2.bin stays local and is
never published. This proves the container mechanics only --
calibration correctness is still measured on the device
against stock throughput/range.

## Bluetooth file-pair measurement prep (2026-12-28, local, unpushed)

Re-reading my unit's stock tree narrows the pair question and
exposes a gap in my own DTS:

- The stock Bluetooth node is `bt_wcn3990`,
  `compatible = "qca,wcn3990"` -- the WCN3990 name, not 3998.
  Its four supplies resolve in the stock regulator tree to
  `pm6150_l10` (vdd-io), `pm6150l_l2` (vdd-core),
  `pm6150l_l10` (vdd-pa, the 3.312 V rail measured enabled
  with users=2 on 2026-12-28) and `pm6150l_l1` (vdd-xtal),
  with stock voltage ranges per rail. So the power side is
  fully measured from my unit.
- My modern DTS has no Bluetooth node at all yet. That is a
  named gap, not a detail: without the node the built-in
  BT_QCA/HCIUART drivers probe nothing. The node gets written
  from the measured supplies above once the UART wiring is
  confirmed from the stock tree; no supply name is inherited.
- The firmware pair is still unmeasured: `crbtfw11/20/21.tlv`
  + `crnv11/20/21.bin` and `apbtfw10/11.tlv` +
  `apnv10/11.bin` all exist on my unit, and the sampled kernel
  log had no Bluetooth lines. The numeric suffix is chosen by
  the vendor stack at load time, so the tree cannot settle it.

Exact read-only measurement on my unit. Toggle Bluetooth off
and on once first so the load actually happens, then extract
only the filenames (the `-oE` form cannot leak addresses):

```
dmesg | grep -oiE '(cr|ap)(btfw|nv)[0-9]+\.(tlv|bin)' | sort | uniq -c
logcat -d | grep -oiE '(cr|ap)(btfw|nv)[0-9]+\.(tlv|bin)' | sort | uniq -c
grep -a -oE '(cr|ap)(btfw|nv)[0-9]+\.(tlv|bin)' /vendor/lib64/libbt-vendor.so 2>/dev/null | sort -u
ls -l /bt_firmware/image/
```

Decision rule, written before the measurement: the pair named
by the log after a real toggle is the pair extracted (locally,
hashed, never published) and named in the firmware map; the
other pairs are not shipped. If both logs stay empty, the
vendor library strings narrow the candidates and the question
stays open -- no pair is chosen by suffix size or habit.

## Bluetooth pair measured (2026-12-28, local, unpushed)

After a real toggle, logcat names exactly one pair, twice:
`apbtfw11.tlv` + `apnv11.bin`. That is the pair this unit loads;
the cr* pairs and ap*10 pair are not shipped. `/bt_firmware/image/`
does not exist on this build (firmware lives under the vendor
firmware paths already inventoried). Extraction stays local,
hashed, never published. BT node prep: stock `qca,wcn3990` with
measured supplies pm6150_l10 (vdd-io), pm6150l_l2 (vdd-core),
pm6150l_l10 (vdd-pa), pm6150l_l1 (vdd-xtal); node written into
the modern DTS once UART wiring is confirmed from the stock tree.

## Real calibration encoded locally (2026-12-28, unpushed)

Extraction landed locally (never published): `bd_k6agl.bin`
(26,328 bytes) plus `WCNSS_qcom_cfg.ini` (620 lines, stock
downstream-driver config; ath10k does not consume it, kept as
baseline only). Ran the encoder on my real file with board
name `xiaomi_sweet_k6a`: output `board-2.bin`, 26,388 bytes
(+60 container overhead), kept in the local extraction tree
outside this repo. Verified independently of the encoder's own
assert: magic `QCA-ATH10K-BOARD`, one BOARD IE (26,360 bytes),
BOARD_NAME sub-IE exactly `xiaomi_sweet_k6a`, BOARD_DATA
sub-IE 26,328 bytes byte-equal to the extracted file (same
sha256), total length exact, no trailing bytes. This proves
the container only. Still unproven: that ath10k on this SoC
requests this variant name (it remains a naming-pattern
choice), and calibration correctness on air vs stock.

Bluetooth pair is measured (`apbtfw11.tlv` + `apnv11.bin`,
above) but still NOT extracted: the extraction searched
`/vendor/firmware`, `/firmware/image`, `/odm/firmware`,
`/vendor/firmware_mnt/image` and `/firmware` and found
neither file. The pair lives somewhere else on this build
(the earlier `bt_firmware/image` listing); next extraction
must search the bt_firmware mount paths explicitly. Until
then BT firmware is a named local gap, not in hand.
