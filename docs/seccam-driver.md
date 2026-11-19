# SECCAM driver reconstruction

## Method

The shipped `seccam_driver.ko` is a non-stripped AArch64 relocatable
object.  The reconstruction used the complete symbol table, relocation
records, `.rodata`, `.data` and the disassembly of `.text`,
`.init.text` and `.exit.text`.  The public securemsm test driver and
QSEECom sources were consulted for the SCM calling convention; the final
implementation follows the shipped object where the public sources
differ.

## Recovered interface

* module name: `seccam_driver`
* character device and class: `seccamtest`
* file operations: `open`, `release`, `unlocked_ioctl`
* ioctl 6: `qcom_scm_camera_protect_all(protect, param)`
* ioctl 7: `qcom_scm_camera_protect_phy_lanes(!!protect, param)`
* argument block: 16 bytes, `protect` at offset 8 and `param` at offset 12
* result: 64-bit elapsed time in microseconds written at offset 0
* error return: `-1`; success return: `0`

The five SCM wrapper entry points present in the shipped object are kept
with the same names and signatures.

## Comparison with the shipped object

The rebuilt object was produced with the same compiler, configuration and
kernel release as the vendor image.

| Property | Result |
|---|---|
| `.text` | byte-identical |
| `.exit.text` | byte-identical |
| `.rodata` | byte-identical |
| undefined symbol set | identical |
| global defined symbol set | identical |
| CFI type hash in function names | identical |
| module metadata | identical |

`.init.text` differs in size because the reconstructed error paths use a
single generic return value, while the compiler laid out the original
error labels separately.  The printed messages and the returned error
value are the same.

The rebuilt object is not byte-identical as a whole because section
ordering and build metadata differ.
