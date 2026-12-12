Qualification status: android13-5.10
=====================================

Source status
-------------

The Lahaina provider trees, the AudioReach tree imported from
LA.VENDOR.13.2.2.c25 and the device tree are present.  The release
glue lives under gki/android13-5.10 and the compatibility headers used
by the external techpack trees are under gki/android13-5.10/compat.

The kernel branch is based on ACK android13-5.10 and carries the MTP
configuration plus the board compatibility fixes:

  * arm64: configs: add MTP8350 GKI defconfig
  * usb: dwc3: allow userspace to control the role switch
  * usb: host: xhci: inherit the parent DMA ops on SMMU-backed platforms
  * drm: add the vendor display compatibility fields
  * dt-bindings: sound: drop the duplicate LPASS identifiers
  * kbuild: pin the MTP8350 release to the qualified KMI baseline

The last commit pins the local release string to
5.10.272-android13-4-g99bdea910c93, which is the KMI expected by the
provider modules on this board.

Build status, verified on the build host against ACK android13-5.10
with the full (non-trimmed) module symbol table:

  * 129 provider modules build as external module trees, including the
    camera, display, USB, audio, WLAN, Bluetooth and PDR groups
  * ABI union check: modules=129, bad_modules=0, missing_symbols=0,
    crc_mismatches=0
  * Image: 5.10.272-android13-4-g99bdea910c93
  * camera.ko: sha256 44be668b0f0fd20906f3c233a32ce15dd91f8851b600a1ed3b953ac25eb588f6
  * boot_a image: sha256 ede79c9e8f04cff9ede32043a533661ac481ad778d9e7a0f2ec6844e11eb79d3
  * module overlay: sha256 b7279e8792af3122dae13ab4e04b12028d9939e3a0b6dda640d96cc7d24a0304

Board status
------------

The release was flashed to boot_a and vendor_boot_a and qualified on
the MTP8350 engineering board:

  * cold boot with a full power cycle reaches UART shell and ADB
    within 66 s; the UART console remains usable together with ADB
  * sys.boot_completed=1 and the release string matches the built
    kernel
  * USB enumerates the MTP, diag and ADB functions together;
    sys.usb.state is mtp,diag,adb and the setting survives reboot
  * WLAN associates with the 5 GHz access point and pings both the
    gateway and a public address with no packet loss
  * Bluetooth reports enabled:true state:ON after cold boot
  * camera provider enumerates five camera devices; rear and front
    preview and still capture work; rear tap-to-focus drives the
    GT9764 VCM over its calibrated range and reports
    FOCUSED_LOCKED
  * repeated front/rear switching, preview taps and shutter presses
    keep the camera provider PID stable
  * the battery reports USB powered and charging status through the
    PMIC; the charging indicator is present after a cold power cycle
  * the system clock is restored after a full power cycle from the
    persistent epoch file; the PMK8350 RTC is not force-written

Known limitations
-----------------

The camera userspace is the prebuilt Android 11 vendor HAL.  One
stress sequence combining flash, front/rear switching, tap-to-focus
and shutter produced a __cfi_check_fail abort in
camera.device@3.4-impl.so.  The device library build id does not match
the BSP reference dump, and the failing cross-DSO type check is inside
the closed HAL, not in the kernel camera ABI.  The provider restarts
automatically and camera enumeration recovers.  Do not disable CFI or
change the kernel UAPI to hide this.

One provider exit with SIGPIPE was observed after a flush while the
closed HAL still wrote a capture result to a closed cameraserver
socket.  The request-manager flush path resets all pending slots, and
the subsequent 20+ switching/tap/shutter cycles kept the provider PID
stable.

The PMK8350 RTC registers are owned by another SPMI execution
environment.  APPS writes are rejected by the SPMI arbiter; forcing
them can reset the PMIC.  System time is therefore persisted as an
epoch file and restored early in boot.  The RTC itself is not used as
a battery-backed wall clock on this board.

The camera module is calibrated for normal viewing distances.  The
10-25 cm full-frame field is soft because of the module optics and
depth of field; the VCM range and AF loop are verified independently
and must not be "corrected" with a fake mapping.

Reproduction
------------

Build the kernel with mtp8350_gki_defconfig and the provider modules
against the resulting Module.symvers.  Repack vendor_boot with the
factory DTB and DTBO, flash boot_a and vendor_boot_a, then run the
functional probe in docs/BUILD-REFERENCE.md.  Back up all three
partitions before flashing and keep the previous images for rollback.
