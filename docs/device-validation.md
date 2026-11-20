# MTP8350 on-device validation

The test used the kernel and all modules from one reference build.
It did not retain factory modules. It used the original Android
userspace and firmware and the preserved Magisk-patched boot ramdisk.

| Payload | SHA-256 |
|---|---|
| Rebuilt kernel Image | 0b591b726d5c902034d71391d7309ea9613f229fd208ee8f672f2775f4319c8b |
| Original boot kernel payload for comparison | 9dfb22da34ee63cd20ded9f44565350b0283fb30a17ba8fceaf6d91b96a7837f |
| boot_a | 3eecb2899757488464f24d0445c4834cb0b27c4e1b469185f0356afe93498602 |
| vendor_boot_a | be43ee27665ce3d0e97a4d853d1c89b30df3bafa5610762addb7fc1dab0efd84 |
| vendor_a | ad49341f8fa71591288a7f454c2d70483591a61d8be46845ff860fa367b7e93d |
| dtbo_a, unchanged | f930935e2fd98a4c0b945d87a781c880aa7271afc8b588c2364bec14cbe9697f |

Runtime GNU build ID: 4ad3b67d49d8163c. All 90 files under
/vendor/lib/modules and the additional first-stage DRM copy matched
the build; all 6,319 versioned module imports matched the generated
export CRCs. DTB index 2 and DTBO index 21 matched the compiled board
payloads. The latter did not require a write.

## Functional checks

- Android reached sys.boot_completed=1 with Magisk root and one
  system_server start after normal reboot and an EPM power cycle.
- Adreno rendering, accelerometer, gyroscope, magnetometer, both
  cameras, and audio playback and capture passed with failures=0.
- QCA6490 associated with the access point, and both gateway and public
  IPv4 replied 4/4 over wlan0.
- BLE advertisement markers were received in both directions; the
  Windows scanner received four matching Android reports. GATT
  traffic and classic Bluetooth audio were not tested.
- A temporary 16 MiB file on /data verified by SHA-256 and was removed.
  The user app count and validation app path persisted across the EPM
  power cycle. The procedure did not flash or format userdata.
- The USB ADB gadget negotiated SuperSpeed. Host/OTG and unconnected
  ports were not exercised.
- The reconstructed SECCAM device node permitted open and close.
  Secure-world camera operations were not covered.

The modem firmware and RMNET drivers were present. Both SIMs were
ABSENT at rest; calls and mobile data with a carrier were not tested.
GNSS delivered satellite reports (109 callbacks, up to 16 satellites in
110 seconds), but no position fix in that test. NFC and fingerprint
were excluded. Other peripherals requiring an external fixture are
not covered by these checks.

An earlier UART capture showed an initramfs read error, a VFS
root-mount panic and entry to 900E. The partition revision in that
failed boot was not read back. The final matching set did not
reproduce that failure during the controlled power-cycle check.

## Issues found and fixed during validation

| Symptom | Cause | Fix |
|---|---|---|
| `camera.ko` missing after boot, CamX aborts in `CSLInitializeHW()` | `camera.ko` was written into the ext4 image without the `security.selinux` attribute, so `vendor_modprobe` could not read it | every replaced module now gets `u:object_r:vendor_file:s0`, verified with `debugfs ea_list` |
| `vendor_modprobe.sh` falls back to a non-existent `5.4-gki` directory | the image was built with a 26-line `modules.blocklist` instead of the shipped 66-line list, so the probe module was a tuner stub that always fails | `modules.blocklist` is taken from the shipped image verbatim; the metadata is tracked in `modules-metadata/` |
| WLAN logs `PCIe device id is 1103, not supported by platform` | the host driver was built with the QCA6390 profile, whose PCI id table only matches `0x1101` | `qca_cld3_wlan.ko` is built with `CONFIG_CNSS_QCA6490=y` and the `default` profile |
| WLAN loads but never probes the host driver, `Failed to probe host driver` | `DYNAMIC_SINGLE_CHIP` was not passed, so the driver looked for `/etc/wifi/wlan/qca_cld/WCNSS_qcom_cfg.ini` instead of `/etc/wifi/wlan/WCNSS_qcom_cfg.ini` | `DYNAMIC_SINGLE_CHIP=wlan` is passed together with `DEVNAME=wlan` |
| camera 0 frames, CSID FIFO overflow | the camera tree was a newer release whose CSID programming differs from the shipped module | `camera-kernel` is the `LA.UM.9.14.r1-16700-LAHAINA.0` release, which matches the vendor CamX ABI |
| `vendor_boot` failed in first-stage init | the ramdisk contained the complete module set and `camera` was loaded before `/vendor` was mounted | the `vendor_boot` ramdisk carries only `msm_drm.ko`; all other modules load from `/vendor/lib/modules` |

## Image layout

vendor_a is a logical partition in super, mounted at /vendor; it
is written via userspace fastbootd. vendor_boot_a is a separate
version 3 physical partition. Only msm_drm.ko loads from its
ramdisk in first-stage init. That same build also appears in the
90-file /vendor module set, where camera and WLAN are loaded at
later init stages. Preserve stock module metadata and SELinux labels
on image copies. The factory-only assign_test_driver.ko and
csptest_driver.ko are excluded; see the security test-module note.
