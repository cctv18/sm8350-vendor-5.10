# Android 12 / 5.10 Qualcomm RPMh board modules

Build the Command DB, RPMh communication, power-domain, regulator and
clock providers together in one external Kbuild directory so that modpost
can resolve their private inter-module exports. The matching GKI kernel
configuration does not enable these providers internally.

The communication and Command DB files are from AOSP kernel/common at
4c7c54d5282535632ad82a459d9a58e130a0452c, drivers/soc/qcom. The three
SM8350-capable provider files and their binding headers snapshot the same
repository at 7f10d301a2991079a8f0cdae012be88fd43f939c. Provider support
includes these upstream changes and the fixes present at that snapshot:

- 639c85628757044fee608079a7185b4dbde6bdab (SM8350 power domains).
- f20b61b86a7503940cbe3da7f346e54adb86e7e4 (power-domain binding values).
- f7b36cc19efb4765467af7cce3a91269fbb529b1 (SM8350 RPMh clocks).
- bebb2c6d5ca23d6b7556d39564212b619e068562 (PM8350/PM8350c regulators).

The provider headers are local to this build. Its device tree needs compatible
RPMh controller children, clock indexes, supply names and power-domain IDs.
The old Lahaina device tree describes some of the same hardware with
incompatible regulator and clock bindings; it is not a drop-in pairing.
