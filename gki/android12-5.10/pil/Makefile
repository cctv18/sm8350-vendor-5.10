# SPDX-License-Identifier: GPL-2.0-only
obj-m := subsystem-restart.o peripheral-loader.o subsys-pil-tz.o secure_buffer.o qmi_helpers.o qrtr.o
subsystem-restart-y := msm_subsystem_restart.o ramdump.o sysmon-qmi.o
qmi_helpers-y := qmi_encdec.o qmi_interface.o
qrtr-y := af_qrtr.o ns.o
ccflags-y += -I$(src)/include -I$(src) -I$(src)/../storage
ccflags-y += -DCONFIG_QCOM_SCM_MODULE=1 -DCONFIG_MSM_SUBSYSTEM_RESTART=1
ccflags-y += -DCONFIG_MSM_PIL=1 -DCONFIG_QCOM_SECURE_BUFFER=1
ccflags-y += -DCONFIG_MSM_SYSMON_COMM=1 -DCONFIG_INTERCONNECT_QCOM=1

obj-m += qrtr-smd.o
obj-m += pdr/
