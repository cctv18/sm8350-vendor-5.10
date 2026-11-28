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

The arbiter, MFD, regmap bus and regulator implementation files are
unchanged; RTC and GPIO additions are described below. The Type-C source calls local role-name parsers instead of the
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

The RTC now includes PMK8350 register data from upstream commit
c8f0ca8b7a4b91f637ccd9a55f37dbac73d6f6bf. The GPIO implementation is based
on the pinned 5.10 driver with same-hardware matches from
57c0a4f0a071be916e534d6f6e52dcf0cd8df8ba, parent SID/peripheral IRQ
translation from d36a97736b2cc9b13db0dfdf6f32b115ec193614, LV/MV subtype
support from 4af95d0937144d6df1b4f262d311cf2e0ace569a and corrected drive
strength encoding from 723e8462a4fe7138bacac528dcdc7d4484c690fd.
The copied pinctrl-utils.h is from the same pinned 5.10 source. The vendor
GPIO state retains its own pinctrl descriptor, avoiding private GKI
pinctrl_dev member access. No PMIC identity is relabeled to an older part.

The native arbiter v5 and all six SPMI MFD slave devices have been observed
to bind on the board. Child GPIO and RTC behavior remains under separate
qualification. Module insertion alone is not a child-function result.
