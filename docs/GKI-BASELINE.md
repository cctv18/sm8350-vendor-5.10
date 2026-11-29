MTP8350 Lahaina GKI 2.0 vendor baseline
=======================================

Layout
------
Each branch corresponds to one AOSP ACK release:

  android12-5.10   ACK android12-5.10
  android13-5.10   ACK android13-5.10
  android13-5.15   ACK android13-5.15
  android14-5.15   ACK android14-5.15
  android14-6.1    ACK android14-6.1
  android15-6.6    ACK android15-6.6
  android16-6.12   ACK android16-6.12
  android17-6.18   ACK android17-6.18

The shared trees audio-kernel, camera-kernel, display-r5, datarmnet,
datarmnet-ext, securemsm, qcacld-3.0, qca-wifi-host-cmn, fw-api and
techpack are imported from the MTP8350 reference vendor source.  The
gki/<release> directory holds the module glue for that release: the
Kbuild entry points, the provider implementations that were adapted to
the release ABI, and the per-release fixups.

device-tree/ holds the Lahaina board device tree.  It is shared so that a
board fix applies to every release, while a release-only DT change is
made on that branch.

GKI 2.0 rules followed here
---------------------------
* No vendor symbol is added to the GKI kernel.  Vendor modules may use
  only symbols exported by the ACK branch (the stable KMI).
* All modules are built out of tree against the matching ACK
  Module.symvers; the kernel tree is never patched to satisfy a vendor
  import.
* The resulting modules are packaged in vendor_boot (the ramdisk carrier
  described in docs/BUILD-REFERENCE.md), so boot and vendor_boot can be
  updated without touching the vendor partition or the rest of the ROM.

Status
------
Build and board status per release is recorded in docs/qualification-<release>.rst.
The Android 11 / Linux 5.4 migration is a separate delivery and is not part of
this repository.
