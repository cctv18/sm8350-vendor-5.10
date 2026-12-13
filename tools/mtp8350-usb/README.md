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

Dual-USB settings app and function switching
--------------------------------------------

The vendor userspace exposes two DWC3 controllers with different
capabilities: a600000.dwc3 is the debug port and registers as a fixed
peripheral, while a800000.dwc3 provides a usb-role-switch for OTG
host/device operation.  mtp-usb-dual.sh treats the configfs UDC binding
as the authoritative "controlled port" indicator, because a600000 has
no usb_role node.

The Android app under app/ is a small priv-app that exposes both port
roles and the five connection modes (MTP, PTP, MIDI, RNDIS tethering,
no data transfer).  Selection applies immediately; there is no Apply
button and no link to the system USB settings.  The status service
keeps a notification in sync with the kernel state.

Composition rules:

  * MTP       -> mtp,diag,adb     (903A)
  * PTP       -> ptp,adb          (4EE6)  via svc usb setFunctions ptp
  * MIDI      -> midi,adb         (4EE9)  via svc usb setFunctions midi
  * RNDIS     -> rndis,diag,adb   (902D)
  * No data   -> diag,adb         (901D)

RNDIS uses an IAD with Class EF/SubClass 04/Protocol 01 and
sub_compatible_id 5162001 so that the Windows rndiscmp.inf driver
binds.  tether_on brings up usb0 at 192.168.220.38, starts dnsmasq and
bounces the link once so the host repeats DHCP.

Build the app against an Android 11 android.jar with aapt2, javac,
d8, zipalign and apksigner.  The Magisk module in
magisk/mtp8350_usb_dual/ installs the APK as a priv-app, copies the
scripts to /data/adb and loads usb_f_rndis.ko (built from the kernel
tree) before init builds the gadget.

Keep every deployed shell script LF-only.  A CRLF copy in
/data/adb/service.d makes sh fail before the first command, which
silently disables MTP/ADB/diag persistence.

MTP storage dedupe
------------------

The stock Android 11 MtpService adds a storage entry every time the
framework replayed a volume state change.  The primary volume receives a
second `mounted -> mounted` callback and the public volumes receive an
`unmounted -> checking -> mounted` sequence after their first mount, so
Windows showed six MTP roots for three real volumes.

`mtpservice/` contains the smali patch, build script and the signed
prebuilt used on MTP8350.  It keeps a per-path HashSet inside MtpService
and skips `addStorage()` when the path is already present.  See
`mtpservice/README.md` for the build and install steps.