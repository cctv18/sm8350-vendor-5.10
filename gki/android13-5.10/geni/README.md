# QUP GENI serial support on Android 12 / 5.10

Build the QUP wrapper and serial glue from Android Common Kernel
4c7c54d5282535632ad82a459d9a58e130a0452c as a vendor module pair against the
matching GKI source and object tree. This pair supplies the regular serial
console once loaded. The base configuration separately supplies the built-in
MSM GENI early console; it is not replaced by either module.

The modules require the ACK device-tree binding. The original Lahaina board
uses qcom,qupv3-geni-se and qcom,msm-geni-console. The wrapper hierarchy,
clock specifiers and pin states must also match, not just the compatible
strings. No hardware output or load ordering is qualified by this source.
