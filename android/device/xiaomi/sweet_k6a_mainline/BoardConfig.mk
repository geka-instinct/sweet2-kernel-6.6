# sweet_k6a (Redmi Note 12 Pro 4G, 2209116AG) mainline device skeleton.
# Mirrors davinci_mainline pattern (LineageOS mi7150-mainline). Values
# marked measured come from my own unit; TODO = not yet sourced.
TARGET_ARCH := arm64
TARGET_ARCH_VARIANT := armv8-a
TARGET_CPU_ABI := arm64-v8a
# measured: A-only, no vendor_boot, boot 128 MiB, dtbo 32 MiB
BOARD_BOOTIMAGE_PARTITION_SIZE := 134217728
BOARD_DTBOIMG_PARTITION_SIZE := 33554432
BOARD_BOOT_HEADER_VERSION := 2
BOARD_KERNEL_PAGESIZE := 4096
# measured os_version field: Android 17.0.0 patch 2026-11 (570425771)
BOARD_KERNEL_CMDLINE := console=tty0 loglevel=7 ignore_loglevel panic=10
# stock serial console NOT adopted: debug UART in SPI mode, panel fbcon only
BOARD_KERNEL_CMDLINE += androidboot.hardware=qcom androidboot.selinux=permissive
# SELinux permissive + suspend off = sibling pattern, experimental only
TARGET_NO_BOOTLOADER := true
# measured 2026-12-27 (lpdump): dynamic partitions, group
# qti_dynamic_partitions, all readonly ext4 logical partitions
BOARD_SUPER_PARTITION_SIZE := 9126805504
BOARD_SUPER_PARTITION_GROUPS := qti_dynamic_partitions
BOARD_QTI_DYNAMIC_PARTITIONS_SIZE := 9122611200
BOARD_QTI_DYNAMIC_PARTITIONS_PARTITION_LIST := system vendor product odm system_ext
# measured logical sizes: system 1184624640 vendor 1088413696
# product 2571268096 odm 1851392 system_ext 1078075392
# TODO: vendor blobs list from own extraction.
