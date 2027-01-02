# Product skeleton. Open HALs per davinci pattern; none built here yet.
PRODUCT_NAME := sweet_k6a_mainline
PRODUCT_DEVICE := sweet_k6a
PRODUCT_BRAND := Xiaomi
PRODUCT_MODEL := 2209116AG
# Graphics HAL skeleton (first in dependency order): packages are
# the sibling-pattern names; none built in this tree yet.
PRODUCT_PACKAGES += \
    android.hardware.graphics.allocator@4.0-service.minigbm \
    android.hardware.graphics.composer@2.4-service \
    libGLES_mesa
# Audio skeleton (second): tinyhal over mainline ASoC; package names
# follow the sibling pattern, none built in this tree yet.
PRODUCT_PACKAGES += \
    android.hardware.audio@7.1-impl \
    android.hardware.audio.service
# Sensors skeleton (third): mainline IIO + sensors HAL.
PRODUCT_PACKAGES += \
    android.hardware.sensors@2.1-service.multihal
# Data branch (2026-12-28): modem coprocessor daemons. Units and
# gated startup order are in rootdir/etc/init.sweet_k6a.rc +
# rootdir/bin/sweet-k6a-data-gate.sh. Package names follow the
# linux-msm projects; none built in this tree yet.
# NOT packages, by design: pd-mapper and qrtr-ns are in-kernel
# (CONFIG_QCOM_PD_MAPPER=y; QRTR name service net/qrtr/ns.c), and
# IPA is a kernel driver (CONFIG_QCOM_IPA=y) with split ipa_fws
# firmware, not a daemon. RIL/radio HAL is still absent: measured
# requirement is dual-SIM DSDS, two radio daemon instances.
PRODUCT_PACKAGES += \
    rmtfs \
    tqftpserv
# TODO packages: hexagonrpcd, radio HAL/RIL (DSDS).
# Firmware extracted from my own device only, never redistributed
# (see firmware-map.txt).
# Missing HAL packages: NOT added as PRODUCT_PACKAGES. Package names
# for camera/radio/wifi/bluetooth/gnss/keymaster/gatekeeper/power/
# health/usb/fingerprint must be read from the sibling tree at build
# time (stock versions measured, package names not). Stubs and audit:
# hal/README.md, manifest-skeleton.xml (unwired on purpose).
# Fingerprint HAL skeleton (fingerprint/): state machine + TEE
# transport design, host-tested; NOT packaged -- TA protocol and
# /dev/fpc_tee uapi unknown, kernel node disabled, props unmeasured.
# PRODUCT_PACKAGES += android.hardware.biometrics.fingerprint-service.sweet_k6a
