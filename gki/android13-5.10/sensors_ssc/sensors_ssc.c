// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2012-2021, The Linux Foundation. All rights reserved.
 */

/*
 * SLPI (Sensors Low Power Island) loader.
 *
 * Userspace (sensors.qti, sscrpcd) brings the sensors DSP out of reset by
 * writing "1" to /sys/kernel/boot_slpi/boot during early-boot.  The node is
 * created here because the sensors PD lives on SLPI, not on ADSP, and the
 * remoteproc/PIL descriptor for it is otherwise never booted.
 */

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/err.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/sysfs.h>
#include <linux/uaccess.h>
#include <linux/workqueue.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/remoteproc.h>
#include <asm/arch_timer.h>
#include <soc/qcom/subsystem_restart.h>

#define IMAGE_LOAD_CMD		1
#define IMAGE_UNLOAD_CMD	0
#define SSR_RESET_CMD		1

#define DRV_NAME		"sensors"
#define CLASS_NAME		"ssc"
#define DRV_VERSION		"2.00"

#define QTICK_DIV_FACTOR	0x249F

/*
 * Userspace encodes the argument size into the ioctl number, so accept both
 * the 64-bit (pointer) and the 32-bit (unsigned int) encodings of the same
 * command.  The payload written back is always a u32.
 */
#define DSPS_IOCTL_MAGIC		'd'
#define DSPS_IOCTL_READ_SLOW_TIMER_PTR	_IOR(DSPS_IOCTL_MAGIC, 3, unsigned int *)
#define DSPS_IOCTL_READ_SLOW_TIMER_INT	_IOR(DSPS_IOCTL_MAGIC, 3, unsigned int)

struct sns_ssc_control {
	struct class *dev_class;
	dev_t dev_num;
	struct device *dev;
	struct cdev *cdev;
};

static struct sns_ssc_control sns_ctl;

struct slpi_loader_private {
	void *pil_h;
	bool legacy_pil;
	struct kobject *boot_slpi_obj;
	struct attribute_group *attr_group;
};

static struct platform_device *slpi_private;
static struct work_struct slpi_ldr_work;

static ssize_t slpi_boot_store(struct kobject *kobj, struct kobj_attribute *attr,
			       const char *buf, size_t count);
static ssize_t slpi_ssr_store(struct kobject *kobj, struct kobj_attribute *attr,
			      const char *buf, size_t count);

static struct kobj_attribute slpi_boot_attribute =
	__ATTR(boot, 0220, NULL, slpi_boot_store);
static struct kobj_attribute slpi_ssr_attribute =
	__ATTR(ssr, 0220, NULL, slpi_ssr_store);

static struct attribute *slpi_attrs[] = {
	&slpi_boot_attribute.attr,
	&slpi_ssr_attribute.attr,
	NULL,
};

static void slpi_loader_unload(struct platform_device *pdev)
{
	struct slpi_loader_private *priv = platform_get_drvdata(pdev);
	void *pil_h;
	bool legacy_pil;

	if (!priv)
		return;

	pil_h = priv->pil_h;
	if (!pil_h)
		return;

	legacy_pil = priv->legacy_pil;
	priv->pil_h = NULL;

	if (legacy_pil)
		subsystem_put(pil_h);
	else
		rproc_shutdown(pil_h);
}

static void slpi_load_fw(struct work_struct *work)
{
	struct platform_device *pdev = slpi_private;
	struct slpi_loader_private *priv;
	struct property *prop;
	int size, ret;

	if (!pdev || !pdev->dev.of_node) {
		pr_err("%s: platform device not ready\n", __func__);
		return;
	}

	priv = platform_get_drvdata(pdev);
	if (!priv)
		return;

	if (priv->pil_h)
		return;

	prop = of_find_property(pdev->dev.of_node, "qcom,rproc-handle", &size);
	if (prop) {
		struct rproc *rproc;

		rproc = rproc_get_by_phandle(be32_to_cpup(prop->value));
		if (!rproc) {
			dev_err(&pdev->dev, "rproc not found\n");
			return;
		}

		/*
		 * The firmware name is taken from the remoteproc node itself;
		 * the generic 5.10 remoteproc core has no rproc_set_firmware().
		 */
		ret = rproc_boot(rproc);
		if (ret) {
			dev_err(&pdev->dev, "rproc boot failed: %d\n", ret);
			return;
		}

		priv->pil_h = rproc;
		priv->legacy_pil = false;
	} else {
		/*
		 * The board describes SLPI through the PIL trusted-zone
		 * binding (qcom,pil-tz-generic) rather than remoteproc, so use
		 * the subsystem-restart handle to bring it out of reset.
		 */
		priv->pil_h = subsystem_get("slpi");
		if (IS_ERR(priv->pil_h)) {
			ret = PTR_ERR(priv->pil_h);
			priv->pil_h = NULL;
			dev_err(&pdev->dev, "SLPI boot failed: %d\n", ret);
			return;
		}
		priv->legacy_pil = true;
	}

	dev_info(&pdev->dev, "SLPI image is loaded\n");
}

static void slpi_loader_do(struct platform_device *pdev)
{
	if (!pdev)
		return;

	dev_dbg(&pdev->dev, "scheduling work to load SLPI firmware\n");
	schedule_work(&slpi_ldr_work);
}

static ssize_t slpi_ssr_store(struct kobject *kobj, struct kobj_attribute *attr,
			      const char *buf, size_t count)
{
	struct platform_device *pdev = slpi_private;
	struct slpi_loader_private *priv;
	int ssr_cmd, ret;

	if (kstrtoint(buf, 10, &ssr_cmd) < 0)
		return -EINVAL;

	if (ssr_cmd != SSR_RESET_CMD)
		return -EINVAL;

	if (!pdev)
		return -ENODEV;

	priv = platform_get_drvdata(pdev);
	if (!priv || !priv->pil_h)
		return -EINVAL;

	dev_info(&pdev->dev, "requesting SLPI restart\n");

	if (priv->legacy_pil) {
		ret = subsystem_restart("slpi");
		if (ret)
			dev_err(&pdev->dev, "SLPI restart failed: %d\n", ret);
	} else {
		rproc_shutdown(priv->pil_h);
		priv->pil_h = NULL;
		slpi_loader_do(pdev);
	}

	return count;
}

static ssize_t slpi_boot_store(struct kobject *kobj, struct kobj_attribute *attr,
			       const char *buf, size_t count)
{
	int boot;

	if (sscanf(buf, "%du", &boot) != 1)
		return -EINVAL;

	if (boot == IMAGE_LOAD_CMD)
		slpi_loader_do(slpi_private);
	else if (boot == IMAGE_UNLOAD_CMD)
		slpi_loader_unload(slpi_private);

	return count;
}

/*
 * Read the virtual QTimer counter and scale it from 19.2MHz down to the
 * 32kHz tick used by the sensors DSP.
 */
static u32 sns_read_qtimer(void)
{
	u64 val = __arch_counter_get_cntvct();

	val <<= 4;
	do_div(val, QTICK_DIV_FACTOR);

	return (u32)val;
}

static int sensors_ssc_open(struct inode *ip, struct file *fp)
{
	return 0;
}

static int sensors_ssc_release(struct inode *inode, struct file *file)
{
	return 0;
}

static long sensors_ssc_ioctl(struct file *file, unsigned int cmd,
			      unsigned long arg)
{
	u32 val;

	switch (cmd) {
	case DSPS_IOCTL_READ_SLOW_TIMER_PTR:
	case DSPS_IOCTL_READ_SLOW_TIMER_INT:
		val = sns_read_qtimer();
		if (put_user(val, (u32 __user *)arg))
			return -EFAULT;
		return 0;
	default:
		return -EINVAL;
	}
}

static const struct file_operations sensors_ssc_fops = {
	.owner = THIS_MODULE,
	.open = sensors_ssc_open,
	.release = sensors_ssc_release,
	.unlocked_ioctl = sensors_ssc_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = sensors_ssc_ioctl,
#endif
};

static int slpi_loader_init_sysfs(struct platform_device *pdev)
{
	struct slpi_loader_private *priv;
	int ret;

	priv = devm_kzalloc(&pdev->dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	platform_set_drvdata(pdev, priv);

	priv->attr_group = devm_kzalloc(&pdev->dev, sizeof(*priv->attr_group),
					GFP_KERNEL);
	if (!priv->attr_group)
		return -ENOMEM;

	priv->attr_group->attrs = slpi_attrs;

	priv->boot_slpi_obj = kobject_create_and_add("boot_slpi", kernel_kobj);
	if (!priv->boot_slpi_obj)
		return -ENOMEM;

	ret = sysfs_create_group(priv->boot_slpi_obj, priv->attr_group);
	if (ret) {
		dev_err(&pdev->dev, "sysfs create group failed: %d\n", ret);
		kobject_del(priv->boot_slpi_obj);
		priv->boot_slpi_obj = NULL;
		return ret;
	}

	slpi_private = pdev;

	return 0;
}

static int sensors_ssc_probe(struct platform_device *pdev)
{
	int ret;

	ret = slpi_loader_init_sysfs(pdev);
	if (ret)
		return ret;

	sns_ctl.dev_class = class_create(THIS_MODULE, CLASS_NAME);
	if (IS_ERR(sns_ctl.dev_class)) {
		ret = PTR_ERR(sns_ctl.dev_class);
		sns_ctl.dev_class = NULL;
		goto err_sysfs;
	}

	ret = alloc_chrdev_region(&sns_ctl.dev_num, 0, 1, DRV_NAME);
	if (ret) {
		dev_err(&pdev->dev, "alloc_chrdev_region failed: %d\n", ret);
		goto err_class;
	}

	sns_ctl.dev = device_create(sns_ctl.dev_class, NULL, sns_ctl.dev_num,
				    &sns_ctl, DRV_NAME);
	if (IS_ERR(sns_ctl.dev)) {
		ret = PTR_ERR(sns_ctl.dev);
		sns_ctl.dev = NULL;
		goto err_region;
	}

	sns_ctl.cdev = cdev_alloc();
	if (!sns_ctl.cdev) {
		ret = -ENOMEM;
		goto err_device;
	}
	cdev_init(sns_ctl.cdev, &sensors_ssc_fops);
	sns_ctl.cdev->owner = THIS_MODULE;

	ret = cdev_add(sns_ctl.cdev, sns_ctl.dev_num, 1);
	if (ret) {
		dev_err(&pdev->dev, "cdev_add failed: %d\n", ret);
		goto err_cdev;
	}

	INIT_WORK(&slpi_ldr_work, slpi_load_fw);

	return 0;

err_cdev:
	kfree(sns_ctl.cdev);
	sns_ctl.cdev = NULL;
err_device:
	device_destroy(sns_ctl.dev_class, sns_ctl.dev_num);
err_region:
	unregister_chrdev_region(sns_ctl.dev_num, 1);
err_class:
	class_destroy(sns_ctl.dev_class);
	sns_ctl.dev_class = NULL;
err_sysfs:
	if (slpi_private) {
		struct slpi_loader_private *priv = platform_get_drvdata(pdev);

		sysfs_remove_group(priv->boot_slpi_obj, priv->attr_group);
		kobject_del(priv->boot_slpi_obj);
		priv->boot_slpi_obj = NULL;
		slpi_private = NULL;
	}
	return ret;
}

static int sensors_ssc_remove(struct platform_device *pdev)
{
	struct slpi_loader_private *priv = platform_get_drvdata(pdev);

	slpi_loader_unload(pdev);

	if (priv && priv->boot_slpi_obj) {
		sysfs_remove_group(priv->boot_slpi_obj, priv->attr_group);
		kobject_del(priv->boot_slpi_obj);
		priv->boot_slpi_obj = NULL;
	}
	slpi_private = NULL;

	if (sns_ctl.cdev) {
		cdev_del(sns_ctl.cdev);
		kfree(sns_ctl.cdev);
		sns_ctl.cdev = NULL;
	}
	if (sns_ctl.dev) {
		device_destroy(sns_ctl.dev_class, sns_ctl.dev_num);
		sns_ctl.dev = NULL;
	}
	if (sns_ctl.dev_class) {
		unregister_chrdev_region(sns_ctl.dev_num, 1);
		class_destroy(sns_ctl.dev_class);
		sns_ctl.dev_class = NULL;
	}

	return 0;
}

static const struct of_device_id msm_ssc_sensors_dt_match[] = {
	{ .compatible = "qcom,msm-ssc-sensors" },
	{ }
};
MODULE_DEVICE_TABLE(of, msm_ssc_sensors_dt_match);

static struct platform_driver sensors_ssc_driver = {
	.probe = sensors_ssc_probe,
	.remove = sensors_ssc_remove,
	.driver = {
		.name = "sensors-ssc",
		.of_match_table = msm_ssc_sensors_dt_match,
	},
};

static int __init sensors_ssc_init(void)
{
	pr_debug("%s driver version %s\n", DRV_NAME, DRV_VERSION);

	return platform_driver_register(&sensors_ssc_driver);
}
module_init(sensors_ssc_init);

static void __exit sensors_ssc_exit(void)
{
	platform_driver_unregister(&sensors_ssc_driver);
}
module_exit(sensors_ssc_exit);

MODULE_LICENSE("GPL v2");
MODULE_DESCRIPTION("Sensors SSC driver");
