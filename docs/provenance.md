# Provenance verification

## Kernel

The kernel repository is the upstream `msm-5.4` history rooted at
`0a008071aaaf9060427aacb84c1baa1ddbfc2838` with the MTP8350 additions
applied on top.  The complete ancestor chain is present; the repository
is not a shallow import.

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

## Vendor trees

The imported vendor trees were compared against the CodeLinaro archives
downloaded for the recorded revisions.  The comparison was performed with
`diff -rq` after extracting each archive with one leading path component
removed.

| Tree | Result |
|---|---|
| audio-kernel | identical, except the three build-time header aliases which are intentionally not tracked |
| camera-kernel | identical, except the `find -H` portability change |
| display-r5 | identical |
| datarmnet-ext | identical |
| qcacld-3.0 | identical |
| qca-wifi-host-cmn | identical |
| fw-api | identical |
| techpack/dataipa | identical |
| techpack/video | identical |

The CodeLinaro archive endpoint for `datarmnet` returned an
authentication page instead of an archive during this work, so the core
driver is recorded as recovered from the previous baseline together with
the upstream revision in its import commit.  Its build behaviour and
symbol surface were verified against the rebuilt kernel.

`device-tree/` is the recovered DTS set from the previous baseline.  The
base DTB and the MTP overlay reproduce the device images byte for byte;
the combined tree is therefore recorded as recovered rather than
attributed to an unverified upstream commit.