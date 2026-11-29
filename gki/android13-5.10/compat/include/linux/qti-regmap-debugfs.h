/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _LINUX_QTI_REGMAP_DEBUGFS_H
#define _LINUX_QTI_REGMAP_DEBUGFS_H
#include <linux/device.h>
#include <linux/regmap.h>

static inline int devm_regmap_qti_debugfs_register(struct device *dev,
						   struct regmap *map)
{
	return 0;
}
#endif
