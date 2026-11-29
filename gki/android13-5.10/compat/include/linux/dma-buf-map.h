/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _LINUX_DMA_BUF_MAP_H
#define _LINUX_DMA_BUF_MAP_H
#include <linux/dma-buf.h>
#include <linux/errno.h>

struct dma_buf_map {
	void *vaddr;
};

static inline int __msm_dma_buf_vmap_compat(struct dma_buf *b,
					    struct dma_buf_map *m)
{
	void *v = dma_buf_vmap(b);

	if (!v)
		return -ENOMEM;
	m->vaddr = v;
	return 0;
}

static inline void __msm_dma_buf_vunmap_compat(struct dma_buf *b,
					       struct dma_buf_map *m)
{
	dma_buf_vunmap(b, m->vaddr);
}

#define dma_buf_vmap(b, m) __msm_dma_buf_vmap_compat((b), (m))
#define dma_buf_vunmap(b, m) __msm_dma_buf_vunmap_compat((b), (m))
#endif
