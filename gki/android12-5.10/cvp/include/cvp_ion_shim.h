/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Secure ION allocation helper for the vendor EVA/CVP driver.
 *
 * The GKI baseline is built without CONFIG_ION, so <linux/ion.h> degrades to
 * inline stubs.  The vendor msm_ion module is still loaded from the vendor
 * ramdisk and exports the real allocator, so the call is routed through this
 * shim, which deliberately avoids the stub header.
 */
#ifndef _CVP_ION_SHIM_H
#define _CVP_ION_SHIM_H

#include <linux/dma-buf.h>
#include <linux/types.h>

/* Legacy Qualcomm heap id for the system secure heap. */
#define CVP_ION_SECURE_HEAP_ID		(1U << 10)

/* Legacy Qualcomm secure buffer flags. */
#define CVP_ION_FLAG_CP_PIXEL		(1U << 19)
#define CVP_ION_FLAG_CP_NON_PIXEL	(1U << 20)
#define CVP_ION_FLAG_SECURE		(1U << 31)

struct dma_buf *cvp_ion_alloc(size_t len, unsigned int heap_id_mask,
			      unsigned int flags);

#endif /* _CVP_ION_SHIM_H */
