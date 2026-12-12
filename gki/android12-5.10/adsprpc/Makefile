# SPDX-License-Identifier: GPL-2.0-only
obj-m += adsprpc.o
adsprpc-y := adsprpc_main.o adsprpc_compat_main.o
ccflags-y += -I$(src)/include -I$(src) -I$(src)/../../compat/include
ccflags-y += -DCONFIG_MSM_FASTRPC=1
# secure_buffer.ko provides hyp_assign_*; without this the header falls back to
# a -EINVAL stub, which breaks remote-heap assignment for the audio/sensors PDs.
ccflags-y += -DCONFIG_QCOM_SECURE_BUFFER=1
