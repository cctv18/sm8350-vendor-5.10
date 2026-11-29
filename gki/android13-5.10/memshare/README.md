# Lahaina memory-share QMI service

The four source files derive from drivers/soc/qcom/memshare in Qualcomm
clo/la/kernel/msm-5.10 commit f0d3a745fcd8d11ba17e0747b72ed337c174def4.
Keep the original service 0x34, version 1, instance 1, QMI message identifiers,
element descriptors and DT bindings. Private trace events use pr_debug.

Load QRTR, QMI helpers, the subsystem notifier/restart providers and secure
buffer before this module. DT client creation is synchronous. The QMI worker
is published only after initialization and client population. Parent removal
drains the notifier and worker, closes QMI, then depopulates clients. A child
removal never releases the parent QMI handle. Reject out-of-range clients and
clients without a DT allocation device. Manual bind/unbind is suppressed.

Allocation, free and restart callbacks share the same mutex. A failed return
of remote-owned memory must retain the allocation, not return it to DMA. An
allocation pins this module until the corresponding free; the module cannot
be unloaded with outstanding memory loans. Mapping failure is reported as a
QMI error and does not expose the unassigned address as a successful loan.
Do not force module removal or reconfigure its reserved-memory device while
firmware owns pages. Runtime DT overlay removal is not supported.

Host tests compile the actual extracted probe, removal, notifier, free and
child-probe functions against bounded API fixtures. Run each Python script
with msm_memshare.c and a disposable output directory. They cover immediate
worker scheduling, notifier failure, parent/child cleanup, failed ownership
reclaim, local-only free and client-table bounds. These tests do not emulate
TrustZone or qualify memory transfers.

Two physical early-init cycles queried DT clients 0, 2 and 1 using a local QMI
client, with reported sizes 0, 0 and 5242880. Both cycles unloaded the observer
and provider and registered the service again successfully. No remote
firmware was started and no memory was loaned in those cycles. Real modem
allocation, ramdump, SSR reclamation and complete Android remain unqualified.
The service must not be treated as an accepted modem-memory implementation
solely on the basis of local queries, build success or symbol CRC matching.
