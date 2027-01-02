#!/system/bin/sh
# sweet_k6a data gate: fail-closed modem start (2026-12-28).
# NOT device-proven. Started once by init after tqftpserv+rmtfs.
# Every check runs BEFORE the modem remoteproc is written; any
# failure leaves the modem off, stops the two daemons, and puts
# the reason in vendor.data.state. EFS (modemst1/modemst2/fsg/fsc)
# is served read-only by rmtfs -r and is never mounted here.
#
# Path overrides exist only so the logic can be mock-tested
# locally; on device every default below is used.

FW_DIR="${DATA_GATE_FW_DIR:-/vendor/firmware/qcom/sm7150/xiaomi/sweet_k6a}"
FW_REL="qcom/sm7150/xiaomi/sweet_k6a"
RPROC_DIR="${DATA_GATE_RPROC_DIR:-/sys/class/remoteproc}"
NET_DIR="${DATA_GATE_NET_DIR:-/sys/class/net}"
RMTFS_DEV="${DATA_GATE_RMTFS_DEV:-/dev/qcom_rmtfs_mem1}"
BLOCK_DIR="${DATA_GATE_BLOCK_DIR:-/dev/block/by-name}"
MOUNTS="${DATA_GATE_MOUNTS:-/proc/mounts}"
WAIT_SECS="${DATA_GATE_WAIT_SECS:-30}"

fail() {
    # $1 = short reason; modem has not been started on this path.
    setprop vendor.data.state "failed-$1"
    echo "data-gate: FAIL $1; modem not started" >&2
    setprop ctl.stop vendor.rmtfs
    setprop ctl.stop vendor.tqftpserv
    exit 1
}

# 1. Both daemons actually running (init start is asynchronous).
waited=0
while [ "$waited" -lt "$WAIT_SECS" ]; do
    if [ "$(getprop init.svc.vendor.tqftpserv)" = "running" ] &&
       [ "$(getprop init.svc.vendor.rmtfs)" = "running" ]; then
        break
    fi
    sleep 1
    waited=$((waited + 1))
done
[ "$(getprop init.svc.vendor.tqftpserv)" = "running" ] ||
    fail tqftpserv-not-running
[ "$(getprop init.svc.vendor.rmtfs)" = "running" ] ||
    fail rmtfs-not-running

# 2. Firmware images the DTS names must exist and be non-empty:
#    modem (MSS) and ipa_fws (split set joined at extraction).
[ -s "$FW_DIR/modem.mbn" ] || fail modem-firmware-missing
[ -s "$FW_DIR/ipa_fws.mbn" ] || fail ipa-firmware-missing

# 3. Measured rmtfs shared memory: client-id 1, 0xf4501000/3 MiB
#    in DTS; the char device is the runtime proof it probed.
[ -e "$RMTFS_DEV" ] || fail rmtfs-mem-missing

# 4. EFS partitions present by name and NOT mounted anywhere.
#    A mounted EFS means something else owns/writes it: refuse.
for part in modemst1 modemst2 fsg fsc; do
    [ -e "$BLOCK_DIR/$part" ] || fail "efs-$part-missing"
    if grep -q "by-name/$part " "$MOUNTS" 2>/dev/null; then
        fail "efs-$part-mounted"
    fi
done

# 5. Discover the modem remoteproc by firmware name, never by a
#    guessed index. Exactly one match, still offline: a modem
#    already running was started without this gate's guarantees.
modem_rproc=""
for d in "$RPROC_DIR"/remoteproc*; do
    [ -f "$d/firmware" ] || continue
    if [ "$(cat "$d/firmware")" = "$FW_REL/modem.mbn" ]; then
        [ -z "$modem_rproc" ] || fail modem-rproc-ambiguous
        modem_rproc="$d"
    fi
done
[ -n "$modem_rproc" ] || fail modem-rproc-not-found
[ "$(cat "$modem_rproc/state")" = "offline" ] ||
    fail modem-not-offline

# 6. Re-check daemons at the last moment, then start the modem.
[ "$(getprop init.svc.vendor.rmtfs)" = "running" ] ||
    fail rmtfs-died-before-modem
[ "$(getprop init.svc.vendor.tqftpserv)" = "running" ] ||
    fail tqftpserv-died-before-modem
setprop vendor.data.state modem-starting
echo start >"$modem_rproc/state" || fail modem-start-write

waited=0
while [ "$waited" -lt "$WAIT_SECS" ]; do
    [ "$(cat "$modem_rproc/state")" = "running" ] && break
    sleep 1
    waited=$((waited + 1))
done
if [ "$(cat "$modem_rproc/state")" != "running" ]; then
    # Modem was asked to start: do NOT stop rmtfs/tqftpserv under
    # it. Report degraded and leave the stack for inspection.
    setprop vendor.data.state degraded-modem-not-running
    echo "data-gate: modem did not reach running" >&2
    exit 1
fi

# 7. IPA is a kernel driver, not a service: its netdev appearing
#    is the observable. Absence is degraded, never "ready", and
#    RIL is still absent (dual-SIM DSDS HAL not built yet).
ipa_seen=""
for n in "$NET_DIR"/*ipa*; do
    [ -e "$n" ] && ipa_seen="$n"
done
if [ -z "$ipa_seen" ]; then
    setprop vendor.data.state degraded-modem-running-ipa-unseen
    echo "data-gate: modem running, no IPA netdev seen" >&2
    exit 1
fi
setprop vendor.data.state modem-running-ipa-present-ril-absent
echo "data-gate: modem running, IPA netdev $ipa_seen, RIL absent"
exit 0
