# SPDX-License-Identifier: Apache-2.0

# Each device includes its own camera/BoardConfigCamera.mk before the common
# BoardConfig. No device IDs or lens roles are selected by this shared adapter.
ifneq ($(strip $(SAMSUNG_CAMERA_PROFILE_DEVICE)),$(TARGET_DEVICE))
$(error Missing or wrong device camera profile for $(TARGET_DEVICE))
endif

SOONG_CONFIG_NAMESPACES += samsungCameraVars
SOONG_CONFIG_samsungCameraVars += extra_ids stock_ids

samsung_camera_empty :=
samsung_camera_space := $(samsung_camera_empty) $(samsung_camera_empty)
samsung_camera_comma := ,
SOONG_CONFIG_samsungCameraVars_extra_ids := $(subst $(samsung_camera_space),$(samsung_camera_comma),$(strip $(SAMSUNG_CAMERA_PUBLIC_EXTRA_IDS)))
SOONG_CONFIG_samsungCameraVars_stock_ids :=

# Enable explicitly from the device BoardConfig, before including the common tree,
# or from the build command line. Disabled until the active blobs have been tested.
ifeq ($(TARGET_ENABLE_SAMSUNG_STOCK_CAMERA_MODES),true)
ifeq ($(strip $(TARGET_SAMSUNG_STOCK_CAMERA_MODE_IDS)),)
$(error Select an explicit device-tested TARGET_SAMSUNG_STOCK_CAMERA_MODE_IDS list for $(TARGET_DEVICE))
endif
ifneq ($(filter-out $(SAMSUNG_CAMERA_STOCK_MODE_IDS),$(TARGET_SAMSUNG_STOCK_CAMERA_MODE_IDS)),)
$(error Unsupported stock camera mode ID for $(TARGET_DEVICE): $(filter-out $(SAMSUNG_CAMERA_STOCK_MODE_IDS),$(TARGET_SAMSUNG_STOCK_CAMERA_MODE_IDS)))
endif
SOONG_CONFIG_samsungCameraVars_stock_ids := $(subst $(samsung_camera_space),$(samsung_camera_comma),$(sort $(TARGET_SAMSUNG_STOCK_CAMERA_MODE_IDS)))
endif
