# Security test module audit

The vendor image contains three modules that are not part of the normal
hardware enablement path:

* `seccam_driver.ko`
* `csptest_driver.ko`
* `assign_test_driver.ko`

## Static evidence

All three objects have no `depends=` entries and define no exported
symbols.  Their own symbol tables contain only the module entry points,
the character device operations and local helper functions.  The only
kernel interfaces they import are the character device, `ktime`, DMA-buf
and Qualcomm SCM helpers.

| Object | Character device | Module description | Kernel interfaces |
|---|---|---|---|
| `seccam_driver.ko` | `seccamtest` | `SECURITY SECCAM TEST` | SCM camera protection |
| `csptest_driver.ko` | `csptest` | `SECURITY CSP TEST` | SCM camera protection |
| `assign_test_driver.ko` | `assigntest` | `SECURITY ASSIGN TEST` | DMA-buf, `hyp_assign_phys` |

The device nodes are created only when the module is loaded.  No service,
HAL, init rc file or other vendor binary in the extracted vendor image
references `seccamtest`, `csptest` or `assigntest`.  The only references
outside the modules are their entries in `modules.load` and
`modules.dep`.  The captured baseline `lsmod` shows all three loaded with
a use count of zero.

## Decision

`seccam_driver.ko` is reconstructed because it exercises the camera SCM
protection calls and its interface is small enough to verify at the
instruction level.

`csptest_driver.ko` and `assign_test_driver.ko` are omitted from the
source baseline.  Their static interface is a standalone test character
device, no other component depends on them, and they do not participate
in a normal boot or hardware enablement path.  The original objects
remain in the preserved image backups.

This decision is based on static analysis and the captured module load
state.  It does not claim that a vendor factory test procedure would
never open these test devices.
