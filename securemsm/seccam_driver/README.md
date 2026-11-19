# SECCAM test driver

This module is a source reconstruction of the `seccam_driver.ko` found in
the MTP8350 vendor image.  It registers the `seccamtest` character device
and implements the two vendor ioctl commands:

| command | operation |
|---|---|
| 6 | `qcom_scm_camera_protect_all(protect, param)` |
| 7 | `qcom_scm_camera_protect_phy_lanes(protect, param)` |

The argument block is 16 bytes.  Command 6 and 7 read `protect` and
`param` from offsets 8 and 12.  The measured duration, in microseconds, is
written back as a 64-bit value at offset 0.

The module also keeps the five SCM wrapper entry points that are present
in the shipped object so that the module symbol surface is unchanged.
