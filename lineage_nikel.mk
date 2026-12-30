#
# SPDX-License-Identifier: Apache-2.0
#

$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)
$(call inherit-product, vendor/lineage/config/common_full_phone.mk)

$(call inherit-product, device/xiaomi/nikel/device.mk)

ifeq ($(wildcard device/meizu/common/ims/ims.mk),)
  $(error nikel: sync device/meizu/common to provide MtkImsService)
endif
$(call inherit-product, device/meizu/common/ims/ims.mk)

DEVICE_PACKAGE_OVERLAYS += device/xiaomi/nikel/overlay

$(call inherit-product, $(SRC_TARGET_DIR)/product/product_launched_with_n_mr1.mk)

PRODUCT_DEVICE := nikel
PRODUCT_NAME := lineage_nikel
BOARD_VENDOR := xiaomi
PRODUCT_BRAND := Xiaomi
PRODUCT_MODEL := Redmi Note 4
PRODUCT_MANUFACTURER := Xiaomi
TARGET_VENDOR := xiaomi

PRODUCT_GMS_CLIENTID_BASE := android-xiaomi

PRODUCT_BUILD_PROP_OVERRIDES += \
    PRIVATE_BUILD_DESC="nikel-user 7.1.1 NMF26O V10.2.1.0.MBFCNXM release-keys"

BUILD_FINGERPRINT := "Xiaomi/nikel/nikel:7.1.1/NMF26O/V10.2.1.0.MBFCNXM:user/release-keys"
