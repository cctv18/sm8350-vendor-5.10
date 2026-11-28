# SM8350 GCC experiment for Android 12 / 5.10

This external Qualcomm Global Clock Controller module keeps the driver and
its clock helpers outside the Android Common Kernel. It targets the
production GKI configuration with COMMON_CLK_QCOM disabled. Do not install it
alongside a second provider exporting the same Qualcomm clock helper symbols.

Source provenance (AOSP kernel/common, with Linux upstream commit IDs):

- GCC driver: 44c20c9ed37fa60e2a6df3f5aefa7b237b7839fb.
- SM8350 GCC bindings: a2e8c80845be43607e4957e9d10ec0c05df57a02.
- Common clock helpers: android12-5.10 at
  4c7c54d5282535632ad82a459d9a58e130a0452c, drivers/clk/qcom.
- Fixed Lucid 5LPE PLL and post-divider operations, extracted from
  f4c7e27aa4b60a77a581d8b542c4d56942ee81ef. The programmable PLL
  operations are not required by this driver.

With the matching compiler and a fully built arm64 GKI kernel object tree:

    make -C "$KERNEL_SRC" O="$KERNEL_OUT" ARCH=arm64 LLVM=1 LLVM_IAS=1 \
        CROSS_COMPILE=aarch64-linux-gnu- CROSS_COMPILE_COMPAT=arm-linux-gnueabi- \
        BRANCH=android12-5.10 KMI_GENERATION=9 M="$PWD" modules

The driver expects upstream qcom,gcc-sm8350 clock specifiers. The original
Lahaina device tree uses qcom,lahaina-gcc and incompatible clock numbering.
Do not flash with an unchanged board device tree. This source does not qualify
an independently updateable kernel or validate the board's boot path.

The board port also provides the camera, display and video AHB critical
clock gates at register offsets 0x26004, 0x27004 and 0x28004. Their selectors
200-202 follow the upstream SM8350 binding. The gates remain critical;
legacy consumers can resolve them without publishing dummy clock handles.
Device-tree GCC references use the native namespace and explicit XO/sleep
inputs. Four legacy PCIe/USB3 dummy PHY clocks are still unresolved and
must not be treated as implemented suppliers.
