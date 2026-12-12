/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _CVP_UAPI_MSM_ION_H
#define _CVP_UAPI_MSM_ION_H
/* Legacy ION flag definitions used by the vendor CVP buffer ABI. */
#define ION_BIT(nr)			(1U << (nr))
#define ION_FLAG_CP_TRUSTED_VM		ION_BIT(15)
#define ION_FLAG_CP_TOUCH		ION_BIT(17)
#define ION_FLAG_CP_BITSTREAM		ION_BIT(18)
#define ION_FLAG_CP_PIXEL		ION_BIT(19)
#define ION_FLAG_CP_NON_PIXEL		ION_BIT(20)
#define ION_FLAG_CP_CAMERA		ION_BIT(21)
#define ION_FLAG_CP_HLOS		ION_BIT(22)
#define ION_FLAG_SECURE			ION_BIT(31)
#endif
