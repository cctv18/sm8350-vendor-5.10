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


#include <soc/qcom/of_common.h>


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

/* Present in the Qualcomm 5.4 kernel, absent from the GKI 5.10 SCM API. */
static inline int qcom_scm_mem_protect_sd_ctrl(u32 devid, phys_addr_t mem_addr,
						u64 mem_size, u32 vmid)
{
	return -ENODEV;
}

/* Provided by the vendor RPMH module; not part of the GKI header. */
extern int rpmh_mode_solver_set(const struct device *dev, bool enable);
extern int rpmh_write_sleep_and_wake(const struct device *dev);

/* Provided by the vendor SCM module. */
extern int qcom_scm_enable_shm_bridge(void);
extern int qcom_scm_delete_shm_bridge(u64 handle);
extern int qcom_scm_create_shm_bridge(u64 pfn_and_ns_perm_flags,
				      u64 ipfn_and_s_perm_flags,
				      u64 size_and_flags, u64 ns_vmids,
				      u64 *handle);

#endif
