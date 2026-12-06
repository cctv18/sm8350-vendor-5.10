/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Compatibility header for the ION interface removed from GKI.
 * The TEE driver only needs the dma-buf API; ION buffers reach it as
 * dma-buf file descriptors.
 */
#ifndef _COMPAT_LINUX_ION_H
#define _COMPAT_LINUX_ION_H

#include <linux/dma-buf.h>
#include <linux/types.h>

#endif /* _COMPAT_LINUX_ION_H */
