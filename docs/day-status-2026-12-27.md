# Day status 2026-12-27 (evening consolidation)

Every mind-map branch, where it stands tonight. Build
proof only; nothing flashed, nothing device-proven,
package still NOT-FOR-FLASHING.

## Branch status

0. **Gates** — backup images taken and hashed on the
   phone; off-phone copy still pending, gate not
   passed. dtbo decision still open. No boot trial.
1. **Firmware** — full name map measured from my unit;
   extraction/joining and Wi-Fi board calibration
   encoding are local mechanical steps at trial time.
2. **Boot/display/touch** — DTS from measured values,
   panel variant with stock init, Goodix touch,
   board-id <46 0>; built, unbooted.
3. **Storage/USB** — measured logical partitions and
   fstab in device skeleton; USB/debug config built in.
4. **Wi-Fi/BT** — drivers built in, calibration entry
   proven absent upstream with local fix path, stock
   baseline measured (vendor driver active, EAPOL/
   DHCP/scan); BT firmware pair still unmeasured.
5. **Audio/sensors** — FS1815 amps: fsm format parsed
   and checksum-verified on my file, register tables
   applied by audited sequence, DAPM paths, both amps
   linked, machine driver enabled. Sensors: four
   physical chips measured, all on ADSP sensor core,
   extraction list written.
6. **Power** — BQ2597x dual pumps measured, driver
   expansion with verified conservative limits built;
   charge policy still to write. Sleep machinery built
   in; stock baseline freeze+mem with active doze;
   wakeup sources unmeasured (debugfs empty).
7. **Fingerprint** — FPC1540 family, active TA measured
   `fpcswt`, skeleton driver + disabled node with
   measured pins; TEE start functions and HAL remain.
8. **Mobile data** — modem split image measured, IPA
   firmware inside modem image, dual-SIM DSDS both
   loaded is a requirement, EFS never-write rule
   recorded; modern IPA path built in.
9. **Camera** — five sensors measured by name/module
   maker, CAMSS built in, main-sensor skeleton with
   measured power/clock; mode tables closed in sensor
   module files, five drivers to write.
10. **Android system** — device skeleton, graphics/
    audio/sensor HAL names; full tree does not fit
    this workstation (measured), HALs remain skeletons.
11. **Root/SCGKEG** — KernelSU-Next integrated and
    built in, config verified; on-device root waits
    for the full version and boot proof.
12. **Package** — AnyKernel-style, strict device+model
    check, boot-only, installer stops before writing,
    NOT-FOR-FLASHING.
13. **Daily proof** — criteria written per branch;
    none met yet, by design, until boot.

## Ready to push (local, unpushed)

- `docs/mobile-data-inventory.md`
- `docs/power-sleep-inventory.md`
- `docs/wifi-bt-inventory.md`
- `docs/day-status-2026-12-27.md` (this file)

Everything earlier today is already on the repo,
last verified head `13653adf`. No firmware, raw
images, fuse IDs, MAC addresses or carrier data in
any of these files.
