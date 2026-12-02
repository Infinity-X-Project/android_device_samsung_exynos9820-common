# Shared product/board packaging switch. Keep the default Mali build unchanged.
# Set true only for an experimental Mesa packaging build with the required
# native tools and dependencies available. This does not activate Panfrost.
EXYNOS9820_PACKAGE_PANFROST := false
# This is a packaging-only port until the kernel and vendor ABI gates pass.
# Reject attempts to use this flag as a production driver selector.
ifneq ($(filter-out false,$(EXYNOS9820_ACTIVATE_PANFROST)),)
$(error Exynos9820 Panfrost activation requires the validated kernel and graphics stack)
endif

ifneq ($(EXYNOS9820_PACKAGE_PANFROST),false)
ifneq ($(EXYNOS9820_PACKAGE_PANFROST),true)
$(error EXYNOS9820_PACKAGE_PANFROST must be true or false)
endif
endif
