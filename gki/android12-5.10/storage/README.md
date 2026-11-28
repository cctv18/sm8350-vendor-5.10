# Qualcomm UFS/SCM for Android 12 / 5.10

The UFS host glue, ICE glue and SCM provider come from AOSP kernel/common
4c7c54d5282535632ad82a459d9a58e130a0452c (android12-5.10), respectively
from drivers/scsi/ufs and drivers/firmware. Build both modules in the same
external Kbuild invocation against the exact ACK tree and Module.symvers.
The GKI configuration used by this directory already builds the common UFS
core and UFS crypto support, but does not build the Qualcomm host or SCM.
Do not install a duplicate SCM provider. The dependency on SCM supplies
the standard Qualcomm ICE API used by the host; it does not change the
GKI export allowlist.

This is a source integration step only. It does not provide the board's
Lahaina HWKM wrapped-key compatibility or claim that existing Android data
can be mounted. Board DT bindings, power, interconnect, PHY, IOMMU, firmware
and data-format compatibility must be independently validated before use.

The Qualcomm PDC wake IRQ provider also uses SCM for the secure interrupt
configuration range. Build its module with this same Kbuild group so its
private SCM imports can be verified by modpost. Keep the upstream qcom,pdc
binding and validate the TLMM wakeup parent against the board DT before
use. This does not establish suspend or resume functionality.

The ARM SMMU units come from ACK 4c7c54d5282535632ad82a459d9a58e130a0452c.
The Qualcomm implementation selector backports the SM8350 match from
upstream d8498b1e4ecc75d023c59acb30e15e3d8d8f07ea to the equivalent dispatch
site in 5.10. The module does not bind the legacy qcom,qsmmu-v500 node.
The board's TBU resources, IOMMU stream mapping and policy must be resolved
and validated separately. This is not a replacement for DMA isolation.
