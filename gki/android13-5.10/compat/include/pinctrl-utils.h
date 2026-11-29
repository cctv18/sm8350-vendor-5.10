/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _AUDIO_COMPAT_PINCTRL_UTILS_H
#define _AUDIO_COMPAT_PINCTRL_UTILS_H
#include <linux/pinctrl/pinctrl.h>
#include <linux/pinctrl/machine.h>
void pinctrl_utils_free_map(struct pinctrl_dev *pctldev,
			    struct pinctrl_map *map, unsigned int num_maps);
#endif
