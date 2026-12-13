Qualification status: android12-5.10
=====================================

Kernel release: 5.10.272-android12-9-g4c7c54d52825
Boot image: boot12clean30.img (5.10.272, clean build)
  sha256 e9046ac0303c520376c754a7daad04cb00e1170ea4363c048e06a73978ae0fff
Vendor boot: vendor_boot12clean30.img
  sha256 f224de04f882571e9694121726bbf71d7a68a8496e2839826409bf163416bd06

Qualified on board 43666bad
---------------------------
* Cold boot from EPM power cycle reaches Android 11 userspace.
* ADB and diag enumerate together; sys.usb.state is mtp,diag,adb.
* UART console is interactive (shell uid 2000) and reports
  sys.boot_completed=1.
* Touch: ST FTS probe creates /dev/input/event2 and the 1440x2880
  multi-touch device.  The host interrupt state is tracked explicitly and
  a five-second watchdog power-cycles and reinitialises the controller if
  an event worker leaves the interrupt disabled.  Injecting that stalled
  state through the driver test attribute produces
  "IRQ stalled for 5944 ms, recovering" and restores a working interrupt.
  Unbind and rebind complete without the former duplicate touch_aoi node,
  and the input device is recreated.
* Battery: qti_battery_charger reports usb/online=1 immediately after a
  cold boot with VBUS present; Android reports AC powered and the status
  bar shows the charging indicator without re-plugging the cable.
  At 100% capacity the charger terminates and the fuel gauge may report
  Discharging while the cable remains attached.
* WiFi: wlan0 associates with the 5 GHz AP and obtains 192.168.2.179/24.
* Bluetooth: btpower probe succeeds; dumpsys bluetooth_manager reports
  enabled: true and state: ON after boot.
* Storage: TF card is mounted as public:179,1 (581B-65F3); UFS LUNs are
  enumerated from scsi host0.
* Audio: lahaina-mtp-snd-card registers and the AudioFlinger output
  threads select AUDIO_DEVICE_OUT_SPEAKER.
* Camera: AOSP Camera2 preview is live and still capture succeeds.
  The last qualified capture is
  /sdcard/DCIM/Camera/IMG_20261213_091104.jpg (5761929 bytes,
  3000x4000).
* USB0: mtp/diag/adb composite works and Windows enumerates the WPD
  device as "Lahaina for arm64".  A file copied to Download over MTP is
  visible from Android with the same SHA-256, and copying it back to the
  host reproduces the same digest.  USB1: the a800000 DWC3 host
  controller binds xhci-hcd.0.auto and exposes three root hubs.
* RTC: after a full EPM power loss the time service restores the last
  saved epoch from /data/adb/mtp_time/epoch instead of starting at 1970;
  the observed drift is bounded by the 30-second save interval.  The
  PMIC RTC itself is not writable by the AP on this board.

Camera bring-up summary
-----------------------
The Android 11 CamX blobs require the 5.4 camera UAPI layout.  The 5.10
camera-kernel UAPI directory was rolled back to that layout and the
CSIPHY lane assignment fields are translated at the ioctl boundary.  The
CSIPHY driver now accumulates the real lane count instead of the last
lane group, selects the nominal sensor MCLK vote (24 MHz for the IMX586
module), and carries the per-lane CPHY data rate table from the Android
13 baseline.

The EVA camera path opens /dev/cvp and uses synx fences directly.
camera.ko must be built with CONFIG_MSM_GLOBAL_SYNX so that cam_sync
registers the CSL bind operations; otherwise synx_bind returns
"invalid bind ops for 0" and CVPNode aborts the camera provider.

Artifacts
---------
The verification logs, screenshots, captured photo and UART boot log are
stored in the shared work directory under work12:
clean30_boot.bin, clean30_cam1b.png, IMG_20261213_091104.jpg,
mtp_probe_clean30.txt and pulltest/mtp_probe_clean30.txt.
