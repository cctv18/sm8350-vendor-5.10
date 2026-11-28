# SPDX-License-Identifier: GPL-2.0-only
ccflags-y += -I$(src)/include
CFLAGS_rpmh-rsc.o += -I$(src)

obj-m += cmd-db.o qcom-rpmh.o icc-bcm-voter.o qnoc-lahaina.o
qcom-rpmh-y := rpmh-rsc.o rpmh.o
icc-bcm-voter-y := bcm-voter.o
qnoc-lahaina-y := lahaina.o icc-rpmh.o qnoc-qos.o

obj-m += rpmhpd.o qcom-rpmh-regulator.o clk-rpmh.o
