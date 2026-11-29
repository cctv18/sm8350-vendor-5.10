Qualification status: android13-5.10
=====================================

Source status: the Lahaina vendor trees and the device tree are present, and
the module glue for this release is under gki/android13-5.10.

Build status: only the provider subset under gki/android13-5.10 was compiled against the
matching ACK kernel during bring-up.  The full module set (audio, camera,
display, datarmnet, securemsm, WLAN) has not been built for this release.

Board status: not tested.  No boot, KMI or functional result is claimed for
this branch.

Before this branch can be used, build the full module set against the ACK
android13-5.10 Module.symvers, resolve any import that is not in the stable KMI, package
the modules into vendor_boot and run the functional probe described in
docs/BUILD-REFERENCE.md.
