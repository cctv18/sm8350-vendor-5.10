# SPDX-License-Identifier: GPL-2.0-only
# Use the private UFS host ABI from the exact matching ACK source tree.
ccflags-y += -I$(srctree)/drivers/scsi/ufs -DCONFIG_QCOM_SCM_MODULE=1
obj-m := qcom-scm.o ufs_qcom.o qcom-pdc.o
qcom-scm-y := qcom_scm.o qcom_scm-smc.o qcom_scm-legacy.o
ufs_qcom-y := ufs-qcom.o ufs-qcom-ice.o

# The SMMU and SCM providers share one modpost invocation.
obj-m += arm_smmu.o
arm_smmu-y := smmu/arm-smmu.o smmu/arm-smmu-impl.o smmu/arm-smmu-nvidia.o smmu/arm-smmu-qcom.o
