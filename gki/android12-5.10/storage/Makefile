# SPDX-License-Identifier: GPL-2.0-only
# Use the private UFS host ABI from the exact matching ACK source tree.
ccflags-y += -I$(srctree)/drivers/scsi/ufs -DCONFIG_QCOM_SCM_MODULE=1
obj-m := qcom-scm.o ufs_qcom.o qcom-pdc.o
qcom-scm-y := qcom_scm.o qcom_scm-smc.o qcom_scm-legacy.o
ufs_qcom-y := ufs-qcom.o ufs-qcom-ice.o
