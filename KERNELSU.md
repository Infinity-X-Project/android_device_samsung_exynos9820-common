# KernelSU implementation selection

KazeSU remains the default. Both root implementations are stored in separate
kernel submodules, but each kernel image contains only one implementation.

For a ROM build, export the selection before lunch and build:

```sh
export KSU_NEXT=y
# Run the usual lunch and build commands for your device.
```

Use `KSU_NEXT=n` or unset the variable to use KazeSU. You can also set
`KSU_NEXT := y` in BoardConfig instead of exporting it. The common BoardConfig
appends the matching `.config` through `TARGET_KERNEL_CONFIG_EXT`, independently
of each device's base defconfig. Both RR and Infinity kernel build rules merge
external `.config` files after the base configuration. Invalid selections fail
instead of silently choosing an implementation.

Initialize both kernel submodules before configuring either variant:

```sh
git -C kernel/samsung/exynos9820 submodule update --init --recursive
```

For a standalone kernel build, merge the matching file from
`arch/arm64/configs/` with the board defconfig using `scripts/kconfig/merge_config.sh`,
then run `olddefconfig`. Check `CONFIG_KSU_IMPLEMENTATION_NEXT=y` for Next,
or unset for KazeSU, and `CONFIG_KSU=y` / `CONFIG_KSU_SUSFS=y` for both.
Keep separate output directories when comparing variants. Next's mount-view
integration requires built-in KSU; its Kbuild rejects `CONFIG_KSU=m`.

Use the manager and userspace matching the selected implementation. This does
not install or run two root managers together and does not change the existing
KazeSU submodule revision. The kernel's built-in SUSFS is shared; do not load
Next's separate SUSFS guard LKM over it. Building successfully does not establish
boot-time compatibility or validate manager/module migration.
