# SPDX-License-Identifier: GPL-2.0-only
#
# kbuild refuses a composite module that contains an object named after the
# module itself, so the MFD and Type-C sources are renamed while the built
# modules keep their upstream names (qcom-spmi-pmic.ko, qcom-pmic-typec.ko).
#
# The GKI kernel does not build regmap-spmi, so the PMIC MFD carries a copy
# of the upstream regmap SPMI bus.  The Type-C provider uses local role-name
# helpers because the Type-C class does not export them.
obj-m := spmi-pmic-arb.o qcom_spmi-regulator.o rtc-pm8xxx.o
obj-m += qcom-spmi-pmic.o qcom-pmic-typec.o
qcom-spmi-pmic-y := spmi-pmic-mfd.o spmi-regmap.o
qcom-pmic-typec-y := pmic-typec.o typec-roles.o

obj-m += pinctrl-spmi-gpio.o

# ADC5/7 uses the same pinned VADC helpers as its channel metadata.
obj-m += qcom-spmi-adc5.o qcom-spmi-temp-alarm.o qcom-spmi-sdam.o
qcom-spmi-adc5-y := spmi-adc5.o qcom-vadc-common.o

obj-m += adc-tm/
obj-m += refgen.o
obj-m += pwrkey/
