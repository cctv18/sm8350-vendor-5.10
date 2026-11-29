Qualification status: android13-5.10
=====================================

Source status: the Lahaina provider trees, the AudioReach tree imported
from LA.VENDOR.13.2.2.c25 and the device tree are present.  The module
glue for this release is under gki/android13-5.10 and the compatibility
headers used by the external techpack trees are under
gki/android13-5.10/compat.

Build status, verified on the build host against ACK android13-5.10 with
the full (non-trimmed) module symbol table:

  * 57 provider modules under gki/android13-5.10 build as one external
    module tree, including the PDR interface module under pil/pdr
  * 30 AudioReach modules under audio-kernel build as an external module
    tree against the same kernel

The camera, display, datarmnet and securemsm trees still need their
kernel API ports completed before they can be built for this release;
the compatibility layer for them is present but the trees are not yet
part of the module set.

Board status: not tested.  No boot, KMI or functional result is claimed
for this branch.

Before this branch can be used, finish the camera/display/datarmnet/
securemsm ports, package every module into vendor_boot and run the
functional probe described in docs/BUILD-REFERENCE.md.
