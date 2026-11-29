# Qualcomm GLINK native SMEM transport

## Provenance and API selection

Import drivers/rpmsg/qcom_glink_native.c, qcom_glink_native.h,
qcom_glink_smem.c, drivers/soc/qcom/subsystem_notif.c,
include/linux/rpmsg/qcom_glink.h and include/soc/qcom/subsystem_notif.h
from Qualcomm CodeLinaro clo/la/kernel/msm-5.10, branch
kernel.lnx.5.10.r1-rel, commit f0d3a745fcd8d11ba17e0747b72ed337c174def4.
The rpmsg_internal.h header comes from matching ACK android12-5.10 commit
4c7c54d5282535632ad82a459d9a58e130a0452c and is byte-identical to that
Qualcomm revision. Its inlines use the native RPMsg core APIs; validate
against the exact ACK structural KMI, not module CRCs alone.

Private IPC logging is replaced by printk debug diagnostics. No GLINK,
SMEM, secure operation, notification or protocol return is stubbed to
success. Local compile-time selectors choose the real module declarations
rather than disabled header inlines. Keep them local, not in common kernel
configuration or global include search paths.

The initialized-but-unstarted object has an invalid IRQ. Removal frees and
drains an actually requested IRQ before callback work, channels, worker and
mailbox data. Run check-remove-lifetime.py with qcom_glink_native.c and a
disposable output directory to exercise started and unstarted removal.

## Loading and integration boundary

Load shared memory and IPCC providers first, then qcom-subsystem-notif,
qcom-glink-native and qcom-glink-smem. Registration creates the edge and
worker; qcom_glink_smem_start starts its IRQ and version exchange. The
Qualcomm downstream API intentionally separates those operations. A native
remoteproc caller expecting registration alone to start the transport needs
an explicit adapter; do not infer compatibility from the function name.

The existing board keeps GLINK edge nodes separate from PIL nodes. The
board probe and subsystem lifecycle integration remain required; these
modules alone do not bind every edge or start remote firmware. SPSS, SPI,
SSR cleanup channels and firmware restart are separate components.

## Observations and limits

An early physical ADSP-edge diagnostic exercised unstarted registration
and removal, then started the transport. The SMEM descriptor advanced TX
head from zero to eight; the FIFO contained the real version-one packet
0000010001000000. Started removal and a second cycle returned zero. IRQ
resources were reusable and the original Android root and partition hashes
were restored after the diagnostic.

The diagnostic allocated normal protocol descriptor/FIFO items and sent the
version through IPCC; it did not boot remote firmware. RX FIFO remained
absent, so no remote handshake, payload exchange, wakeup, SSR, suspend,
hibernation or complete Android operation is claimed. Do not force a peer
restart or change memory ownership to make a read-only observation pass.

## Board-specific GLINK restart cleanup

msm_glink_ssr.c derives from drivers/soc/qcom/msm_glink_ssr.c in Qualcomm
clo/la/kernel/msm-5.10 commit f0d3a745fcd8d11ba17e0747b72ed337c174def4.
The board qcom,notify-edges graph selects which live remote endpoint receives
a stopped peer's cleanup request. Do not load the generic qcom_glink_ssr
consumer at the same time: both claim the glink_ssr RPMsg channel.

Use printk instead of private IPC logging. Leave the little-endian command,
name and sequence fields unchanged. The OF phandle iterator owns its current
reference and releases it when advancing; error continuations must not put
that reference a second time. Serialize cleanup requests per RPMsg endpoint
so concurrent subsystem chains cannot overwrite its sequence or completion.
Unregistering notifiers drains their callbacks before device-managed state is
released. An actual send failure or response timeout remains observable.

Load this driver before starting peers. Physical modem/SPSS testing observed
a cleanup request and matching response; modem/ADSP cycles repeated lpass
cleanup acknowledgements. The SPSS minimal-service diagnostic later hit its
firmware watchdog, also reproduced using the original 5.4 kernel without
Android services. A standalone modem shutdown acknowledgement likewise timed
out on both kernels. These failures remain open at the complete-system level;
module insertion, a cleanup response and the host regressions do not qualify
Android, modem service, SPSS applications, suspend or a complete GKI release.
