# SPDX-License-Identifier: GPL-2.0-only
#
# The loader calls into the SCM PAS interface.  CONFIG_QCOM_SCM is not set in
# the GKI configuration because the provider is built as an external module, so
# the inline stubs in <linux/qcom_scm.h> would otherwise be compiled in and
# every PAS request would fail with -ENODEV.
ccflags-y += -DCONFIG_QCOM_SCM=1

obj-m := qcom_mdt_loader.o
qcom_mdt_loader-y := mdt_loader.o
