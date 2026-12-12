Qualification status: android12-5.10
=====================================

Kernel release: 5.10.272-android12-9-g4c7c54d52825
Boot image: boot12diag3 (5.10.272, clean instrumented build)
Vendor boot: vendor_boot12clean28.img
  sha256 73c5571a649651a205c86cacb98729176e778927acb947c1bbb2e1db7ad53022

Qualified on board 43666bad
---------------------------
* Cold boot from EPM power cycle reaches Android 11 userspace.
* ADB and diag enumerate together; sys.usb.state is mtp,diag,adb.
* UART console is interactive (shell uid 2000) and reports
  sys.boot_completed=1.
* Touch: ST FTS probe creates /dev/input/event2 and the 1440x2880
  multi-touch device.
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
  /sdcard/DCIM/Camera/IMG_20261213_072636.jpg (6078632 bytes).
* USB0: mtp/diag/adb composite works. USB1: the a800000 DWC3 host
  controller binds xhci-hcd.0.auto and exposes three root hubs.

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
clean28_boot.bin, clean28_statusbar.png, clean28_cam1.png,
IMG_20261213_072636.jpg and clean28_verify.txt.
