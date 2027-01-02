#!/bin/sh
# kernel-extract.sh -- sweet2 (Xiaomi 2209116AG) device file extraction
#
# WARNING / تحذير: the files this script collects are PROPRIETARY vendor
# files. They stay LOCAL only. Do NOT publish them, do NOT upload them to
# GitHub, do NOT share them publicly. Send the resulting tar.gz only to
# the person who asked for it, through a private channel.
#
# What it does:
#   - READ-ONLY on the device: it only reads vendor/firmware files.
#   - NEVER reads persist / EFS / modemst content (hard denylist below).
#   - NEVER writes any partition. The only writes are:
#       /sdcard/kernel-extract/          (copied files + inventory)
#       /sdcard/kernel-extract.tar.gz    (the one file to send back)
#   - Continues on error: a missing file is recorded, never fatal.
#   - Skips fs1815.fsm (amp firmware already collected earlier).
#   - Collects NO serial / MAC / IMEI: only a short allowlist of safe
#     properties is dumped, never a full getprop.
#
# How to run (root Termux):
#   su
#   sh /sdcard/kernel-extract.sh
#
# Test overrides (used only for the offline mock test, not on device):
#   SRC_ROOT=/path/to/fake/root OUT=/path/to/out sh kernel-extract.sh
#   TAR_OUT=/path/to/file.tar.gz   (default: $OUT.tar.gz when OUT is
#                                   overridden, else /sdcard/...)
#
# POSIX sh. Assumes root (su) so vendor/firmware paths are readable.

set -u
umask 077

SRC_ROOT=${SRC_ROOT:-}
OUT=${OUT:-/sdcard/kernel-extract}
if [ -z "${TAR_OUT:-}" ]; then
    if [ "$OUT" = "/sdcard/kernel-extract" ]; then
        TAR_OUT=/sdcard/kernel-extract.tar.gz
    else
        TAR_OUT=$OUT.tar.gz
    fi
fi

# --- safety guards on output paths -------------------------------------
case $OUT in
    ""|"/"|"/sdcard"|"/vendor"|"/vendor/"*|"/system"|"/system/"*|\
    "/odm"|"/odm/"*|"/firmware"|"/firmware/"*|"/persist"|"/persist/"*)
        echo "REFUSING: unsafe OUT=$OUT" >&2
        exit 1
        ;;
esac
case $TAR_OUT in
    ""|"/"|"/dev/"*)
        echo "REFUSING: unsafe TAR_OUT=$TAR_OUT" >&2
        exit 1
        ;;
esac

# Single-file size cap: protects against accidentally copying a huge
# modem/remoteproc image. Anything bigger is listed, not copied.
MAX_COPY_BYTES=${MAX_COPY_BYTES:-104857600}

mkdir -p "$OUT" || { echo "cannot create $OUT" >&2; exit 1; }
INV=$OUT/inventory.txt
WORK=$OUT/.work
mkdir -p "$WORK" || exit 1
: > "$INV"

inv() { printf '%s\n' "$*" >> "$INV"; }
say() { printf '%s\n' "$*"; }

group() {
    say ""
    say "== [$1] $2"
    inv ""
    inv "== [$1] $2"
}

note() {
    say "  note: $*"
    inv "NOTE $*"
}

file_size() {
    # wc -c works everywhere (toybox, Termux, desktop); stat flags differ.
    wc -c < "$1" 2>/dev/null | tr -d ' '
}

file_sha() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" 2>/dev/null | cut -d' ' -f1
    elif command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$1" 2>/dev/null | cut -d' ' -f1
    else
        printf 'no-sha256-tool'
    fi
}

# Hard denylist: persist/EFS/modemst content is NEVER read or copied,
# even if a search pattern happens to reach it.
is_forbidden() {
    case $1 in
        *"/persist/"*|*"/persist"|*modemst*|*"/efs/"*|*"/efs"|\
        *"/mnt/vendor/persist"*|*"/data/vendor/persist"*|\
        *"nvram"*|*"/sec_efs"*|*"/carrier/"*)
            return 0 ;;
        *)
            return 1 ;;
    esac
}

# copy_one GROUP SRC_PATH   (SRC_PATH includes SRC_ROOT prefix)
copy_one() {
    _grp=$1
    _src=$2
    _base=${_src##*/}
    if [ "$_base" = "fs1815.fsm" ]; then
        inv "SKIPPED $_grp $_src reason=fs1815.fsm already collected earlier"
        say "  skip (already have): $_src"
        return 0
    fi
    if is_forbidden "$_src"; then
        inv "SKIPPED $_grp $_src reason=forbidden persist/EFS/modemst area"
        say "  skip (forbidden area): $_src"
        return 0
    fi
    if [ ! -f "$_src" ]; then
        inv "MISSING $_grp $_src"
        return 0
    fi
    _size=$(file_size "$_src")
    case $_size in ''|*[!0-9]*) _size=0 ;; esac
    if [ "$_size" -gt "$MAX_COPY_BYTES" ]; then
        inv "SKIPPED $_grp $_src size=$_size reason=over size cap, list-only"
        say "  skip (too large, $_size bytes): $_src"
        return 0
    fi
    # Destination preserves the relative path under the group directory:
    #   /vendor/lib64/camera/x.so -> $OUT/camera/vendor/lib64/camera/x.so
    _rel=${_src#"$SRC_ROOT"}
    _rel=${_rel#/}
    # Same file can match two patterns (e.g. fingerprint.*.so and
    # *fingerprint*.so): copy it once per group, note the duplicate.
    if [ -f "$WORK/seen" ] && grep -F -x -q "$_grp/$_rel" "$WORK/seen" 2>/dev/null; then
        inv "DUPLICATE $_grp $_rel reason=already copied by an earlier pattern"
        return 0
    fi
    printf '%s\n' "$_grp/$_rel" >> "$WORK/seen"
    _dst=$OUT/$_grp/$_rel
    _dstdir=${_dst%/*}
    mkdir -p "$_dstdir" 2>/dev/null
    if cp "$_src" "$_dst" 2>/dev/null; then
        _sha=$(file_sha "$_dst")
        inv "COPIED $_grp $_rel size=$_size sha256=$_sha"
        say "  copied: $_rel ($_size bytes)"
    else
        inv "FAILED $_grp $_src reason=cp failed (permission?)"
        say "  FAILED to copy: $_src"
    fi
}

# copy_pattern GROUP MAXDEPTH PATTERN DIR [DIR...]
# Searches each DIR (device paths, SRC_ROOT is prepended) for files whose
# name matches PATTERN (shell glob). Records MISSING once if no DIR yields
# a match. Missing directories are tolerated.
copy_pattern() {
    _grp=$1; _depth=$2; _pat=$3; shift 3
    _list=$WORK/list.$$
    : > "$_list"
    # PATTERN may hold alternatives separated by | (either name order,
    # e.g. *s5khm2*sensormodule*|*sensormodule*s5khm2*); MISSING is
    # recorded only when no alternative matches anywhere.
    _rest=$_pat
    while :; do
        case $_rest in
            *"|"*) _one=${_rest%%|*}; _rest=${_rest#*|} ;;
            *) _one=$_rest; _rest= ;;
        esac
        for _dir in "$@"; do
            if [ -d "$SRC_ROOT$_dir" ]; then
                find "$SRC_ROOT$_dir" -maxdepth "$_depth" -type f \
                    -name "$_one" 2>/dev/null >> "$_list"
            fi
        done
        [ -n "$_rest" ] || break
    done
    if [ ! -s "$_list" ]; then
        inv "MISSING $_grp pattern=$_pat dirs=$*"
        say "  missing: $_pat (in $*)"
        rm -f "$_list"
        return 0
    fi
    sort -u "$_list" > "$_list.sorted" 2>/dev/null && mv "$_list.sorted" "$_list"
    while IFS= read -r _f; do
        [ -n "$_f" ] && copy_one "$_grp" "$_f"
    done < "$_list"
    rm -f "$_list"
}

# list_pattern GROUP MAXDEPTH PATTERN DIR [DIR...]
# Like copy_pattern but list-only: names + sizes into inventory, no copy.
list_pattern() {
    _grp=$1; _depth=$2; _pat=$3; shift 3
    _list=$WORK/list.$$
    : > "$_list"
    # PATTERN may hold alternatives separated by | (either name order,
    # e.g. *s5khm2*sensormodule*|*sensormodule*s5khm2*); MISSING is
    # recorded only when no alternative matches anywhere.
    _rest=$_pat
    while :; do
        case $_rest in
            *"|"*) _one=${_rest%%|*}; _rest=${_rest#*|} ;;
            *) _one=$_rest; _rest= ;;
        esac
        for _dir in "$@"; do
            if [ -d "$SRC_ROOT$_dir" ]; then
                find "$SRC_ROOT$_dir" -maxdepth "$_depth" -type f \
                    -name "$_one" 2>/dev/null >> "$_list"
            fi
        done
        [ -n "$_rest" ] || break
    done
    if [ ! -s "$_list" ]; then
        inv "MISSING-LIST $_grp pattern=$_pat dirs=$*"
        say "  missing (list): $_pat (in $*)"
        rm -f "$_list"
        return 0
    fi
    sort -u "$_list" > "$_list.sorted" 2>/dev/null && mv "$_list.sorted" "$_list"
    while IFS= read -r _f; do
        [ -n "$_f" ] || continue
        _rel=${_f#"$SRC_ROOT"}; _rel=${_rel#/}
        inv "LIST $_grp $_rel size=$(file_size "$_f")"
    done < "$_list"
    say "  listed: $_pat"
    rm -f "$_list"
}

# list_dir GROUP DIR -- names+sizes of top-level files, list-only.
list_dir() {
    _grp=$1; _dir=$2
    if [ ! -d "$SRC_ROOT$_dir" ]; then
        inv "MISSING-LIST $_grp dir=$_dir"
        say "  missing dir (list): $_dir"
        return 0
    fi
    _n=0
    for _f in "$SRC_ROOT$_dir"/*; do
        [ -f "$_f" ] || continue
        _rel=${_f#"$SRC_ROOT"}; _rel=${_rel#/}
        inv "LIST $_grp $_rel size=$(file_size "$_f")"
        _n=$((_n + 1))
    done
    inv "LIST-COUNT $_grp $_dir files=$_n"
    say "  listed dir: $_dir ($_n files)"
}

# ---------------------------------------------------------------- header
say "kernel-extract: sweet2 device file extraction (read-only sources)"
say "WARNING: proprietary files, LOCAL only, do not publish or share publicly."
inv "kernel-extract inventory -- sweet2 (Xiaomi 2209116AG)"
inv "WARNING: proprietary vendor files, LOCAL only, do not publish/share publicly."
inv "Sources are read-only. persist/EFS/modemst never read. No partition written."
inv "No serial/MAC/IMEI collected. fs1815.fsm skipped (already collected)."
if [ -n "$SRC_ROOT" ]; then
    inv "SRC_ROOT override in use: $SRC_ROOT (mock/test mode)"
    note "SRC_ROOT override in use (mock/test mode): $SRC_ROOT"
fi

FW_DIRS="/vendor/firmware /firmware/image /odm/firmware /vendor/firmware_mnt/image"
CAM_DIRS="/vendor/lib64/camera /vendor/lib/camera /odm/lib64/camera /odm/lib/camera"
HW_DIRS="/vendor/lib64/hw /vendor/lib/hw /odm/lib64/hw /odm/lib/hw"

# ------------------------------------------------------------ 1. camera
group camera "sensor modules + tuning (list-only for the rest)"
for _s in s5khm2 ov16a1q s5k4h7 ov02b1b gc02m1; do
    # shellcheck disable=SC2086
    copy_pattern camera 2 "*${_s}*sensormodule*|*sensormodule*${_s}*" $CAM_DIRS
    # shellcheck disable=SC2086
    copy_pattern camera 2 "*${_s}*tuning*|*tuning*${_s}*" $CAM_DIRS
    # shellcheck disable=SC2086
    copy_pattern camera 2 "com.qti.sensor.${_s}*.so" $CAM_DIRS /vendor/lib64 /vendor/lib
done
# shellcheck disable=SC2086
copy_pattern camera 2 "com.qti.sensor.*.so" $CAM_DIRS
# Everything else in the camera dirs: names+sizes only (size sanity).
for _d in $CAM_DIRS; do list_dir camera "$_d"; done
list_pattern camera 1 "libcamx*" /vendor/lib64 /vendor/lib

# ------------------------------------------------------------- 2. audio
group audio "mixer / policy / platform / ACDB / sound trigger / effects"
copy_pattern audio 2 "mixer_paths*.xml" /vendor/etc /odm/etc
copy_pattern audio 2 "audio_policy*.xml" /vendor/etc /odm/etc
copy_pattern audio 2 "audio_platform_info*.xml" /vendor/etc /odm/etc
copy_pattern audio 3 "*" /vendor/etc/acdbdata/Forte
list_dir audio /vendor/etc/acdbdata
copy_pattern audio 2 "sound_trigger*.xml" /vendor/etc /odm/etc
copy_pattern audio 2 "sound_trigger*.conf" /vendor/etc /odm/etc
copy_pattern audio 2 "audio_effects*.xml" /vendor/etc /vendor/etc/audio /odm/etc
copy_pattern audio 2 "audio_effects*.conf" /vendor/etc /vendor/etc/audio /odm/etc
note "fs1815.fsm (amp firmware) skipped on purpose: already collected earlier."

# ------------------------------------------------------- 3. fingerprint
group fingerprint "HAL + fpc libraries (list) + trusted-app sets (copy)"
# shellcheck disable=SC2086
copy_pattern fingerprint 1 "fingerprint.*.so" $HW_DIRS
# shellcheck disable=SC2086
copy_pattern fingerprint 1 "*fingerprint*.so" $HW_DIRS
list_pattern fingerprint 1 "libgf*" /vendor/lib64 /vendor/lib /odm/lib64
list_pattern fingerprint 1 "*fpc*.so" /vendor/lib64 /vendor/lib /odm/lib64
for _ta in fpcswt fpcswe fpctuc; do
    # Whole split set: .mdt + .b00 .b01 ... wherever it lives.
    # shellcheck disable=SC2086
    copy_pattern fingerprint 4 "${_ta}.*" $FW_DIRS /vendor/firmware_mnt
done

# -------------------------------------------------------------- 4. Wi-Fi
group wifi "board calibration file + WCNSS config"
# shellcheck disable=SC2086
copy_pattern wifi 4 "bd_k6agl.bin" $FW_DIRS /vendor/etc/wifi /firmware
list_pattern wifi 4 "bd_*.bin" /vendor/firmware /firmware/image
copy_pattern wifi 3 "WCNSS_qcom_cfg.ini" /vendor/etc/wifi /vendor/firmware /odm/etc/wifi
note "WCNSS_qcom_cfg.ini is served by an overlay on this device; copied as-is, exactly as found."
list_dir wifi /vendor/etc/wifi

# ---------------------------------------------------------------- 5. BT
group bluetooth "BT firmware pair only"
# shellcheck disable=SC2086
copy_pattern bluetooth 4 "apbtfw11.tlv" $FW_DIRS /firmware
# shellcheck disable=SC2086
copy_pattern bluetooth 4 "apnv11.bin" $FW_DIRS /firmware

# ------------------------------------------------------------ 6. sensors
group sensors "sensor config JSON + registry config + HAL list"
copy_pattern sensors 2 "*.json" /vendor/etc/sensors/config /odm/etc/sensors/config
copy_pattern sensors 2 "sns_reg_config*" /vendor/etc/sensors /odm/etc/sensors
note "sns_reg_config under persist is NOT read (persist is forbidden); only the vendor copy, if any, is taken."
# shellcheck disable=SC2086
list_pattern sensors 1 "*sensors*.so" $HW_DIRS
list_pattern sensors 1 "libsensor*" /vendor/lib64 /vendor/lib
list_dir sensors /vendor/etc/sensors

# ------------------------------------------------------------ 7. display
group display "calibration / QDCM xml + panel files"
copy_pattern display 2 "*qdcm*.xml" /vendor/etc /odm/etc
copy_pattern display 2 "*display*calib*" /vendor/etc /odm/etc
copy_pattern display 2 "*color*calib*" /vendor/etc /odm/etc
copy_pattern display 2 "*dsi*panel*.txt" /vendor/etc /odm/etc /vendor/firmware
list_pattern display 2 "*panel*" /vendor/etc /odm/etc
list_pattern display 2 "*qdcm*" /vendor/etc /odm/etc

# ----------------------------------------------------------- 8. vibrator
group vibrator "aw862xx haptics firmware + HAL list"
copy_pattern vibrator 4 "aw862*" /vendor/firmware /odm/firmware /firmware/image
copy_pattern vibrator 2 "*aw862*" /vendor/etc /odm/etc
# shellcheck disable=SC2086
list_pattern vibrator 1 "*vibrator*.so" $HW_DIRS

# ---------------------------------------------------------- 9. modem/RIL
group modem "RIL + modem firmware LIST-ONLY, IPA firmware set copied"
list_pattern modem 1 "libqcril*" /vendor/lib64 /vendor/lib
list_pattern modem 1 "*qcril*" /vendor/lib64 /vendor/lib
list_pattern modem 2 "*rild*" /vendor/bin /vendor/bin/hw
list_pattern modem 2 "modem*" /firmware/image /vendor/firmware
note "modem firmware is listed only (huge); nothing of it is copied."
# shellcheck disable=SC2086
copy_pattern modem 4 "ipa_fws.*" $FW_DIRS /firmware

# ------------------------------------------------------------- 10. vintf
group vintf "HAL manifests / compatibility matrices / init rc list"
copy_pattern vintf 3 "*.xml" /vendor/etc/vintf /odm/etc/vintf
list_dir vintf /vendor/etc/vintf
list_dir vintf /odm/etc/vintf
list_dir vintf /vendor/etc/init

# --------------------------------------------------- 11. firmware lists
group firmware "firmware + DSP directory lists, remoteproc sets list-only"
list_dir firmware /vendor/firmware
list_dir firmware /firmware/image
list_dir firmware /vendor/dsp/adsp
list_dir firmware /vendor/dsp/cdsp
for _rp in adsp cdsp modem venus wlanmdsp; do
    list_pattern firmware 3 "${_rp}.*" /vendor/firmware /firmware/image
done
note "remoteproc split sets (adsp/cdsp/modem/venus/wlanmdsp) are list-only: huge. Only small trusted-app sets were copied (fingerprint group)."

# ---------------------------------------------- 12. safe props + xml list
group props "allowlisted safe properties + /vendor/etc xml list"
inv "PROPS-BEGIN (allowlist only; no serial/MAC/IMEI, no full getprop)"
if command -v getprop >/dev/null 2>&1; then
    for _p in \
        ro.product.device ro.product.board ro.board.platform ro.hardware \
        ro.build.version.release ro.build.version.sdk \
        ro.vendor.build.version.release ro.vendor.build.version.sdk \
        ro.vendor.audio.sdk.fluencetype ro.audio.monitorRotation \
        vendor.audio.hal.output.suspend.supported \
        ro.surface_flinger.has_HDR_display \
        ro.surface_flinger.has_wide_color_display \
        vendor.display.enable_optimize_refresh \
        ro.vendor.touchpanel.pressure.scale \
        ro.boot.hardware.sku
    do
        _v=$(getprop "$_p" 2>/dev/null)
        inv "PROP $_p=$_v"
    done
else
    inv "PROP getprop unavailable on this system"
    say "  getprop unavailable, props skipped"
fi
inv "PROPS-END"
list_pattern props 1 "*.xml" /vendor/etc

# ------------------------------------------------------- manifest + tar
rm -rf "$WORK"

say ""
say "== manifest"
# SHA256SUMS over every copied payload file (relative paths).
# inventory.txt and SHA256SUMS themselves are excluded (self-reference).
(
    cd "$OUT" || exit 1
    find . -type f ! -name inventory.txt ! -name SHA256SUMS 2>/dev/null |
    sort |
    while IFS= read -r _f; do
        _h=$(file_sha "$_f")
        printf '%s  %s\n' "$_h" "${_f#./}"
    done
) > "$OUT/SHA256SUMS"
_manifest_lines=$(wc -l < "$OUT/SHA256SUMS" | tr -d ' ')
say "  SHA256SUMS: $_manifest_lines files"
inv "MANIFEST SHA256SUMS files=$_manifest_lines"

_copied=$(grep -c '^COPIED ' "$INV" 2>/dev/null || printf '0')
_missing=$(grep -c '^MISSING ' "$INV" 2>/dev/null || printf '0')
_listed=$(grep -c '^LIST ' "$INV" 2>/dev/null || printf '0')
_skipped=$(grep -c '^SKIPPED ' "$INV" 2>/dev/null || printf '0')
inv "SUMMARY copied=$_copied missing-patterns=$_missing listed=$_listed skipped=$_skipped"
say "  copied=$_copied missing-patterns=$_missing listed=$_listed skipped=$_skipped"

say ""
say "== tar"
_out_parent=${OUT%/*}
_out_base=${OUT##*/}
[ -n "$_out_parent" ] || _out_parent=/
if tar -czf "$TAR_OUT" -C "$_out_parent" "$_out_base" 2>/dev/null; then
    _tar_size=$(file_size "$TAR_OUT")
    _tar_sha=$(file_sha "$TAR_OUT")
    say "  tar created: $TAR_OUT"
    say "  size: $_tar_size bytes"
    say "  sha256: $_tar_sha"
else
    say "  FAILED to create $TAR_OUT -- send the folder $OUT instead"
    _tar_size=0
    _tar_sha=failed
fi

say ""
say "DONE. Send this ONE file back: $TAR_OUT"
say "WARNING: proprietary files, LOCAL only. Do not publish, do not upload"
say "to GitHub, do not share publicly. Private channel only."
exit 0
