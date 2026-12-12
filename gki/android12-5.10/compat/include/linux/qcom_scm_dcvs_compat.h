/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * The GKI qcom-scm module does not implement the legacy DCVS interface.
 * The GPU governor degrades to a fixed-level policy when these return
 * -EOPNOTSUPP; frequency scaling through the interconnect clock is kept.
 */
#ifndef _QCOM_SCM_DCVS_COMPAT_H
#define _QCOM_SCM_DCVS_COMPAT_H

#include <linux/types.h>
#include <linux/errno.h>

static inline bool qcom_scm_dcvs_core_available(void) { return false; }
static inline bool qcom_scm_dcvs_ca_available(void) { return false; }
static inline int qcom_scm_dcvs_reset(void) { return -EOPNOTSUPP; }
static inline int qcom_scm_dcvs_init_v2(phys_addr_t addr, size_t size, int *ver)
{
	return -EOPNOTSUPP;
}
static inline int qcom_scm_dcvs_init_ca_v2(phys_addr_t addr, size_t size)
{
	return -EOPNOTSUPP;
}
static inline int qcom_scm_dcvs_update(int level, s64 total, s64 busy)
{
	return -EOPNOTSUPP;
}
static inline int qcom_scm_dcvs_update_v2(int level, s64 total, s64 busy)
{
	return -EOPNOTSUPP;
}
static inline int qcom_scm_dcvs_update_ca_v2(int level, s64 total, s64 busy,
					     int count)
{
	return -EOPNOTSUPP;
}
static inline int qcom_scm_io_reset(void) { return -EOPNOTSUPP; }

#endif
