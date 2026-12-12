/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __ION_HH_RM_DRV_SHIM_H
#define __ION_HH_RM_DRV_SHIM_H

#include <linux/errno.h>
#include <linux/types.h>

typedef u32 hh_vmid_t;

#define HH_TRUSTED_VM 0

static inline int hh_rm_get_vmid(int vm, hh_vmid_t *vmid)
{
	return -ENODEV;
}

#endif
