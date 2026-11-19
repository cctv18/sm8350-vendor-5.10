# Security test modules

The device `vendor_a` image contains three self-contained GPL character
drivers that have no public Lahaina 5.4 source tree.  This note records
what was observed in the shipped objects and what is provided in this
repository.

| Module | Size | SHA-256 | Description |
|---|---:|---|---|
| `seccam_driver.ko` | 23792 | `f82aba2e06f465f4c9aa19f31ffbe24561d95288008bcc30e6707525d707c9e4` | SECURITY SECCAM TEST |
| `csptest_driver.ko` | 20504 | `3d75be6b0460ef3e509da30c1e228c68a05f95b50be66cad605be92ce6928184` | SECURITY CSP TEST |
| `assign_test_driver.ko` | 20064 | `c2de67ca863d0d3dedd02115355507158949dcc4b75b822fff11125c44a5381b` | SECURITY ASSIGN TEST |

All three are aarch64 relocatable kernel objects built with the same
Android clang r383902b1 toolchain and the same kernel release string as
the rest of the image.

## SECCAM driver

`seccam_driver.ko` was reconstructed from the shipped object.  The ELF
symbol table, relocations, string table and AArch64 disassembly show:

* one character device named `seccamtest`, dynamically allocated with one
  minor;
* `open` and `close` handlers that only log;
* an unlocked ioctl handler taking a 16-byte argument block;
* ioctl command `6`: `qcom_scm_camera_protect_all(protect, param)`;
* ioctl command `7`: `qcom_scm_camera_protect_phy_lanes(protect != 0,
  sign_extended(param))`;
* any other command logs `incorrect cmd ID (%u)` and returns `-1`;
* on success the elapsed time is divided by 1000 and the resulting
  microsecond value is written back as a 64-bit value at offset 0 of the
  argument block;
* five global SCM wrapper entry points are present in the object
  (`qcom_scm_camera_protect_all_wrapper`,
  `qcom_scm_camera_protect_phy_lanes_wrapper`,
  `qcom_scm_is_mode_switch_available_wrapper`,
  `qcom_scm_config_cpu_errata_wrapper`,
  `qcom_scm_is_secure_wdog_trigger_available_wrapper`);
* the module exports no symbols, has no module dependencies, uses no
  device-tree node and has no platform driver.

The reconstruction lives in `securemsm/seccam_driver/`.  It preserves
the device name, ioctl numbers, argument layout, SCM calls, timing result
and the five wrapper entry points.  It was cross-checked against the
public `seccam_test_driver` implementation used by later Qualcomm
kernels; the later implementation has additional Object/IClientEnv and
dma-buf paths that are not present in the 5.4 object and are therefore
not included.

## csptest and assign_test

Both remaining objects are test drivers and are intentionally not
included in this repository:

* `csptest_driver.ko` creates a single `csptest` character device and
  implements three private ioctl commands that only query SCM
  availability (`qcom_scm_is_mode_switch_available`,
  `qcom_scm_config_cpu_errata`,
  `qcom_scm_is_secure_wdog_trigger_available`) and return a timing
  value.  It exports no symbols and has no dependencies.
* `assign_test_driver.ko` creates a single `assign_test` character
  device, obtains a dma-buf from a user file descriptor, attaches and
  maps it to the platform device and calls `hyp_assign_phys` to assign
  the memory to a destination VM.  It exports no symbols and has no
  dependencies.

Evidence that they are test-only and are not used by the normal
userspace:

* the module descriptions are `SECURITY CSP TEST` and `SECURITY ASSIGN
  TEST`;
* `modules.dep` lists no dependencies for either module;
* the captured `lsmod` output shows both loaded with a use count of 0,
  as does `seccam_driver`;
* no binary, init script or property in the vendor image references
  `csptest`, `assign_test`, `seccamtest` or their device nodes;
* neither module has a device-tree compatible string or platform
  driver;
* neither module exports a symbol.

The only residual reference is an SELinux label for
`vendor.qti.hardware.seccam@1.0-service-qti`; the matching service
binary is not present in the `vendor_a` image.

## Verification scope

The reconstruction was compared statically (ELF symbols, relocations,
strings and disassembly) and compiled against the reconstructed kernel.
It has not been loaded on the device after rebuilding, so this note does
not claim a post-flash runtime result.