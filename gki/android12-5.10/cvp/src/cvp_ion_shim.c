// SPDX-License-Identifier: GPL-2.0-only
/*
 * Secure ION allocation helper for the vendor EVA/CVP driver.
 */

#include <linux/dma-buf.h>
#include <linux/types.h>

#include "cvp_ion_shim.h"

/*
 * Provided by the vendor msm_ion module.  It cannot be reached through
 * <linux/ion.h> because that header degrades to a stub when the GKI baseline
 * is configured without CONFIG_ION.
 */
extern struct dma_buf *ion_alloc(size_t len, unsigned int heap_id_mask,
				 unsigned int flags);

struct dma_buf *cvp_ion_alloc(size_t len, unsigned int heap_id_mask,
			      unsigned int flags)
{
	return ion_alloc(len, heap_id_mask, flags);
}
