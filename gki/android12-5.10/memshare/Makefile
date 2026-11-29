# SPDX-License-Identifier: GPL-2.0-only
obj-m := memshare.o
memshare-y := msm_memshare.o heap_mem_ext_v01.o
ccflags-y += -I$(src)/../pil/include
ccflags-y += -DCONFIG_MSM_SUBSYSTEM_RESTART=1 -DCONFIG_QCOM_SECURE_BUFFER=1
