# Shared product/board packaging switch. Keep the default Mali build unchanged.
# Set true only for an experimental Mesa packaging build with the required
# native tools and dependencies available. This does not activate Panfrost.
EXYNOS9820_PACKAGE_PANFROST ?= false
EXYNOS9820_ACTIVATE_PANFROST ?= false
EXYNOS9820_PACKAGE_PANFROST_TOF_BRIDGE ?= false
EXYNOS9820_PACKAGE_PANFROST_RUSTICL ?= false
EXYNOS9820_TEST_PANFROST_LINEAR_BUFFERS ?= false

ifneq ($(EXYNOS9820_PACKAGE_PANFROST),false)
ifneq ($(EXYNOS9820_PACKAGE_PANFROST),true)
$(error EXYNOS9820_PACKAGE_PANFROST must be true or false)
endif
endif

# Activation remains blocked until the kernel and vendor ABI gates pass.
ifneq ($(EXYNOS9820_ACTIVATE_PANFROST),false)
$(error Exynos9820 Panfrost activation requires the validated kernel and graphics stack)
endif

ifneq ($(EXYNOS9820_PACKAGE_PANFROST_TOF_BRIDGE),false)
ifneq ($(EXYNOS9820_PACKAGE_PANFROST_TOF_BRIDGE),true)
$(error EXYNOS9820_PACKAGE_PANFROST_TOF_BRIDGE must be true or false)
endif
ifneq ($(EXYNOS9820_PACKAGE_PANFROST),true)
$(error ToF bridge packaging requires Mesa packaging)
endif
endif

# Independently compile the experimental gralloc policy; never enable by default.
ifneq ($(EXYNOS9820_TEST_PANFROST_LINEAR_BUFFERS),false)
ifneq ($(EXYNOS9820_TEST_PANFROST_LINEAR_BUFFERS),true)
$(error EXYNOS9820_TEST_PANFROST_LINEAR_BUFFERS must be true or false)
endif
ifneq ($(EXYNOS9820_PACKAGE_PANFROST),true)
$(error Linear policy compilation requires Mesa packaging)
endif
endif

# Explicit qualification packaging, not GPU selection.
ifneq ($(EXYNOS9820_PACKAGE_PANFROST_RUSTICL),false)
ifneq ($(EXYNOS9820_PACKAGE_PANFROST_RUSTICL),true)
$(error EXYNOS9820_PACKAGE_PANFROST_RUSTICL must be true or false)
endif
ifneq ($(EXYNOS9820_PACKAGE_PANFROST),true)
$(error Rusticl qualification packaging requires Mesa packaging)
endif
endif
