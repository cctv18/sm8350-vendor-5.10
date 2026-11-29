# Qualcomm shared-memory providers

## Provenance

Import drivers/soc/qcom/smem.c and drivers/hwspinlock/qcom_hwspinlock.c
from Qualcomm CodeLinaro clo/la/kernel/msm-5.10, branch
kernel.lnx.5.10.r1-rel, commit f0d3a745fcd8d11ba17e0747b72ed337c174def4.
Both implementations remain unmodified. Module object names avoid a generic
smem module collision; the driver and exported function names stay unchanged.

The hwspinlock_internal.h definition is copied without modification from
ACK android12-5.10 commit 4c7c54d5282535632ad82a459d9a58e130a0452c,
drivers/hwspinlock/hwspinlock_internal.h. It is a revision-specific private
layout, not an independently declared stable vendor ABI. Rebuild the provider
for the selected ACK revision and validate the structural KMI and module
imports; do not use a different kernel header by inference from CRC alone.

## Loading and behavior

Load qcom-hwspinlock before qcom-smem. The existing qcom,tcsr-mutex and
qcom,smem nodes supply the lock and memory region; no address or host table
is invented. Exported shared-memory allocation and lookup functions retain
firmware partition validation and hardware locking. The Qualcomm revision
supports host IDs below 15 and revalidates partition entries for lookup.

Run check-partitions.py with smem.c and a disposable output directory. The
synthetic host-13 fixture exercises the actual enumeration function. It does
not assert that the current board firmware contains such a partition.

An early physical regression loaded native ACK SMEM, this Qualcomm SMEM and
native ACK SMEM sequentially. All three returned item 137 size 288, format
15, SoC ID 415 and version 0x10000, matching image-table and free-space reads.
The observer did not allocate memory or boot remote processors. Both provider
revisions bound on this board; the host-count extension is not presented as
an observed boot fix. Unloading was tested only without live consumers.

This does not qualify subsystem restart, remote firmware, hibernation,
suspend, concurrent clients or complete Android operation. Do not unload a
provider while consumers retain shared-memory pointers.
