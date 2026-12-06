// SPDX-License-Identifier: GPL-2.0-only
/*
 * Aggregate clock controller module for the SM8350 (lahaina) platform.
 *
 * The global, display, graphics, video and camera clock controllers all
 * share the common Qualcomm clock helper library, so they are packaged as
 * a single module with one module init/exit pair.
 */

#include <linux/init.h>
#include <linux/module.h>

int gcc_lahaina_init(void);
void gcc_lahaina_exit(void);
int disp_cc_lahaina_init(void);
void disp_cc_lahaina_exit(void);
int gpu_cc_lahaina_init(void);
void gpu_cc_lahaina_exit(void);
int video_cc_lahaina_init(void);
void video_cc_lahaina_exit(void);
int cam_cc_lahaina_init(void);
void cam_cc_lahaina_exit(void);
int qcom_clk_init(void);
void qcom_clk_exit(void);

static int __init mtp8350_clk_init(void)
{
	int ret;

	ret = qcom_clk_init();
	if (ret)
		return ret;

	ret = gcc_lahaina_init();
	if (ret)
		return ret;

	ret = disp_cc_lahaina_init();
	if (ret)
		return ret;

	ret = gpu_cc_lahaina_init();
	if (ret)
		return ret;

	ret = video_cc_lahaina_init();
	if (ret)
		return ret;

	return cam_cc_lahaina_init();
}

static void __exit mtp8350_clk_exit(void)
{
	cam_cc_lahaina_exit();
	video_cc_lahaina_exit();
	gpu_cc_lahaina_exit();
	disp_cc_lahaina_exit();
	gcc_lahaina_exit();
	qcom_clk_exit();
}

module_init(mtp8350_clk_init);
module_exit(mtp8350_clk_exit);

MODULE_DESCRIPTION("Qualcomm SM8350 clock controllers");
MODULE_LICENSE("GPL v2");
