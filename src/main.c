// SPDX-License-Identifier: GPL-2.0-only
/*
 * rf-2a4m1 — module entry. The USB driver (probe/disconnect + the identity gate) is in src/usb.c;
 * the protocol core is src/core/; the cfg80211 face is src/cfg80211.c.
 */
#include <linux/module.h>
#include <linux/usb.h>
#include "rf-2a4m1.h"

extern struct usb_driver rf2a4m1_usb_driver;
module_usb_driver(rf2a4m1_usb_driver);

MODULE_DESCRIPTION("GenBasic RF-2A4M1 2.4 GHz 802.11n USB Wi-Fi driver");
MODULE_AUTHOR("GenBasic");
MODULE_LICENSE("GPL");
MODULE_FIRMWARE(RF2A4M1_FW_NAME);
