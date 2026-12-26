# SPDX-License-Identifier: Apache-2.0
DEVICE_PATH := device/tecno/kj7
KJ7_KERNEL_PATH := device/tecno/kj7-kernel

TARGET_ARCH := arm64
TARGET_ARCH_VARIANT := armv8-2a
TARGET_CPU_ABI := arm64-v8a
TARGET_CPU_ABI2 :=
TARGET_CPU_VARIANT := cortex-a76
TARGET_CPU_VARIANT_RUNTIME := cortex-a76

TARGET_BOARD_PLATFORM := mt6789
TARGET_BOOTLOADER_BOARD_NAME := TECNO-KJ7
TARGET_NO_BOOTLOADER := true
TARGET_OTA_ASSERT_DEVICE := TECNO-KJ7,TECNO_KJ7,KJ7,kj7
include $(DEVICE_PATH)/transsion-partitions.mk

AB_OTA_UPDATER := true
AB_OTA_PARTITIONS += \
    boot \
    dtbo \
    init_boot \
    lk \
    odm_dlkm \
    product \
    system \
    system_ext \
    vbmeta \
    vbmeta_system \
    vbmeta_vendor \
    vendor \
    vendor_boot \
    vendor_dlkm

TARGET_NO_KERNEL := false
TARGET_FORCE_PREBUILT_KERNEL := true
TARGET_PREBUILT_KERNEL := $(KJ7_KERNEL_PATH)/kernel
TARGET_PREBUILT_KERNEL_HEADERS := $(KJ7_KERNEL_PATH)/kernel-headers.tar.gz
BOARD_BOOT_HEADER_VERSION := 4
BOARD_USES_GENERIC_KERNEL_IMAGE := true
BOARD_RAMDISK_USE_LZ4 := true
BOARD_KERNEL_PAGESIZE := 4096
# The header stores absolute addresses. Base zero reproduces the stock values.
BOARD_KERNEL_BASE := 0x00000000
BOARD_KERNEL_CMDLINE := bootopt=64S3,32N2,64N2
BOARD_MKBOOTIMG_ARGS := \
    --header_version $(BOARD_BOOT_HEADER_VERSION) \
    --kernel_offset 0x40000000 \
    --ramdisk_offset 0x66f00000 \
    --tags_offset 0x47c80000 \
    --dtb_offset 0x47c80000
BOARD_INIT_BOOT_HEADER_VERSION := $(BOARD_BOOT_HEADER_VERSION)
BOARD_MKBOOTIMG_INIT_ARGS := --header_version $(BOARD_INIT_BOOT_HEADER_VERSION)
BOARD_INCLUDE_DTB_IN_BOOTIMG := true
BOARD_PREBUILT_DTBIMAGE_DIR := $(KJ7_KERNEL_PATH)/dtb
BOARD_PREBUILT_DTBOIMAGE := $(KJ7_KERNEL_PATH)/dtbo.img

include $(KJ7_KERNEL_PATH)/modules.mk

BOARD_BOOTIMAGE_PARTITION_SIZE := 67108864
BOARD_INIT_BOOT_IMAGE_PARTITION_SIZE := 8388608
BOARD_VENDOR_BOOTIMAGE_PARTITION_SIZE := 67108864
BOARD_DTBOIMG_PARTITION_SIZE := 8388608
BOARD_FLASH_BLOCK_SIZE := 262144
BOARD_SUPER_PARTITION_SIZE := 8870707200
# Keep the LP group name for Virtual A/B. Stock max is 8868610048 bytes;
# the build reserves 4194304 bytes (4 MiB) from physical super.
BOARD_SUPER_PARTITION_GROUPS := main
BOARD_TRANSSION_DYNAMIC_PARTITIONS_SIZE := 8866512896
BOARD_MAIN_SIZE := $(BOARD_TRANSSION_DYNAMIC_PARTITIONS_SIZE)
BOARD_MAIN_PARTITION_LIST := system system_ext product vendor vendor_dlkm odm_dlkm

ifeq ($(WITH_GMS),true)
TARGET_RO_FILE_SYSTEM_TYPE := erofs
else
TARGET_RO_FILE_SYSTEM_TYPE := ext4
endif

BOARD_SYSTEMIMAGE_FILE_SYSTEM_TYPE := $(TARGET_RO_FILE_SYSTEM_TYPE)
BOARD_SYSTEM_EXTIMAGE_FILE_SYSTEM_TYPE := $(TARGET_RO_FILE_SYSTEM_TYPE)
BOARD_PRODUCTIMAGE_FILE_SYSTEM_TYPE := $(TARGET_RO_FILE_SYSTEM_TYPE)
BOARD_VENDORIMAGE_FILE_SYSTEM_TYPE := $(TARGET_RO_FILE_SYSTEM_TYPE)
BOARD_VENDOR_DLKMIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_ODM_DLKMIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_USERDATAIMAGE_FILE_SYSTEM_TYPE := f2fs
TARGET_USERIMAGES_USE_EXT4 := true
TARGET_USERIMAGES_USE_F2FS := true
-include vendor/lineage/config/BoardConfigReservedSize.mk
TARGET_COPY_OUT_VENDOR := vendor
TARGET_COPY_OUT_PRODUCT := product
TARGET_COPY_OUT_SYSTEM_EXT := system_ext
TARGET_COPY_OUT_VENDOR_DLKM := vendor_dlkm
TARGET_COPY_OUT_ODM_DLKM := odm_dlkm
BOARD_USES_METADATA_PARTITION := true

BOARD_MOVE_RECOVERY_RESOURCES_TO_VENDOR_BOOT := true
BOARD_MOVE_GSI_AVB_KEYS_TO_VENDOR_BOOT := true
TARGET_RECOVERY_FSTAB := $(DEVICE_PATH)/rootdir/etc/recovery.fstab
TARGET_RECOVERY_PIXEL_FORMAT := RGBX_8888

# prebuilt-images/lk.img carries Fenrir (Verified Boot green/locked state while
# keeping physical seccfg unlocked) + Tachikoma + lk-init-boot, paired with
# vbmeta --flags 3 so custom/release builds pass without enforcing AVB dm-verity.
KJ7_AVB_KEY ?= external/avb/test/data/testkey_rsa2048.pem
BOARD_AVB_ENABLE := true
BOARD_AVB_ALGORITHM := SHA256_RSA2048
BOARD_AVB_KEY_PATH := $(KJ7_AVB_KEY)
BOARD_AVB_ROLLBACK_INDEX := 4
BOARD_AVB_MAKE_VBMETA_IMAGE_ARGS += --flags 3
BOARD_AVB_BOOT_KEY_PATH := $(KJ7_AVB_KEY)
BOARD_AVB_BOOT_ALGORITHM := SHA256_RSA2048
BOARD_AVB_BOOT_ROLLBACK_INDEX := 4
BOARD_AVB_BOOT_ROLLBACK_INDEX_LOCATION := 3
BOARD_AVB_VBMETA_SYSTEM := system
BOARD_AVB_VBMETA_SYSTEM_KEY_PATH := $(KJ7_AVB_KEY)
BOARD_AVB_VBMETA_SYSTEM_ALGORITHM := SHA256_RSA2048
BOARD_AVB_VBMETA_SYSTEM_ROLLBACK_INDEX := 4
BOARD_AVB_VBMETA_SYSTEM_ROLLBACK_INDEX_LOCATION := 2
BOARD_AVB_VBMETA_VENDOR := vendor
BOARD_AVB_VBMETA_VENDOR_KEY_PATH := $(KJ7_AVB_KEY)
BOARD_AVB_VBMETA_VENDOR_ALGORITHM := SHA256_RSA2048
BOARD_AVB_VBMETA_VENDOR_ROLLBACK_INDEX := 4
BOARD_AVB_VBMETA_VENDOR_ROLLBACK_INDEX_LOCATION := 4

VENDOR_SECURITY_PATCH := 2025-04-05
BOARD_SHIPPING_API_LEVEL := 31
TARGET_VENDOR_PROP += $(DEVICE_PATH)/vendor.prop
TARGET_PRODUCT_PROP += $(DEVICE_PATH)/product.prop

DEVICE_MANIFEST_FILE := \
    $(DEVICE_PATH)/vintf/manifest.xml \
    $(sort $(wildcard $(DEVICE_PATH)/vintf/manifest/*.xml))
DEVICE_MATRIX_FILE := $(DEVICE_PATH)/vintf/compatibility_matrix.xml
DEVICE_FRAMEWORK_COMPATIBILITY_MATRIX_FILE := \
    hardware/mediatek/vintf/mediatek_framework_compatibility_matrix.xml \
    hardware/mediatek/vintf/mediatek_framework_compatibility_matrix_aidl.xml \
    $(DEVICE_PATH)/vintf/framework_compatibility_matrix.xml

# Power
$(call soong_config_set,power_libperfmgr,mode_extension_lib,//device/tecno/kj7/power:libperfmgr-ext-tecno_kj7)

# Health / Charging Control
$(call soong_config_set,lineage_health,charging_control_charging_path,/sys/devices/platform/charger/bypass_charger)
$(call soong_config_set,lineage_health,charging_control_charging_enabled,0)
$(call soong_config_set,lineage_health,charging_control_charging_disabled,1)

# SELinux
include device/mediatek/sepolicy_vndr/SEPolicy.mk
BOARD_VENDOR_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/vendor
SYSTEM_EXT_PRIVATE_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/private

# Wi-Fi
BOARD_WLAN_DEVICE := MediaTek
WPA_SUPPLICANT_VERSION := VER_0_8_X
BOARD_WPA_SUPPLICANT_DRIVER := NL80211
BOARD_HOSTAPD_DRIVER := NL80211
WIFI_DRIVER_FW_PATH_PARAM := "/dev/wmtWifi"
WIFI_DRIVER_FW_PATH_STA := "STA"
WIFI_DRIVER_FW_PATH_AP := "AP"
WIFI_DRIVER_FW_PATH_P2P := "P2P"
WIFI_DRIVER_STATE_CTRL_PARAM := "/dev/wmtWifi"
WIFI_DRIVER_STATE_ON := "1"
WIFI_DRIVER_STATE_OFF := "0"

# Stock KJ7 firmware reserves ap1 for a concurrent SoftAP interface. The
# bundled MTK gen4m driver exposes AP/DBDC support; make the Android 17 AIDL
# Wi-Fi HAL advertise the vendor's STA + AP mode as well as STA + P2P.
WIFI_HAL_INTERFACE_COMBINATIONS := {{{STA}, 1}, {{AP}, 1}}, {{{STA}, 1}, {{P2P}, 1}}

WIFI_HIDL_UNIFIED_SUPPLICANT_SERVICE_RC_ENTRY := true

include vendor/tecno/kj7/BoardConfigVendor.mk
-include vendor/tecno/leicacamera/BoardConfig.mk
