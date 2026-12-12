/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Qualcomm SCM camera helpers are implemented by the vendor kernel's
 * qcom_scm driver. The GKI kernel does not provide them, and the calls are
 * only reachable from virtualized secure-camera paths.
 */
#ifndef _QCOM_SCM_CAMERA_COMPAT_H
#define _QCOM_SCM_CAMERA_COMPAT_H

#include <linux/types.h>

static inline int qcom_scm_smmu_notify_secure_lut(u64 dev_id, bool secure)
{
	return -EOPNOTSUPP;
}

static inline int qcom_scm_camera_protect_phy_lanes(bool protect, u64 regmask)
{
	return -EOPNOTSUPP;
}

#endif /* _QCOM_SCM_CAMERA_COMPAT_H */
