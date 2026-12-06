// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2017-2019, 2021, The Linux Foundation. All rights reserved.
 */

#include <linux/of.h>
#include <linux/list.h>
#include <linux/slab.h>
#include <linux/module.h>
#include <linux/notifier.h>
#include <linux/platform_device.h>
#include <soc/qcom/subsystem_notif.h>
#include "qcom_glink.h"
#include <linux/rpmsg.h>


#define GLINK_INFO(fmt, ...) pr_debug("glink-probe: " fmt, ##__VA_ARGS__)
#define GLINK_ERR(dev, fmt, ...) dev_err(dev, fmt, ##__VA_ARGS__)

extern const struct dev_pm_ops glink_native_pm_ops;

struct glink_edges {
	struct list_head edges;
};

struct edge_info {
	struct list_head list;
	struct device *dev;
	struct device_node *node;

	const char *glink_label;
	const char *ssr_label;
	void *glink;

	int (*register_fn)(struct edge_info *einfo);
	void (*unregister_fn)(struct edge_info *einfo);
	struct notifier_block nb;
	void *notifier_handle;
};


static int glink_probe_ssr_cb(struct notifier_block *this,
			      unsigned long code, void *data)
{
	struct edge_info *einfo = container_of(this, struct edge_info, nb);

	dev_info(einfo->dev, "subsys event %lu for %s\n",
		 code, einfo->ssr_label);

	switch (code) {
	case SUBSYS_BEFORE_POWERUP:
	case SUBSYS_AFTER_POWERUP:
		if (!einfo->glink) {
			int ret = einfo->register_fn(einfo);
			if (ret)
				return notifier_from_errno(ret);
		}
		break;
	case SUBSYS_AFTER_SHUTDOWN:
	case SUBSYS_POWERUP_FAILURE:
		einfo->unregister_fn(einfo);
		break;
	default:
		break;
	}
	return NOTIFY_DONE;
}

static int glink_probe_smem_reg(struct edge_info *einfo)
{
	struct device *dev = einfo->dev;
	int ret;

	einfo->glink = qcom_glink_smem_register(dev, einfo->node);
	if (IS_ERR_OR_NULL(einfo->glink)) {
		ret = einfo->glink ? PTR_ERR(einfo->glink) : -ENODEV;
		einfo->glink = NULL;
		return ret;
	}
	ret = qcom_glink_smem_start(einfo->glink);
	if (ret) {
		qcom_glink_smem_unregister(einfo->glink);
		einfo->glink = NULL;
		return ret;
	}
	GLINK_INFO("registered and started %s\n", einfo->ssr_label);
	return 0;
}

static void glink_probe_smem_unreg(struct edge_info *einfo)
{
	if (einfo->glink)
		qcom_glink_smem_unregister(einfo->glink);

	einfo->glink = NULL;
	GLINK_INFO("unregister for %s\n", einfo->ssr_label);
}
static int glink_probe_spss_reg(struct edge_info *einfo)
{
	struct device *dev = einfo->dev;
	int ret;

	einfo->glink = qcom_glink_spss_register(dev, einfo->node);
	if (IS_ERR_OR_NULL(einfo->glink)) {
		GLINK_ERR(dev, "register failed for %s\n", einfo->ssr_label);
		ret = einfo->glink ? PTR_ERR(einfo->glink) : -ENODEV;
		einfo->glink = NULL;
		return ret;
	}

	return 0;
}

static void glink_probe_spss_unreg(struct edge_info *einfo)
{
	if (einfo->glink)
		qcom_glink_spss_unregister(einfo->glink);

	einfo->glink = NULL;
}

static int probe_subsystem(struct device *dev, struct device_node *np,
			   struct glink_edges *edges)
{
	struct edge_info *einfo;
	const char *transport;
	int ret;
	void *handle;

	einfo = devm_kzalloc(dev, sizeof(*einfo), GFP_KERNEL);
	if (!einfo)
		return -ENOMEM;

	ret = of_property_read_string(np, "label", &einfo->ssr_label);
	if (ret < 0)
		einfo->ssr_label = np->name;

	ret = of_property_read_string(np, "qcom,glink-label",
				      &einfo->glink_label);
	if (ret < 0) {
		GLINK_ERR(dev, "no qcom,glink-label for %s\n",
			  einfo->ssr_label);
		goto free_einfo;
	}

	einfo->dev = dev;
	einfo->node = of_node_get(np);

	ret = of_property_read_string(np, "transport", &transport);
	if (ret < 0) {
		GLINK_ERR(dev, "%s missing transport\n", einfo->ssr_label);
		goto free_einfo;
	}

	if (!strcmp(transport, "smem")) {
		einfo->register_fn = glink_probe_smem_reg;
		einfo->unregister_fn = glink_probe_smem_unreg;
	} else if (!strcmp(transport, "spss")) {
		einfo->register_fn = glink_probe_spss_reg;
		einfo->unregister_fn = glink_probe_spss_unreg;
	} else {
		ret = -EINVAL;
		goto free_einfo;
	}

	einfo->nb.notifier_call = glink_probe_ssr_cb;

	handle = subsys_notif_register_notifier(einfo->ssr_label, &einfo->nb);
	if (IS_ERR_OR_NULL(handle)) {
		GLINK_ERR(dev, "could not register for SSR notifier for %s\n",
			  einfo->ssr_label);
		ret = handle ? PTR_ERR(handle) : -ENODEV;
		goto free_einfo;
	}
	einfo->notifier_handle = handle;

	list_add_tail(&einfo->list, &edges->edges);
	dev_info(dev, "glink probe for %s, transport %s\n",
		 einfo->ssr_label, transport);

	return 0;

free_einfo:
	of_node_put(einfo->node);
	devm_kfree(dev, einfo);
	return ret;
}

static int glink_remove(struct platform_device *pdev)
{
	struct glink_edges *edges = platform_get_drvdata(pdev);
	struct edge_info *einfo, *tmp;

	list_for_each_entry_safe(einfo, tmp, &edges->edges, list) {
		subsys_notif_unregister_notifier(einfo->notifier_handle, &einfo->nb);
		einfo->unregister_fn(einfo);
		list_del(&einfo->list);
		of_node_put(einfo->node);
	}
	return 0;
}

static int glink_probe(struct platform_device *pdev)
{
	struct glink_edges *edges;
	struct device_node *cn;
	int ret;

	edges = devm_kzalloc(&pdev->dev, sizeof(*edges), GFP_KERNEL);
	if (!edges)
		return -ENOMEM;
	INIT_LIST_HEAD(&edges->edges);
	platform_set_drvdata(pdev, edges);
	for_each_available_child_of_node(pdev->dev.of_node, cn) {
		ret = probe_subsystem(&pdev->dev, cn, edges);
		if (ret) {
			of_node_put(cn);
			glink_remove(pdev);
			return ret;
		}
	}
	return 0;
}

static const struct of_device_id glink_match_table[] = {
	{ .compatible = "qcom,glink" },
	{},
};

static struct platform_driver glink_probe_driver = {
	.probe = glink_probe,
	.remove = glink_remove,
	.driver = {
		.name = "msm_glink",
		.of_match_table = glink_match_table,
		.pm = &glink_native_pm_ops,
	},
};

static int __init glink_probe_init(void)
{
	int ret;

	ret = platform_driver_register(&glink_probe_driver);
	if (ret) {
		pr_err("%s: glink_probe register failed %d\n",
			__func__, ret);
		return ret;
	}

	return 0;
}
arch_initcall(glink_probe_init);

static void __exit glink_probe_exit(void)
{
	platform_driver_unregister(&glink_probe_driver);
}
module_exit(glink_probe_exit);

MODULE_DESCRIPTION("Qualcomm Technologies, Inc. GLINK probe helper driver");
MODULE_LICENSE("GPL v2");
