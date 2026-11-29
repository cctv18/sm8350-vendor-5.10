/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Hardware fence client interface of the Qualcomm display driver.
 * The fence controller is only present on SoCs with the dedicated DPU
 * hardware fence block; on the MTP8350 platform the display driver falls
 * back to the sync-fence path when registration is unavailable.
 */
#ifndef _MSM_HW_FENCE_H
#define _MSM_HW_FENCE_H

#include <linux/types.h>

enum hw_fence_client_id {
	HW_FENCE_CLIENT_ID_CTX0,
	HW_FENCE_CLIENT_ID_CTL0,
	HW_FENCE_CLIENT_ID_CTL1,
	HW_FENCE_CLIENT_ID_CTL2,
	HW_FENCE_CLIENT_ID_CTL3,
	HW_FENCE_CLIENT_ID_CTL4,
	HW_FENCE_CLIENT_ID_CTL5,
	HW_FENCE_CLIENT_ID_CTL6,
	HW_FENCE_CLIENT_ID_CTL7,
	HW_FENCE_CLIENT_ID_CTL8,
	HW_FENCE_CLIENT_ID_CTL9,
	HW_FENCE_CLIENT_ID_CTL10,
	HW_FENCE_CLIENT_ID_CTL11,
	HW_FENCE_CLIENT_ID_CTL12,
	HW_FENCE_CLIENT_ID_CTL13,
	HW_FENCE_CLIENT_ID_CTL14,
	HW_FENCE_CLIENT_ID_CTL15,
	HW_FENCE_CLIENT_ID_MAX,
};

struct msm_hw_fence_mem_addr {
	u32 offset;
	u32 size;
};

struct msm_hw_fence_create_params {
	u32 ctx_id;
	u32 flags;
	u32 seqno;
	u64 mem_addr;
};

struct msm_hw_fence_client_info {
	enum hw_fence_client_id client_id;
	void *ipc_client;
};

static inline void *msm_hw_fence_register(enum hw_fence_client_id client_id,
					  void *client_data)
{
	return ERR_PTR(-EOPNOTSUPP);
}

static inline void msm_hw_fence_deregister(void *handle)
{
}

static inline int msm_hw_fence_create(void *handle,
				      struct msm_hw_fence_create_params *params)
{
	return -EOPNOTSUPP;
}

#endif /* _MSM_HW_FENCE_H */
