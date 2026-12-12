# SPDX-License-Identifier: GPL-2.0-only
#
# The TEE driver is built as a vendor module. CONFIG_QSEECOM is not part of
# the GKI configuration, so declare it here for the driver's own headers.
ccflags-y += -DCONFIG_QSEECOM=1
ccflags-y += -I$(src)/include
ccflags-y += -I$(src)/../../compat/include
ccflags-y += -include $(src)/../../compat/include/vendor-kernel-compat.h
# pr_fmt is redefined after the forced compat include; the remaining two
# warnings come from DMA_BIT_MASK()'s constant-folded 64-bit branch.
ccflags-y += -Wno-macro-redefined -Wno-shift-count-overflow -Wno-constant-conversion
obj-m := qseecom_dlkm.o
qseecom_dlkm-y := qseecom.o
qseecom_dlkm-$(CONFIG_COMPAT) += compat_qseecom.o
