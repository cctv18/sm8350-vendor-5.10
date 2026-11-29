/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _AUDIO_COMPAT_QCOM_PINCTRL_H
#define _AUDIO_COMPAT_QCOM_PINCTRL_H
#include <linux/types.h>

/*
 * The downstream 5.4 pinctrl driver exposed a direct MPM wake-bit helper.
 * The 5.10 pinctrl-irqchip routes the same request through irq_set_wake(),
 * which programs the wakeup parent (PDC/MPM) for the GPIO interrupt.
 */
#define msm_gpio_mpm_wake_set(gpio, enable)				\
({									\
	int __wake_irq = gpiod_to_irq(gpio_to_desc((gpio)));		\
	(__wake_irq < 0) ? __wake_irq :					\
		irq_set_irq_wake(__wake_irq, (enable));			\
})
#endif
