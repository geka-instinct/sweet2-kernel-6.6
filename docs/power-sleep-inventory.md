# Power and sleep inventory

What my unit's stock system does, what the modern tree
already carries, and what deep sleep actually needs.
Written 2026-12-27, after the mobile-data inventory.
Nothing here is flashed or device-proven.

## Measured / known from my unit

- The stock kernel command line carries
  `lpm_levels.sleep_disabled=1` — a downstream-only knob.
  Whatever the stock ROM's reason, the shipped
  configuration does not prove deep sleep behaviour to
  copy; it proves the opposite caution. The modern tree
  has no such knob and nothing in the test setup suspends,
  so there is no measured sleep state to inherit.
- The stock tree carries the platform power machinery by
  name: RPMH clock/power voting (`qcom,rpmh-clk-sdmmagpie`),
  the MPM2 sleep counter, AOSS thermal zones, SMP2P
  sleepstate entries between processors, and PMIC power-on
  blocks. Sleep on this platform is a negotiation between
  the application processor, the always-on processor, the
  PMIC and every remote processor — not a driver.
- Charging hardware is already inventoried elsewhere:
  PMIC SMB2 charger + QG fuel gauge built in, and the
  BQ2597x dual charge pumps measured on my unit with a
  conservative-limit driver expansion. Power here means
  idle/suspend drain, not charging.

## Already in the modern tree

Verified in the built `.config`, all built in, no silent
demotion: `CONFIG_SUSPEND`, `CONFIG_PM_SLEEP`,
`CONFIG_PM_AUTOSLEEP`, `CONFIG_PM_WAKELOCKS`,
`CONFIG_CPU_IDLE` with the menu governor,
`CONFIG_ARM_PSCI_CPUIDLE` (+ domain idle),
`CONFIG_QCOM_RPMH`, `CONFIG_QCOM_RPMHPD`/`RPMPD`,
`CONFIG_QCOM_AOSS_QMP`, `CONFIG_QCOM_COMMAND_DB`,
`CONFIG_QCOM_PDC`, `CONFIG_QCOM_SMEM(_STATE)`, and the
PM8XXX RTC. The platform DTS include carries the RPMH,
PDC, AOSS and idle-state nodes for SM7150; my board file
adds nothing power-specific yet, which is correct until a
board-level wakeup source is measured.

So the machinery exists. What does not exist is proof:
the sibling mainline pattern ships suspend off by default,
and every driver on my board (panel, touch, amps, charge
pumps, fingerprint skeleton, camera skeleton) has
suspend/resume paths that have never run on this hardware.

## Gaps, named

1. **Wakeup sources.** Power key, RTC alarm, touch,
   fingerprint, modem, WLAN and charger wakeups each need
   their interrupt marked wakeup-capable and proven to
   actually wake the SoC. A missing one is a phone that
   either never sleeps or never wakes.
2. **Driver suspend/resume.** Each board driver must
   quiesce and restore cleanly: panel off/on with its
   measured init sequence, touch, amps powered down,
   charge pumps in their safe state, remote processors
   in low-power mode rather than crashed. One bad resume
   is a black screen or a reboot, not a statistic.
3. **Remote-processor low power.** ADSP (sensors/audio),
   modem and WLAN must enter their sleep states and wake
   on events; a coprocessor held awake drains the battery
   with the screen off and looks exactly like "no deep
   sleep" from outside.
4. **Measurement.** Success is a current number, not a
   state name: overnight drain percentage and suspend
   residency (time in deepest state vs awake) against the
   stock system on the same unit, screen off, both SIMs
   registered, WLAN on. Better than stock means a lower
   measured drain at equal connectivity, or it is not
   better.

## Measured baseline on my unit (2026-12-27 21:23)

- `/sys/power/state` = `freeze mem`. The stock kernel
  offers suspend-to-RAM despite the `sleep_disabled`
  command-line knob above, so the baseline to beat
  includes a real mem state, not freeze only.
- `dumpsys batterystats` shows repeated
  `DeviceIdleController.deep` doze cycles entering and
  leaving full device-idle across 2026-12-23 to
  2026-12-27. Doze is active on stock; the modern tree
  must reach the same idle behaviour, measured by
  overnight drain, before deep sleep can be called
  working, let alone better.

## Measurements still needed from the unit (read-only)

```
cat /sys/kernel/debug/wakeup_sources 2>/dev/null | head -30
```

Top wakeup sources on stock, as the baseline the modern
tree is measured against. Changes nothing.

## Wakeup-source measurement attempt (2026-12-27 21:25)

- `cat /sys/kernel/debug/wakeup_sources` returned
  empty on my unit (debugfs not exposed there), so
  the top stock wakeup sources are still unmeasured.
  No value is recorded rather than a guessed one.
  Alternative baseline when needed: batterystats
  wake-lock history, already partially captured in
  the doze cycles above.

## Driver suspend/resume audit (2026-12-28, local)

Every board driver checked in the tree for system-sleep
ops, runtime PM and wakeup marking. Nothing here is
device-proven; no sleep state has run on my unit.

Config first: `SUSPEND`, `PM_SLEEP`, `PM_AUTOSLEEP`,
`PM_WAKELOCKS` (limit 100, GC on), `CPU_IDLE` (menu),
`ARM_PSCI_CPUIDLE` + domain idle, `QCOM_PDC`, RPMH/RPMHPD,
AOSS QMP, command-db, SMEM — all built in. `PM_RUNTIME`
is not a symbol on 7.1; runtime PM is always on with
`CONFIG_PM`. `HIBERNATION` off, matching stock's
freeze/mem. PSCI `SYSTEM_SUSPEND` is feature-probed at
runtime, so whether mem really collapses is the
firmware's answer, not the config's. Idle states in the
SoC DTS run to cluster AOSS sleep. The suspend symbols
were only inherited from the platform fragment; they are
now pinned in `configs/sweet-k6a.config` so a fragment
change cannot silently demote deep sleep. `PM_DEBUG`
stays off; turn it (and `PM_SLEEP_DEBUG`) on for the
first sleep-test build, not for a release.

Per driver:

- **Panel** (ams667yr01): no PM ops of its own, correctly.
  mdss `SET_SYSTEM_SLEEP_PM_OPS` → KMS suspend →
  `drm_mode_config_helper_suspend` → panel
  disable/unprepare (reset asserted, supplies off).
  Resume re-runs prepare with the measured init.
- **Touch** (goodix_gtx8): real suspend/resume — IRQ
  disabled, reset asserted, both regulators off; resume
  powers on and re-enables the IRQ. No wakeup marking:
  no double-tap wake, and whether stock enables one on
  my unit is unmeasured. If resume power-on fails, the
  IRQ stays disabled (upstream behaviour, noted).
- **Amps** (fs16xx): no PM ops; DAPM owns power and ASoC
  core suspend powers the widgets down (`snd_soc_suspend`
  → DAPM sync → POST_PMD), so an idle or suspended card
  leaves both amps off. Probe leaves reset asserted.
- **Charge pumps** (bq25980 family, my BQ25970s): two
  real defects found and fixed, see below. No system
  sleep ops needed beyond the wake IRQ; the pumps keep
  their hardware limits while the AP sleeps.
- **Wi-Fi** (ath10k SNOC): WoW suspend/resume exists in
  mac80211, but `ath10k_snoc_hif_suspend` returns
  `-EPERM` unless the device is wakeup-capable, and
  nothing marks it so — no `wakeup-source` in any DTS
  layer, no `device_init_wakeup` in the driver, same on
  every sm7150 board in tree. Consequence if userspace
  configures WoWLAN: suspend returns 1, cfg80211
  disconnects the interface, the system still sleeps but
  Wi-Fi drops and cannot wake it. Not patched: making
  hif suspend succeed means `enable_irq_wake` on a GIC
  SPI (CE2), and whether PDC routes that line to wake
  the SoC from mem is unmeasured — a "successful" WoW
  that never wakes is not provably better. Named gap,
  needs the device or a PDC wake-map measurement.
- **Bluetooth** (hci_qca, wcn3998): no PM ops, no
  host-wake GPIO in the DTS node, so BT cannot wake the
  AP and its sleep state is the firmware's business.
  Named gap, same measurement class as Wi-Fi.
- **Fingerprint**: no driver in tree, node disabled, so
  no wakeup and no suspend path at all. Blocked on the
  fingerprint branch, not on power.
- **Camera**: CAMSS has system-sleep ops
  (`pm_runtime_force_suspend`); the s5khm2 skeleton is
  runtime-PM only, sensor off when not streaming, and
  streaming still refuses. A suspend mid-stream is
  untested by construction.
- **Remote processors** (ADSP/modem PAS q6v5, glink,
  IPA): no PM ops and no wakelocks — mainline norm.
  They negotiate low power with AOSS/RPMH themselves;
  whether they actually collapse on my unit is exactly
  the overnight-drain measurement, still owed. Legacy
  WCNSS PIL/CTRL are `=m` and unused on the modem-WLAN
  path; the package ships no modules, so they are
  absent, which is fine only because nothing loads them.
- **Wakeup sources that do exist**: power key
  (`pm8941-pwrkey`, wakeup by default), PMIC RTC alarm
  (`devm_device_init_wakeup`), SMB2 main charger cable
  IRQ (wakeup + `devm_pm_set_wake_irq`), USB dwc3
  (`wakeup-source` in the SoC DTS). Modem wake is via
  the remoteproc/AOSS path, unproven.

### Charge-pump watchdog + wake IRQ fix

The bq25980 driver's watchdog write was broken three
ways, provable from the code alone: the timer index was
written unshifted through `GENMASK(4,3)` (always landing
as field 0), the disable bit `BIT(2)` sat outside that
mask so "0 disables" (the binding contract) was never
written, and on my BQ25970 the whole register is wrong —
vendor `bq25970_reg.h` puts the watchdog in REG_0B,
timer field bits[1:0] (0.5/1/5/30 s), disable bit 2,
while the driver wrote 0x10, a fault-status register on
this chip. Nothing pets the watchdog, and the vendor
driver disables it outright
(`bq2597x_enable_wdt(bq, false)`), so an unconfigured
POR watchdog expiring during a long suspend was a real
risk to the clamped charge limits. Fix: per-chip
watchdog register/mask/disable-bit/timer table in
`chip_info`, shifted field write with the disable bit
inside the update mask, default still disabled. The
alert IRQ also had no wakeup marking, unlike the SMB2
main charger; it now gets `devm_device_init_wakeup` +
`devm_pm_set_wake_irq`. Known tension left alone: the
DTS says level-low, the driver requests falling-edge,
and the handler clears no flags — level would storm.
Edge wake through PDC is unproven, same class as Wi-Fi.
`bq25980_charger.o` rebuilt clean and the wake-irq
symbol verified in the object;
`patches/bq25980-watchdog-wakeirq.patch` carries the
delta and was apply-verified against the pre-fix file.

Verdict, plainly: the machinery and most drivers are in
better shape than feared — panel, touch, amps, camera
and the PMIC wakeup sources all have real paths. The
charge pumps had a genuine silent defect and now match
the vendor's own watchdog policy. Wi-Fi/Bluetooth wake
and fingerprint wake do not exist yet, and none of this
is deep sleep proven: that is still an overnight drain
number on my unit, which no audit can substitute for.
