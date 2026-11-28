# SPDX-License-Identifier: GPL-2.0-only
ccflags-y += -I$(src) -DCONFIG_QCOM_RPMH_MODULE=1 -DCONFIG_QCOM_COMMAND_DB_MODULE=1
obj-m := cmd-db.o mtp8350-rpmh.o rpmhpd.o qcom-rpmh-regulator.o clk-rpmh.o
mtp8350-rpmh-y := rpmh-rsc.o rpmh.o
