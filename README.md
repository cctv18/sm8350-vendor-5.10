# Lahaina vendor modules and board device trees

This repository carries the out-of-tree Qualcomm vendor modules and the
board device-tree sources for the MTP8350 (SM8350 LahainaP) Android 11
baseline.  It is maintained as a single-branch (`main`) repository,
independently of the companion `msm-5.4` kernel repository.

## Layout

| Path | Contents |
|---|---|
| `audio-kernel/` | Lahaina audio techpack (`*_dlkm.ko`) |
| `camera-kernel/` | Lahaina camera driver (`camera.ko`) |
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

`device-tree/qcom/mtp8350-lahaina.dts` and
`device-tree/qcom/mtp8350-lahainap-mtp-overlay.dts` are the two sources
that reproduce the MTP8350 DTB and DTBO extracted from the device.

## Upstream provenance

Each import commit records the upstream URL and commit identifier.  The
imported trees were compared against the corresponding CodeLinaro
archives; the imports are byte-identical apart from the local changes
listed below.

| Directory | Upstream | Commit |
|---|---|---|
| `audio-kernel` | `platform/vendor/opensource/audio-kernel` | `d5397f5c5813bbffaa7526ea0a0433c012adc746` |
| `camera-kernel` | `platform/vendor/opensource/camera-kernel` | `abf580c09c83f358483bcbbc255a827179eb48cc` |
| `display-r5` | `platform/vendor/opensource/display-drivers` | `4852f49fbe3d6092b86bc50aadcebd19f4fe0585` |
| `datarmnet` | `platform/vendor/qcom-opensource/datarmnet` | `af7b029c04b160c96d03c613b0ec9b7aff787703` |
| `datarmnet-ext` | `platform/vendor/qcom-opensource/datarmnet-ext` | `44cc524a14301e6dad08d3e9e2955bfbc8a7afd2` |
| `qcacld-3.0` | `platform/vendor/qcom-opensource/wlan/qcacld-3.0` | `1edc28df9b2b59a60f82ee6e6ac67127760a146a` (2.0.8.17E) |
| `qca-wifi-host-cmn` | `platform/vendor/qcom-opensource/wlan/qca-wifi-host-cmn` | `0b286aa1c9c40c548c9cf5e158583ef45f75e844` |
| `fw-api` | `platform/vendor/qcom-opensource/wlan/fw-api` | `53e46d312e60b1b16157fca02e9e5ef5f0196521` |
| `techpack/dataipa` | `platform/vendor/opensource/dataipa` | `431df715d1b4dde545caf7d24e2a5245134ee4af` |
| `techpack/video` | `platform/vendor/opensource/video-driver` | `4ade85e8ddd36adfc8f1ad8203566c736d774320` |

The base URL is `https://git.codelinaro.org/clo/la/`.  The device tree
snapshot was recovered from the previous baseline; its provenance is
recorded in the corresponding commit rather than attributed to an
unverified upstream revision.

## Local changes

* `camera-kernel/Kbuild` enumerates headers with `find -H` so the camera
  driver builds when its module root is a symbolic link.
* `datarmnet/core` and `datarmnet-ext/shs` use a relocatable trace-header
  include path instead of the Android source-tree layout.
* `securemsm/seccam_driver/` is a source reconstruction of the shipped
  `seccam_driver.ko`.  See `docs/security-test-modules.md`.

## Building

The vendor tree is designed to be linked below the kernel checkout only
for the duration of a build.  The delivered repository contains no such
links.  The link locations, Makefile/Kconfig expectations and the exact
compiler invocation are documented in `BUILD.md` in the delivery archive,
and implemented by the reference build script.

The short form is:

```sh
ln -s ../vendor "$KERNEL/vendor-lahaina"
ln -s ../vendor-lahaina/techpack/dataipa "$KERNEL/techpack/dataipa"
ln -s ../vendor-lahaina/techpack/video "$KERNEL/techpack/video"
ln -s ../../../../vendor-lahaina/device-tree "$KERNEL/arch/arm64/boot/dts/vendor"
ln -s ../vendor-lahaina/audio-kernel "$KERNEL/techpack/audio"
ln -s ../vendor-lahaina/camera-kernel "$KERNEL/techpack/camera"
ln -s ../vendor-lahaina/display-r5 "$KERNEL/techpack/display"
ln -s ../qca-wifi-host-cmn qcacld-3.0/cmn
```

The three audio header aliases (`audio-kernel/soc/core.h`,
`audio-kernel/soc/pinctrl-utils.h` and `audio-kernel/include/soc/internal.h`)
are also created in the disposable build tree.