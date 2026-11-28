# Lahaina SPMI/PMIC provider modules

The SM8350 platform describes its PMIC topology under the SPMI arbiter at
`soc/qcom,spmi@c440000`: PM8350, PM8350B, PM8350C, PMK8350, PMR735A and
PMR735B.  The GKI kernel keeps `CONFIG_SPMI=y` but leaves
`CONFIG_SPMI_MSM_PMIC_ARB` unset, so neither the arbiter nor any of the
PMIC child drivers exist in a stock GKI build.  Without the arbiter the
regulator, RTC and Type-C providers below have no bus to bind to.

| Object | Source | Purpose |
|---|---|---|
| `spmi-pmic-arb.ko` | `drivers/spmi/spmi-pmic-arb.c` | SPMI bus controller |
| `qcom-spmi-pmic.ko` | `drivers/mfd/qcom-spmi-pmic.c` | PMIC revision/child enumeration |
| `qcom_spmi-regulator.ko` | `drivers/regulator/qcom_spmi-regulator.c` | SPMI regulator providers |
| `rtc-pm8xxx.ko` | `drivers/rtc/rtc-pm8xxx.c` | PMIC RTC |
| `qcom-pmic-typec.ko` | `drivers/usb/typec/qcom-pmic-typec.c` | PMIC Type-C port |

All five files are unmodified copies of the corresponding files in the
Android Common Kernel `android12-5.10` branch at
`4c7c54d5282535632ad82a459d9a58e130a0452c`; the Kbuild file only groups
them into out-of-tree modules.  Keeping them here lets the vendor tree
supply the PMIC stack without patching the GKI kernel, so the kernel can
still be replaced independently.

Load order matters: `spmi-pmic-arb` must be probed before
`qcom-spmi-pmic`, and both before the regulator, RTC and Type-C drivers.
