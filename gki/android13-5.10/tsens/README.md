# Lahaina TSENS24xx provider

## Source provenance

The implementation originates from Qualcomm CodeLinaro
clo/la/kernel/msm-5.10, branch kernel.lnx.5.10.r1-rel, commit
f0d3a745fcd8d11ba17e0747b72ed337c174def4:

* drivers/thermal/msm-tsens.c, tsens2xxx.c, tsens.h
* drivers/thermal/tsens-calib.c, tsens-dbg.c, tsens-mtc.c, tsens-mtc.h
* drivers/firmware/qcom_scm.c and qcom_scm.h for TSENS recovery

The parent match remains qcom,tsens24xx, not an alias for an unverified
common-kernel TSENS version. Register maps, watchdog monitoring, critical
and upper/lower interrupts, read conversion and SCM recovery are retained.
The unsupported TSENS14xx matches are not advertised. The MTC reset helper
is global with its original export, correcting static EXPORT_SYMBOL.

readl_relaxed_no_log uses its exact non-RTB expansion readl_relaxed. The
diagnostic IPC ring transport is replaced by printk while retaining real
hardware bus/debug reads. Module-local selectors activate the real API.

The SCM provider adds same-revision qcom_scm_tsens_reinit, service 0x1e and
command 0x05, with its original descriptor and secure return handling.
No recovery call is replaced by unconditional success. A working sensor
does not exercise this path; firmware-reset qualification is separate.

## Shared sensor interface

Common OF registration accepts only the first matching zone. Each physical
sensor is therefore represented by one child endpoint per thermal zone.
The DT fragment redirects zones without changing trips, delays or maps.
Each endpoint stores its own low/high window and reads the real sensor.
The physical IRQ window is max(low), min(high) across those endpoints.
IRQ notifications update every shared zone and rearm the hardware window.
Normalize ACK's -INT_MAX unbounded-low sentinel to the hardware driver's
INT_MIN. Otherwise truncation creates a real low threshold and IRQ storm.

Use public thermal APIs, not private thermal_core.h or OF zone layouts.
Parent devices own IRQ and workqueue lifetime. IRQ devres drain before
notification work and callback data. Reload/unbind needs separate testing.

## Device-tree integration

Append ../device-tree/lahaina-tsens-gki.dtsi after the matching board base tree
before dtc compilation. Its absolute node paths are DT paths, not host
filesystem paths. It creates 49 endpoints for 29 physical sensors in the
selected Lahaina tree. The original board overlay remains applicable.
Validate referenced nodes and overlay fixups before use on another tree.
Keep parent register and IRQ descriptions unchanged.

Native OF does not consume downstream thermal-governor identically.
Before thermal userspace starts, apply the original per-zone policy through
public policy sysfs. User-space notification, ADC/modem/BCL consumers and
full Android operation remain separate gates, not certified by TSENS reads.

## Observations and limits

All 49 zones registered on both controllers and returned temperatures.
After sentinel normalization, both upper/lower IRQ counts stayed zero
in an idle observation. Lowering one passive trip from 108000 to 34000
millidegrees and applying bounded CPU4 load caused five PDC26 interrupts
and capped the big cluster at 672000 kHz. Restoring that trip restored
2188800 kHz. Critical trips were unchanged. This does not certify critical
shutdown, long stress, suspend, firmware reset or whole-device operation.

Run the host regression on the function extracted from the real source:

    python3 check-shared-window.py msm-tsens.c HOST_OUTPUT_DIRECTORY

The test covers merge order, unbounded windows and negative temperatures.
Module KMI gates and physical IRQ/cooling tests are additional checks.

The apply-thermal-policy.sh helper reads the existing per-zone
thermal-governor strings and applies them through policy sysfs. Run it after
sensor/module registration and before the Android thermal service. It accepts
optional sysfs-root and thermal-zone-DT-root arguments for fixture testing.
Unknown policies or a readback mismatch fail rather than silently selecting
a different governor. Fixture checks are not physical notification tests.

The helper fails if sysfs, the DT policy directory or all matching zones are
missing. It must run after the intended providers register; success is not a
claim that absent sensors exist. Run check-policy-helper.py with the script
and a disposable output directory for positive and negative fixture checks.

An early native-kernel diagnostic read back 92 registered policies; applying
the board DT changed 55 from step_wise to user_space. A bounded passive-only
threshold experiment on cpu-0-0-usr received the native NAME, TEMP, TRIP and
EVENT uevent fields and restored the original 125000 millidegree threshold.
No critical trip changed and no Android thermal daemon ran in that probe.
The initramfs shell needs a valid /dev/null before static Bionic startup.
