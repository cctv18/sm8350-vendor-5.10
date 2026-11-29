# Android 12 / 5.10 QMP PHY

The external Qualcomm QMP PHY driver starts from AOSP kernel/common at
4c7c54d5282535632ad82a459d9a58e130a0452c, drivers/phy/qualcomm. The SM8350
UFS configuration and V5 register definitions come from upstream commit
0e43fdb94a8363cfd78e8d14580ea2f5b82789a8 in the same repository.

The new match is qcom,sm8350-qmp-ufs-phy. This module implements the PHY
provider, not the UFS host controller or inline encryption. Use a matching
upstream binding and separately qualify the board's UFS and wrapped-key
storage behavior; do not test by disabling encryption or formatting data.
