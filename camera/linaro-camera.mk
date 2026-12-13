#
# Open Linaro camera HAL (hardware/samsung_slsi-linaro/camera/N23).
#
# Inherit this from the device.mk of a device whose sensors are listed in
# camera/BoardConfigCamera.mk and whose vendor tree no longer carries
# Samsung's libexynoscamera3 and camera.exynos98x5.
#

TARGET_USES_LINARO_CAMERA := true

PRODUCT_PACKAGES += \
    camera.linaro

PRODUCT_SOONG_NAMESPACES += \
    hardware/samsung_slsi-linaro/camera/N23
