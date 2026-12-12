/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Stub of the Qualcomm virtual-address minidump interface.  The interface is
 * only used to expose driver buffers to the QCOM minidump collector, which is
 * not part of the GKI kernel, so the hooks below degrade to no-ops.
 */
#ifndef _COMPAT_SOC_QCOM_VA_MD_H
#define _COMPAT_SOC_QCOM_VA_MD_H

#include <linux/kernel.h>
#include <linux/notifier.h>

#define MAX_VA_MINIDUMP_STR_LEN	32

struct va_md_entry {
	char owner[MAX_VA_MINIDUMP_STR_LEN];
	u64 vaddr;
	u64 size;
};

static inline bool qcom_va_md_enabled(void)
{
	return false;
}

static inline int qcom_va_md_add_region(struct va_md_entry *entry)
{
	return -ENODEV;
}

static inline int qcom_va_md_register(const char *name, struct notifier_block *nb)
{
	return -ENODEV;
}

static inline int qcom_va_md_unregister(const char *name, struct notifier_block *nb)
{
	return -ENODEV;
}

#endif
