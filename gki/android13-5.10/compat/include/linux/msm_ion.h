/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _AUDIO_COMPAT_MSM_ION_H
#define _AUDIO_COMPAT_MSM_ION_H
#include <linux/dma-buf.h>
#include <linux/dma-heap.h>
/* Legacy userspace ABI flag retained for the audio calibration import path. */
#define ION_FLAG_CACHED		1

#define ION_BIT(nr)		(1UL << (nr))

/* Legacy ION secure-buffer flags from the msm-5.4 uapi. */
#define ION_FLAG_CP_TRUSTED_VM		ION_BIT(15)
#define ION_FLAG_CP_TOUCH		ION_BIT(17)
#define ION_FLAG_CP_BITSTREAM		ION_BIT(18)
#define ION_FLAG_CP_PIXEL		ION_BIT(19)
#define ION_FLAG_CP_NON_PIXEL		ION_BIT(20)
#define ION_FLAG_CP_CAMERA		ION_BIT(21)
#define ION_FLAG_CP_HLOS		ION_BIT(22)
#define ION_FLAG_CP_SPSS_SP		ION_BIT(23)
#define ION_FLAG_CP_SPSS_SP_SHARED	ION_BIT(24)
#define ION_FLAG_CP_SEC_DISPLAY		ION_BIT(25)
#define ION_FLAG_CP_APP			ION_BIT(26)
#define ION_FLAG_CP_CAMERA_PREVIEW	ION_BIT(27)
#define ION_FLAG_CP_CDSP		ION_BIT(29)
#define ION_FLAG_CP_SPSS_HLOS_SHARED	ION_BIT(30)
#define ION_FLAGS_CP_MASK		0x6FFE8000UL
#define ION_FLAG_SECURE			ION_BIT(31)

#endif
