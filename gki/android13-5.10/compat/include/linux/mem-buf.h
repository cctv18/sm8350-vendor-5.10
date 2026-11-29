/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Minimal compatibility shim for camera-kernel on kernels that do not
 * provide the Gunyah mem-buf interface. Only the protected-memory lend
 * path is affected; it is unavailable without a Gunyah hypervisor.
 */
#ifndef _COMPAT_LINUX_MEM_BUF_H
#define _COMPAT_LINUX_MEM_BUF_H

#include <linux/dma-buf.h>
#include <linux/errno.h>
#include <linux/types.h>

struct mem_buf_lend_kernel_arg {
	u32 nr_acl_entries;
	int *vmids;
	int *perms;
};

static inline int mem_buf_lend(struct dma_buf *dmabuf,
			       struct mem_buf_lend_kernel_arg *arg)
{
	return -EOPNOTSUPP;
}

#endif /* _COMPAT_LINUX_MEM_BUF_H */
