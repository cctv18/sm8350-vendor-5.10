# Building the vendor modules

The vendor repository is a companion to the `msm-5.4` kernel repository.
It is not built on its own: the kernel tree supplies `Module.symvers`,
the arm64 toolchain plumbing and the techpack entry points.  The two
repositories stay separate and are joined by links inside a disposable
kernel checkout.

## Link layout

Run these from the root of the kernel checkout:

```sh
ln -s /path/to/vendor/audio-kernel       techpack/audio
ln -s /path/to/vendor/camera-kernel      techpack/camera
ln -s /path/to/vendor/display-r5         techpack/display
ln -s /path/to/vendor/techpack/dataipa   techpack/dataipa
ln -s /path/to/vendor/techpack/video     techpack/video
ln -s /path/to/vendor/device-tree        arch/arm64/boot/dts/vendor
ln -s /path/to/vendor/qca-wifi-host-cmn  qcacld-3.0/cmn
ln -s ../../drivers/pinctrl/core.h        audio-kernel/soc/core.h
ln -s ../../drivers/pinctrl/pinctrl-utils.h audio-kernel/soc/pinctrl-utils.h
ln -s ../../drivers/base/regmap/internal.h audio-kernel/include/soc/internal.h
```

The three audio header links are relative to `audio-kernel/soc` and
`audio-kernel/include/soc` respectively; they only exist during a build
and are not part of the repository.

## Kernel-side requirements

The baseline kernel already carries the required Kbuild changes:

* `Makefile`: `techpack-dirs` is extended when `techpack/video/include/uapi`
  exists, so the linked Venus UAPI subtree is installed with `headers_install`.
* `techpack/Kbuild`: the linked `dataipa` and `video` techpacks are entered
  when their directories are present, instead of being hard-coded to the
  in-tree copies.
* `arch/arm64/configs/mtp8350_defconfig` enables the Qualcomm clock,
  interconnect, pinctrl and regulator providers that the vendor modules
  import, and sets `CONFIG_DRM_MSM=m`, `CONFIG_RMNET_CORE=m`,
  `CONFIG_RMNET_CTL=m`, `CONFIG_RMNET_OFFLOAD=m`, `CONFIG_RMNET_SHS=m`,
  `CONFIG_QCA_CLD_WLAN=m`, `CONFIG_CNSS_QCA6490=y` and `CONFIG_HIF_PCI=y`.

No vendor-specific Kconfig symbol is added to the kernel: the external
modules are selected on their own `make M=` command lines.

## Building

```sh
export KERNEL_DIR=/path/to/msm-5.4
export KERNEL_OUT=/path/to/kernel-out
export CLANG_DIR=/path/to/clang-r383902b1
scripts/build-vendor-modules.sh /path/to/modules-out
```

`KERNEL_OUT` must already contain `Image` and `Module.symvers` from a
kernel build made with the same compiler and the same source revision.
The script strips debug information from every module, matching the
layout used by the vendor image.

The WLAN driver is built three times.  The MTP8350 uses WCN6855
(QCA6490, PCI device id `0x1103`), so `qca_cld3_wlan.ko` is built with
the `default` profile, `CONFIG_CNSS_QCA6490=y` and
`DYNAMIC_SINGLE_CHIP=wlan`.  The latter must match `DEVNAME`; it selects
the `/etc/wifi/wlan/WCNSS_qcom_cfg.ini` configuration path.  The two
alternative modules are built for the QCA6390 and QCA6750 variants so
the same image can boot other boards that carry them.

## Module metadata

`modules-metadata/` contains the `modules.load`, `modules.dep`,
`modules.alias`, `modules.softdep` and `modules.blocklist` files that
belong to `/lib/modules` on the vendor partition.  They are derived from
the vendor image shipped with the device, with the two test modules that
are not built here (`assign_test_driver`, `csptest_driver`) removed from
`modules.load` and `modules.dep`.  Install them next to the modules;
`vendor_modprobe.sh` reads `modules.blocklist`, and `modprobe` needs the
dependency and alias files.

Every module must be installed with owner `0:0`, mode `0644`, and the
`security.selinux` extended attribute set to `u:object_r:vendor_file:s0`.
A module without that attribute is unreadable for `vendor_modprobe` and
will silently fail to load at boot even though a manual `insmod` from a
root shell succeeds.

## Installing into an image

The modules live in `/lib/modules` of the `vendor` logical partition
(the `vendor_a` slot), not in `vendor_boot`.  `vendor_boot` carries only
`lib/modules/msm_drm.ko`, which is needed before the vendor partition is
mounted.  Replace both sets together when changing the kernel ABI.