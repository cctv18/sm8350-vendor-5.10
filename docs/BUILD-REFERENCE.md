Building the vendor modules
===========================

This is a reference for the two-repository model: the ACK kernel is built
from the kernel repository, the vendor modules from this repository, and
the two are joined inside a disposable kernel checkout.  The delivered
trees are not linked to each other.

Link layout inside the kernel checkout
--------------------------------------
    ln -s <vendor>/audio-kernel        techpack/audio
    ln -s <vendor>/camera-kernel       techpack/camera
    ln -s <vendor>/display-r5          techpack/display
    ln -s <vendor>/techpack/dataipa    techpack/dataipa
    ln -s <vendor>/techpack/video      techpack/video
    ln -s <vendor>/device-tree         arch/arm64/boot/dts/vendor
    ln -s <vendor>/qca-wifi-host-cmn   qcacld-3.0/cmn
    ln -s ../../drivers/pinctrl/core.h            audio-kernel/soc/core.h
    ln -s ../../drivers/pinctrl/pinctrl-utils.h   audio-kernel/soc/pinctrl-utils.h
    ln -s ../../drivers/base/regmap/internal.h    audio-kernel/include/soc/internal.h

The last three links are relative to audio-kernel/soc and
audio-kernel/include/soc and exist only while building.

Kernel-side Makefile and Kbuild changes
---------------------------------------
The GKI kernel is kept as close to ACK as possible.  Three changes are
required and are carried by the kernel repository branches:

1. Makefile: add techpack/video/include/uapi to the headers_install
   include list when the linked techpack/video directory exists, so the
   Venus UAPI headers are installed for camera and video modules.
2. techpack/Kbuild: enter the linked dataipa and video techpacks when the
   directories exist instead of requiring the in-tree copies.
3. arch/arm64/configs/mtp8350_gki_defconfig: board options layered on
   gki_defconfig:

       CONFIG_DRM_MSM=m
       CONFIG_QCA_CLD_WLAN=m
       CONFIG_CNSS2=y
       CONFIG_CNSS_QCA6490=y
       CONFIG_HIF_PCI=y
       CONFIG_RMNET_CORE=m CONFIG_RMNET_CTL=m
       CONFIG_RMNET_OFFLOAD=m CONFIG_RMNET_SHS=m
       CONFIG_QCOM_TSENS=m CONFIG_QCOM_SMEM=m CONFIG_QCOM_SMP2P=m
       CONFIG_QCOM_SMSM=m CONFIG_QCOM_GLINK=y CONFIG_QCOM_SCM=y
       CONFIG_QCOM_CLK_RPMH=y CONFIG_QCOM_CLK_SMD_RPM=y
       CONFIG_PINCTRL_SM8350=m CONFIG_QCOM_APR=m CONFIG_SND_SOC_QCOM=m

No vendor Kconfig symbol is introduced.

Building
--------
    export KERNEL_DIR=/path/to/ack-kernel
    export KERNEL_OUT=/path/to/ack-kernel-out
    export CLANG_DIR=/path/to/clang
    scripts/build-vendor-modules.sh /path/to/modules-out

KERNEL_OUT must already contain Image and Module.symvers from a kernel
built with the same source revision and compiler.  The script builds
audio, camera, display, datarmnet core/offload/shs, securemsm seccam and
the three WLAN chip variants, then strips debug information.

Packaging into vendor_boot
--------------------------
The modules are not written to the vendor partition.  They are placed in
a read-only ext4 image inside vendor_boot and overmounted at
/vendor/lib/modules by the first-stage init hook:

  * the image is built with mke2fs -t ext4 -b 4096 -m 0 -d <modules-out>
  * every module gets owner 0:0, mode 0644 and the
    security.selinux=u:object_r:vendor_file:s0 attribute
  * vendor_boot cmdline carries rdinit=/mtp-loop-init
  * /mtp-loop-init attaches the image read-only as loop0 and execs the
    original /init with its original argv
  * first-stage fstab gains the loop mount after /vendor

This keeps boot and vendor_boot independent of the vendor partition and
is the layout required by GKI 2.0.

KMI validation
--------------
For each release, build the module set against that ACK branch and check
that every imported symbol is in the branch Module.symvers with a matching
CRC.  A symbol that exists only as a kernel-internal export cannot be used;
implement the functionality in the vendor module or drop the optional
feature instead of changing the GKI KMI.
