# SPDX-License-Identifier: GPL-2.0-only
ccflags-y += -I$(src)/include -DCONFIG_REGULATOR_PROXY_CONSUMER=1
ccflags-y += -DCONFIG_QCOM_COMMAND_DB_MODULE=1 -DCONFIG_QCOM_RPMH_MODULE=1
obj-m := mtp8350-legacy-rpmh-regulator.o mtp8350-legacy-gdsc-regulator.o
mtp8350-legacy-rpmh-regulator-y := rpmh-regulator.o proxy-consumer.o
mtp8350-legacy-gdsc-regulator-y := gdsc-regulator.o
