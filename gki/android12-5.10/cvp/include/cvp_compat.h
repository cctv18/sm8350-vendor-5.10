/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Build-time compatibility definitions for the vendor EVA/CVP driver on the
 * android13-5.10 GKI baseline.  Only definitions that the baseline headers
 * do not provide are added here.
 */
#ifndef _CVP_COMPAT_H
#define _CVP_COMPAT_H

#include <linux/dma-mapping.h>

/*
 * The downstream 5.4 IOMMU providers understand a delayed-unmap attribute so
 * that mappings survive until the buffer is freed.  The 5.10 provider unmaps
 * eagerly, which the driver tolerates, so the attribute is a no-op here.
 */
#ifndef DMA_ATTR_DELAYED_UNMAP
#define DMA_ATTR_DELAYED_UNMAP		0UL
#endif

#ifndef DMA_ATTR_IOMMU_USE_UPSTREAM_HINT
#define DMA_ATTR_IOMMU_USE_UPSTREAM_HINT	0UL
#endif

/* LLCC slice identifiers used by the CVP firmware, from the 5.4 baseline. */
#ifndef LLCC_CVP
#define LLCC_CVP			26
#endif
#ifndef LLCC_CVPFW
#define LLCC_CVPFW			27
#endif

/* DDR device types reported through /memory/ddr_device_type. */
#ifndef DDR_TYPE_LPDDR4
#define DDR_TYPE_LPDDR4			6
#endif
#ifndef DDR_TYPE_LPDDR4X
#define DDR_TYPE_LPDDR4X		7
#endif
#ifndef DDR_TYPE_LPDDR5
#define DDR_TYPE_LPDDR5			8
#endif

/*
 * The LLCC slice helpers are only usable when the LLCC platform driver is
 * built in.  Without it the helpers are inline stubs that return NULL, so the
 * firmware cache-slice activation would abort the whole core init.  Report the
 * system cache as absent in that configuration and let the driver run without
 * the slice reservation.
 */
#ifdef CONFIG_QCOM_LLCC
#define CVP_SYSCACHE_AVAILABLE	1
#else
#define CVP_SYSCACHE_AVAILABLE	0
#endif

#endif /* _CVP_COMPAT_H */
