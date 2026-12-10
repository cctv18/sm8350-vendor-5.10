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

/*
 * A dma-buf that did not come through the Gunyah mem-buf driver is owned
 * exclusively by the local VM: no remote VM holds an ACL entry for it.
 * Returning false here would mark every ordinary ION buffer as "not owned",
 * which makes adsprpc treat it as protected memory and burn a secure SMMU
 * context for it.
 */
static inline bool mem_buf_dma_buf_exclusive_owner(struct dma_buf *dmabuf)
{
	return true;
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
