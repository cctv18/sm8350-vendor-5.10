// SPDX-License-Identifier: GPL-2.0-only
/*
 * Minimal clock debug hooks.
 *
 * The full Qualcomm clock debugfs support depends on internal clock-core
 * headers that are not exported to loadable modules.  Keep the call sites
 * functional while leaving the debugfs front-end out of this module.
 */

#include <linux/kernel.h>
#include <linux/seq_file.h>
#include <linux/clk-provider.h>

#include "clk-debug.h"

void clk_common_debug_init(struct clk_hw *hw, struct dentry *dentry)
{
}

void clk_debug_measure_add(struct clk_hw *hw, struct dentry *dentry)
{
}

void clk_debug_print_hw(struct clk_hw *hw, struct seq_file *f)
{
}

int clk_hw_debug_register(struct device *dev, struct clk_hw *clk_hw)
{
	return 0;
}

int clk_debug_init(void)
{
	return 0;
}

void clk_debug_exit(void)
{
}
