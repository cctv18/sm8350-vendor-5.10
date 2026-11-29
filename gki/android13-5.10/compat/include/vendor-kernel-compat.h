/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Definitions that the Qualcomm vendor kernel provides to its in-tree
 * drivers but which are not part of the GKI kernel headers.
 * The attribute bits below are only consumed by Qualcomm IOMMU code; the
 * generic DMA API ignores them, so they use bits outside the upstream range.
 */
#ifndef _VENDOR_KERNEL_COMPAT_H
#define _VENDOR_KERNEL_COMPAT_H

#include <linux/dma-mapping.h>
#include <linux/of.h>

#ifndef DMA_ATTR_SKIP_ZEROING
#define DMA_ATTR_SKIP_ZEROING		(1UL << 18)
#endif
#ifndef DMA_ATTR_NO_DELAYED_UNMAP
#define DMA_ATTR_NO_DELAYED_UNMAP	(1UL << 19)
#endif
#ifndef DMA_ATTR_EXEC_MAPPING
#define DMA_ATTR_EXEC_MAPPING		(1UL << 20)
#endif
#ifndef DMA_ATTR_IOMMU_USE_UPSTREAM_HINT
#define DMA_ATTR_IOMMU_USE_UPSTREAM_HINT	(1UL << 21)
#endif
#ifndef DMA_ATTR_FORCE_COHERENT
#define DMA_ATTR_FORCE_COHERENT		(1UL << 22)
#endif
#ifndef DMA_ATTR_FORCE_NON_COHERENT
#define DMA_ATTR_FORCE_NON_COHERENT	(1UL << 23)
#endif
#ifndef DMA_ATTR_DELAYED_UNMAP
#define DMA_ATTR_DELAYED_UNMAP		(1UL << 24)
#endif
#ifndef DMA_ATTR_IOMMU_USE_LLC_NWA
#define DMA_ATTR_IOMMU_USE_LLC_NWA	(1UL << 25)
#endif
#ifndef DMA_ATTR_SYS_CACHE_ONLY
#define DMA_ATTR_SYS_CACHE_ONLY		(1UL << 26)
#endif
#ifndef DMA_ATTR_SYS_CACHE_ONLY_NWA
#define DMA_ATTR_SYS_CACHE_ONLY_NWA	(1UL << 27)
#endif


/*
 * The Qualcomm vendor kernel exposes the DDR type through a helper that
 * reads the "ddr_device_type" property of the /memory node.
 */
static inline int of_fdt_get_ddrtype(void)
{
	struct device_node *mem_node;
	u32 ddr_type;
	int ret;

	mem_node = of_find_node_by_path("/memory");
	if (!mem_node)
		return -ENOENT;

	ret = of_property_read_u32(mem_node, "ddr_device_type", &ddr_type);
	of_node_put(mem_node);
	if (ret < 0)
		return -ENOENT;

	return ddr_type;
}


/* Removed from the kernel in 5.5; vendor code still uses them. */
#ifndef _COMPAT_STRUCT_TIMEVAL_DEFINED
#define _COMPAT_STRUCT_TIMEVAL_DEFINED
struct timeval {
	long tv_sec;
	long tv_usec;
};
#endif

#ifndef _COMPAT_STRUCT_TIMESPEC_DEFINED
#define _COMPAT_STRUCT_TIMESPEC_DEFINED
struct timespec {
	long tv_sec;
	long tv_nsec;
};
#endif

#ifndef VFL_TYPE_GRABBER
#define VFL_TYPE_GRABBER VFL_TYPE_VIDEO
#endif

#endif
