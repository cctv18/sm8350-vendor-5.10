# Lahaina vendor modules and board device trees

This repository carries the out-of-tree Qualcomm vendor modules and the
board device-tree sources for the MTP8350 (SM8350 LahainaP) Android 11
baseline.  It is maintained as a single-branch (`main`) repository,
independently of the companion `msm-5.4` kernel repository.

## Layout

| Path | Contents |
|---|---|
| `audio-kernel/` | Lahaina audio techpack (`*_dlkm.ko`) |
| `camera-kernel/` | Lahaina camera driver (`camera.ko`), 16700 release |
| `display-r5/` | Lahaina R5 display driver (`msm_drm.ko`) |
| `datarmnet/` | RMNET core driver |
| `datarmnet-ext/` | RMNET offload and SHS drivers |
| `qcacld-3.0/` | WLAN host driver |
| `qca-wifi-host-cmn/` | WLAN host common code |
| `fw-api/` | WLAN firmware interface headers |
| `techpack/dataipa/` | IPA and GSI driver |
| `techpack/video/` | Venus video driver |
| `device-tree/` | Lahaina and MTP8350 device-tree sources |
| `securemsm/seccam_driver/` | SECCAM SCM test driver (source reconstruction) |
| `modules-metadata/` | `/lib/modules` metadata for the vendor image |
| `scripts/` | build helpers |

`device-tree/qcom/mtp8350-lahaina.dts` and
`device-tree/qcom/mtp8350-lahainap-mtp-overlay.dts` are the two sources
that reproduce the MTP8350 DTB and DTBO extracted from the device.

## Upstream provenance

Each import commit records the upstream URL and commit identifier.  The
imported trees were compared file-by-file against the CodeLinaro trees
fetched at those revisions.  No difference was found except the local
changes listed below.

| Directory | Upstream | Commit |
|---|---|---|
| `audio-kernel` | `platform/vendor/opensource/audio-kernel` | `d5397f5c5813bbffaa7526ea0a0433c012adc746` |
| `camera-kernel` | `platform/vendor/opensource/camera-kernel` | `91bd85941e5ce227446b539072eae46d7e16c0f5` |
| `display-r5` | `platform/vendor/opensource/display-drivers` | `4852f49fbe3d6092b86bc50aadcebd19f4fe0585` |
| `datarmnet` | `platform/vendor/qcom-opensource/datarmnet` | `af7b029c04b160c96d03c613b0ec9b7aff787703` |
| `datarmnet-ext` | `platform/vendor/qcom-opensource/datarmnet-ext` | `44cc524a14301e6dad08d3e9e2955bfbc8a7afd2` |
| `qcacld-3.0` | `platform/vendor/qcom-opensource/wlan/qcacld-3.0` | `1edc28df9b2b59a60f82ee6e6ac67127760a146a` (2.0.8.17E) |
| `qca-wifi-host-cmn` | `platform/vendor/qcom-opensource/wlan/qca-wifi-host-cmn` | `0b286aa1c9c40c548c9cf5e158583ef45f75e844` |
| `fw-api` | `platform/vendor/qcom-opensource/wlan/fw-api` | `53e46d312e60b1b16157fca02e9e5ef5f0196521` |
| `techpack/dataipa` | `platform/vendor/opensource/dataipa` | `431df715d1b4dde545caf7d24e2a5245134ee4af` |
| `techpack/video` | `platform/vendor/opensource/video-driver` | `4ade85e8ddd36adfc8f1ad8203566c736d774320` |

The base URL is `https://git.codelinaro.org/clo/la/`.  The two `datarmnet`
repositories require authentication on the CodeLinaro instance; their
trees are preserved from the previous baseline and the declared
revisions above are the ones recorded by that baseline.

The device-tree snapshot was recovered from the previous baseline.  The
two MTP8350 sources reproduce vendor_boot DTB index 2 and DTBO index 21
byte for byte; the combined tree is not attributed to an unverified
upstream commit.

## Local changes

* `camera-kernel/Kbuild` enumerates headers with `find -H` so the camera
  driver builds when its module root is a symbolic link.
* The WLAN helper builds the QCA6490 host driver for this board with the
  `default` profile and `DYNAMIC_SINGLE_CHIP=wlan`; the config path encodes
  that name, so it must match `DEVNAME`.
* `datarmnet/core` and `datarmnet-ext/shs` use a relocatable trace-header
  include path instead of the Android source-tree layout.
* `securemsm/seccam_driver/` is a source reconstruction of the shipped
  `seccam_driver.ko`.  See `docs/security-test-modules.md`.

## Verification

The following values were measured while building this tree against the
kernel repository and flashing the result to the engineering unit:

| Object | Value |
|---|---|
| Kernel configuration | `e5fd2a5318e2c1ae87f15dbc1feabe1778f06391b91ab5ec41d11594f6fcb7bb` |
| `mtp8350-lahaina.dtb` | `cf52ae76f5784c606a41c50d862dbd9d58bcc3b0775138931aa326cde89b60db` |
| `mtp8350-lahainap-mtp-overlay.dtbo` | `e11ca613630af6d4ddc7a98544326db5737f7e14cc51002f0f4f72d5d69d43c8` |
| Rebuilt kernel `Image` | `0b591b726d5c902034d71391d7309ea9613f229fd208ee8f672f2775f4319c8b` (46,402,048 bytes) |
| Boot image carrying that `Image` | `3eecb2899757488464f24d0445c4834cb0b27c4e1b469185f0356afe93498602` |
| Vendor image | `ad49341f8fa71591288a7f454c2d70483591a61d8be46845ff860fa367b7e93d` |
| Vendor boot image | `be43ee27665ce3d0e97a4d853d1c89b30df3bafa5610762addb7fc1dab0efd84` |
| Stock `boot_a` kernel payload | `18b0552d800dd93590f3a2d9601b7754786b5b0ef94e23f4507b2f3e424bbb28` (46,402,048 bytes) |

The configuration and the two device-tree outputs reproduce the device
byte for byte.  The rebuilt kernel `Image` is not claimed to be
byte-identical to the stock payload: the public source snapshot and the
vendor build differ in code generation, and the build directory is part of
the CFI type hashes.  Both images are 46,402,048 bytes and expose the same
module ABI; the rebuilt one was booted on the unit and used for the
validation below.

All 90 modules installed in `/vendor/lib/modules` were built from this tree
and their on-device SHA-256 values match the build output.  All imports of
every module in the original `vendor_a` image are resolved by the rebuilt
kernel plus the rebuilt external modules; the rebuilt set also resolves all
of its own imports.  See `docs/security-test-modules.md` for the static
audit of the three security test modules and `docs/device-validation.md` for
the hardware results.

## Building

The vendor tree is designed to be linked below the kernel checkout only
for the duration of a build.  The delivered repository contains no such
links.  The reference script in the delivery archive exports both
repositories with `git archive`, creates the links in that disposable
copy and then compiles.

The link locations are:

| Link | Target |
|---|---|
| `KERNEL/vendor-lahaina` | exported vendor repository |
| `KERNEL/techpack/dataipa` | `vendor-lahaina/techpack/dataipa` |
| `KERNEL/techpack/video` | `vendor-lahaina/techpack/video` |
| `KERNEL/techpack/audio` | `vendor-lahaina/audio-kernel` |
| `KERNEL/techpack/camera` | `vendor-lahaina/camera-kernel` |
| `KERNEL/techpack/display` | `vendor-lahaina/display-r5` |
| `KERNEL/arch/arm64/boot/dts/vendor` | `vendor-lahaina/device-tree` |
| `VENDOR/qcacld-3.0/cmn` | `../qca-wifi-host-cmn` |

The audio module additionally expects private kernel headers at three
fixed relative positions; the reference script creates those aliases in
the disposable copy only.  The exact compiler invocation, the kernel
Makefile/Kconfig changes and the configuration options are documented in
`BUILD.md` in the delivery archive.