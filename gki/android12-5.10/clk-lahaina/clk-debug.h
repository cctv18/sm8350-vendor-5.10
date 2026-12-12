/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __QCOM_CLK_DEBUG_H__
#define __QCOM_CLK_DEBUG_H__

#include <linux/kernel.h>
#include <linux/seq_file.h>
#include <linux/bug.h>
#include <linux/clk-provider.h>

struct clk_hw;
struct dentry;

void clk_common_debug_init(struct clk_hw *hw, struct dentry *dentry);
void clk_debug_measure_add(struct clk_hw *hw, struct dentry *dentry);
void clk_debug_print_hw(struct clk_hw *hw, struct seq_file *f);
int clk_debug_init(void);
int clk_hw_debug_register(struct device *dev, struct clk_hw *clk_hw);
void clk_debug_exit(void);

#define clock_debug_output(m, fmt, ...)			\
	do {						\
		if (m)					\
			seq_printf(m, fmt, ##__VA_ARGS__);	\
		else					\
			pr_info(fmt, ##__VA_ARGS__);	\
	} while (0)

#define clock_debug_output_cont(m, fmt, ...)		\
	do {						\
		if (m)					\
			seq_printf(m, fmt, ##__VA_ARGS__);	\
		else					\
			pr_cont(fmt, ##__VA_ARGS__);	\
	} while (0)

#define WARN_CLK(hw, cond, fmt, ...)					\
	do {								\
		clk_debug_print_hw(hw, NULL);				\
		WARN(cond, "%s: " fmt, clk_hw_get_name(hw), ##__VA_ARGS__); \
	} while (0)

#endif
