# Peripheral image loading, secure buffers and system monitor

## Provenance

Import the following Qualcomm clo/la/kernel/msm-5.10 files from branch
kernel.lnx.5.10.r1-rel, commit f0d3a745fcd8d11ba17e0747b72ed337c174def4:

- drivers/soc/qcom/msm_subsystem_restart.c, ramdump.c, sysmon-qmi.c,
  peripheral-loader.c, peripheral-loader.h, subsys-pil-tz.c,
  secure_buffer.c, elf.h and minidump_private.h;
- include/soc/qcom/subsystem_restart.h, subsystem_notif.h, sysmon.h,
  secure_buffer.h, ramdump.h and minidump.h;
- include/linux/mailbox/qmp.h and the Lahaina interconnect binding;
- trace_msm_ssr_event.h, trace_msm_pil_event.h and trace_secure_buffer.h.

The QMI encoder/interface and QRTR core, namespace and RPMsg transport are
byte-identical imports from ACK android12-5.10 commit
4c7c54d5282535632ad82a459d9a58e130a0452c: drivers/soc/qcom/qmi_encdec.c,
qmi_interface.c and net/qrtr/af_qrtr.c, ns.c, qrtr.h and smd.c. The latter
is named qrtr-smd.c locally. It handles the IPCRTR RPMsg channel; omitting
it leaves SSCTL disconnected even when the remote firmware boots.

Use local trace include paths and the native three-argument SCM PAS
metadata-buffer/size API. secure_buffer includes only the downstream
region-descriptor structures and helpers in qcom-scm-regions.h, extracted
from that Qualcomm public SCM header; do not shadow native linux/qcom_scm.h
with incompatible two-argument PAS declarations. Keep one notifier provider
in the GLINK directory and one SCM provider in storage.

## Build and load

The parent Kbuild builds these external modules with the matching ACK
configuration and symbol allowlist. Local selectors enable actual provider
declarations, not disabled header inlines. Load SMEM, IPCC, SMP2P, SCM and
QMP before PIL; load QRTR, qmi_helpers, qrtr-smd and qcom-subsystem-notif
before subsystem-restart. Load secure_buffer and peripheral-loader before
subsys-pil-tz. Supply original matching firmware from a read-only mount.

Do not infer function from module insertion success. Peripheral-loader init
clears volatile PIL IMEM bookkeeping. Secure-buffer registration does not
exercise ownership assignment. The GLINK directory supplies the board lifecycle adapter for separate
qcom,glink nodes. Registering SMEM alone does not start it; use that adapter
and its explicit start contract. No remote firmware is automatically started
by merely loading the PIL providers.

## Observations and remaining work

Ten PIL platform nodes bound during the early board probe. A separate ADSP
diagnostic loaded the original firmware, received the error-ready IRQ and
exchanged GLINK version/channel traffic. Adding the native QRTR transport
connected SSCTL and prevented the observed reset at PAS shutdown after a
failed graceful request. Firmware response succeeded, but the downstream
system monitor still waited for an absent optional shutdown acknowledgement
and timed out. This import preserves that failure for a separate fix.

These observations do not qualify all remote processors, Android services,
restart, suspend, hibernation or the complete device. Keep isolated logging
and firmware-boot observer modules outside the maintained source set.

## Optional shutdown acknowledgement

The original ADSP device tree has no qcom,shutdown-ack interrupt. Its SSCTL
firmware returns a successful QMI response without the optional indication.
Like native ACK qcom_sysmon.c, only wait for a separate completion when a
shutdown IRQ is actually wired. Record the parsed IRQ in the subsystem
descriptor. A response transport error, timeout or remote failure remains
an error; absence of an IRQ never converts those failures to success.

The extracted sysmon_send_shutdown regression checks a valid response,
transport failure, response timeout, remote error, an IRQ acknowledgement,
a missing IRQ acknowledgement and the existing timeout/IRQ fallback.
Two physical ADSP boot/GLINK/SSCTL/shutdown cycles completed, including a
second firmware load after the first shutdown. No complete Android or
other remote-processor functionality is implied by those two cycles.
