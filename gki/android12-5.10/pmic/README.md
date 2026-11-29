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

## Same-hardware ADC7, temperature alarm and SDAM providers

The following files originate from Qualcomm CodeLinaro
clo/la/kernel/msm-5.10, branch kernel.lnx.5.10.r1-rel, commit
f0d3a745fcd8d11ba17e0747b72ed337c174def4:

| Local file | Upstream path |
|---|---|
| spmi-adc5.c | drivers/iio/adc/qcom-spmi-adc5.c |
| qcom-vadc-common.c | drivers/iio/adc/qcom-vadc-common.c |
| qcom-vadc-common.h | drivers/iio/adc/qcom-vadc-common.h |
| qcom,spmi-vadc.h | include/dt-bindings/iio/qcom,spmi-vadc.h |
| adc-tm-clients.h | include/linux/adc-tm-clients.h |
| qcom-spmi-temp-alarm.c | drivers/thermal/qcom/qcom-spmi-temp-alarm.c |
| qcom-spmi-sdam.c | drivers/nvmem/qcom-spmi-sdam.c |

The ADC7 channel and scaling tables include the charger, SMB139x and
current-feedback inputs described by the board tree but missing from the
pinned common-kernel ADC driver. Local header includes keep this dependency
set together without overriding common-kernel headers. The channel-array
bound check rejects the first index beyond the array. The RAW read callback
is retained alongside PROCESSED reads for existing IIO consumers.

The temperature-alarm driver retains PMIC7 TEMP_DAC and TEMP_LITE support.
Trip type and temperature are obtained through thermal-zone public callbacks,
not by copying the kernel-private thermal_trip layout or thermal_core.h.
The exported OF trip-count and validity helpers are declared with their
original prototypes. SDAM is unchanged from the pinned implementation.

Load the PMIC arbiter and MFD, then the GPIO providers before the ADC.
Temperature-alarm consumers follow the ADC. On-board early-boot observations
have returned integers for all 35 original IIO input files, five PMIC thermal
temperatures and read-only four-byte SDAM windows on seven devices. They do
not certify all readings or thermal interrupt/shutdown policy. In particular,
the wireless-charger thermistor differs from the original Android baseline
and remains under investigation; charger/ADC-TM consumers are not yet fully
ported. Do not treat module insertion, CRC matching or a diagnostic ramdisk
boot as complete Android or whole-device qualification.

## ADC thermal monitor and PMIC revision provider

The adc-tm directory imports drivers/thermal/qcom/adc-tm.c, adc-tm-common.c,
adc-tm5.c, adc-tm7.c and adc-tm.h, include/linux/adc-tm-clients.h,
include/linux/qpnp/qpnp-revid.h and drivers/platform/msm/qpnp-revid.c from
the same Qualcomm msm-5.10 commit f0d3a745fcd8d11ba17e0747b72ed337c174def4.
Only the two downstream header includes are redirected to sibling files.
The four ADC-TM objects form one qcom-adc-tm module. Module-local
CONFIG_QTI_ADC_TM_MODULE and CONFIG_QPNP_REVID_MODULE selectors expose
provider declarations; these are not changes to common-kernel configuration.

Load qpnp-revid and qcom-adc-tm after the arbiter, MFD, GPIO and ADC providers.
The actual qcom,adc-tm7 board child has bound to qcom,adc-tm on hardware,
and ADC-backed thermal-zone reads have returned temperature values. The
wireless-charger thermistor remains about 51 C both before and after loading
ADC-TM while the original Android baseline is about 24 C. Loading ADC-TM is
therefore not a demonstrated fix for that discrepancy. Thermal interrupt,
threshold notification, suspend and shutdown behavior still require separate
qualification; keep the original protection policy enabled throughout.

## V5 peripheral write ownership

Restore the write-EE check in pmic_arb_offset_v5 from Qualcomm CodeLinaro
clo/la/kernel/msm-5.10, commit f0d3a745fcd8d11ba17e0747b72ed337c174def4,
drivers/spmi/spmi-pmic-arb.c. The same check exists in the original board
kernel. Reject foreign-EE writes with EPERM before touching the APID write
window. Observer reads remain allowed and owned writes keep their offsets.
Do not change firmware ownership or use another execution environment to
bypass a rejected access. A diagnostic write to the foreign GPIO2 peripheral
has demonstrated why an unchecked MMIO write can cause a fatal bus abort.
This guard is not a workaround for the wireless thermistor discrepancy.

Run check-owner-offset.py with the driver source and a disposable host-output
directory to check foreign writes, observer reads, owned offsets and missing
PPIDs using the actual extracted offset function.
