# MTP8350 on-device validation

This note records the hardware validation of the vendor baseline.  The test
stack used the kernel built from the companion `msm-5.4` repository and the
vendor image assembled from this tree, with no module taken from the
original image.

## Result

* Boot: `sys.boot_completed=1`, one `system_server` start, Magisk root active,
  no spontaneous reboot across the test session.
* Vendor image SHA-256: `595590ca730475541e7cc8470a3735475eddcf3cbf5618146726d3d818cdb1ab`.
* Vendor boot image SHA-256: `87c05555cc7d2e45ef8e7e7e7eca1fa3a4b4a78986286fc7f573a3e9af41475d`.
* GPU, accelerometer/gyroscope/magnetometer, both cameras, audio playback and
  audio capture passed the functional probe with no failures.
* WLAN loaded the QCA6490 host driver, associated with the test access point
  and passed IPv4 and internet connectivity checks.
* Bluetooth enabled; the modem firmware loaded and `rmnet` interfaces came up;
  USB exposed ADB and the vendor functions at super speed; `/data` accepted a
  16 MiB write and read back.
* `seccam_driver` loads at boot, creates `/dev/seccamtest` and does not produce
  a kernel warning or crash.

## Module policy

All 90 modules in the image are built from this tree.  `assign_test_driver.ko`
and `csptest_driver.ko` are not built and are not present: they are factory
test drivers that expose no interface used by the platform, and the system
boots and passes the functional probe without them.

## Issues found and fixed during validation

| Symptom | Cause | Fix |
|---|---|---|
| `camera.ko` missing after boot, CamX aborts in `CSLInitializeHW()` | `camera.ko` was written into the ext4 image without the `security.selinux` attribute, so `vendor_modprobe` could not read it | every replaced module now gets `u:object_r:vendor_file:s0`, verified with `debugfs ea_list` |
| `vendor_modprobe.sh` falls back to a non-existent `5.4-gki` directory | the image was built with a 26-line `modules.blocklist` instead of the shipped 66-line list, so the probe module was a tuner stub that always fails | `modules.blocklist` is taken from the shipped image verbatim; the metadata is tracked in `modules-metadata/` |
| WLAN logs `PCIe device id is 1103, not supported by platform` | the host driver was built with the QCA6390 profile, whose PCI id table only matches `0x1101` | `qca_cld3_wlan.ko` is built with `CONFIG_CNSS_QCA6490=y` and the `default` profile |
| WLAN loads but never probes the host driver, `Failed to probe host driver` | `DYNAMIC_SINGLE_CHIP` was not passed, so the driver looked for `/etc/wifi/wlan/qca_cld/WCNSS_qcom_cfg.ini` instead of `/etc/wifi/wlan/WCNSS_qcom_cfg.ini` | `DYNAMIC_SINGLE_CHIP=wlan` is passed together with `DEVNAME=wlan` |
| camera 0 frames, CSID FIFO overflow | the camera tree was a newer release whose CSID programming differs from the shipped module | `camera-kernel` is the `LA.UM.9.14.r1-16700-LAHAINA.0` release, which matches the vendor CamX ABI |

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