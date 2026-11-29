# SPDX-License-Identifier: GPL-2.0-only
obj-m := qcom-glink-native.o qcom-glink-smem.o qcom-subsystem-notif.o
qcom-glink-native-y := qcom_glink_native.o
qcom-glink-smem-y := qcom_glink_smem.o
qcom-subsystem-notif-y := subsystem_notif.o
# Select the real module APIs instead of the disabled in-header stubs.
ccflags-y += -DCONFIG_RPMSG_QCOM_GLINK_SMEM=1 -DCONFIG_MSM_SUBSYSTEM_RESTART=1

obj-m += glink-probe.o qcom-glink-spss.o
glink-probe-y := glink_probe.o
qcom-glink-spss-y := qcom_glink_spss.o
ccflags-y += -I$(src)/../pil/include -DCONFIG_RPMSG_QCOM_GLINK_SPSS=1

obj-m += msm_glink_ssr.o
