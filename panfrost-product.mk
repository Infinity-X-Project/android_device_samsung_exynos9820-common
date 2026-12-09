# Mesa Panfrost product packages (both ABIs).
include device/samsung/exynos9820-common/panfrost-build.mk
ifeq ($(EXYNOS9820_PACKAGE_PANFROST),true)
PRODUCT_PACKAGES += \
    libgallium_dri \
    libEGL_mesa \
    libGLESv1_CM_mesa \
    libGLESv2_mesa \
    vulkan.panfrost

# Private ARM64 desktop GL and OpenCL runtimes for every common-tree product.
PRODUCT_PACKAGES += \
    panfrost_desktop \
    panfrost_opencl27
endif
# The legacy camera Rusticl runtime (vendor/samsung/exynos9820-common/panfrost-rusticl)
# is installed only through the ToF bridge libGLES_mali, i.e. on the boards
# whose vendor tree ships the ToF datapath blob. The link-check diagnostic
# is opt-in.
ifeq ($(EXYNOS9820_PACKAGE_PANFROST_RUSTICL),true)
PRODUCT_PACKAGES += panfrost_rusticl_linkcheck
endif
