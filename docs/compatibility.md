# Compatibility — variants, partitions, rollback gates

## Device identity

- Redmi Note 12 Pro 4G, model 2209116AG, codenames sweet2 / sweet_k6a.
- SoC Snapdragon 732G (SM7150-AC), Adreno 618.
- Do not confuse with `sweet` (Redmi Note 10 Pro): same platform family,
  different board. sweet sources are reference only.

## Variants to identify before any build (read-only)

- Panel type (2 variants) and touch controller (2 variants; Goodix is the
  documented mainline path — if this unit is not Goodix, owner decides:
  continue without touch or stop).
- Fingerprint sensor and camera sensor set, from live device tree / boot log.

## Partition generations

- postmarketOS SM7150 ports moved to U-Boot second-stage with a different
  partition scheme; old and new generations are incompatible and mixing them
  is a known no-boot cause. Every build must state which generation it targets.
- Known experimental install (erase dtbo, write boot) destroys the current
  system; here it is the last step, never the first.

## Backup gate (before any write, ever)

Hash-verified backups on the build machine first: boot, dtbo, vendor_boot if
present, vbmeta, super, plus the official firmware package for this exact
model. Persist/EFS/modem: read-only inventory, never written. The current
WCNSS overlay module on the owner's Android must not be disabled.

## Phase gates

0. Research/prep (current): variant ID, source audit, backup checklist.
1. Build without device: toolchain, defconfig, measured build time.
2. Package and inspect without writing.
3. First boot only with fresh explicit owner approval, pre-written success
   criteria, and rollback proven on paper. Boot success without successful
   rollback to Android with working WiFi counts as phase failure.
4. Basics one by one; camera/modem/fingerprint last, low expectations.

## Deep-audit updates 2026-12-27

- No upstream sweet_k6a DTS/Android target: first boot needs a new DTS
  cloned from sweet plus panel/touch variant identification of this unit.
- Firmware path conventions conflict (sweet DTS `qcom/sm7150/xiaomi/sweet/`
  vs firmware repo `qcom/sm7150/sweet_k6a/`): unify before packaging.
- Firmware blobs in the public repo are 2024/OS1.0.5.0 and unlicensed:
  re-extract from own device, never redistribute from that repo.
