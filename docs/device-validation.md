# MTP8350 on-device validation

This note records the hardware validation of the complete baseline.  The
test stack used the kernel built from the companion `msm-5.4` repository
with `mtp8350_defconfig`, the vendor modules built from this tree, the
vendor device trees built from the same revisions, and the `vendor_boot`
ramdisk rebuilt from the same kernel output.  No module was taken from the
original vendor image.

## Result

* Boot: `sys.boot_completed=1`, one `system_server` start, Magisk root
  active, no spontaneous reboot across the test session.
* Kernel payload: `0b591b726d5c902034d71391d7309ea9613f229fd208ee8f672f2775f4319c8b`.
* `boot_a`: `3eecb2899757488464f24d0445c4834cb0b27c4e1b469185f0356afe93498602`.
* `vendor_boot_a`: `be43ee27665ce3d0e97a4d853d1c89b30df3bafa5610762addb7fc1dab0efd84`.
* `vendor_a`: `ad49341f8fa71591288a7f454c2d70483591a61d8be46845ff860fa367b7e93d`.
* `dtbo_a`: `f930935e2fd98a4c0b945d87a781c880aa7271afc8b588c2364bec14cbe9697f`.
* Module files: 90 in `/vendor/lib/modules`; every SHA-256 matches the
  clean build output, with no file left from the factory image.
* GPU, accelerometer/gyroscope/magnetometer, both cameras, audio playback
  and audio capture passed the functional probe with `failures=0`.
* WLAN loaded the QCA6490 host driver, associated with the test access point
  and passed IPv4 and internet connectivity checks.
* Bluetooth enabled and reached `state: ON`; the controller accepted BLE
  advertising.
* USB exposed ADB and the vendor functions at super speed; `/data` accepted
  a 16 MiB write and read back with the expected SHA-256.
* `seccam_driver` loads at boot, creates `/dev/seccamtest` and does not
  produce a kernel warning or crash.
* The `mtp8350-lahaina.dtb` and `mtp8350-lahainap-mtp-overlay.dtbo` payloads
  reproduce the DTB and DTBO read from the device byte for byte.

## Module policy

All 90 modules in the image are built from this tree.  The factory
`assign_test_driver.ko` and `csptest_driver.ko` are not built and are not
present: they are factory test drivers that expose no interface used by the
platform, and the system boots and passes the functional probe without them.
`seccam_driver.ko` is rebuilt from the reconstructed source and keeps the
`/dev/seccamtest` interface of the factory module.

## Not covered by this unit

* Cellular call and data paths: both SIM slots report `ABSENT`, so the
  modem firmware and `rmnet` interfaces were checked but no operator
  registration could be performed.
* GNSS: the receiver reported satellite measurements but no position fix
  was obtained in the available indoor test location.
* Fingerprint and NFC: no usable device is exposed by this engineering
  unit, and the factory baseline does not drive one either.
* Bluetooth peer transfer: the Android controller accepted BLE advertising,
  but the Windows test host could not complete a peer connection.

## Issues found and fixed during validation

| Symptom | Cause | Fix |
|---|---|---|
| `camera.ko` missing after boot, CamX aborts in `CSLInitializeHW()` | `camera.ko` was written into the ext4 image without the `security.selinux` attribute, so `vendor_modprobe` could not read it | every replaced module now gets `u:object_r:vendor_file:s0`, verified with `debugfs ea_list` |
| `vendor_modprobe.sh` falls back to a non-existent `5.4-gki` directory | the image was built with a 26-line `modules.blocklist` instead of the shipped 66-line list, so the probe module was a tuner stub that always fails | `modules.blocklist` is taken from the shipped image verbatim; the metadata is tracked in `modules-metadata/` |
| WLAN logs `PCIe device id is 1103, not supported by platform` | the host driver was built with the QCA6390 profile, whose PCI id table only matches `0x1101` | `qca_cld3_wlan.ko` is built with `CONFIG_CNSS_QCA6490=y` and the `default` profile |
| WLAN loads but never probes the host driver, `Failed to probe host driver` | `DYNAMIC_SINGLE_CHIP` was not passed, so the driver looked for `/etc/wifi/wlan/qca_cld/WCNSS_qcom_cfg.ini` instead of `/etc/wifi/wlan/WCNSS_qcom_cfg.ini` | `DYNAMIC_SINGLE_CHIP=wlan` is passed together with `DEVNAME=wlan` |
| camera 0 frames, CSID FIFO overflow | the camera tree was a newer release whose CSID programming differs from the shipped module | `camera-kernel` is the `LA.UM.9.14.r1-16700-LAHAINA.0` release, which matches the vendor CamX ABI |
| `vendor_boot` failed in first-stage init | the ramdisk contained the complete module set and `camera` was loaded before `/vendor` was mounted | the `vendor_boot` ramdisk carries only `msm_drm.ko`; all other modules load from `/vendor/lib/modules` |

## Image assembly

The vendor image was assembled on a disposable copy of the original ext4
image.  Module files were replaced with read-back verification, the SELinux
label `u:object_r:vendor_file:s0` was applied to every replaced file, and
`e2fsck -fn` completed without errors.  The AVB hashtree and FEC were
regenerated with the original salt, SHA-1 block hashes, 4096-byte blocks and
two FEC roots.  The same procedure applied to the unmodified image reproduced
the original hashtree bytes exactly.

`vendor_boot` carries only `lib/modules/msm_drm.ko` in its vendor ramdisk; the
remaining 89 modules live in `/lib/modules` of the `vendor` logical partition.
Both sets were rebuilt from the same kernel revision.
