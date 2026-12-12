# SPDX-License-Identifier: GPL-2.0-only
obj-m := pmic_glink.o qti_battery_charger_main.o

qti_battery_charger_main-y := qti_battery_charger.o qti_typec_class.o

ccflags-y += -I$(src)/include -Wno-error
ccflags-y += -DCONFIG_MSM_SERVICE_LOCATOR=1 -DCONFIG_MSM_SERVICE_NOTIFIER=1 -DCONFIG_MSM_SUBSYSTEM_RESTART=1
ccflags-y += -DCONFIG_QTI_PMIC_GLINK=1 -DCONFIG_QTI_BATTERY_CHARGER=1
