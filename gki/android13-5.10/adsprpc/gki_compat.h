/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Compatibility shims for building the downstream adsprpc driver against the
 * GKI 5.10 kernel, which does not export the Qualcomm remoteproc notifier
 * enumeration or the subset-part socinfo query to modules.
 */
#ifndef _ADSPRPC_GKI_COMPAT_H
#define _ADSPRPC_GKI_COMPAT_H

#include <linux/types.h>

#ifndef QCOM_SSR_BEFORE_POWERUP
enum qcom_ssr_notify_type {
	QCOM_SSR_BEFORE_POWERUP,
	QCOM_SSR_AFTER_POWERUP,
	QCOM_SSR_BEFORE_SHUTDOWN,
	QCOM_SSR_AFTER_SHUTDOWN,
};
#endif

#ifndef PART_NSP
#define PART_NSP 15
#endif

static inline bool socinfo_get_part_info(int part)
{
	return false;
}

#endif /* _ADSPRPC_GKI_COMPAT_H */
