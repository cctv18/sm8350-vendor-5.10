MTP8350 Lahaina vendor baseline: android13-5.10
======================================

This branch carries the Lahaina vendor module sources and device tree for
the AOSP ACK android13-5.10 baseline. Module glue, per-version compatibility fixes
and the MTP8350 device tree live in gki/android13-5.10 and device-tree.

Module sources under audio-kernel, camera-kernel, display-r5, datarmnet,
datarmnet-ext, securemsm, qcacld-3.0, qca-wifi-host-cmn and techpack are
shared across branches; this branch records how they were imported and
which of them were adapted for android13-5.10.

Adaptation status
-----------------
Imported and adapted modules are under gki/android13-5.10. Per-module build and board
results for this branch are recorded in docs/qualification-android13-5.10.rst.

Provenance
----------
The shared driver trees were imported from the MTP8350 reference vendor
source set with per-file upstream provenance recorded in docs/provenance.
Each branch starts from the previous branch content and adds only the
changes needed for that ACK version.
