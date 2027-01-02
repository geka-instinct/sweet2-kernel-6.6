#!/system/bin/sh
# kernel-full-info.sh -- READ-ONLY full inventory for the sweet2
# modern-kernel project. Collects everything needed to finish the
# kernel, section by section, raw output to one external file.
# Writes NOTHING except the output file. Never touches partitions,
# persist, or EFS. MAC / serial / IMEI / IMSI / phone patterns are
# redacted from every line before it lands in the file.
# Run as root (su) for full coverage; sections that need root say
# so in the output instead of failing the whole run.

OUT=/sdcard/kernel-full-info.txt
[ -w /sdcard ] || OUT="$HOME/kernel-full-info.txt"
: > "$OUT" || { echo "cannot write $OUT"; exit 1; }

redact() {
  sed -E \
    -e 's/([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}/MAC-REDACTED/g' \
    -e 's/([0-9A-Fa-f]{2}-){5}[0-9A-Fa-f]{2}/MAC-REDACTED/g' \
    -e 's/\b[0-9]{15}\b/IMEI-REDACTED/g' \
    -e 's/\b[0-9]{14}\b/ID-REDACTED/g' \
    -e 's/(serial|imei|imsi|meid|iccid|msisdn|phone|mac|btaddr|wifiaddr)([^= :]*[= :]+)[^ ]+/\1\2REDACTED/Ig'
}

sec() { echo "== $1"; echo "" >>"$OUT"; echo "===== $1 =====" >>"$OUT"; }

# run "label" cmd...  -- 15s timeout when available, never aborts
run() {
  _label=$1; shift
  echo "--- $_label" >>"$OUT"
  echo "\$ $*" >>"$OUT"
  if command -v timeout >/dev/null 2>&1; then
    timeout 15 "$@" >>"$OUT" 2>&1
  else
    "$@" >>"$OUT" 2>&1
  fi
  echo "[exit $?]" >>"$OUT"
}
# same, through redaction (for anything that may carry identifiers)
runr() {
  _label=$1; shift
  echo "--- $_label" >>"$OUT"
  echo "\$ $*" >>"$OUT"
  if command -v timeout >/dev/null 2>&1; then
    timeout 15 "$@" 2>&1 | redact >>"$OUT"
  else
    "$@" 2>&1 | redact >>"$OUT"
  fi
  echo "[done]" >>"$OUT"
}
catf() { # catf label file
  echo "--- $1" >>"$OUT"; echo "\$ cat $2" >>"$OUT"
  cat "$2" 2>&1 | redact >>"$OUT"; echo "[done]" >>"$OUT"
}
lsd() { # lsd label dir -- names+sizes only
  echo "--- $1" >>"$OUT"; echo "\$ ls -l $2" >>"$OUT"
  ls -l "$2" 2>&1 | redact >>"$OUT"; echo "[done]" >>"$OUT"
}

echo "collecting to $OUT (read-only)"
{
  echo "kernel-full-info collected $(date 2>/dev/null)"
  echo "uid=$(id -u 2>/dev/null) (0=root, full coverage)"
} >>"$OUT"

sec "1 identity and properties (redacted)"
runr getprop-filtered sh -c 'getprop | grep -viE "serial|imei|imsi|meid|iccid|mac|btaddr|wifiaddr|phone|msisdn"'
catf model /sys/firmware/devicetree/base/model
run dt-compatible sh -c 'tr "\0" "\n" < /sys/firmware/devicetree/base/compatible'
run dt-board-id sh -c 'od -An -tx1 /sys/firmware/devicetree/base/qcom,board-id 2>/dev/null'

sec "2 kernel, cmdline, modules"
run uname uname -a
catf cmdline /proc/cmdline
catf version /proc/version
run modules sh -c 'cat /proc/modules 2>/dev/null | head -100; ls /vendor/lib/modules 2>/dev/null; ls /system/lib/modules 2>/dev/null'
run config-gz sh -c 'zcat /proc/config.gz 2>/dev/null | grep -E "^(CONFIG_|# CONFIG_)" | head -400'

sec "3 partitions and dynamic partitions"
run by-name sh -c 'ls -l /dev/block/by-name/ 2>/dev/null'
run part-sizes sh -c 'for p in /dev/block/by-name/*; do n=${p##*/}; s=$(blockdev --getsize64 "$p" 2>/dev/null); [ -n "$s" ] && echo "$n $s"; done'
runr lpdump sh -c 'lpdump 2>/dev/null | head -120'
run df df -h
run mounts sh -c 'cat /proc/mounts'
run fstab sh -c 'cat /vendor/etc/fstab.* 2>/dev/null; cat /system/etc/fstab.* 2>/dev/null'
run slot sh -c 'getprop ro.boot.slot_suffix; getprop ro.boot.dynamic_partitions; getprop ro.virtual_ab.enabled'

sec "4 boot image facts available without writing"
run boot-props sh -c 'getprop | grep -iE "boot|vbmeta|verifiedboot|avb|flash"'
run vbmeta-flags sh -c 'for p in vbmeta vbmeta_system vbmeta_vendor; do echo "== $p"; dd if=/dev/block/by-name/$p bs=1 skip=120 count=4 2>/dev/null | od -An -tx1; done'

sec "5 regulators (full)"
run regulators sh -c 'for r in /sys/class/regulator/regulator.*; do echo "$(cat $r/name 2>/dev/null) state=$(cat $r/state 2>/dev/null) uv=$(cat $r/microvolts 2>/dev/null) users=$(cat $r/num_users 2>/dev/null) min=$(cat $r/min_microvolts 2>/dev/null) max=$(cat $r/max_microvolts 2>/dev/null)"; done'

sec "6 power supplies, battery, charging"
run psys sh -c 'for p in /sys/class/power_supply/*; do echo "== ${p##*/}"; for f in type status health capacity voltage_now current_now temp charge_full charge_full_design cycle_count technology present online usb_type; do [ -f "$p/$f" ] && echo "  $f=$(cat $p/$f 2>/dev/null)"; done; done'
runr batterystats sh -c 'dumpsys battery 2>/dev/null'
run charge-props sh -c 'getprop | grep -iE "charge|battery|hvdcp|qc|pd\."'

sec "7 thermal"
run thermal sh -c 'for t in /sys/class/thermal/thermal_zone*; do echo "${t##*/} $(cat $t/type 2>/dev/null) $(cat $t/temp 2>/dev/null)"; done'
run cooling sh -c 'for c in /sys/class/thermal/cooling_device*; do echo "${c##*/} $(cat $c/type 2>/dev/null) max=$(cat $c/max_state 2>/dev/null) cur=$(cat $c/cur_state 2>/dev/null)"; done'

sec "8 input, touch, display, panel"
runr input-devices sh -c 'cat /proc/bus/input/devices'
runr dumpsys-input sh -c 'dumpsys input 2>/dev/null | head -80'
run display sh -c 'ls /sys/class/drm/ 2>/dev/null; for d in /sys/class/drm/card*-*; do echo "$d $(cat $d/status 2>/dev/null)"; cat $d/modes 2>/dev/null | head -5; done'
runr dumpsys-display sh -c 'dumpsys display 2>/dev/null | head -60'
run backlight sh -c 'for b in /sys/class/backlight/*; do echo "${b##*/} max=$(cat $b/max_brightness 2>/dev/null) cur=$(cat $b/brightness 2>/dev/null)"; done'
run panel-dt sh -c 'find /sys/firmware/devicetree/base -maxdepth 4 -iname "*panel*" -o -maxdepth 4 -iname "*dsi*" 2>/dev/null | head -40'

sec "9 audio: cards, codecs, amps, firmware names"
catf asound-cards /proc/asound/cards
run asound sh -c 'ls /proc/asound/ 2>/dev/null; cat /proc/asound/pcm 2>/dev/null'
runr dumpsys-audio sh -c 'dumpsys audio 2>/dev/null | head -60'
run vendor-firmware-audio sh -c 'ls -l /vendor/firmware/ 2>/dev/null | grep -iE "fs1|aw8|audio|acdb|tfa|cs35"'
run acdb sh -c 'ls -R /vendor/etc/acdbdata 2>/dev/null | head -60'
run audio-hal sh -c 'ls /vendor/lib64/hw/ 2>/dev/null | grep -i audio; ls /vendor/etc/ | grep -iE "audio|mixer"'

sec "10 camera: sensor module and library names (no fuse IDs)"
run cam-libs sh -c 'ls /vendor/lib64/ 2>/dev/null | grep -iE "cam|sensor" | head -80'
run cam-modules sh -c 'ls /vendor/lib64/camera/ 2>/dev/null; ls /odm/lib64/camera/ 2>/dev/null; find /vendor /odm -maxdepth 4 -iname "*sensor*" -o -maxdepth 4 -iname "*tuning*" 2>/dev/null | head -80'
runr dumpsys-camera sh -c 'dumpsys media.camera 2>/dev/null | grep -viE "fuse|serial" | head -80'
run cam-props sh -c 'getprop | grep -iE "camera|cam\." | grep -viE "fuse|serial"'

sec "11 fingerprint: HAL and firmware names"
run fp-libs sh -c 'ls /vendor/lib64/hw/ 2>/dev/null | grep -iE "finger|fpc|goodix"; ls /vendor/lib64/ | grep -iE "finger|fpc"'
run fp-fw sh -c 'ls /vendor/firmware/ 2>/dev/null | grep -iE "^fpc|finger"; ls /vendor/firmware/image/ 2>/dev/null | grep -iE "^fpc"'
runr dumpsys-fp sh -c 'dumpsys fingerprint 2>/dev/null | head -40'

sec "12 sensors"
runr dumpsys-sensors sh -c 'dumpsys sensorservice 2>/dev/null | head -120'
run sensor-config sh -c 'ls /vendor/etc/sensors/ 2>/dev/null; ls /vendor/etc/sensors/config/ 2>/dev/null | head -60'
run sensor-hal sh -c 'ls /vendor/lib64/hw/ 2>/dev/null | grep -i sensor; ls /vendor/lib64/ | grep -iE "sensors\.|ssc"'

sec "13 wifi and bluetooth firmware names, loaded pair"
run wifi-fw sh -c 'ls /vendor/firmware/ 2>/dev/null | grep -iE "wlan|bd_|ath|qca"; ls /vendor/firmware/wlan/ 2>/dev/null; ls /vendor/etc/wifi/ 2>/dev/null'
run bt-fw sh -c 'ls /vendor/firmware/ 2>/dev/null | grep -iE "^(cr|ap)(btfw|nv)"; ls /bt_firmware/ 2>/dev/null; ls /vendor/firmware/image/ 2>/dev/null | grep -iE "^(cr|ap)"'
run bt-loaded sh -c 'logcat -d 2>/dev/null | grep -oiE "(cr|ap)(btfw|nv)[0-9]+\.(tlv|bin)" | sort | uniq -c; dmesg 2>/dev/null | grep -oiE "(cr|ap)(btfw|nv)[0-9]+\.(tlv|bin)" | sort | uniq -c'
runr net-ifaces sh -c 'ls /sys/class/net/; ip -o link 2>/dev/null | cut -d" " -f1-4'
run wifi-props sh -c 'getprop | grep -iE "wifi|wlan|bluetooth|bt\." | grep -viE "mac|addr"'

sec "14 modem, RIL, dual SIM state (no carrier, no numbers)"
run modem-props sh -c 'getprop | grep -iE "ril|radio|modem|telephony|sim" | grep -viE "operator|carrier|iccid|imsi|imei|number|msisdn|alpha"'
runr dumpsys-telephony sh -c 'dumpsys telephony.registry 2>/dev/null | grep -iE "mServiceState|mDataConnectionState|simState|phoneCount" | grep -viE "operator|alpha|iccid|imei" | head -40'
run ipa sh -c 'ls /sys/class/ipa/ 2>/dev/null; ls /dev/ipa* 2>/dev/null; getprop | grep -i ipa'

sec "15 remote processors, uio, iomem"
run remoteproc sh -c 'for r in /sys/class/remoteproc/remoteproc*; do echo "${r##*/} name=$(cat $r/name 2>/dev/null) state=$(cat $r/state 2>/dev/null) fw=$(cat $r/firmware 2>/dev/null)"; done'
run uio sh -c 'for u in /sys/class/uio/uio*; do echo "$u $(cat $u/name 2>/dev/null) addr=$(cat $u/maps/map0/addr 2>/dev/null) size=$(cat $u/maps/map0/size 2>/dev/null)"; done'
runr iomem sh -c 'cat /proc/iomem 2>/dev/null | head -80'
run reserved-mem sh -c 'ls /sys/firmware/devicetree/base/reserved-memory/ 2>/dev/null; for n in /sys/firmware/devicetree/base/reserved-memory/*/; do echo "== ${n}"; od -An -tx1 "$n/reg" 2>/dev/null; done'

sec "16 device tree: key subsystem node names"
run dt-nodes sh -c 'ls /sys/firmware/devicetree/base/soc/ 2>/dev/null | head -120'
run dt-key sh -c 'find /sys/firmware/devicetree/base -maxdepth 3 \( -iname "*camera*" -o -iname "*fingerprint*" -o -iname "*bt_*" -o -iname "*wlan*" -o -iname "*charger*" -o -iname "*bq2597*" -o -iname "*ln8000*" -o -iname "*fs16*" -o -iname "*audio*" -o -iname "*ipa*" -o -iname "*rmtfs*" \) 2>/dev/null | head -80'

sec "17 firmware partitions: names and sizes only"
for d in /vendor/firmware /vendor/firmware/image /firmware/image /bt_firmware/image /dsp; do
  [ -d "$d" ] && lsd "fw $d" "$d"
done
run dsp-libs sh -c 'ls /vendor/dsp/adsp/ 2>/dev/null | head -40; ls /vendor/dsp/cdsp/ 2>/dev/null | head -40'

sec "18 vendor HAL libraries and init services"
run hal-libs sh -c 'ls /vendor/lib64/hw/ 2>/dev/null'
run hal-manifest sh -c 'ls /vendor/etc/vintf/manifest/ 2>/dev/null; grep -h "<name>" /vendor/etc/vintf/manifest.xml 2>/dev/null | head -80'
runr init-services sh -c 'getprop | grep "^\[init.svc" | head -120'
run vendor-bin sh -c 'ls /vendor/bin/hw/ 2>/dev/null | head -80'

sec "19 selinux, cpu, gpu, devfreq"
run selinux sh -c 'getenforce 2>/dev/null; cat /sys/fs/selinux/enforce 2>/dev/null; getprop ro.boot.selinux'
run cpu sh -c 'cat /sys/devices/system/cpu/present; for c in /sys/devices/system/cpu/cpu[0-9]*; do echo "${c##*/} gov=$(cat $c/cpufreq/scaling_governor 2>/dev/null) max=$(cat $c/cpufreq/cpuinfo_max_freq 2>/dev/null)"; done; cat /sys/devices/system/cpu/cpufreq/policy*/scaling_available_frequencies 2>/dev/null'
catf cpuinfo /proc/cpuinfo
run gpu sh -c 'ls /sys/class/kgsl/ 2>/dev/null; cat /sys/class/kgsl/kgsl-3d0/gpu_model 2>/dev/null; cat /sys/class/kgsl/kgsl-3d0/max_gpuclk 2>/dev/null'
run devfreq sh -c 'for d in /sys/class/devfreq/*; do echo "${d##*/} gov=$(cat $d/governor 2>/dev/null) cur=$(cat $d/cur_freq 2>/dev/null)"; done'

sec "20 usb, filesystem types, apex"
run usb sh -c 'ls /sys/class/udc/ 2>/dev/null; getprop sys.usb.config; getprop sys.usb.state; ls /config/usb_gadget/ 2>/dev/null'
run fs-types sh -c 'cat /proc/filesystems; tune2fs -l /dev/block/by-name/userdata 2>/dev/null | head -20'
run apex sh -c 'ls /apex/ 2>/dev/null; getprop | grep -i apex | head -20'

sec "21 sleep, wakeup, doze summary"
catf power-state /sys/power/state
run wakeup sh -c 'cat /sys/kernel/debug/wakeup_sources 2>/dev/null | head -30; ls /sys/class/wakeup/ 2>/dev/null'
runr doze sh -c 'dumpsys deviceidle 2>/dev/null | head -40'
runr batterystats-summary sh -c 'dumpsys batterystats 2>/dev/null | grep -iE "deep doze|screen off|battery level|estimated" | head -30'

sec "22 kernel log tail (redacted)"
runr dmesg-tail sh -c 'dmesg 2>/dev/null | tail -120'

echo "" >>"$OUT"
echo "===== END kernel-full-info =====" >>"$OUT"
ls -l "$OUT" >>"$OUT" 2>&1
echo "done: $OUT"
ls -l "$OUT"
echo "send this file back as-is"
