MTP8350 single-enumeration USB gadget
=====================================

The Android 11 vendor userspace and the 5.10 GKI kernel disagree about
who owns the USB gadget composition.  system init.usb.rc sets
sys.usb.configfs=0 from "on init", while the vendor rules set it back to
1 as soon as vendor.usb.controller appears.  If the controller is
published before the framework has finished its own selection, init
builds and attaches a gadget, the framework changes the composition, and
init attaches it again.  Windows logs WPD-MTPClassDriver 1006 for each
disconnect and MTP/adb/diag can disappear.

00-mtp-usb-init.sh keeps persist.vendor.usb.controller.default=none
during early boot.  The ffs links are built, but no UDC is attached.
After boot_completed, after system_server has opened the MTP functionfs
endpoints, and after sys.usb.config has been stable for ten seconds, the
script publishes the real controller and writes the UDC exactly once.
The normal path never unbinds or re-enumerates.  A single controlled
rearm exists only as a failure recovery path.

Install on a Magisk-rooted device:

    adb push 00-mtp-usb-init.sh /data/adb/service.d/00-mtp-usb-init.sh
    adb shell chmod 0755 /data/adb/service.d/00-mtp-usb-init.sh

For a vendor image, install the same script as an init service that runs
after boot_completed and after the MTP ffs service is up.  Keep
persist.vendor.usb.controller.default=none in the product properties.

Verification:

  * sys.usb.state=mtp,diag,adb and the UDC state is configured;
  * /config/usb_gadget/g1/UDC is written only once per boot;
  * Windows shows the WPD, diag (903A MI_01) and ADB (903A MI_02)
    interfaces at the same time, with no 1006/1007/1008 events;
  * MTP copy works in both directions and SHA-256 matches.

mtp-usb-manager.sh is an optional diagnostic/recovery helper.  It is not
required on a healthy boot.
