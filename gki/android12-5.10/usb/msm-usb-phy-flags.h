/* SPDX-License-Identifier: GPL-2.0-only */
/* struct usb_phy flags from the stock 5.4 include/linux/usb/dwc3-msm.h.
 * Keep the real GKI usb_phy structure; do not shadow linux/usb/phy.h.
 */
#ifndef _MSM_USB_PHY_FLAGS_H
#define _MSM_USB_PHY_FLAGS_H
#include <linux/bitops.h>
#define PHY_HOST_MODE                  BIT(0)
#define DEVICE_IN_SS_MODE              BIT(1)
#define PHY_LANE_A                     BIT(2)
#define PHY_LANE_B                     BIT(3)
#define PHY_HSFS_MODE                   BIT(4)
#define PHY_LS_MODE                     BIT(5)
#define EUD_SPOOF_DISCONNECT            BIT(6)
#define EUD_SPOOF_CONNECT               BIT(7)
#define PHY_SUS_OVERRIDE               BIT(8)
#define PHY_USB_DP_CONCURRENT_MODE      BIT(9)
#endif
