# SPDX-License-Identifier: GPL-2.0-only
ccflags-y += -DCONFIG_THERMAL_TSENS_MODULE=1 -DCONFIG_QCOM_SCM_MODULE=1 -I$(src)
obj-m := msm_tsens.o
msm_tsens-y := msm-tsens.o tsens2xxx.o tsens-dbg.o tsens-mtc.o tsens-calib.o
