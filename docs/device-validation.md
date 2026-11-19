# MTP8350 on-device validation

This note records the hardware validation of the vendor baseline.  The test
stack used the kernel built from the companion `msm-5.4` repository and the
vendor image assembled from this tree.

## Result

* Boot: `sys.boot_completed=1`, one `system_server` start, Magisk root active.
* Kernel image SHA-256: `9ee71ddb7fd9898f08e16418432fd53b6396ae8e67ef1218d8ec075e8eb27f49`.
* Vendor image SHA-256: `c7a56db328aca2b80d08caca7525b5a32f2a886cb65db43c78935aac50014bb2`.
* GPU, accelerometer/gyroscope/magnetometer, both cameras, audio playback and
  audio capture passed the functional probe with no failures.
* WLAN associated and passed IPv4 connectivity checks; Bluetooth enabled; the
  modem firmware loaded; USB exposed ADB and the vendor functions; `/data` and
  the emulated shared storage were writable.
* `seccam_driver` loads, creates `/dev/seccamtest` (major 481) and does not
  produce a kernel warning or crash.

## Module policy

84 modules were rebuilt from this tree and written to the test image.  The
complete list is in `device-validation-modules.txt`.

The following modules are retained from the original vendor image:

| Module | Reason |
|---|---|
| `camera.ko` | The imported camera source revision does not match the ioctl interface expected by the vendor CamX userspace binary.  Loading the rebuilt module makes `CSLHwLinkKMDHardwares()` fail with `EINVAL`; the original module is used for the validated image. |
| `machine_dlkm.ko`, `platform_dlkm.ko` | The original files share 100 extents with each other.  They are kept unchanged so that the shared-block layout of the read-only filesystem is preserved. |
| `qca_cld3_wlan.ko`, `qca_cld3_qca6390.ko`, `qca_cld3_qca6750.ko` | The board-specific WLAN profiles share extents and the runtime profile cannot be selected from the file name alone.  The original modules are retained. |
| `assign_test_driver.ko`, `csptest_driver.ko` | Test-only modules; they are not part of the reconstructed baseline and are not rebuilt. |

## Image assembly

The vendor image was modified on a disposable copy of the original ext4
image.  Module files were replaced with read-back verification, the SELinux
label `u:object_r:vendor_file:s0` was preserved, and `e2fsck -fn` completed
without errors.  The AVB hashtree and FEC were regenerated with the original
salt, SHA-1 block hashes, 4096-byte blocks and two FEC roots.  The same
procedure applied to the unmodified image reproduced the original hashtree
bytes exactly.
