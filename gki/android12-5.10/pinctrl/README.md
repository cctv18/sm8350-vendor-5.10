# SM8350 TLMM for Android 12 / 5.10

The module groups the Android Common Kernel Qualcomm pinctrl core from
4c7c54d5282535632ad82a459d9a58e130a0452c with the upstream SM8350 driver
at db66f2829caa82cebafba9d7b6b8d31db45bec7f, including the corrected UFS
and SDC offsets. The private pinctrl headers come from the same 5.10
revision as the core. Do not load alongside another copy of pinctrl-msm.

Build the qcom subdirectory with the pinned compiler and prepared GKI
object tree. For the linked module, use that build's Module.symvers.
The driver matches qcom,sm8350-tlmm; a stock qcom,lahaina-pinctrl node
cannot be changed to that string alone. Both the register ranges and
board pin groups need a separate device-tree review. Wake interrupts
need a working PDC provider; do not suppress that dependency.
