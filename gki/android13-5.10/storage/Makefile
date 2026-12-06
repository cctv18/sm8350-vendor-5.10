# SPDX-License-Identifier: GPL-2.0-only
# Use the private UFS host ABI from the exact matching ACK source tree.
ccflags-y += -I$(src)/../compat/include
ccflags-y += -I$(srctree)/drivers/scsi/ufs -DCONFIG_QCOM_SCM_MODULE=1
ccflags-y += -I$(src)/../ice-hwkm/include -DCONFIG_QTI_CRYPTO_COMMON_MODULE=1
CFLAGS_ufs-qcom-ice.o += -DCONFIG_QTI_HW_KEY_MANAGER_MODULE=1
obj-m := qcom-scm.o ufs_qcom.o qcom-pdc.o
qcom-scm-y := qcom_scm.o qcom_scm-smc.o qcom_scm-legacy.o
ufs_qcom-y := ufs-qcom.o ufs-qcom-ice.o

ccflags-y += -I$(src)/smmu -I$(src)/smmu/include -DCONFIG_ARM_SMMU=1
CFLAGS_smmu/qcom-iommu-util.o += -DQCOM_IOMMU_UTIL_IMPLEMENTATION=1
CFLAGS_smmu/iommu-logger.o += -DCONFIG_QTI_IOMMU_SUPPORT_MODULE=1

# Preserve the board fail-closed default in the external SMMU build.
CFLAGS_smmu/arm-smmu.o += -DCONFIG_ARM_SMMU_DISABLE_BYPASS_BY_DEFAULT=1
CFLAGS_smmu/arm-smmu.o += -DCONFIG_QCOM_SECURE_BUFFER=1

# The SMMU and SCM providers share one modpost invocation.
obj-m += qcom_iommu_util.o
qcom_iommu_util-y := smmu/qcom-iommu-util.o smmu/qcom-io-pgtable-arm.o

obj-m += iommu_logger.o
iommu_logger-y := smmu/iommu-logger.o

obj-m += arm_smmu.o
arm_smmu-y := smmu/arm-smmu.o smmu/arm-smmu-impl.o smmu/arm-smmu-nvidia.o \
	smmu/arm-smmu-qcom.o smmu/arm-smmu-qcom-pm.o smmu/arm-smmu-debug.o

# Qualcomm Lahaina TLMM pin controller, built from the matching CLO 5.10 source.
ccflags-y += -I$(src)/pinctrl -I$(srctree)/drivers/pinctrl/qcom
obj-m += pinctrl_lahaina.o
pinctrl_lahaina-y := pinctrl/pinctrl-lahaina.o pinctrl/pinctrl-msm.o

# Qualcomm EUD provider required by the legacy ssusb extcon link.
obj-m += msm-eud.o
CFLAGS_msm-eud.o += -DCONFIG_QCOM_SCM=1
