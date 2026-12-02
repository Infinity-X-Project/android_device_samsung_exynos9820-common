# Shared product/board packaging switch. Keep the default Mali build unchanged.
# Set true only for an experimental Mesa packaging build with the required
# native tools and dependencies available. This does not activate Panfrost.
EXYNOS9820_PACKAGE_PANFROST := false

ifneq ($(EXYNOS9820_PACKAGE_PANFROST),false)
ifneq ($(EXYNOS9820_PACKAGE_PANFROST),true)
$(error EXYNOS9820_PACKAGE_PANFROST must be true or false)
endif
endif
