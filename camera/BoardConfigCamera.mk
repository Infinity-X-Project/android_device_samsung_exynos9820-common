#
# Camera HAL configuration.
#
# The devices that inherit camera/linaro-camera.mk use the open Linaro N23 HAL
# from hardware/samsung_slsi-linaro/camera, built as camera.linaro, and the
# sensor, rotation and lens data below. The other devices keep Samsung's closed
# libexynoscamera3 and camera.exynos9820 from their vendor tree until they are
# ported.
#
# Kernel/HAL ABI: the HAL's camera2_shot_ext layout (core/src/9xxx/
# fimc-is-metadata_exynos9820.h) is asserted against the kernel's
# fimc-is-metadata.h at compile time. The F62 has a different kernel layout
# (+24 bytes, a stripe field, renumbered enums) that the HAL selects with
# use_camera_exynos9820_f62_meta; its struct sizes and enum values were checked
# against the kernel's fimc-is2-f62 header.
#

ifeq ($(TARGET_USES_LINARO_CAMERA),true)

# Slots (HAL name -> kernel sensor id/flite node):
#   back      -> rear   (id 0, SS0)    front   -> front (id 1, SS1)
#   back_1    -> rear2  (id 2, SS2)    back_2  -> rear3 (id 4, SS4)
#   front_1   -> front2 (id 3, SS3)    back_4  -> ToF  (id 3, SS3)
#   front_3   -> front ToF (id 5, SS5)
$(call soong_config_set,exynos_camera,target_soc_base,exynos9820)
$(call soong_config_set_bool,exynos_camera,use_camera_exynos9820_meta,true)
$(call soong_config_set,exynos_camera,back_camera_sensor,SENSOR_NAME_SAK2L4)
$(call soong_config_set,exynos_camera,front_camera_sensor,SENSOR_NAME_S5K3J1)
$(call soong_config_set,exynos_camera,back_2_camera_sensor,SENSOR_NAME_S5K3P9)
$(call soong_config_set,exynos_camera,back_camera_rotation,90)
$(call soong_config_set,exynos_camera,front_camera_rotation,270)
$(call soong_config_set,exynos_camera,secure_camera_rotation,270)

# The plugin framework (libexynoscamera_plugin) is built from the HAL's own
# tree. Its headers are required by the core HAL even when no plugin is used.
$(call soong_config_set_bool,exynos_camera,uses_slsi_plugin,true)

# Lens data: the S10 family reports different optics than the Note10
ifneq ($(filter beyond0lte beyond1lte beyond2lte beyondx,$(TARGET_DEVICE)),)
$(call soong_config_set_bool,exynos_camera,use_beyondlte_lenses,true)
endif

# Telephoto
ifneq ($(filter beyond1lte beyond2lte beyondx,$(TARGET_DEVICE)),)
$(call soong_config_set,exynos_camera,back_1_camera_sensor,SENSOR_NAME_S5K3M3)
endif
ifneq ($(filter d1 d1x d2s d2x,$(TARGET_DEVICE)),)
$(call soong_config_set,exynos_camera,back_1_camera_sensor,SENSOR_NAME_S5K3M5)
endif

# Secondary front camera: the 4HA of the beyond2lte (kernel id 3, SS3)
ifeq ($(TARGET_DEVICE),beyond2lte)
$(call soong_config_set,exynos_camera,front_1_camera_sensor,SENSOR_NAME_S5K4HA)
endif

# The F62 (Exynos 9825, M62 board) has its own kernel metadata layout and sensors:
# rear IMX682 (id 0, SS0), front IMX616 (id 1, SS1), depth GC5035 (id 2, SS2),
# ultra wide S5K3L6 (id 3, SS3) and macro GC5035 (id 4, SS4). It has no telephoto,
# so the Note10 defaults above are replaced for the rear and front cameras too.
ifeq ($(TARGET_DEVICE),f62)
$(call soong_config_set_bool,exynos_camera,use_camera_exynos9820_f62_meta,true)
$(call soong_config_set,exynos_camera,back_camera_sensor,SENSOR_NAME_IMX682)
$(call soong_config_set,exynos_camera,front_camera_sensor,SENSOR_NAME_IMX616)
$(call soong_config_set,exynos_camera,back_1_camera_sensor,SENSOR_NAME_GC5035)
$(call soong_config_set,exynos_camera,back_2_camera_sensor,SENSOR_NAME_S5K3L6)
$(call soong_config_set,exynos_camera,back_3_camera_sensor,SENSOR_NAME_GC5035)
endif

# Time-of-flight cameras. The Note10+ has the IMX516 on kernel id 3 (SS3). The
# kernel also describes an IMX316 for it; the HAL's ToF code expects the IMX516
# on that device and the IMX316 on the S10 5G, which has one on the back (id 3,
# SS3) and one on the front (id 5, SS5).
ifneq ($(filter d2s d2x,$(TARGET_DEVICE)),)
$(call soong_config_set,exynos_camera,back_4_camera_sensor,SENSOR_NAME_IMX516)
endif
ifeq ($(TARGET_DEVICE),beyondx)
$(call soong_config_set,exynos_camera,back_4_camera_sensor,SENSOR_NAME_IMX316)
$(call soong_config_set,exynos_camera,front_3_camera_sensor,SENSOR_NAME_IMX316)
endif

# The Linaro HAL numbers its cameras itself, so the provider needs none of the
# extra IDs that Samsung's blob hides its telephoto, depth and macro cameras
# behind.

# Makes hw_get_module() choose camera.linaro over a Samsung camera.exynos98x5.
TARGET_VENDOR_PROP += $(COMMON_PATH)/camera/linaro-camera.prop

else

# Samsung's closed HAL
SOONG_CONFIG_NAMESPACES += samsungCameraVars
SOONG_CONFIG_samsungCameraVars += extra_ids
# ID=52 is telephoto
SOONG_CONFIG_samsungCameraVars_extra_ids := 52

endif
