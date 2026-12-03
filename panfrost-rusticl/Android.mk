# SPDX-License-Identifier: Apache-2.0
LOCAL_PATH := $(call my-dir)

ifeq ($(EXYNOS9820_PACKAGE_PANFROST_RUSTICL),true)
ifneq ($(TARGET_BUILD_VARIANT),userdebug)
$(error Rusticl qualification is restricted to userdebug)
endif
ifneq ($(TARGET_ARCH),arm64)
$(error Only the verified ARM64 Rusticl runtime is available)
endif
ifeq ($(strip $(EXYNOS9820_RUSTICL_STAGE)),)
$(error Set EXYNOS9820_RUSTICL_STAGE to the verified runtime directory)
endif

panfrost_rusticl_stage := $(EXYNOS9820_RUSTICL_STAGE)
panfrost_rusticl_inputs := $(addprefix $(panfrost_rusticl_stage)/,libc++_shared.so libLLVM.so libLLVMSPIRVLib.so libclang-cpp.so libdrm.so libOpenCL.so libRusticlOpenCL.so)
ifneq ($(words $(wildcard $(panfrost_rusticl_inputs))),7)
$(error Rusticl qualification stage is incomplete)
endif
panfrost_rusticl_stamp := $(PRODUCT_OUT)/obj/PANFROST_RUSTICL/runtime-verified.stamp
$(panfrost_rusticl_stamp): PRIVATE_STAGE := $(panfrost_rusticl_stage)
$(panfrost_rusticl_stamp): PRIVATE_SCRIPT := $(LOCAL_PATH)/stage-runtime.py
$(panfrost_rusticl_stamp): $(panfrost_rusticl_inputs) $(LOCAL_PATH)/stage-runtime.py $(LOCAL_PATH)/runtime-lock.json
	$(hide) mkdir -p $(dir $@)
	$(hide) rm -f $@
	$(hide) python3 $(PRIVATE_SCRIPT) verify $(PRIVATE_STAGE)
	$(hide) touch $@

# Unique module names, original SONAMEs, private install directory.
# Preserve Android ELF dependency, symbol and page-size validation.
include $(CLEAR_VARS)
LOCAL_MODULE := panfrost_rusticl_cxx
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_INSTALLED_MODULE_STEM := libc++_shared.so
LOCAL_MODULE_RELATIVE_PATH := panfrost-rusticl
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 64
LOCAL_PREBUILT_MODULE_FILE := $(panfrost_rusticl_stage)/libc++_shared.so
LOCAL_STRIP_MODULE := false
LOCAL_CHECK_ELF_FILES := true
LOCAL_SYSTEM_SHARED_LIBRARIES := libc libm libdl
LOCAL_ADDITIONAL_DEPENDENCIES := $(panfrost_rusticl_stamp)
include $(BUILD_PREBUILT)

include $(CLEAR_VARS)
LOCAL_MODULE := panfrost_rusticl_llvm
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_INSTALLED_MODULE_STEM := libLLVM.so
LOCAL_MODULE_RELATIVE_PATH := panfrost-rusticl
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 64
LOCAL_PREBUILT_MODULE_FILE := $(panfrost_rusticl_stage)/libLLVM.so
LOCAL_STRIP_MODULE := false
LOCAL_CHECK_ELF_FILES := true
LOCAL_SYSTEM_SHARED_LIBRARIES := libc libm libdl
LOCAL_SHARED_LIBRARIES := panfrost_rusticl_cxx
LOCAL_ADDITIONAL_DEPENDENCIES := $(panfrost_rusticl_stamp)
include $(BUILD_PREBUILT)

include $(CLEAR_VARS)
LOCAL_MODULE := panfrost_rusticl_spirv
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_INSTALLED_MODULE_STEM := libLLVMSPIRVLib.so
LOCAL_MODULE_RELATIVE_PATH := panfrost-rusticl
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 64
LOCAL_PREBUILT_MODULE_FILE := $(panfrost_rusticl_stage)/libLLVMSPIRVLib.so
LOCAL_STRIP_MODULE := false
LOCAL_CHECK_ELF_FILES := true
LOCAL_SYSTEM_SHARED_LIBRARIES := libc libm libdl
LOCAL_SHARED_LIBRARIES := panfrost_rusticl_llvm panfrost_rusticl_cxx
LOCAL_ADDITIONAL_DEPENDENCIES := $(panfrost_rusticl_stamp)
include $(BUILD_PREBUILT)

include $(CLEAR_VARS)
LOCAL_MODULE := panfrost_rusticl_clang
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_INSTALLED_MODULE_STEM := libclang-cpp.so
LOCAL_MODULE_RELATIVE_PATH := panfrost-rusticl
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 64
LOCAL_PREBUILT_MODULE_FILE := $(panfrost_rusticl_stage)/libclang-cpp.so
LOCAL_STRIP_MODULE := false
LOCAL_CHECK_ELF_FILES := true
LOCAL_SYSTEM_SHARED_LIBRARIES := libc libm libdl
LOCAL_SHARED_LIBRARIES := panfrost_rusticl_llvm panfrost_rusticl_cxx
LOCAL_ADDITIONAL_DEPENDENCIES := $(panfrost_rusticl_stamp)
include $(BUILD_PREBUILT)

include $(CLEAR_VARS)
LOCAL_MODULE := panfrost_rusticl_drm
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_INSTALLED_MODULE_STEM := libdrm.so
LOCAL_MODULE_RELATIVE_PATH := panfrost-rusticl
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 64
LOCAL_PREBUILT_MODULE_FILE := $(panfrost_rusticl_stage)/libdrm.so
LOCAL_STRIP_MODULE := false
LOCAL_CHECK_ELF_FILES := true
LOCAL_SYSTEM_SHARED_LIBRARIES := libc libm libdl
LOCAL_ADDITIONAL_DEPENDENCIES := $(panfrost_rusticl_stamp)
include $(BUILD_PREBUILT)

include $(CLEAR_VARS)
LOCAL_MODULE := panfrost_rusticl_loader
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_INSTALLED_MODULE_STEM := libOpenCL.so
LOCAL_MODULE_RELATIVE_PATH := panfrost-rusticl
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 64
LOCAL_PREBUILT_MODULE_FILE := $(panfrost_rusticl_stage)/libOpenCL.so
LOCAL_STRIP_MODULE := false
LOCAL_CHECK_ELF_FILES := true
LOCAL_SYSTEM_SHARED_LIBRARIES := libc libm libdl
LOCAL_ADDITIONAL_DEPENDENCIES := $(panfrost_rusticl_stamp)
include $(BUILD_PREBUILT)

include $(CLEAR_VARS)
LOCAL_MODULE := panfrost_rusticl_provider
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_INSTALLED_MODULE_STEM := libRusticlOpenCL.so
LOCAL_MODULE_RELATIVE_PATH := panfrost-rusticl
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 64
LOCAL_PREBUILT_MODULE_FILE := $(panfrost_rusticl_stage)/libRusticlOpenCL.so
LOCAL_STRIP_MODULE := false
LOCAL_CHECK_ELF_FILES := true
LOCAL_SYSTEM_SHARED_LIBRARIES := libc libm libdl
LOCAL_SHARED_LIBRARIES := panfrost_rusticl_cxx libcutils libsync liblog libz panfrost_rusticl_drm panfrost_rusticl_llvm panfrost_rusticl_clang panfrost_rusticl_spirv
LOCAL_ADDITIONAL_DEPENDENCIES := $(panfrost_rusticl_stamp)
include $(BUILD_PREBUILT)

panfrost_rusticl_inputs :=
panfrost_rusticl_stage :=
panfrost_rusticl_stamp :=
endif
