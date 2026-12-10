# Thermal control ownership

The mainline Exynos9820 kernel owns CPU, GPU and ISP cooling. BIG, MID and G3D
use `power_allocator`; LITTLE and ISP use the kernel's cooling maps. Their
limits and calibration come from the device tree and ECT data.

The five cooling devices in `thermal_info_config.json` therefore use the
Samsung-hosted thermal HAL's `ReadOnly` mode. They remain visible through the
thermal HAL, but the HAL does not register a writer, clear their state, or
create cooling votes for them. Assigning a read-only device to `BindedCdevInfo`
is a configuration error. The sensor thresholds remain Android severity
notifications; they do not replace the kernel's hardware throttling policy.

Keep `persist.vendor.enable.thermal.genl=false`. This makes the HAL poll the
kernel-governed sensors instead of rewriting their trip points for generic
netlink notifications. Do not switch the zones to `user_space` or add HAL votes
to these same cooling devices without redesigning control ownership.

The JSON and the HAL's `ReadOnly` support must ship together. The implementation
lives in `hardware/samsung/thermal`; the product selects that namespace instead
of `hardware/google/pixel/thermal`. Both Infinity and Ressurected trees need the
same Samsung hardware implementation and device configuration. No changes to the
upstream Google Pixel source tree are needed.

For device validation, check the policies and cooling devices under
`/sys/class/thermal`, Android temperatures and cooling states in the thermal HAL
dump, and callback severity under a controlled workload. Confirm there are no
missing cooling-request-map errors. A cool idle device legitimately has state
zero; it does not establish whether sustained-load cooling works.
