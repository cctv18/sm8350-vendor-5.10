# Security test modules

The device `vendor_a` image contains three self-contained GPL character
drivers that have no public Lahaina 5.4 source tree.  This note records
what was observed in the shipped objects, what is provided in this
repository, and what was deliberately left out.

| Module | Size | SHA-256 | Description |
|---|---:|---|---|
| `seccam_driver.ko` | 23792 | `f82aba2e06f465f4c9aa19f31ffbe24561d95288008bcc30e6707525d707c9e4` | SECURITY SECCAM TEST |
| `csptest_driver.ko` | 20504 | `3d75be6b0460ef3e509da30c1e228c68a05f95b50be66cad605be92ce6928184` | SECURITY CSP TEST |
| `assign_test_driver.ko` | 20064 | `c2de67ca863d0d3dedd02115355507158949dcc4b75b822fff11125c44a5381b` | SECURITY ASSIGN TEST |

All three are aarch64 relocatable kernel objects built with the same
Android clang r383902b1 toolchain and the same kernel release string as
the rest of the image.  None of them exports a symbol, and none has a
module dependency.

## SECCAM driver

`seccam_driver.ko` was reconstructed from the shipped object.  The
disassembly shows:

* one character device named `seccamtest`, dynamically allocated with one
  minor;
* `open` and `close` handlers that only log;
* an unlocked ioctl handler taking a 16-byte argument block;
* ioctl command `6`: `qcom_scm_camera_protect_all(protect, param)`;
* ioctl command `7`: `qcom_scm_camera_protect_phy_lanes(protect != 0,
  sign_extended(param))`;
* any other command logs `incorrect cmd ID (%u)` and returns `-1`;
* after a successful SCM call the elapsed time is divided by 1000 and the
  resulting microsecond value is written back as a 64-bit value at offset
  0 of the argument block;
* five global SCM wrapper entry points are present in the object:
  `qcom_scm_camera_protect_all_wrapper`,
  `qcom_scm_camera_protect_phy_lanes_wrapper`,
  `qcom_scm_is_mode_switch_available_wrapper`,
  `qcom_scm_config_cpu_errata_wrapper` and
  `qcom_scm_is_secure_wdog_trigger_available_wrapper`;
* the module exports no symbols, has no module dependencies, uses no
  device-tree node and has no platform driver.

The reconstruction lives in `securemsm/seccam_driver/`.  It was compiled
with the same clang and kernel configuration as the shipped object and
compared section by section:

| Section | Shipped object | Reconstructed object |
|---|---|---|
| `.text` | `778a01f8802be82d346ca2e9ecb646dfa678c33826899ea9db54212c175b8c41` | same |
| `.rodata` | `43da3d19cb41ffa01fee67781d3fd87089995abe82ec0566e2f07475c3945c21` | same |
| `.init.text` | `309371de70f7a5f9f61999e887871ddb82086833bde65d1cec72d2844b574416` | same |
| `.exit.text` | `e4f8528c68c0022f0e0b2585df98f7d7d6a3582ded1fc3f285f524749398c5a6` | same |

The imported and exported symbol sets, the five wrapper entry points, the
character-device strings and the `modinfo` fields also match.  The
reconstruction therefore preserves the instruction-level behaviour and
the userspace ABI of the shipped module.

The public `seccam_test_driver` used by later Qualcomm kernels has
additional Object/IClientEnv, dma-buf and CSF commands.  Those are not
present in the 5.4 object and are not included here.

## csptest and assign_test

`csptest_driver.ko` creates a single `csptest` character device and
implements three private commands (`0xBFC8496A`, `0xBFC8496B` and
`0xBFC8496C`).  The handlers call
`qcom_scm_is_mode_switch_available()`,
`qcom_scm_is_secure_wdog_trigger_available()` and
`qcom_scm_config_cpu_errata()` respectively, then write an elapsed
microsecond value to the argument pointer.  There is no
`copy_from_user()` in the object.

`assign_test_driver.ko` creates a single `assign_test` character device.
Its ioctl obtains a dma-buf from a user file descriptor, attaches and maps
it to the platform device and calls `hyp_assign_phys()` to assign the
buffer to the destination VM.  The strings record both directions
(`Assigned HLOS memory to CP BITSTREAM` and
`Assigned CP BITSTREAM memory to HLOS`).

## Test-only evidence

The two remaining drivers are test interfaces, not part of a normal
hardware enablement path:

* their module descriptions are `SECURITY CSP TEST` and
  `SECURITY ASSIGN TEST`;
* `modules.dep` lists no dependencies for either module;
* the captured `lsmod` output shows both loaded with a use count of 0,
  as does `seccam_driver`;
* neither module has a device-tree compatible string or a platform
  driver, and neither exports a symbol;
* `modules.load` lists all three modules twice, but no init script,
  property or HAL service references them;
* the only userspace object in `vendor_a` that references the device
  nodes is the standalone factory test utility `bin/scipp_test`; its
  strings contain `/dev/seccamtest`, `/dev/csptest` and
  `/dev/assign_test`.  `scipp_test` is not started by any init script.
* the SELinux `vendor_file_contexts` file contains a label for
  `vendor.qti.hardware.seccam@1.0-service-qti`, but that service binary is
  not present in the `vendor_a` image.

## Decision

`seccam_driver.ko` is reconstructed because its interface is small,
security relevant and can be verified at instruction level.

`csptest_driver.ko` and `assign_test_driver.ko` are omitted from the
source baseline.  Their only userspace consumer is the factory test tool
`scipp_test`; no normal boot path, HAL service or hardware enablement
path depends on them.  The original objects remain in the preserved image
backups and are not silently replaced.

This decision is based on static analysis only.  No destructive ioctl
from these drivers was executed on the device during this work.