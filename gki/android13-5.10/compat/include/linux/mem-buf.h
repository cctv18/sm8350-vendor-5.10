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

typedef int (*mem_buf_dma_buf_destructor)(void *dtor_data);

static inline bool mem_buf_dma_buf_exclusive_owner(struct dma_buf *dmabuf)
{
	return false;
}

static inline int mem_buf_dma_buf_copy_vmperm(struct dma_buf *dmabuf,
					      int **vmids, int **perms,
					      int *nr_acl_entries)
{
	return -EOPNOTSUPP;
}

static inline int mem_buf_dma_buf_set_destructor(struct dma_buf *dmabuf,
						 mem_buf_dma_buf_destructor dtor,
						 void *dtor_data)
{
	return -EOPNOTSUPP;
}

#endif /* _COMPAT_LINUX_MEM_BUF_H */
