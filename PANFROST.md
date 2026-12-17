# Exynos9820 Panfrost configuration

This branch uses Mesa Panfrost as its only graphics stack. The configuration
is split by responsibility:

- `panfrost-build.mk`: shared option defaults and validation.
- `panfrost-product.mk`: Mesa packages and optional Rusticl link-check tool.
- `panfrost-graphics.prop`: EGL/Vulkan selection and Skia GL properties.
- `BoardConfigCommon.mk`: Gralloc policy, Vulkan feature selection and policy paths.
- `sepolicy/panfrost/`: production Mesa labels; `sepolicy/panfrost-rusticl/`:
  opt-in Rusticl diagnostic policy.

| Existing option | Default | Meaning |
| --- | --- | --- |
| `EXYNOS9820_PACKAGE_PANFROST` | true | Required on this branch |
| `EXYNOS9820_ACTIVATE_PANFROST` | true | Required on this branch |
| `EXYNOS9820_TEST_PANFROST_LINEAR_BUFFERS` | true | Existing linear Gralloc policy |
| `EXYNOS9820_PACKAGE_PANFROST_RUSTICL` | false | Optional Rusticl link-check diagnostic, not the ToF runtime |

Option names are retained for existing product and device overrides. The
vendor repository supplies the Mesa ARM/ARM64 libraries, and the ToF bridge
pulls in its ARM64 Rusticl runtime where needed. PanVK is experimental on
this GPU; `common.mk` advertises Vulkan 1.3, hardware level 0 and compute
level 0. The existing Samsung Memtrack service consumes
`total_gpu_mem`, `dma_buf_gpu_mem` and per-process `kprcs` under the GPU's
platform-device sysfs directory. See the vendor Mesa README and Linaro
Graphics `tools/PANFROST.md` for build tooling and diagnostics.

## Integration ownership

| Repository | Panfrost integration |
| --- | --- |
| `hardware/samsung` | Camera service environment and selected AIDL Memtrack service |
| `hardware/samsung_slsi-linaro/config` | Exynos9820 Gralloc configuration and Soong flag forwarding |
| `hardware/samsung_slsi-linaro/exynos` | Gralloc4 linear allocation, metadata and legacy handle compatibility |
| `hardware/samsung_slsi-linaro/codec2` | Linear P010 CSC path selected by the same Soong flag |
| `hardware/samsung_slsi-linaro/graphics` | ToF OpenCL adapter and retained graphics/accounting diagnostics |
| `vendor/samsung/exynos9820-common` | Mesa, Rusticl and ToF adapter packaging |

The kernel supplies the existing `total_gpu_mem` and `dma_buf_gpu_mem` byte
counters globally and for each opening thread group under `kprcs/<tgid>/`.
The selected Samsung HAL reports private GPU memory as the difference between
these counters. This is the existing accounting contract, not a PSS interface.
The Linaro accounting tools remain separate from the selected AIDL service.

The linear allocation flag disables the Mali GPU AFBC allocation option, not
Exynos hardware composer AFBC. The legacy V3 transport layout is retained.
The ToF adapter keeps the proprietary blob's expected `libGLES_mali.so` name;
it forwards OpenCL and does not implement EGL or GLES.

## Compatibility contracts

The following names and boundaries are intentional, even where they retain
historical terminology:

- `GRALLOC_PANFROST_LINEAR_BUFFERS` selects the same allocator, mapper and
  Codec2 paths through the Linaro configuration repository.
- `GRALLOC_LEGACY_V3_HANDLE` retains the existing wire format. The mapper
  reconstructs supported linear plane extents after import; protected and
  unsupported layouts retain their existing handling.
- `samsung.exynos.graphics.CpuPlaneLayouts` is the existing CPU metadata
  contract. It is distinct from the standard GPU plane-layout metadata.
- `android.hardware.memtrack-service.samsung-mali` remains the selected
  service name despite using Panfrost counters; no HAL service or init
  identity is renamed.
- `libGLES_mali` is the ToF blob's OpenCL compatibility module, not an EGL
  driver. Its source filegroups, export map and installed SONAME are retained.
- The Rusticl private directory avoids shadowing platform libraries. The
  optional link-check service is distinct from the runtime dependency chain.
- Existing policy paths, labels and permissions are kept intact. The GPU
  devfreq label is separate from GPU memory accounting nodes.

The supplied kernel is a read-only reference. Its presence does not imply
that the retained experimental snapshot diagnostics are active in the
production HAL. Changes to these contracts require a separate functional
review and are outside the source cleanup.
