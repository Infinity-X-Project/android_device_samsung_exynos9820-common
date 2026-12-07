# Panfrost is the only GPU stack on this branch. Mesa is packaged from
# vendor/samsung/exynos9820-common/panfrost-mesa; the kernel has no Mali kbase.
# Keep the existing option names for device and product overrides.
EXYNOS9820_PACKAGE_PANFROST ?= true
EXYNOS9820_ACTIVATE_PANFROST ?= true
EXYNOS9820_PACKAGE_PANFROST_RUSTICL ?= false
# Mesa's Android gralloc fallback imports linear buffers only.
EXYNOS9820_TEST_PANFROST_LINEAR_BUFFERS ?= true

# Validate packaging before the activation requirement, preserving diagnostics.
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

# Optional settings below already require Mesa packaging through the guard above.
# Linear gralloc allocation for buffers Mesa imports.
ifneq ($(EXYNOS9820_TEST_PANFROST_LINEAR_BUFFERS),false)
ifneq ($(EXYNOS9820_TEST_PANFROST_LINEAR_BUFFERS),true)
$(error EXYNOS9820_TEST_PANFROST_LINEAR_BUFFERS must be true or false)
endif
endif

# Opt-in Rusticl link-check diagnostic (the runtime itself comes with the
# ToF bridge on the boards that need it).
ifneq ($(EXYNOS9820_PACKAGE_PANFROST_RUSTICL),false)
ifneq ($(EXYNOS9820_PACKAGE_PANFROST_RUSTICL),true)
$(error EXYNOS9820_PACKAGE_PANFROST_RUSTICL must be true or false)
endif
endif
