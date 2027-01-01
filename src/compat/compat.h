/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Cross-kernel compatibility shims for rf-2a4m1.
 *
 * Force-included into every translation unit (see Kbuild). Each shim is gated
 * on LINUX_VERSION_CODE so one source tree builds against every supported
 * stable kernel. Populated alongside the driver source; the supported floor is
 * enforced by BUILD_EXCLUSIVE_KERNEL in dkms.conf.
 */
#ifndef RF_2A4M1_COMPAT_H
#define RF_2A4M1_COMPAT_H

#include <linux/version.h>

/*
 * Add a shim when a build fails without it, and read the version where the interface
 * changed from the kernel tags. The compile matrix builds the driver on every
 * kernel that dkms.conf promises.
 */

/*
 * SHIM 1 -- cfg80211_port_authorized() GAINED `td_bitmap` + `td_bitmap_len` (transition disable).
 *
 * Without it, on 5.15 and below:
 *   src/cfg80211.c:378: error: too many arguments to function 'cfg80211_port_authorized'
 *
 * ⚠️ THE BOUNDARY IS 6.1.160, NOT 6.1 AND NOT 6.2 -- and that is the whole reason this comment
 * exists. Measured across the upstream tags rather than assumed:
 *
 *     v6.0    old (3-arg)        v6.1.158  old       v6.2   NEW (5-arg)
 *     v6.1    old (3-arg)        v6.1.159  old       v6.3   NEW
 *     v5.15   old (3-arg)        v6.1.160  NEW       v6.6   NEW
 *
 * So it landed in mainline at 6.2 and was BACKPORTED INTO 6.1.y at 6.1.160 -- meaning a gate of
 * `< KERNEL_VERSION(6, 2, 0)` would be wrong for every 6.1.160+ kernel, and `< KERNEL_VERSION(6,
 * 1, 0)` would be wrong for every 6.1.0..6.1.159 kernel. A single `>= KERNEL_VERSION(6, 1, 160)`
 * is correct for both, because KERNEL_VERSION packs the patchlevel: 6.2.0 = 0x060200 sorts above
 * 6.1.160 = 0x0601a0.
 *
 * RESIDUAL RISK, STATED: a distro that backports this into some other stable series (e.g. a
 * 5.15.y) would take the wrong branch. The failure mode is a LOUD COMPILE ERROR at this call
 * site, not silent misbehaviour, and the fix is to widen the condition with that kernel named.
 */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 1, 160)
#define rf_2a4m1_port_authorized(ndev, bssid) \
	cfg80211_port_authorized((ndev), (bssid), GFP_KERNEL)
#else
#define rf_2a4m1_port_authorized(ndev, bssid) \
	cfg80211_port_authorized((ndev), (bssid), NULL, 0, GFP_KERNEL)
#endif

/*
 * SHIM 2 -- the MLO `int link_id` parameter on .add_key / .del_key / .set_default_key.
 *
 * Without it, on 5.15 and below, three cfg80211_ops initialisers are rejected:
 *   src/cfg80211.c:1172: error: initialization of 'int (*)(struct wiphy *, struct net_device *,
 *   u8, bool, const u8 *, struct key_params *)' from incompatible pointer type
 *   'int (*)(struct wiphy *, struct net_device *, int, u8, bool, const u8 *, struct key_params *)'
 *
 * Boundary read from the tags: v5.15 and v6.0 have no `link_id`; v6.1 has it. Unlike shim 1 this
 * one is where the release number suggests -- checked rather than assumed, which is the only way
 * to know the difference.
 *
 * An ARITY-ADAPTER macro for cfg80211_ops: the
 * parameter is spelled once, in the signature, so the three handlers stay single definitions
 * rather than being duplicated per kernel era.
 */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 1, 0)
#define RF_2A4M1_KEY_LINK_ID_PARAM
#define RF_2A4M1_KEY_LINK_ID_UNUSED	do { } while (0)
#else
#define RF_2A4M1_KEY_LINK_ID_PARAM	int link_id,
#define RF_2A4M1_KEY_LINK_ID_UNUSED	do { (void)link_id; } while (0)
#endif

/*
 * cfg80211 callback changes, read from the headers of v5.4 to v6.13:
 *   5.8   .mgmt_frame_register became .update_mgmt_frame_registrations (cfg80211.c)
 *   6.0   .stop_ap gained the link
 *   6.7   .change_beacon takes a cfg80211_ap_update around the beacon data
 *   6.13  .set_monitor_channel gained the net_device (cfg80211.c); 6.12.101 took it over
 */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 7, 0)
#define rf_2a4m1_ap_update		struct cfg80211_ap_update
#define rf_2a4m1_ap_update_beacon(u)	(&(u)->beacon)
#else
#define rf_2a4m1_ap_update		struct cfg80211_beacon_data
#define rf_2a4m1_ap_update_beacon(u)	(u)
#endif

/* cfg80211 registers an interface that cfg80211 itself asked for since 5.12. Before that the
 * .add_virtual_intf / .del_virtual_intf ops do it with the plain calls, under the same RTNL. */
#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 12, 0)
#define cfg80211_register_netdevice(ndev)	register_netdevice(ndev)
#define cfg80211_unregister_netdevice(ndev)	unregister_netdevice(ndev)
#endif

/* A /proc file with only a read function: struct proc_ops is new in 5.6. */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
#define RF_2A4M1_PROC_READ(name, fn) \
	static const struct proc_ops name = { .proc_read = (fn) }
#else
#define RF_2A4M1_PROC_READ(name, fn) \
	static const struct file_operations name = { .owner = THIS_MODULE, .read = (fn) }
#endif

/* Protocol numbers that the headers of 5.4 do not have. */
#define RF_2A4M1_RADIOTAP_NOSEQNO	0x0010
#define RF_2A4M1_CATEGORY_S1G		22

/* sk_requests_wifi_status() of 6.16, whose parts every supported kernel has. */
#define rf_2a4m1_sk_wants_status(sk) \
	((sk) && sk_fullsock(sk) && sock_flag((sk), SOCK_WIFI_STATUS))

/*
 * cfg80211 callback changes, read from the headers of v6.18 to v7.4:
 *   7.1  the station and key callbacks take a wireless_dev instead of a net_device,
 *        all but .set_default_key
 *   7.4  .add_key, .get_key and .del_key take a key type instead of "bool pairwise"
 */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(7, 1, 0)
#define rf_2a4m1_cfg_dev		struct wireless_dev
#define rf_2a4m1_cfg_ndev(cdev)	((cdev)->netdev)
#else
#define rf_2a4m1_cfg_dev		struct net_device
#define rf_2a4m1_cfg_ndev(cdev)	(cdev)
#endif

#if LINUX_VERSION_CODE >= KERNEL_VERSION(7, 4, 0)
#define rf_2a4m1_key_type		enum nl80211_key_type
#define RF_2A4M1_KEY_PAIRWISE(t)	((t) == NL80211_KEYTYPE_PAIRWISE)
/* The other types are not in this hardware, and must not pass as a group key. */
#define RF_2A4M1_KEY_TYPE_OK(t)	((t) == NL80211_KEYTYPE_PAIRWISE || \
				 (t) == NL80211_KEYTYPE_GROUP)
#else
#define rf_2a4m1_key_type		bool
#define RF_2A4M1_KEY_PAIRWISE(t)	(t)
#define RF_2A4M1_KEY_TYPE_OK(t)	((void)(t), true)
#endif

/* 7.3: cfg80211_probe_status() gained the link; -1 = not multi-link. */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(7, 3, 0)
#define rf_2a4m1_probe_status(ndev, peer, cookie, acked) \
	cfg80211_probe_status((ndev), (peer), (cookie), -1, (acked), 0, false, GFP_KERNEL)
#else
#define rf_2a4m1_probe_status(ndev, peer, cookie, acked) \
	cfg80211_probe_status((ndev), (peer), (cookie), (acked), 0, false, GFP_KERNEL)
#endif

/* 6.1: netif_napi_add() dropped the weight argument (always NAPI_POLL_WEIGHT). */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 1, 0)
#define rf_2a4m1_napi_add(ndev, napi, poll)	netif_napi_add((ndev), (napi), (poll))
#else
#define rf_2a4m1_napi_add(ndev, napi, poll) \
	netif_napi_add((ndev), (napi), (poll), NAPI_POLL_WEIGHT)
#endif

#endif /* RF_2A4M1_COMPAT_H */
