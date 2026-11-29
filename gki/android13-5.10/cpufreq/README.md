# Lahaina EPSS CPU frequency provider

The driver, public header and DCVSH trace definitions originate from
Qualcomm CodeLinaro clo/la/kernel/msm-5.10, branch
kernel.lnx.5.10.r1-rel, commit
f0d3a745fcd8d11ba17e0747b72ed337c174def4:

* drivers/cpufreq/qcom-cpufreq-hw.c
* include/linux/qcom-cpufreq-hw.h
* include/trace/events/dcvsh.h

The local build redirects these headers and trace generation to sibling
files. readl_relaxed_no_log is replaced by readl_relaxed, its exact fallback
expansion in the same revision of include/linux/msm_rtb.h. The hardware LUT,
cycle counters, DCVSH interrupts, performance locks and thermal-pressure
handling remain implemented. The module-local selector enables the vendor
declarations without altering the common-kernel configuration.

The downstream device tree uses THERMAL_MAX_LIMIT and values relative to it.
The common thermal binder recognizes only THERMAL_NO_LIMIT. After cooling
registration, the vendor adapter parses the existing cooling maps, queries
the real device get_max_state callback, decodes the downstream limits and
binds them through thermal_zone_bind_cooling_device. It does not copy private
thermal framework layouts, edit trip temperatures or hard-code frequency
table lengths. Entries already accepted by the common binder are preserved.
The initial common bind may report EINVAL for a downstream encoding before
the vendor adapter supplies its translated binding; inspect the actual
binding result rather than counting that initial message as final failure.

Load after the clock, interrupt, power and interconnect providers. On the
board, policies for CPUs 0-3, 4-6 and 7 expose the same frequency tables as
the original kernel. The relative cooling maps for the big and prime CPU
clusters, PM8350 and XO zones have bound at their real maximum cooling
states. These are diagnostic-boot observations, not proof of complete
thermal-trip notification, DCVSH interrupt, hotplug or suspend behavior.
TSENS integration and full Android qualification remain pending.

The host decoder regression uses the function extracted from the driver:

    python3 check-cooling-limits.py qcom-cpufreq-hw.c HOST_OUTPUT_DIRECTORY

It covers relative bounds, NO_LIMIT, ordinary states and invalid ranges for
128 maximum-state values. It does not replace physical thermal testing.
