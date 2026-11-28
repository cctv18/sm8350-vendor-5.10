# SPDX-License-Identifier: GPL-2.0-only
#
# The GKI kernel does not build regmap-spmi, so the PMIC MFD carries a copy
# of the upstream regmap SPMI bus.  The Type-C provider uses local role-name
# helpers because the Type-C class does not export them.
obj-m := spmi-pmic-arb.o qcom_spmi-regulator.o rtc-pm8xxx.o
obj-m += qcom-spmi-pmic.o qcom-pmic-typec.o
qcom-spmi-pmic-y := qcom-spmi-pmic.o spmi-regmap.o
qcom-pmic-typec-y := qcom-pmic-typec.o typec-roles.o
