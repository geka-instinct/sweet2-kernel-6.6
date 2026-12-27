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
