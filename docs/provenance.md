# Provenance verification

## Kernel

The kernel repository is the upstream `msm-5.4` history rooted at
`0a008071aaaf9060427aacb84c1baa1ddbfc2838` with the MTP8350 additions
applied on top.  The complete ancestor chain is present: the repository
is not shallow and contains 898,735 commits on the single branch `main`.

The additions are:

| Commit subject | Purpose |
|---|---|
| `arm64: restore the Lahaina baseline Kconfig probes` | keep `olddefconfig` stable for the captured configuration |
| `arm64: configs: add the MTP8350 reference configuration` | device configuration |
| `drm/msm: use relative XML source paths in the generated header` | remove the original build-directory path from a generated header |
| `kbuild: allow linked Lahaina IPA and Venus techpacks` | recognise techpacks linked from the vendor repository |
| `soc: qcom: ddr_stats: export frequency residency data` | restore the exported residency queries |
| `firmware: qcom_scm: add SMMU paravirtualisation calls` | restore the exported paravirtual SMMU operations |
| `soc: qcom: subsystem_restart: export the restart level` | restore the exported restart-level accessor |
| `docs: document the MTP8350 baseline additions` | record the composition of this baseline |

## Vendor trees

The imported vendor trees were compared file-by-file against CodeLinaro
trees fetched at the recorded revisions, including the whole file set
(not only the files used by the build).

| Tree | Result |
|---|---|
| audio-kernel | identical, except the three build-time header aliases which are intentionally not tracked |
| camera-kernel | All 468 tracked paths and Git file modes match commit 91bd85941e5ce227446b539072eae46d7e16c0f5, tree 2b16437025afa59400e8ebc94732a34c780195b0. |
| display-r5 | identical |
| qcacld-3.0 | identical |
| qca-wifi-host-cmn | identical |
| fw-api | identical |
| techpack/dataipa | identical |
| techpack/video | identical |
| datarmnet | CodeLinaro requires authentication for this project; the tree is preserved from the previous baseline with the declared upstream revision |
| datarmnet-ext | same authentication limitation as `datarmnet` |

The most recent CodeLinaro archive endpoint for `datarmnet` returned a
login page instead of an archive, so those two trees are recorded
honestly as recovered from the previous baseline rather than claimed as
freshly re-downloaded.  Their build behaviour and symbol surface were
verified against the rebuilt kernel and the rest of the module set.

The shortened camera object name in the import commit was a transcription
error. The full upstream object and matched subtree are listed above.

## Device trees

`device-tree/` is the recovered DTS set from the previous baseline.  The
two MTP8350 sources reproduce the device images byte for byte:

| Image | SHA-256 |
|---|---|
| `mtp8350-lahaina.dtb` | `cf52ae76f5784c606a41c50d862dbd9d58bcc3b0775138931aa326cde89b60db` |
| `mtp8350-lahainap-mtp-overlay.dtbo` | `e11ca613630af6d4ddc7a98544326db5737f7e14cc51002f0f4f72d5d69d43c8` |

The combined tree is recorded as recovered, not attributed to an
unverified upstream commit.

## Symbol verification

The rebuilt kernel plus the rebuilt external modules resolve every
imported symbol of every module in the original `vendor_a` image.  The
reverse check also passes: every import of the rebuilt module set is
provided by the rebuilt kernel or by another rebuilt module.  There is
no unresolved symbol in the final build.
