/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __QCOM_PINCTRL_H
#define __QCOM_PINCTRL_H

#include <linux/types.h>

struct resource;

bool msm_gpio_get_pin_address(unsigned int gpio, struct resource *res);

#endif
