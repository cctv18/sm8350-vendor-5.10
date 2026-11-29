# Lahaina interconnect and RPMh for Android 12 / 5.10

These modules must be built together. Keep a single Command DB and RPMh
provider: mixing the board provider with an ACK RPMh copy leads to duplicate
exports and mismatched interfaces. The regulator, power-domain and clock
consumers include the board provider's private API declarations.

The Lahaina topology and RPMh/Command DB implementation are based on
Qualcomm msm-5.4 commit bcf162c8441e7ee4f9e33de4c57ab53a9a03e2f3.
The ICC glue is adapted to Linux interconnect core at Android Common Kernel
4c7c54d5282535632ad82a459d9a58e130a0452c. The power-domain, regulator and
clock providers and binding headers are from ACK 7f10d301a2991079a8f0cdae012be88fd43f939c.

The code retains the distinct board NoC and voter topology. It has not
been qualified with the MTP board's DT and firmware. Full module linkage,
EPSS L3 interconnect synchronization and the APPSS wake/sleep transaction
sequence require independent validation before boot and suspend testing.
