/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __CVP_PAS_H
#define __CVP_PAS_H

#include <linux/device.h>
#include <linux/firmware.h>
#include <linux/types.h>

int cvp_pas_load(struct device *dev, const struct firmware *fw, const char *name,
		 int pas_id, void *mem_region, phys_addr_t mem_phys,
		 size_t mem_size);

#endif /* __CVP_PAS_H */
