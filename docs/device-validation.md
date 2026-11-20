# MTP8350 on-device validation

This note records the hardware validation of the vendor baseline.  The test
stack used the kernel, modules and device trees built from the two delivered
repositories.  No module or device-tree payload was taken from the original
image.

## Result

* Boot: `sys.boot_completed=1`, one `system_server` start, Magisk root active,
  no spontaneous reboot; a second normal reboot reproduced the same state with
  a new `boot_id`.
* Kernel source: `6da46c3c6fc1cb26d49a72bbb6030ef133ae262e`.
* Kernel image: `0b591b726d5c902034d71391d7309ea9613f229fd208ee8f672f2775f4319c8b`
  (46,402,048 bytes).
* Boot image carrying that kernel: `3eecb2899757488464f24d0445c4834cb0b27c4e1b469185f0356afe93498602`.
* Vendor image: `ad49341f8fa71591288a7f454c2d70483591a61d8be46845ff860fa367b7e93d`.
* Vendor boot image: `be43ee27665ce3d0e97a4d853d1c89b30df3bafa5610762addb7fc1dab0efd84`.
* GPU, accelerometer/gyroscope/magnetometer, both cameras, audio playback and
  audio capture passed the functional probe with `failures=0`.
* WLAN loaded the QCA6490 host driver, associated with the test access point
  and passed four gateway and four internet ICMP replies.
* Bluetooth enabled and the controller accepted a BLE advertisement; the
  modem firmware loaded and `rmnet` interfaces came up; USB exposed ADB and the
  vendor functions at super speed; `/data` accepted a 16 MiB write and the
  readback hash matched.
* `seccam_driver` loads at boot, creates `/dev/seccamtest` and does not produce
  a kernel warning or crash.
* All 90 `.ko` files in `/vendor/lib/modules` have the SELinux label
  `u:object_r:vendor_file:s0`, and each on-device SHA-256 matches the module
  built from this tree.

## Module policy

All 90 modules in the image are built from this tree.  `assign_test_driver.ko`
and `csptest_driver.ko` are not built and are not present: they are factory
test drivers that expose no interface used by the platform, and the system
boots and passes the functional probe without them.

## Not covered

* Both SIM slots report `ABSENT`; no call or mobile-data test was possible.
* GNSS delivered satellite callbacks but no position fix on the indoor bench.
* A host-side BLE peer capture was not obtained.
* NFC and fingerprint hardware were not exercised because no verified fixture
  was available.

## Issues found and fixed during validation

| Symptom | Cause | Fix |
|---|---|---|
| `camera.ko` missing after boot, CamX aborts in `CSLInitializeHW()` | `camera.ko` was written into the ext4 image without the `security.selinux` attribute, so `vendor_modprobe` could not read it | every replaced module now gets `u:object_r:vendor_file:s0`, verified with `debugfs ea_list` |
| `vendor_modprobe.sh` falls back to a non-existent `5.4-gki` directory | the image was built with a 26-line `modules.blocklist` instead of the shipped 66-line list, so the probe module was a tuner stub that always fails | `modules.blocklist` is taken from the shipped image verbatim; the metadata is tracked in `modules-metadata/` |
| WLAN logs `PCIe device id is 1103, not supported by platform` | the host driver was built with the QCA6390 profile, whose PCI id table only matches `0x1101` | `qca_cld3_wlan.ko` is built with `CONFIG_CNSS_QCA6490=y` and the `default` profile |
| WLAN loads but never probes the host driver, `Failed to probe host driver` | `DYNAMIC_SINGLE_CHIP` was not passed, so the driver looked for `/etc/wifi/wlan/qca_cld/WCNSS_qcom_cfg.ini` instead of `/etc/wifi/wlan/WCNSS_qcom_cfg.ini` | `DYNAMIC_SINGLE_CHIP=wlan` is passed together with `DEVNAME=wlan` |
| camera 0 frames, CSID FIFO overflow | the camera tree was a newer release whose CSID programming differs from the shipped module | `camera-kernel` is the `LA.UM.9.14.r1-16700-LAHAINA.0` release, which matches the vendor CamX ABI |
| kernel panic `VFS: Unable to mount root fs` after the first boot-image repack | the ramdisk was placed directly after the kernel without the page alignment required by the v3 boot header | boot images place the ramdisk at the next 4096-byte boundary, matching the stock layout |

## Image assembly

The vendor image was modified on a disposable copy of the original ext4
image.  Module files were replaced with read-back verification, the SELinux
label `u:object_r:vendor_file:s0` was applied to every replaced file, and
`e2fsck -fn` completed without errors.  The AVB hashtree and FEC were
regenerated with the original salt, SHA-1 block hashes, 4096-byte blocks and
two FEC roots.  The same procedure applied to the unmodified image reproduced
the original hashtree bytes exactly.

`vendor_boot` carries only `lib/modules/msm_drm.ko` in its vendor ramdisk; the
remaining modules live in `/lib/modules` of the `vendor` logical partition.
Both sets were rebuilt from the same kernel revision.
