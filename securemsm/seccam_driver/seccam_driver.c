// SPDX-License-Identifier: GPL-2.0-only
/*
 * SECCAM test driver.
 *
 * The character device name, ioctl numbers, SCM operations and timing
 * result returned to userspace follow the vendor seccam_driver.ko.  The
 * two ioctl commands take a 16-byte argument; the first eight bytes are
 * reserved and the last two words carry the operation parameters.  On
 * success the elapsed time in microseconds is written back to the first
 * eight bytes of the argument.
 */

#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/ktime.h>
#include <linux/module.h>
#include <linux/qcom_scm.h>
#include <linux/uaccess.h>

#define SECCAMTEST_NAME		"seccamtest"
#define SECCAM_IOCTL_PROTECT_ALL	6
#define SECCAM_IOCTL_PROTECT_PHY_LANES	7

struct seccam_ioctl_data {
	u64 elapsed_us;
	u32 protect;
	u32 param;
};

static dev_t seccam_dev;
static struct cdev seccam_cdev;
static struct class *seccam_class;

bool qcom_scm_is_mode_switch_available_wrapper(void)
{
	return !!qcom_scm_is_mode_switch_available();
}

int qcom_scm_config_cpu_errata_wrapper(void)
{
	return qcom_scm_config_cpu_errata();
}

bool qcom_scm_is_secure_wdog_trigger_available_wrapper(void)
{
	return !!qcom_scm_is_secure_wdog_trigger_available();
}

int qcom_scm_camera_protect_all_wrapper(u32 protect, u32 param)
{
	return qcom_scm_camera_protect_all(protect, param);
}

int qcom_scm_camera_protect_phy_lanes_wrapper(int protect, int regmask)
{
	return qcom_scm_camera_protect_phy_lanes(!!protect,
						 (u64)(s64)regmask);
}

static int seccamtest_open(struct inode *inode, struct file *file)
{
	pr_info("SECCAMTEST: driver open\n");
	return 0;
}

static int seccamtest_close(struct inode *inode, struct file *file)
{
	pr_info("SECCAMTEST: driver close\n");
	return 0;
}

static long seccamtest_ioctl(struct file *file, unsigned int cmd,
			     unsigned long arg)
{
	struct seccam_ioctl_data data = { };
	ktime_t start, end;
	s64 elapsed;
	int ret;

	if (copy_from_user(&data, (void __user *)arg, sizeof(data))) {
		pr_err("SECCAMTEST: copy_to_user failed\n");
		return -1;
	}

	start = ktime_get();
	switch (cmd) {
	case SECCAM_IOCTL_PROTECT_ALL:
		ret = qcom_scm_camera_protect_all(data.protect, data.param);
		break;
	case SECCAM_IOCTL_PROTECT_PHY_LANES:
		ret = qcom_scm_camera_protect_phy_lanes(!!data.protect,
				(u64)(s64)(s32)data.param);
		break;
	default:
		pr_alert("incorrect cmd ID (%u)\n", cmd);
		return -1;
	}

	if (ret) {
		pr_err("SECCAMTEST: SCM call failed\n");
		return -1;
	}

	end = ktime_get();
	elapsed = ktime_to_us(ktime_sub(end, start));
	if (copy_to_user((void __user *)arg, &elapsed, sizeof(elapsed))) {
		pr_err("SECCAMTEST: copy_to_user failed\n");
		return -1;
	}

	return 0;
}

static struct file_operations seccamtest_fops = {
	.owner = THIS_MODULE,
	.open = seccamtest_open,
	.release = seccamtest_close,
	.unlocked_ioctl = seccamtest_ioctl,
};

static int __init seccam_init(void)
{
	struct device *dev;
	int ret;

	pr_info("SECCAMTEST: init\n");

	ret = alloc_chrdev_region(&seccam_dev, 0, 1, SECCAMTEST_NAME);
	if (ret < 0) {
		pr_err("SECCAMTEST: alloc_chrdev_region() failed with error: %d\n",
		       ret);
		return -EFAULT;
	}

	pr_info("SECCAMTEST: allocated major=%u, minor=%u\n",
		MAJOR(seccam_dev), MINOR(seccam_dev));

	cdev_init(&seccam_cdev, &seccamtest_fops);
	ret = cdev_add(&seccam_cdev, seccam_dev, 1);
	if (ret < 0) {
		pr_err("SECCAMTEST: cdev_add() failed with error: %d\n", ret);
		return -EFAULT;
	}

	seccam_class = class_create(THIS_MODULE, SECCAMTEST_NAME);
	if (IS_ERR_OR_NULL(seccam_class)) {
		cdev_del(&seccam_cdev);
		unregister_chrdev_region(seccam_dev, 1);
		pr_err("SECCAMTEST: class_create() failed\n");
		return -EFAULT;
	}

	dev = device_create(seccam_class, NULL, seccam_dev, NULL, SECCAMTEST_NAME);
	if (IS_ERR_OR_NULL(dev)) {
		class_destroy(seccam_class);
		cdev_del(&seccam_cdev);
		unregister_chrdev_region(seccam_dev, 1);
		pr_err("SECCAMTEST: device_create() failed\n");
		return -EFAULT;
	}

	return ret;
}

static void __exit seccam_exit(void)
{
	pr_alert("Goodbye world.\n");
	device_destroy(seccam_class, seccam_dev);
	class_destroy(seccam_class);
	cdev_del(&seccam_cdev);
	unregister_chrdev_region(seccam_dev, 1);
}

module_init(seccam_init);
module_exit(seccam_exit);

MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Security Assurance team");
MODULE_DESCRIPTION("SECURITY SECCAM TEST");
