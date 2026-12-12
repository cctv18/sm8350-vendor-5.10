/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Minimal definitions that the Qualcomm vendor kernel supplies to KGSL but
 * that are not part of the GKI kernel or of its exported IOMMU helpers.
 */
#ifndef _KGSL_VENDOR_COMPAT_H
#define _KGSL_VENDOR_COMPAT_H

#include <linux/errno.h>
#include <linux/io-pgtable.h>
#include <linux/iommu.h>
#include <linux/types.h>

/*
 * The downstream arm-smmu keeps pagetable bookkeeping next to the io-pgtable
 * configuration.  The GKI arm-smmu does not implement that extension; the
 * structure is only populated on the qcom,adreno-smmu path, which is not used
 * on this platform.  Keep the layout so the shared KGSL code compiles, and
 * leave the code path disabled at run time.
 */
struct qcom_io_pgtable_info {
	struct io_pgtable_cfg cfg;
};

static inline int qcom_scm_kgsl_set_smmu_aperture(u32 cb_num)
{
	return -EOPNOTSUPP;
}

static inline int qcom_scm_kgsl_set_smmu_lpac_aperture(u32 cb_num)
{
	return -EOPNOTSUPP;
}

#endif
