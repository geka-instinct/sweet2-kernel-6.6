#!/bin/sh
# Charge-pump policy for sweet_k6a (BQ2597x master+slave).
# Standard power-supply properties only. Conservative first
# enablement: pumps engage only on a negotiated high-voltage
# source, in a safe temperature/capacity window, and drop out
# immediately on any fault. Limits themselves live in the
# driver/DTS (2 A bus / 4 A battery defaults, verified).
# PSY_ROOT is overridable for mock testing.
PSY_ROOT="${PSY_ROOT:-/sys/class/power_supply}"
read_prop() { cat "$PSY_ROOT/$1/$2" 2>/dev/null; }

decide() {
    online=$(read_prop usb online)
    vbus_uv=$(read_prop usb voltage_now)
    capacity=$(read_prop battery capacity)
    temp_decic=$(read_prop battery temp)
    health=$(read_prop battery health)
    status=$(read_prop battery status)
    # Defaults that fail closed when a property is missing.
    [ "$online" = "1" ] || { echo off:no-source; return; }
    [ "$status" = "Charging" ] || { echo off:not-charging; return; }
    [ "$health" = "Good" ] || { echo off:health; return; }
    case "$vbus_uv" in ''|*[!0-9]*) echo off:vbus-unknown; return;; esac
    # Negotiated QC/PD high voltage only (>= 8.5 V); a plain
    # 5 V source never engages the pumps.
    [ "$vbus_uv" -ge 8500000 ] || { echo off:low-voltage; return; }
    case "$capacity" in ''|*[!0-9]*) echo off:capacity-unknown; return;; esac
    # Taper zone stays on the main charger.
    [ "$capacity" -lt 80 ] || { echo off:taper; return; }
    case "$temp_decic" in ''|*[!0-9-]*) echo off:temp-unknown; return;; esac
    # 15.0..40.0 C engage window.
    [ "$temp_decic" -ge 150 ] && [ "$temp_decic" -le 400 ] || { echo off:temp; return; }
    echo on
}
decide
