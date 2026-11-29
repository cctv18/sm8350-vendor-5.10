# Synopsys FEMTO high-speed USB PHY

The source is retained without changes from AOSP common android12-5.10
commit 4c7c54d5282535632ad82a459d9a58e130a0452c:

- drivers/phy/qualcomm/phy-qcom-snps-femto-v2.c

Build it with the same kernel configuration and symbol versions as the
other board modules. The native DWC3 core and Qualcomm glue are already
built into the pinned GKI image. The PHY is an external vendor module.

The native binding uses qcom,usb-snps-hs-7nm-phy, generic phys and phy-names,
a ref clock, a reset and vdda-pll/vdda18/vdda33 supplies. The downstream
qcom,usb-hsphy-snps-femto binding and usb-phy references are not equivalent.
The native glue maps QSCRATCH at 0x0a6f8800, not the DWC3 core resource.
A same-hardware reference is ACK android14-6.1 commit
 dd2874e8da554a477f07d28d622ef621f6a3dc6c,
arch/arm64/boot/dts/qcom/sm8350.dtsi.

An isolated high-speed peripheral diagnostic enumerated a real DWC3 UDC
and exchanged an identical ACM payload in both directions. That experiment
held the legacy USB GDSC on and used fixed peripheral mode. It is not the
production power-management or USB role-switch design. It does not certify
SuperSpeed, Type-C, host mode, suspend/resume, EUD coexistence or Android
USB function integration. The diagnostic DT is intentionally not installed
as the default board tree. Preserve the fail-closed SMMU policy.
