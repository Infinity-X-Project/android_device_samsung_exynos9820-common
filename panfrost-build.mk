# GPU stack selection for the Panfrost branch. Panfrost is the only GPU
# driver here: the kernel builds no Mali kbase driver and the Mali blobs are
# not packaged. Mesa comes as prebuilts from
# vendor/samsung/exynos9820-common/panfrost-mesa.
EXYNOS9820_PACKAGE_PANFROST ?= true
EXYNOS9820_ACTIVATE_PANFROST ?= true
EXYNOS9820_PACKAGE_PANFROST_TOF_BRIDGE ?= false
EXYNOS9820_PACKAGE_PANFROST_RUSTICL ?= false
# Mesa's Android gralloc fallback imports linear buffers only.
EXYNOS9820_TEST_PANFROST_LINEAR_BUFFERS ?= true

ifneq ($(EXYNOS9820_PACKAGE_PANFROST),false)
ifneq ($(EXYNOS9820_PACKAGE_PANFROST),true)
$(error EXYNOS9820_PACKAGE_PANFROST must be true or false)
endif
endif

ifneq ($(EXYNOS9820_ACTIVATE_PANFROST),true)
$(error EXYNOS9820_ACTIVATE_PANFROST must be true: there is no Mali stack on this branch)
endif
ifneq ($(EXYNOS9820_PACKAGE_PANFROST),true)
$(error Panfrost activation requires Mesa packaging)
endif

ifneq ($(EXYNOS9820_PACKAGE_PANFROST_TOF_BRIDGE),false)
ifneq ($(EXYNOS9820_PACKAGE_PANFROST_TOF_BRIDGE),true)
$(error EXYNOS9820_PACKAGE_PANFROST_TOF_BRIDGE must be true or false)
endif
ifneq ($(EXYNOS9820_PACKAGE_PANFROST),true)
$(error ToF bridge packaging requires Mesa packaging)
endif
endif

# Linear gralloc allocation for buffers Mesa imports.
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
