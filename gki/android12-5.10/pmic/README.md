# SPMI and PMIC provider modules

Source provenance: Android Common Kernel android12-5.10 commit
4c7c54d5282535632ad82a459d9a58e130a0452c.

| Local file | Pinned source |
|---|---|
| spmi-pmic-arb.c | drivers/spmi/spmi-pmic-arb.c |
| spmi-pmic-mfd.c | drivers/mfd/qcom-spmi-pmic.c |
| spmi-regmap.c | drivers/base/regmap/regmap-spmi.c |
| qcom_spmi-regulator.c | drivers/regulator/qcom_spmi-regulator.c |
| rtc-pm8xxx.c | drivers/rtc/rtc-pm8xxx.c |
| pmic-typec.c | drivers/usb/typec/qcom-pmic-typec.c |

The arbiter, MFD, regmap bus, regulator and RTC implementation files are
unchanged. The Type-C source calls local role-name parsers instead of the
unexported typec_find_port_power_role and typec_find_port_data_role helpers.
The local parsers retain the corresponding source/destination enum mapping.
Composite module names differ from constituent object names as required by
Kbuild. The regmap SPMI implementation is linked into the MFD because the
pinned GKI does not supply it.

The legacy board tree describes a downstream SPMI-v2 child model and PMIC
peripherals. Native driver matches must be verified individually. Building
these modules does not prove that the native PMIC MFD recognizes each board
child, that the RTC layout matches or that the PM8150B Type-C implementation
supports the PM8350B/firmware-managed connection. Do not relabel incompatible
PMIC children to make a probe succeed.

Load the arbiter before its MFD and child providers. Check actual SPMI bus
and child bindings, read-only PMIC revision and RTC observations. Preserve
firmware power ownership and reserved peripheral permissions. Initial board
qualification has not yet reached these drivers; an earlier diagnostic init
failed during ELF loading before any module code executed.
