// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2017-2020, The Linux Foundation. All rights reserved.
 */

#include <linux/err.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/slab.h>
#include <linux/thermal.h>
#include "tsens.h"
#include <linux/of_platform.h>
#include <linux/mutex.h>

LIST_HEAD(tsens_device_list);
DEFINE_MUTEX(tsens_list_lock);

static int tsens_get_temp(void *data, int *temp)
{
	struct tsens_sensor *s = data;
	struct tsens_device *tmdev = s->tmdev;

	return tmdev->ops->get_temp(s, temp);
}

static int tsens_get_zeroc_status(void *data, int *status)
{
	struct tsens_sensor *s = data;

	return tsens_2xxx_get_zeroc_status(s, status);
}

static int tsens_set_trip_temp(void *data, int low_temp, int high_temp)
{
	struct tsens_sensor *s = data;
	struct tsens_device *tmdev = s->tmdev;

	if (tmdev->ops->set_trips)
		return tmdev->ops->set_trips(s, low_temp, high_temp);

	return 0;
}

static int tsens_init(struct tsens_device *tmdev)
{
	return tmdev->ops->hw_init(tmdev);
}

static int tsens_calib(struct tsens_device *tmdev)
{
	return tmdev->ops->calibrate(tmdev);
}

static int tsens_register_interrupts(struct tsens_device *tmdev)
{
	if (tmdev->ops->interrupts_reg)
		return tmdev->ops->interrupts_reg(tmdev);

	return 0;
}

static const struct of_device_id tsens_table[] = {
	{	.compatible = "qcom,msm8996-tsens",
		.data = &data_tsens2xxx,
	},
	{	.compatible = "qcom,msm8953-tsens",
		.data = &data_tsens2xxx,
	},
	{	.compatible = "qcom,msm8998-tsens",
		.data = &data_tsens2xxx,
	},
	{	.compatible = "qcom,msmhamster-tsens",
		.data = &data_tsens2xxx,
	},
	{	.compatible = "qcom,sdm660-tsens",
		.data = &data_tsens23xx,
	},
	{	.compatible = "qcom,sdm630-tsens",
		.data = &data_tsens23xx,
	},
	{	.compatible = "qcom,sm6150-tsens",
		.data = &data_tsens23xx,
	},
	{	.compatible = "qcom,sdm845-tsens",
		.data = &data_tsens24xx,
	},
	{	.compatible = "qcom,tsens24xx",
		.data = &data_tsens24xx,
	},
	{	.compatible = "qcom,tsens26xx",
		.data = &data_tsens26xx,
	},
	{}
};
MODULE_DEVICE_TABLE(of, tsens_table);


static int get_device_tree_data(struct platform_device *pdev,
				struct tsens_device *tmdev)
{
	struct device_node *of_node = pdev->dev.of_node;
	const struct of_device_id *id;
	const struct tsens_data *data;
	int rc = 0;
	struct resource *res_tsens_mem;
	u32 zeroc_id;

	if (!of_match_node(tsens_table, of_node)) {
		pr_err("Need to read SoC specific fuse map\n");
		return -ENODEV;
	}

	id = of_match_node(tsens_table, of_node);
	if (id == NULL) {
		pr_err("can not find tsens_table of_node\n");
		return -ENODEV;
	}

	data = id->data;
	tmdev->ops = data->ops;
	tmdev->ctrl_data = data;
	tmdev->pdev = pdev;
	tmdev->dev = &pdev->dev;

	if (!tmdev->ops || !tmdev->ops->hw_init || !tmdev->ops->get_temp) {
		pr_err("Invalid ops\n");
		return -EINVAL;
	}

	/* TSENS register region */
	res_tsens_mem = platform_get_resource_byname(pdev,
				IORESOURCE_MEM, "tsens_srot_physical");
	if (!res_tsens_mem) {
		pr_err("Could not get tsens physical address resource\n");
		return -EINVAL;
	}

	tmdev->tsens_srot_addr = devm_ioremap_resource(&pdev->dev,
							res_tsens_mem);
	if (IS_ERR(tmdev->tsens_srot_addr)) {
		dev_err(&pdev->dev, "Failed to IO map TSENS registers.\n");
		return PTR_ERR(tmdev->tsens_srot_addr);
	}

	/* TSENS TM register region */
	res_tsens_mem = platform_get_resource_byname(pdev,
				IORESOURCE_MEM, "tsens_tm_physical");
	if (!res_tsens_mem) {
		pr_err("Could not get tsens physical address resource\n");
		return -EINVAL;
	}

	tmdev->tsens_tm_addr = devm_ioremap_resource(&pdev->dev,
								res_tsens_mem);
	if (IS_ERR(tmdev->tsens_tm_addr)) {
		dev_err(&pdev->dev, "Failed to IO map TSENS TM registers.\n");
		return PTR_ERR(tmdev->tsens_tm_addr);
	}

	tmdev->phys_addr_tm = res_tsens_mem->start;

	/* TSENS eeprom register region */
	res_tsens_mem = platform_get_resource_byname(pdev,
				IORESOURCE_MEM, "tsens_eeprom_physical");
	if (!res_tsens_mem) {
		pr_debug("Could not get tsens physical address resource\n");
	} else {
		tmdev->tsens_calib_addr = devm_ioremap_resource(&pdev->dev,
								res_tsens_mem);
		if (IS_ERR(tmdev->tsens_calib_addr)) {
			dev_err(&pdev->dev, "Failed to IO map TSENS EEPROM registers.\n");
			rc = PTR_ERR(tmdev->tsens_calib_addr);
		}  else {
			rc = tsens_calib(tmdev);
			if (rc) {
				pr_err("Error initializing TSENS controller\n");
				return rc;
			}
		}
	}

	if (!of_property_read_u32(of_node, "0C-sensor-num", &zeroc_id))
		tmdev->zeroc_sensor_id = (int)zeroc_id;
	else
		tmdev->zeroc_sensor_id = MIN_TEMP_DEF_OFFSET;

	tmdev->tsens_reinit_wa =
		of_property_read_bool(of_node, "tsens-reinit-wa");
	return rc;
}

/* One native-OF provider endpoint per zone, sharing the real hardware sensor. */
struct tsens_zone {
    struct list_head node;
    struct tsens_sensor *sensor;
    struct platform_device *provider;
    struct thermal_zone_device *tzd;
    int low;
    int high;
    bool zeroc;
};

static void tsens_merge_window(int low, int high, int *merged_low,
                               int *merged_high)
{
    if (low > *merged_low)
        *merged_low = low;
    if (high < *merged_high)
        *merged_high = high;
}

static int tsens_zone_get_temp(void *data, int *temp)
{
    struct tsens_zone *zone = data;

    if (zone->zeroc)
        return tsens_get_zeroc_status(zone->sensor, temp);
    return tsens_get_temp(zone->sensor, temp);
}

/* The caller holds sensor->zone_lock. Hardware programming is serialized. */
static int tsens_sensor_apply_window(struct tsens_sensor *sensor)
{
    struct tsens_zone *zone;
    int low = INT_MIN, high = INT_MAX;

    list_for_each_entry(zone, &sensor->zones, node)
        tsens_merge_window(zone->low, zone->high, &low, &high);

    if (low >= high)
        return -ERANGE;
    return tsens_set_trip_temp(sensor, low, high);
}

/* ACK uses -INT_MAX for an unbounded low trip; hardware code uses INT_MIN. */
static int tsens_normalize_low(int low)
{
    return low == -INT_MAX ? INT_MIN : low;
}

static int tsens_zone_set_trips(void *data, int low, int high)
{
    struct tsens_zone *zone = data;
    struct tsens_sensor *sensor = zone->sensor;
    int old_low, old_high, ret;

    mutex_lock(&sensor->zone_lock);
    old_low = zone->low;
    old_high = zone->high;
    zone->low = tsens_normalize_low(low);
    zone->high = high;
    ret = sensor->notifying ? 0 : tsens_sensor_apply_window(sensor);
    if (ret) {
        zone->low = old_low;
        zone->high = old_high;
    }
    mutex_unlock(&sensor->zone_lock);
    return ret;
}

static const struct thermal_zone_of_device_ops tsens_zone_ops = {
    .get_temp = tsens_zone_get_temp,
    .set_trips = tsens_zone_set_trips,
};

static const struct thermal_zone_of_device_ops tsens_zero_zone_ops = {
    .get_temp = tsens_zone_get_temp,
};

static void tsens_zone_release(void *data)
{
    struct tsens_zone *zone = data;

    thermal_zone_of_sensor_unregister(&zone->provider->dev, zone->tzd);
    list_del(&zone->node);
    platform_device_unregister(zone->provider);
}

static int tsens_add_zone(struct tsens_device *tmdev, struct device_node *node,
                          u32 id, bool zeroc)
{
    struct tsens_sensor *sensor;
    struct tsens_zone *zone;
    int ret;

    if (id >= TSENS_MAX_SENSORS)
        return -EINVAL;
    sensor = zeroc ? &tmdev->zeroc : &tmdev->sensor[id];
    if (!tmdev->ops->sensor_en(tmdev, sensor->hw_id))
        return -ENODEV;

    zone = devm_kzalloc(tmdev->dev, sizeof(*zone), GFP_KERNEL);
    if (!zone)
        return -ENOMEM;
    zone->sensor = sensor;
    zone->low = INT_MIN;
    zone->high = INT_MAX;
    zone->zeroc = zeroc;
    zone->provider = of_platform_device_create(node, NULL, tmdev->dev);
    if (!zone->provider)
        return -ENODEV;

    list_add_tail(&zone->node, &sensor->zones);
    zone->tzd = thermal_zone_of_sensor_register(&zone->provider->dev, 0,
                                               zone, zeroc ? &tsens_zero_zone_ops : &tsens_zone_ops);
    if (IS_ERR(zone->tzd)) {
        ret = PTR_ERR(zone->tzd);
        list_del(&zone->node);
        platform_device_unregister(zone->provider);
        return ret;
    }
    ret = devm_add_action_or_reset(tmdev->dev, tsens_zone_release, zone);
    if (ret)
        return ret;
    if (IS_ERR_OR_NULL(sensor->tzd))
        sensor->tzd = zone->tzd;
    dev_info(tmdev->dev, "registered zone %s hardware sensor %u%s\n",
             zone->tzd->type, sensor->hw_id, zeroc ? " zero-C" : "");
    return 0;
}

static int tsens_thermal_zone_register(struct tsens_device *tmdev)
{
    struct device_node *child;
    u32 id;
    int i, ret, count = 0;

    for (i = 0; i < TSENS_MAX_SENSORS; i++) {
        tmdev->sensor[i].tmdev = tmdev;
        tmdev->sensor[i].hw_id = i;
        tmdev->sensor[i].tzd = ERR_PTR(-ENODEV);
        INIT_LIST_HEAD(&tmdev->sensor[i].zones);
        mutex_init(&tmdev->sensor[i].zone_lock);
        mutex_init(&tmdev->sensor[i].notify_lock);
    }
    tmdev->zeroc.tmdev = tmdev;
    tmdev->zeroc.hw_id = tmdev->zeroc_sensor_id;
    tmdev->zeroc.tzd = ERR_PTR(-ENODEV);
    INIT_LIST_HEAD(&tmdev->zeroc.zones);
    mutex_init(&tmdev->zeroc.zone_lock);
    mutex_init(&tmdev->zeroc.notify_lock);

    for_each_available_child_of_node(tmdev->dev->of_node, child) {
        if (!of_device_is_compatible(child, "qcom,tsens-zone"))
            continue;
        ret = of_property_read_u32(child, "qcom,sensor-id", &id);
        if (!ret)
            ret = tsens_add_zone(tmdev, child, id,
                                 of_property_read_bool(child, "qcom,zero-c"));
        if (ret) {
            of_node_put(child);
            return ret;
        }
        count++;
    }
    return count ? 0 : -ENODEV;
}

void tsens_notify_sensor(struct tsens_sensor *sensor)
{
    struct tsens_zone *zone;

    mutex_lock(&sensor->notify_lock);
    mutex_lock(&sensor->zone_lock);
    sensor->notifying = true;
    mutex_unlock(&sensor->zone_lock);
    list_for_each_entry(zone, &sensor->zones, node)
        thermal_zone_device_update(zone->tzd, THERMAL_EVENT_UNSPECIFIED);
    mutex_lock(&sensor->zone_lock);
    sensor->notifying = false;
    mutex_unlock(&sensor->zone_lock);

    /* The IRQ handler masks fired thresholds even if the window is unchanged. */
    if (sensor != &sensor->tmdev->zeroc) {
        int ret;

        mutex_lock(&sensor->zone_lock);
        ret = tsens_sensor_apply_window(sensor);
        mutex_unlock(&sensor->zone_lock);
        if (ret)
            dev_err(sensor->tmdev->dev, "sensor %u window rearm failed: %d\n",
                     sensor->hw_id, ret);
    }
    mutex_unlock(&sensor->notify_lock);
}

static void tsens_stop_work(void *data)
{
    struct tsens_device *tmdev = data;

    unsigned int i;

    for (i = 0; i < tmdev->nr_requested_irqs; i++)
        disable_irq_wake(tmdev->requested_irqs[i]);
    mutex_lock(&tsens_list_lock);
    list_del_init(&tmdev->list);
    mutex_unlock(&tsens_list_lock);
    cancel_work_sync(&tmdev->therm_fwk_notify);
    destroy_workqueue(tmdev->tsens_reinit_work);
}

static int tsens_tm_remove(struct platform_device *pdev)
{
	platform_set_drvdata(pdev, NULL);

	return 0;
}

static void tsens_therm_fwk_notify(struct work_struct *work)
{
	int i, rc, temp;
	struct tsens_device *tmdev =
		container_of(work, struct tsens_device, therm_fwk_notify);

	TSENS_DBG(tmdev, "Controller %pK\n", &tmdev->phys_addr_tm);
	for (i = 0; i < TSENS_MAX_SENSORS; i++) {
		if (tmdev->ops->sensor_en(tmdev, i)) {
			rc = tsens_get_temp(&tmdev->sensor[i], &temp);
			if (rc) {
				pr_err("%s: Error:%d reading temp sensor:%d\n",
					__func__, rc, i);
				continue;
			}
			TSENS_DBG(tmdev, "Calling trip_temp for sensor %d\n",
					i);
			tsens_notify_sensor(&tmdev->sensor[i]);
		}
	}
	if (tmdev->zeroc_sensor_id != MIN_TEMP_DEF_OFFSET) {
		rc = tsens_get_zeroc_status(&tmdev->zeroc, &temp);
		if (rc) {
			pr_err("%s: Error:%d reading temp sensor:%d\n",
				   __func__, rc, i);
			return;
		}
		TSENS_DBG(tmdev, "Calling trip_temp for sensor %d\n", i);
		tsens_notify_sensor(&tmdev->zeroc);
	}
}

static int tsens_tm_probe(struct platform_device *pdev)
{
	struct tsens_device *tmdev = NULL;
	int rc;
	char tsens_name[40];

	if (!(pdev->dev.of_node))
		return -ENODEV;

	tmdev = devm_kzalloc(&pdev->dev,
			sizeof(struct tsens_device) +
			TSENS_MAX_SENSORS *
			sizeof(struct tsens_sensor),
			GFP_KERNEL);
	if (tmdev == NULL)
		return -ENOMEM;

	rc = get_device_tree_data(pdev, tmdev);
	if (rc) {
		pr_err("Error reading TSENS DT\n");
		return rc;
	}

	rc = tsens_init(tmdev);
	if (rc) {
		pr_err("Error initializing TSENS controller\n");
		return rc;
	}

	snprintf(tsens_name, sizeof(tsens_name), "tsens_wq_%pa",
		&tmdev->phys_addr_tm);

	tmdev->tsens_reinit_work = alloc_workqueue(tsens_name,
		WQ_HIGHPRI, 0);
	if (!tmdev->tsens_reinit_work) {
		rc = -ENOMEM;
		return rc;
	}
	INIT_WORK(&tmdev->therm_fwk_notify, tsens_therm_fwk_notify);
	rc = tsens_thermal_zone_register(tmdev);
	if (rc) {
		destroy_workqueue(tmdev->tsens_reinit_work);
		pr_err("Error registering the thermal zone\n");
		return rc;
	}

	mutex_lock(&tsens_list_lock);
	list_add_tail(&tmdev->list, &tsens_device_list);
	mutex_unlock(&tsens_list_lock);
	rc = devm_add_action_or_reset(tmdev->dev, tsens_stop_work, tmdev);
	if (rc)
		return rc;

	rc = tsens_register_interrupts(tmdev);
	if (rc < 0) {
		pr_err("TSENS interrupt register failed:%d\n", rc);
		return rc;
	}

	platform_set_drvdata(pdev, tmdev);

	return rc;
}

static struct platform_driver tsens_tm_driver = {
	.probe = tsens_tm_probe,
	.remove = tsens_tm_remove,
	.driver = {
		.name = "msm-tsens",
		.of_match_table = tsens_table,
	},
};

static int __init tsens_tm_init_driver(void)
{
	return platform_driver_register(&tsens_tm_driver);
}
subsys_initcall(tsens_tm_init_driver);

static void __exit tsens_tm_deinit(void)
{
	platform_driver_unregister(&tsens_tm_driver);
}
module_exit(tsens_tm_deinit);

MODULE_ALIAS("platform:" TSENS_DRIVER_NAME);
MODULE_LICENSE("GPL v2");
