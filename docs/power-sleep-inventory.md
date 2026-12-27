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
