# SPDX-License-Identifier: GPL-2.0-only
obj-m := service-locator.o service-notifier.o
ccflags-y += -I$(src)/include -I$(src)/../pil/include
ccflags-y += -DCONFIG_MSM_SUBSYSTEM_RESTART=1
ccflags-y += -DCONFIG_MSM_SERVICE_LOCATOR=1 -DCONFIG_MSM_SERVICE_NOTIFIER=1
