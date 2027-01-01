// SPDX-License-Identifier: GPL-2.0-only
/*
 * RF-2A4M1 - cfg80211 interface.
 *
 * Registers a wiphy + net_device with cfg80211 and advertises the MT7601U
 * silicon envelope (2.4 GHz, channels 1-13, 802.11b/g rates, HT MCS 0-7 1SS,
 * WEP/TKIP/CCMP/BIP ciphers, STA/AP/monitor).  The cfg80211 ops marshal user
 * requests into the MAC/MLME core's SME entry symbols (the MAC
 * runs host-side in this module's core), and the core drives the silicon
 * through the kernel USB HAL (src/usb.c).
 *
 * Copyright (C) GenBasic.
 */
#include <linux/module.h>
#include <linux/netdevice.h>
#include <linux/ethtool.h>
#include <linux/etherdevice.h>
#include <linux/random.h>
#include <linux/string.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/ieee80211.h>
#include <crypto/algapi.h>
#include <net/cfg80211.h>
#include <net/sock.h>
#include <linux/if_arp.h>

#include "rf-2a4m1.h"
#include "rf-2a4m1_mac.h"

/* ---- 2.4 GHz channels 1-13 (channel 14 / 2484 MHz is JP-only, disabled). ---- */
#define CHAN2G(_ch, _freq) {			\
	.band = NL80211_BAND_2GHZ,		\
	.center_freq = (_freq),			\
	.hw_value = (_ch),			\
	.max_power = 20,			\
}
static struct ieee80211_channel rf_2a4m1_channels[] = {
	CHAN2G(1, 2412), CHAN2G(2, 2417), CHAN2G(3, 2422), CHAN2G(4, 2427),
	CHAN2G(5, 2432), CHAN2G(6, 2437), CHAN2G(7, 2442), CHAN2G(8, 2447),
	CHAN2G(9, 2452), CHAN2G(10, 2457), CHAN2G(11, 2462), CHAN2G(12, 2467),
	CHAN2G(13, 2472),
};

/* ---- 802.11b (CCK) + 802.11g (OFDM) bitrates. ---- */
#define RATE(_rate, _flags) {			\
	.bitrate = (_rate),			\
	.hw_value = (_rate),			\
	.flags = (_flags),			\
}
static struct ieee80211_rate rf_2a4m1_rates[] = {
	RATE(10, 0), RATE(20, IEEE80211_RATE_SHORT_PREAMBLE),
	RATE(55, IEEE80211_RATE_SHORT_PREAMBLE),
	RATE(110, IEEE80211_RATE_SHORT_PREAMBLE),
	RATE(60, 0), RATE(90, 0), RATE(120, 0), RATE(180, 0),
	RATE(240, 0), RATE(360, 0), RATE(480, 0), RATE(540, 0),
};

/* HT: HT20/HT40, SGI-20/40, Greenfield, RX-STBC, 1-stream MCS 0-7 + MCS 32
 * (matching mainline drivers/net/wireless/mediatek/mt7601u/init.c). */
static struct ieee80211_supported_band rf_2a4m1_band_2ghz = {
	.band		= NL80211_BAND_2GHZ,
	.channels	= rf_2a4m1_channels,
	.n_channels	= ARRAY_SIZE(rf_2a4m1_channels),
	.bitrates	= rf_2a4m1_rates,
	.n_bitrates	= ARRAY_SIZE(rf_2a4m1_rates),
	.ht_cap = {
		.ht_supported = true,
		.cap = IEEE80211_HT_CAP_SUP_WIDTH_20_40 |
		       IEEE80211_HT_CAP_GRN_FLD |
		       IEEE80211_HT_CAP_SGI_20 |
		       IEEE80211_HT_CAP_SGI_40 |
		       (1 << IEEE80211_HT_CAP_RX_STBC_SHIFT),
		.ampdu_factor = IEEE80211_HT_MAX_AMPDU_64K,
		.ampdu_density = IEEE80211_HT_MPDU_DENSITY_2,
		.mcs = {
			.rx_mask = { 0xff, 0, 0, 0, 0x01, 0, 0, 0, 0, 0 },
			.rx_highest = cpu_to_le16(150),	/* MCS7 HT40 SGI */
			.tx_params = IEEE80211_HT_MCS_TX_DEFINED,
		},
	},
};

static const u32 rf_2a4m1_cipher_suites[] = {
	WLAN_CIPHER_SUITE_WEP40,
	WLAN_CIPHER_SUITE_WEP104,
	WLAN_CIPHER_SUITE_TKIP,
	WLAN_CIPHER_SUITE_CCMP,
	WLAN_CIPHER_SUITE_GCMP,		/* host SW offload via core gcmp.c */
	WLAN_CIPHER_SUITE_GCMP_256,	/* host SW offload via core gcmp.c (Suite-B 192) */
	WLAN_CIPHER_SUITE_AES_CMAC,	/* 00-0f-ac:6; hostapd 2.10 reads this as WPA_DRIVER_CAPA_ENC_BIP */
	WLAN_CIPHER_SUITE_BIP_GMAC_128,	/* 00-0f-ac:11; host SW offload via core bip.c */
	WLAN_CIPHER_SUITE_BIP_GMAC_256,	/* 00-0f-ac:12; Suite-B 192 host SW via core bip.c */
	WLAN_CIPHER_SUITE_BIP_CMAC_256,	/* 00-0f-ac:13; host SW offload via core bip.c */
};

/* ================================================================== */
/* The SME crypto vtable the 4-way needs.                             */
/*                                                                    */
/* THIS GLUE DOES NOT DEFINE ONE. It binds rf_2a4m1_sme_crypto_real,  */
/* the complete five-slot plug the core itself defines, declared in   */
/* rf_2a4m1_core.h.                                                   */
/*                                                                    */
/* There used to be a hand-written `rf_2a4m1_sme_crypto_impl` here    */
/* whose four adapters were behaviourally identical to the core's own */
/* .kdf/.mic/.key_wrap/.key_unwrap -- a second answer to "what is our */
/* crypto" sitting in the same .ko as the first, which is exactly the */
/* thing C1's one-authority rule forbids. Three things were wrong     */
/* with it at once, and none of them was visible to any gate:         */
/*                                                                    */
/*   - it named `struct rf_2a4m1_sme_crypto`, a tag with no           */
/*     definition anywhere (the core emits the tag unprefixed);       */
/*   - it left .data_crypt NULL, against five unguarded               */
/*     s->crypto->data_crypt(...) sites in the emitted connect.c;     */
/*   - and by existing it kept the core's own complete plug at zero   */
/*     references -- compiled into the .ko, unbound, unreachable.     */
/*                                                                    */
/* Binding the core's plug answers all three at once, and it is the   */
/* same object the portable-core link set has been exercising in      */
/* host-sim all along.                                                */
/* ================================================================== */

/*
 * THIS GLUE NO LONGER BINDS A NONCE SOURCE, and that is the point.
 *
 * There used to be an `rf_2a4m1_crypto_gen_nonce` here, bound into the .gen_nonce
 * vtable slot, drawing from get_random_bytes() behind an rng_is_initialized() gate.
 * It was correct in isolation and wrong architecturally: binding it left the
 * KAT-proven CTR_DRBG that ships in this very module as dead code behind a
 * fail-closed stub, and made "what is a nonce, and what happens when there is none"
 * an integration decision that differed between drivers.
 *
 * Per the C1 entropy contract, a target overrides ONE seam and nothing else:
 * crypto_platform_entropy(). The emitted core seeds its DRBG through that seam and
 * draws every nonce, GTK, SAE rand/mask and SA-Query id from it, so the kernel CRNG
 * still backs all of them -- through one funnel with one fail-closed semantic.
 * `struct sme_crypto` has no .gen_nonce member to bind.
 */
size_t rf_2a4m1_crypto_platform_entropy(u8 *buf, size_t len)
{
	/* get_random_bytes() draws from the CRNG and cannot fail once initialised, so
	 * gate on rng_is_initialized() and report a SHORT COUNT honestly. The core's
	 * seeding step treats short as fail-closed and refuses to instantiate. */
	if (!rng_is_initialized())
		return 0;

	get_random_bytes(buf, len);
	return len;
}

/* ================================================================== */
/* netdev ops (FullMAC data path).                                    */
/* ================================================================== */
static int rf_2a4m1_ndo_open(struct net_device *ndev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);
	int ret;

	ret = rf_2a4m1_usb_set_hw_mac(dev, dev->macaddr.a);
	if (ret)
		return ret;
	netif_start_queue(ndev);
	return 0;
}

static int rf_2a4m1_mac_reprogram_cb(void *ctx, const uint8_t *mac)
{
	return rf_2a4m1_usb_set_hw_mac((struct rf_2a4m1_dev *)ctx, mac);
}

static int rf_2a4m1_ndo_set_mac_address(struct net_device *ndev, void *addr)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);
	const struct sockaddr *sa = addr;
	struct rf_2a4m1_mac_cb cb = {
		.reprogram = rf_2a4m1_mac_reprogram_cb,
		.ctx = dev,
	};
	int ret;

	ret = rf_2a4m1_set_mac_core(dev->macaddr.a, sa->sa_data,
				    netif_running(ndev), &cb);
	if (ret)
		return ret;
	eth_hw_addr_set(ndev, dev->macaddr.a);
	return 0;
}

static void rf_2a4m1_scan_stop(struct rf_2a4m1_dev *dev);

static void rf_2a4m1_roc_cancel_all(struct rf_2a4m1_dev *dev);
static void rf_2a4m1_pno_cancel_all(struct rf_2a4m1_dev *dev);
static void rf_2a4m1_ibss_stop(struct rf_2a4m1_dev *dev);
static void rf_2a4m1_mesh_stop(struct rf_2a4m1_dev *dev);
static void rf_2a4m1_mesh_rx_beacon(struct rf_2a4m1_dev *dev, const u8 *frame,
				    size_t len);

static int rf_2a4m1_ndo_stop(struct net_device *ndev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);

	netif_stop_queue(ndev);
	/* cfg80211 frees the scan request on NETDEV_DOWN, so the sweep must be over by then. */
	rf_2a4m1_scan_stop(dev);
	rf_2a4m1_roc_cancel_all(dev);
	rf_2a4m1_pno_cancel_all(dev);
	rf_2a4m1_ibss_stop(dev);
	rf_2a4m1_mesh_stop(dev);
	rf_2a4m1_tdls_clear_all(dev);
	rf_2a4m1_tx_amsdu_flush(dev, true);
	spin_lock_bh(&dev->qos_map_lock);
	WRITE_ONCE(dev->qos_map_valid, false);
	spin_unlock_bh(&dev->qos_map_lock);
	mutex_lock(&dev->sme_lock);
	dev->hw_key_installed = false;
	memzero_explicit(dev->hw_tk, sizeof(dev->hw_tk));
	memzero_explicit(dev->hw_gtk, sizeof(dev->hw_gtk));
	dev->ft_ies_valid = false;
	dev->ft_ies_len = 0;
	dev->ft_mdid = 0;
	memzero_explicit(dev->ft_ies, sizeof(dev->ft_ies));
	memzero_explicit(&dev->sme_ft, sizeof(dev->sme_ft));
	mutex_unlock(&dev->sme_lock);
	spin_lock_bh(&dev->wow_lock);
	rf_2a4m1_fw_wow_pat_disarm(&dev->wow);
	memzero_explicit(dev->wow_kek, sizeof(dev->wow_kek));
	memzero_explicit(dev->wow_kck, sizeof(dev->wow_kck));
	memzero_explicit(dev->wow_cfg_buf, sizeof(dev->wow_cfg_buf));
	dev->wow_replay_ctr = 0;
	dev->wow_cfg_len = 0;
	dev->wow_rekey_valid = false;
	spin_unlock_bh(&dev->wow_lock);
	return 0;
}

static netdev_tx_t rf_2a4m1_ndo_start_xmit(struct sk_buff *skb,
					   struct net_device *ndev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);
	int ret;

	if (!dev || dev->state == RF_2A4M1_STATE_REMOVING ||
	    READ_ONCE(dev->suspended) || skb_linearize(skb)) {
		ndev->stats.tx_dropped++;
		dev_kfree_skb(skb);
		return NETDEV_TX_OK;
	}

	if (ndev->ieee80211_ptr &&
	    ndev->ieee80211_ptr->iftype == NL80211_IFTYPE_MONITOR) {
		ret = rf_2a4m1_usb_monitor_tx(dev, skb->data, skb->len);
		if (!ret) {
			ndev->stats.tx_packets++;
			ndev->stats.tx_bytes += skb->len;
		} else {
			ndev->stats.tx_dropped++;
		}
		dev_kfree_skb(skb);
		return NETDEV_TX_OK;
	}

	if (ndev->ieee80211_ptr &&
	    ndev->ieee80211_ptr->iftype == NL80211_IFTYPE_MESH_POINT) {
		ret = rf_2a4m1_usb_mesh_data_tx(dev, skb->data, skb->len);
		if (!ret) {
			ndev->stats.tx_packets++;
			ndev->stats.tx_bytes += skb->len;
		} else {
			ndev->stats.tx_dropped++;
		}
		dev_kfree_skb(skb);
		return NETDEV_TX_OK;
	}

	if (ndev->ieee80211_ptr &&
	    ndev->ieee80211_ptr->iftype == NL80211_IFTYPE_ADHOC) {
		ret = rf_2a4m1_usb_ibss_data_tx(dev, skb->data, skb->len);
		if (!ret) {
			ndev->stats.tx_packets++;
			ndev->stats.tx_bytes += skb->len;
		} else {
			ndev->stats.tx_dropped++;
		}
		dev_kfree_skb(skb);
		return NETDEV_TX_OK;
	}

	/* AP data is fromDS. The station path below is toDS and waits for
	 * the in-driver 4-way's hw_key_installed flag. */
	if (ndev->ieee80211_ptr &&
	    rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype)) {
		struct sk_buff *ack = NULL;
		u8 status_pktid = 0;

		/* hostapd sets SO_WIFI_STATUS on its EAPOL socket. The FIFO
		 * report completes the clone; the original skb is freed here. */
		if (rf_2a4m1_sk_wants_status(skb->sk) &&
		    !is_multicast_ether_addr(skb->data)) {
			ack = skb_clone_sk(skb);
			if (ack)
				status_pktid = RF_2A4M1_PID_WIFIACK;
		}
		ret = rf_2a4m1_ap_data_tx(dev, skb->data, skb->len, status_pktid);
		if (ack) {
			if (ret)
				kfree_skb(ack);
			else
				rf_2a4m1_wifi_ack_queue(dev, ack);
		}
		if (!ret) {
			ndev->stats.tx_packets++;
			ndev->stats.tx_bytes += skb->len;
		} else {
			ndev->stats.tx_dropped++;
		}
		dev_kfree_skb(skb);
		return NETDEV_TX_OK;
	}

	/*
	 * Encapsulate the 802.3 frame as an HW-CCMP-encrypted 802.11 Data frame
	 * and DMA it out on AC_BE: the chip inserts the CCMP header + encrypts +
	 * appends the MIC (native offload, wcid = the pairwise key slot, WIV=0).
	 * Each skb is an independent async bulk-out URB anchored for teardown, so
	 * multiple frames pipeline; the queue is never stopped, so the stack is
	 * free to hand us the next skb immediately.
	 */
	ret = rf_2a4m1_usb_hw_data_tx(dev, skb->data, skb->len);
	if (!ret) {
		ndev->stats.tx_packets++;
		ndev->stats.tx_bytes += skb->len;
	} else {
		ndev->stats.tx_dropped++;
	}
	dev_kfree_skb(skb);
	return NETDEV_TX_OK;
}

static const struct net_device_ops rf_2a4m1_netdev_ops = {
	.ndo_open	= rf_2a4m1_ndo_open,
	.ndo_stop	= rf_2a4m1_ndo_stop,
	.ndo_start_xmit	= rf_2a4m1_ndo_start_xmit,
	.ndo_set_mac_address = rf_2a4m1_ndo_set_mac_address,
};

/*
 * Publish the connect target's BSS to cfg80211 and return a REFERENCED
 * struct cfg80211_bss for it. The caller hands that reference straight to
 * cfg80211_connect_bss(), which consumes it -- so this must NOT be paired with
 * a cfg80211_put_bss() on the success path.
 *
 * Why it exists: cfg80211 warns on a successful connect result for a BSS it was
 * never told about (net/wireless/sme.c looks the AP up by BSSID + SSID and warns
 * if it is absent). A FullMAC driver is expected to announce the AP first -- via
 * a scan or an inform_bss. This driver has no scan (the .scan op is an
 * unimplemented seam), so it announces the AP here, at connect completion:
 *
 *  - Faithful path: if the RX worker overheard the target's beacon or
 *    probe-response, hand cfg80211 that raw frame + its signal. cfg80211 then
 *    parses the AP's own IEs (SSID, RSN, supported rates, HT) -- exactly what
 *    user space (NetworkManager / wpa_supplicant) reads back off the BSS.
 *  - Fallback: build a minimal BSS (BSSID + SSID IE + ESS/Privacy
 *    capability) from the connect request when no frame was captured.
 *
 * Returns NULL only if a channel cannot be resolved or the inform allocation
 * fails; the caller then falls back to a bssid-only result.
 */
static struct cfg80211_bss *rf_2a4m1_publish_target_bss(struct rf_2a4m1_dev *dev)
{
	struct ieee80211_channel *chan = dev->connect_chan;
	struct cfg80211_bss *bss = NULL;
	u8 frame[sizeof(dev->bss_frame)];
	u8 ie[2 + IEEE80211_MAX_SSID_LEN];
	u16 frame_len;
	size_t ielen;
	s8 rssi;

	/* The connect request usually carries the channel; if not, derive it
	 * from the channel the chip is actually tuned to. */
	if (!chan && dev->cur_channel)
		chan = ieee80211_get_channel(dev->wiphy,
			ieee80211_channel_to_frequency(dev->cur_channel,
						       NL80211_BAND_2GHZ));
	if (!chan)
		return NULL;		/* cannot inform cfg80211 without a channel */

	/* Snapshot whatever the RX worker captured, under the lock. */
	spin_lock(&dev->bss_frame_lock);
	frame_len = dev->bss_frame_len;
	rssi = dev->bss_frame_rssi;
	if (frame_len && frame_len <= sizeof(frame))
		memcpy(frame, dev->bss_frame, frame_len);
	else
		frame_len = 0;
	spin_unlock(&dev->bss_frame_lock);

	/* Signal is mBm when the wiphy's signal type is CFG80211_SIGNAL_TYPE_MBM
	 * (set in rf_2a4m1_wiphy_alloc): dBm * 100. */
	if (frame_len) {
		bss = cfg80211_inform_bss_frame(dev->wiphy, chan,
						(struct ieee80211_mgmt *)frame,
						frame_len, (s32)rssi * 100,
						GFP_KERNEL);
		if (bss)
			return bss;	/* faithful path succeeded */
		/* else: inform failed -- fall through to the constructed BSS */
	}

	ie[0] = WLAN_EID_SSID;
	ie[1] = dev->connect_ssid_len;
	if (dev->connect_ssid_len)
		memcpy(ie + 2, dev->connect_ssid, dev->connect_ssid_len);
	ielen = 2 + dev->connect_ssid_len;

	return cfg80211_inform_bss(dev->wiphy, chan, CFG80211_BSS_FTYPE_UNKNOWN,
				   dev->connect_bssid, 0,
				   WLAN_CAPABILITY_ESS | WLAN_CAPABILITY_PRIVACY,
				   100 /* beacon interval (TU) */,
				   ie, ielen, (s32)rssi * 100, GFP_KERNEL);
}

/* The station's group-key verdicts as an event log: a BIP-protected group frame accepted or
 * refused, a Beacon dropped under the BIGTK, an OCI that matched or did not.
 * Edge-triggered for the same reason the retransmit row in the connect worker is, and in the same
 * shape: every number printed is the core's own, none is a literal.
 *
 * It has to be edge-triggered because a station that REFUSES a forged Deauth changes no state
 * whatever — turning a forgery down is precisely the absence of an event — so a row that printed
 * only on a transition would report "nothing happened" about a station that just defended itself,
 * and a gate reading this log could not tell a guarded association from an unguarded one. The ocv
 * fields ride along because the question the arm answers is "was OCV actually in force on this
 * association", and ocv_on/auto say so beside the numbers that show it was exercised.
 *
 * bigtk_ok is deliberately NOT a trigger. It is the only one of these counters that a healthy link
 * increments forever — once per Beacon, at the AP's beacon interval — so a row per increment is a
 * frame trace on the console, which is the thing C15 established a shipped driver must not do (and
 * on this board dev_dbg is no substitute: the initrd has no dynamic_debug control to turn it on).
 * Its cumulative value is read idle from /proc/rf2a4m1-stabip, which is the counter of record;
 * this row is the event log.
 *
 * It is called from the RX path (usb.c, after the frame goes to the HAL/SME) and not only from the
 * connect worker, because that is where a measurement caught it: a boot whose /proc read said
 * unprot=1 had C2ROWS_N=0 in dmesg — the refusal happened after the connect worker had stopped
 * running, so an event log that only runs during association logs the handshake and not the attack,
 * which is the one event anybody would want to read afterwards. Only counters are touched here. */
void rf_2a4m1_sta_bip_note(struct rf_2a4m1_dev *dev)
{
	if (dev->sme.bip_ok != dev->connect_last_bip_ok ||
	    dev->sme.bip_mic != dev->connect_last_bip_mic ||
	    dev->sme.bip_replay != dev->connect_last_bip_replay ||
	    dev->sme.bip_malformed != dev->connect_last_bip_malformed ||
	    dev->sme.mgmt_unprot_dropped != dev->connect_last_unprot_dropped ||
	    dev->sme.mgmt_prot_honored != dev->connect_last_honored ||
	    dev->sme.bigtk_installed != dev->connect_last_bigtk_installed ||
	    dev->sme.bigtk_fail != dev->connect_last_bigtk_fail ||
	    dev->sme.bigtk_replay != dev->connect_last_bigtk_replay ||
	    dev->sme.bigtk_no_mmie != dev->connect_last_bigtk_no_mmie ||
	    dev->sme.ocv_ok != dev->connect_last_ocv_ok ||
	    dev->sme.ocv_missing != dev->connect_last_ocv_missing ||
	    dev->sme.ocv_fail != dev->connect_last_ocv_fail) {
		dev->connect_last_bip_ok = dev->sme.bip_ok;
		dev->connect_last_bip_mic = dev->sme.bip_mic;
		dev->connect_last_bip_replay = dev->sme.bip_replay;
		dev->connect_last_bip_malformed = dev->sme.bip_malformed;
		dev->connect_last_unprot_dropped = dev->sme.mgmt_unprot_dropped;
		dev->connect_last_honored = dev->sme.mgmt_prot_honored;
		dev->connect_last_bigtk_installed = dev->sme.bigtk_installed;
		dev->connect_last_bigtk_ok = dev->sme.bigtk_ok;
		dev->connect_last_bigtk_fail = dev->sme.bigtk_fail;
		dev->connect_last_bigtk_replay = dev->sme.bigtk_replay;
		dev->connect_last_bigtk_no_mmie = dev->sme.bigtk_no_mmie;
		dev->connect_last_ocv_ok = dev->sme.ocv_ok;
		dev->connect_last_ocv_missing = dev->sme.ocv_missing;
		dev->connect_last_ocv_fail = dev->sme.ocv_fail;
		dev_info(dev->dev,
			 "connect: sta bip: ok=%u mic=%u replay=%u malformed=%u unprot=%u honored=%u | bigtk inst=%u ok=%u fail=%u replay=%u no_mmie=%u | ocv ok=%u missing=%u fail=%u (ocv_on=%u auto=%u)\n",
			 dev->sme.bip_ok, dev->sme.bip_mic, dev->sme.bip_replay,
			 dev->sme.bip_malformed, dev->sme.mgmt_unprot_dropped,
			 dev->sme.mgmt_prot_honored, dev->sme.bigtk_installed,
			 dev->sme.bigtk_ok, dev->sme.bigtk_fail, dev->sme.bigtk_replay,
			 dev->sme.bigtk_no_mmie, dev->sme.ocv_ok, dev->sme.ocv_missing,
			 dev->sme.ocv_fail, (unsigned int)dev->sme.ocv_enabled,
			 (unsigned int)dev->sme.ocv_auto);
	}
}

/* ================================================================== */
/* Connect-completion: the core advances the connect FSM as    */
/* the AP's frames arrive (via the HAL RX -> sme_rx path); it has no    */
/* CONNECTED callback, so a glue-side delayed work polls the SME state  */
/* and fires the cfg80211 up-call when it reaches CONNECTED / FAILED,   */
/* or times out.                                                      */
/* ================================================================== */
/* Let data flow again, unless a sweep still has the radio away from the AP's channel. */
static void rf_2a4m1_tx_resume(struct rf_2a4m1_dev *dev)
{
	bool scanning;

	spin_lock_bh(&dev->scan_lock);
	scanning = rf_2a4m1_sweeping(dev);
	spin_unlock_bh(&dev->scan_lock);
	if (!scanning && netif_running(dev->ndev))
		netif_wake_queue(dev->ndev);
}

/*
 * Run after each frame the SME consumed, with sme_lock held. Two things the core changes on
 * its own and does not call out for:
 *   - the AP ended the association: tell cfg80211, or userspace stays "connected" for good;
 *   - a pairwise or group rekey replaced a key: reload the chip's tables, or it goes on
 *     decrypting with the old one and every frame under the new key is lost.
 */
void rf_2a4m1_sta_after_rx(struct rf_2a4m1_dev *dev)
{
	if (!dev->sta_linked)
		return;

	if (dev->sme.link_lost_seq != dev->link_lost_seq || dev->sme.state == RF_2A4M1_SME_FAILED) {
		u16 reason = dev->sme.link_lost_reason ? : WLAN_REASON_UNSPECIFIED;

		dev->sta_linked = false;
		WRITE_ONCE(dev->sta_in_ps, false);
		dev->hw_key_installed = false;
		rf_2a4m1_tx_amsdu_flush(dev, true);
		dev_info(dev->dev, "link lost: subtype=%u reason=%u protected=%u\n",
			 dev->sme.link_lost_subtype, reason,
			 dev->sme.link_lost_protected);
		if (READ_ONCE(dev->wow.armed)) {
			struct rf_2a4m1_fw_wow_wakeup wu;
			bool wake;

			spin_lock_bh(&dev->wow_lock);
			wake = rf_2a4m1_fw_wow_pat_eval_event(
				&dev->wow, RF_2A4M1_FW_WOW_TRIG_DISCONNECT, &wu);
			spin_unlock_bh(&dev->wow_lock);
			if (wake)
				rf_2a4m1_wow_wakeup_fire(dev, &wu);
		}
		cfg80211_disconnected(dev->ndev, reason, NULL, 0, false, GFP_KERNEL);
		return;
	}

	if (!dev->hw_key_installed || !dev->sme.data_key_valid)
		return;
	if (crypto_memneq(dev->hw_tk, dev->sme.installed_tk, sizeof(dev->hw_tk))) {
		/* The chip encrypts at transmit time, and message 4 must still go out under the
		 * old key: stop the data path and let everything queued leave first. */
		netif_tx_disable(dev->ndev);
		rf_2a4m1_tx_amsdu_flush(dev, false);
		rf_2a4m1_usb_tx_settle(dev);
		rf_2a4m1_usb_install_hw_keys(dev);
		rf_2a4m1_tx_resume(dev);
	} else if (crypto_memneq(dev->hw_gtk, dev->sme.gtk, sizeof(dev->hw_gtk)) ||
		   dev->hw_gtk_keyid != dev->sme.gtk_keyid) {
		rf_2a4m1_usb_install_hw_gtk(dev);
	}
}

static void rf_2a4m1_connect_poll(struct rf_2a4m1_dev *dev);

static void rf_2a4m1_connect_worker(struct work_struct *w)
{
	struct rf_2a4m1_dev *dev =
		container_of(to_delayed_work(w), struct rf_2a4m1_dev, connect_work);

	mutex_lock(&dev->sme_lock);
	rf_2a4m1_connect_poll(dev);
	mutex_unlock(&dev->sme_lock);
}

static void rf_2a4m1_connect_poll(struct rf_2a4m1_dev *dev)
{
	u64 now_ms;

	if (dev->state == RF_2A4M1_STATE_REMOVING || !dev->connect_pending)
		return;

	/* D.1 / R1.1: drive core SME protocol deadlines (Auth/Assoc/4-way/SA-Query/BA). */
	now_ms = rf_2a4m1_plat_time_ms();
	rf_2a4m1_sme_timers_sync(&dev->sme_timers, now_ms);
	(void)rf_2a4m1_sme_timers_tick(&dev->sme_timers, now_ms);

	/* The station's group-key counters are read from /proc/rf2a4m1-stabip, and that file has
	 * to name a device to read. Binding here rather than at probe means the file exists once
	 * this dongle has actually been asked to be a station, which is when its numbers mean
	 * anything; a station that was never brought up reads "absent", which is the truth. */
	rf_2a4m1_stabip_bind(dev);

	/*
	 * Trace every FSM step. The end-of-run state alone cannot separate "the
	 * ladder stopped here" from "the ladder never got here before the poll
	 * window closed" -- and those need opposite fixes.
	 */
	if (dev->sme.state != dev->connect_last_state) {
		dev_info(dev->dev,
			 "connect: sme.state %u -> %u at %u ms (eapol_rx=%d ptk=%d gtk=%d)\n",
			 dev->connect_last_state, dev->sme.state,
			 dev->connect_polls * RF_2A4M1_CONNECT_POLL_MS,
			 atomic_read(&dev->rx_eapol),
			 dev->sme.ptk_installed, dev->sme.gtk_installed);
		dev_info(dev->dev,
			 "connect: 4-way stages: m1_rx=%u m2_tx=%u m3_rx=%u m4_tx=%u bad_mic=%u ocv_fail=%u\n",
			 dev->sme.eapol_m1_rx, dev->sme.eapol_m2_tx,
			 dev->sme.eapol_m3_rx, dev->sme.eapol_m4_tx,
			 dev->sme.bad_mic, dev->sme.ocv_fail);
		/* The ring, at the moment the station came up. The IT-278 C arm's read-out asks for the TX1
		 * ring's hardware-index PROGRESSION next to the 4-way completion and the accepted count, and one
		 * snapshot at RX enable is not a progression: with a second sample at CONNECTED the artifact itself
		 * carries the movement, and the harvest's census prints first and last rather than the round
		 * asserting it. Read-only; no register is written here.
		 */
		if (dev->sme.state == RF_2A4M1_SME_CONNECTED || dev->sme.connected)
			rf_2a4m1_print_rxfce(dev, "connected");
		/* The §12.7.6.4 verdict, on the line group that ALWAYS prints. The failure dump that
		 * used to carry it is gated on a failed SAE, so a station that finished SAE and then
		 * stalled at M3 printed nothing anywhere -- measured 2026-11-03, m3_rx=1 / m4_tx=0
		 * with no breadcrumb of any kind, which left "is my new check refusing a real AP?"
		 * unanswerable. Once an M3 has been seen, say what its RSN KDE did.
		 */
		if (dev->sme.eapol_m3_rx) {
			char m3h[64 * 3 + 1], anh[64 * 3 + 1];
			int mi = 0, ai = 0;
			uint8_t k;

			for (k = 0; k < dev->sme.dbg_m3_kde_len && k < 64 &&
				     mi < (int)sizeof(m3h) - 4; k++)
				mi += scnprintf(m3h + mi, sizeof(m3h) - mi, "%02x ",
						dev->sme.dbg_m3_kde[k]);
			m3h[mi] = '\0';
			for (k = 0; k + 2 < dev->sme.ann_rsne_len && k < 64 &&
				     ai < (int)sizeof(anh) - 4; k++)
				ai += scnprintf(anh + ai, sizeof(anh) - ai, "%02x ",
						dev->sme.ann_rsne[2 + k]);
			anh[ai] = '\0';
			dev_info(dev->dev,
				 "connect: m3rsne: mismatch=%u absent=%u m3len=%u annlen=%u m3=[%s] ann=[%s]\n",
				 dev->sme.dbg_m3_rsne_mismatch,
				 dev->sme.dbg_m3_rsne_absent,
				 dev->sme.dbg_m3_rsne_mismatch_len,
				 dev->sme.dbg_ann_rsne_len, m3h, anh);
		}
		/* Success-path breadcrumb (C17). Until now the PWE method, the RSNXE verdict and the
		 * M3 RSN-comparison result were printed ONLY in the failure dump, so a connect that
		 * WORKED left no evidence of which method it used -- arm B's H2E proof had to be read
		 * off the AP's Commit status instead, and a §12.7.6.4 refusal would have looked like
		 * every other failure. Same fields, on the way up.
		 */
		if (dev->sme.state == RF_2A4M1_SME_CONNECTED || dev->sme.connected)
			dev_info(dev->dev,
				 "connect: sae ok pwe my=%u ap=%u rsnxe=%u/%u ann_rsne=%u | m3rsne mismatch=%u absent=%u phase=%u ok=%d commit=%u/%u confirm=%u/%u m4_tx=%u\n",
				 dev->sme.dbg_my_commit_status, dev->sme.dbg_ap_commit_status,
				 dev->sme.dbg_rsnxe_seen, dev->sme.sae_rsnxe_len,
				 dev->sme.ann_rsne_len,
				 dev->sme.dbg_m3_rsne_mismatch, dev->sme.dbg_m3_rsne_absent,
				 dev->sme.sae_phase, (int)dev->sme.sae_ok,
				 dev->sme.sae_commit_tx, dev->sme.sae_commit_rx,
				 dev->sme.sae_confirm_tx, dev->sme.sae_confirm_rx,
				 dev->sme.eapol_m4_tx);
		dev->connect_last_state = dev->sme.state;
	}

	/*
	 * BOTH SIDES of the SCANNING-exit compare, in one line, whenever an announce
	 * arrives. A STA stuck in SCANNING is silent about WHY: no announce at all, an
	 * announce from the wrong BSSID, one that parses with no SSID, or one that parses
	 * fine and simply does not match. Printing what the announce SUPPLIED next to what
	 * s->ssid already HELD separates those in one run. Gated on the counter moving, so a
	 * stalled connect prints once per announce rather than once per poll.
	 */
	if (dev->sme.bss_ann_total != dev->connect_last_ann) {
		dev->connect_last_ann = dev->sme.bss_ann_total;
		dev_info(dev->dev,
			 "connect: bss-announce total=%u peer_ok=%u | supplied ssid_len=%u '%.*s' | sme holds ssid_len=%u '%.*s' | state=%u\n",
			 dev->sme.bss_ann_total, dev->sme.bss_ann_peer_ok,
			 dev->sme.bss_ann_ssid_len,
			 (int)dev->sme.bss_ann_ssid_len, dev->sme.bss_ann_ssid,
			 dev->sme.ssid_len,
			 (int)dev->sme.ssid_len, dev->sme.ssid,
			 dev->sme.state);
		/*
		 * The parser's INPUTS beside the two paths' spans for the same frame.
		 * A short span over a whole buffer and a truncated buffer with an
		 * honest span give the same empty parse; the body bytes tell them
		 * apart. A well-formed beacon body reads 12 bytes of fixed field then
		 * `00 <len> <ssid>` -- IE 0 at offset 12.
		 */
		dev_info(dev->dev,
			 "connect: announce inputs: subtype=%u body_len=%u | usb spans: scan_flen=%u sme_info_len=%u n=%u | body[0..15]=%16ph\n",
			 dev->sme.bss_ann_subtype, dev->sme.bss_ann_body_len,
			 dev->dbg_ap_bcn_flen, dev->dbg_ap_bcn_infolen,
			 dev->dbg_ap_bcn_count,
			 dev->sme.bss_ann_body0);
		/*
		 * ARRIVED (driver) vs ACCEPTED (SME), for the frames our target sent.
		 * "(scan)" is how many of each landed while a scan was in flight -- the
		 * radio was off the AP's channel for most of that, so a subtype whose
		 * arrivals are all in that column was heard despite the sweep, not
		 * because of it.
		 */
		dev_info(dev->dev,
			 "connect: from target BSSID at driver: beacon=%u(%u scan) probe_resp=%u(%u) auth=%u(%u) assoc_resp=%u(%u) deauth=%u(%u) | SME accepted announces=%u\n",
			 dev->dbg_ap_sub[8], dev->dbg_ap_sub_scan[8],
			 dev->dbg_ap_sub[5], dev->dbg_ap_sub_scan[5],
			 dev->dbg_ap_sub[11], dev->dbg_ap_sub_scan[11],
			 dev->dbg_ap_sub[1], dev->dbg_ap_sub_scan[1],
			 dev->dbg_ap_sub[12], dev->dbg_ap_sub_scan[12],
			 dev->sme.bss_ann_peer_ok);
		/* The core's own seams, so a gap names the edge that drops the frame. */
		dev_info(dev->dev,
			 "connect: sme rx seams: calls=%u mgmt=%u auth=%u auth_ok=%u auth_drop=%u | announces=%u state=%u\n",
			 dev->sme.dbg_rx_calls, dev->sme.dbg_rx_mgmt,
			 dev->sme.dbg_rx_auth, dev->sme.dbg_rx_auth_ok,
			 dev->sme.dbg_rx_auth_drop,
			 dev->sme.bss_ann_total, dev->sme.state);
		/*
		 * Dragonfly's own progress, per connect. The seams above can only say a
		 * frame arrived or did not; the SAE counters are what separates "the peer's
		 * Confirm never reached the SME" from "it arrived and the phase gate did not
		 * take it" -- both otherwise look identical from here: a connect parked in
		 * SME_SCANNING with an association never sent. commit_tx/confirm_tx say what
		 * we transmitted, commit_rx/confirm_rx what we accepted.
		 */
		/* The IE walk, printed. Whether the RSNXE (EID 244) is absent from the AP's
		 * Beacon/Probe-Resp or merely beyond the body we were handed is the difference
		 * between "this AP does not do H2E" and "our RX truncated the frame", and until now
		 * both printed as rsnxe=0/0.
		 */
		{
			char ies[48];
			int qi = 0;
			uint8_t k;

			for (k = 0; k < dev->sme.dbg_ann_ie_count && qi < (int)sizeof(ies) - 4; k++)
				qi += scnprintf(ies + qi, sizeof(ies) - qi, "%02x ",
						  dev->sme.dbg_ann_ie_ids[k]);
			ies[qi] = '\0';
			dev_info(dev->dev,
				 "connect: ann: blen=%u ies=[%s]\n",
				 dev->sme.dbg_ann_body_len, ies);
		}
		dev_info(dev->dev,
			 "connect: sae: akm=%u pw=%u phase=%u ok=%d commit=%u/%u confirm=%u/%u | pwe my=%u ap=%u rsnxe=%u/%u c2st=%u\n",
			 dev->sme.akm, dev->sme.sae_pw_len, dev->sme.sae_phase,
			 (int)dev->sme.sae_ok, dev->sme.sae_commit_tx,
			 dev->sme.sae_commit_rx, dev->sme.sae_confirm_tx,
			 dev->sme.sae_confirm_rx,
			 dev->sme.dbg_my_commit_status, dev->sme.dbg_ap_commit_status,
			 dev->sme.dbg_rsnxe_seen, dev->sme.sae_rsnxe_len,
			 dev->sme.dbg_sae_c2_rstatus);
		/* §12.7.6.4 refusal, in bytes. A mismatch counter alone cannot tell an attacker's
		 * edit apart from a legitimate difference between the beacon's RSNE and the AP's
		 * own M3 copy, and on 2026-11-03 it was the latter that a counter would have
		 * silently blamed on us. Dump is capped at 64 octets each; the lengths printed are
		 * the true ones, so a cut-off dump is visible as one.
		 */
		if (dev->sme.dbg_m3_rsne_mismatch || dev->sme.dbg_m3_rsne_absent) {
			char m3h[64 * 3 + 1], anh[64 * 3 + 1];
			int mi = 0, ai = 0;
			uint8_t k;

			for (k = 0; k < dev->sme.dbg_m3_kde_len && k < 64 &&
				     mi < (int)sizeof(m3h) - 4; k++)
				mi += scnprintf(m3h + mi, sizeof(m3h) - mi, "%02x ",
						dev->sme.dbg_m3_kde[k]);
			m3h[mi] = '\0';
			for (k = 0; k + 2 < dev->sme.ann_rsne_len && k < 64 &&
				     ai < (int)sizeof(anh) - 4; k++)
				ai += scnprintf(anh + ai, sizeof(anh) - ai, "%02x ",
						dev->sme.ann_rsne[2 + k]);
			anh[ai] = '\0';
			dev_info(dev->dev,
				 "connect: m3rsne: mismatch=%u absent=%u m3len=%u annlen=%u m3=[%s] ann=[%s]\n",
				 dev->sme.dbg_m3_rsne_mismatch,
				 dev->sme.dbg_m3_rsne_absent,
				 dev->sme.dbg_m3_rsne_mismatch_len,
				 dev->sme.dbg_ann_rsne_len, m3h, anh);
		}
		/*
		 * C17 per-hop provenance, one line, four hops:
		 *   seen/short  -- hop 1, the RX worker classified the frame by subtype
		 *                  (short = too short to carry the body we read)
		 *   deliv/netdev -- hop 2, whether the frame went to the core SME at all or
		 *                  was consumed by the netdev path instead (never both)
		 *   core ...      -- hops 3/4, the core's own gates: frames refused because the
		 *                  machine was already SME_FAILED (at the entry and at the
		 *                  demux), the unknown-peer drop, and dbg_fail_reason, the
		 *                  code of the last transition into SME_FAILED:
		 *                  0 never · 2 peer Commit refused · 4 AP Confirm refused ·
		 *                  5/9 our own SAE Commit could not be transmitted ·
		 *                  6 auth refused by the AP · 7 assoc refused by the AP ·
		 *                  10 the MFP gate refused the (Re)Assoc-Resp · 11 OWE failed · 13 C19: no Commit was available to carry the anti-clogging token ·
	 *                  14 C22: this SAE phase's retransmit budget was spent (§12.4.8.6) ·
	 *                  15 C22: there was no stored Commit to retransmit.
		 * Read together they separate "the AP never sent it" from "the driver ate it"
		 * from "the core refused it", which is what the fixes at each hop turn on.
		 */
		dev_info(dev->dev,
			 "connect: rx hops: seen a1=%u a11=%u short=%u/%u | deliv a1=%u a11=%u | netdev a1=%u a11=%u | core entry_fail=%u demux_fail=%u short=%u peer=%u fail=%u crej=%u | c2 status=%u reject=%u blen=%u | ac token_rx=%u resend=%u no_token=%u dup=%u build_fail=%u\n",
			 dev->dbg_rx_hop_seen[1], dev->dbg_rx_hop_seen[11],
			 dev->dbg_rx_hop_short[1], dev->dbg_rx_hop_short[11],
			 dev->dbg_rx_hop_delivered[1], dev->dbg_rx_hop_delivered[11],
			 dev->dbg_rx_hop_netdev[1], dev->dbg_rx_hop_netdev[11],
			 dev->sme.dbg_rx_entry_failed, dev->sme.dbg_demux_failed,
			 dev->sme.dbg_demux_short, dev->sme.dbg_peer_drop,
			 dev->sme.dbg_fail_reason,
			 dev->sme.dbg_commit_reject,
			 dev->sme.dbg_sae_c2_status, dev->sme.dbg_sae_c2_reject,
			 dev->sme.dbg_sae_c2_blen,
			 /* C19 anti-clogging (§12.4.6): an AP that demands a token used to be
			  * indistinguishable from an AP that never answered, because its status-76
			  * Commit fell out of the status gate uncounted. `token_rx` without `resend`
			  * means we heard the demand and could not answer it; `resend=1` followed by a
			  * repeat request (`token_rx=2, dup=1`) is the shape that says the AP never
			  * accepted the token we sent — under sae_anti_clogging_threshold=0 the AP asks
			  * once per Commit, so one resend is all a good exchange ever shows.
			  */
			 dev->sme.dbg_ac_token_rx, dev->sme.dbg_ac_resend,
			 dev->sme.dbg_ac_token_missing, dev->sme.dbg_ac_resend_dup,
			 dev->sme.dbg_ac_build_fail);
		/*
		 * C17: the Assoc-Resp -> ASSOCED seam. A SAE STA runs with pmf_mode REQUIRED
		 * (sme_set_sae), so its (Re)Assoc-Resp is judged by the 802.11w 12.6.4 gate and a
		 * refusal is terminal; from the driver's side that looks identical to an AP that
		 * never sent EAPOL, because under SME_FAILED the core drops every later frame at
		 * the door (eapol_rx climbs, m1_rx does not). These counters separate the three:
		 * the response never reached the SME (resp=0 nostate=0), the state gate refused it
		 * (nostate>0), or the MFP gate refused it (reject>0) -- with ies/caps saying what the
		 * frame actually carried.
		 */
		dev_info(dev->dev,
			 "connect: assoc/mfp: resp=%u nostate=%u reject=%u ies=%u | pmf walk=%u rsne=%u zerocaps=%u caps=0x%04x | m1_early=%u mfp=%d aid=0x%04x\n",
			 dev->sme.dbg_assoc_resp_rx, dev->sme.dbg_assoc_resp_nostate,
			 dev->sme.dbg_assoc_resp_reject, dev->sme.dbg_assoc_resp_ies,
			 dev->sme.dbg_pmf_walk, dev->sme.dbg_pmf_rsne,
			 dev->sme.dbg_pmf_zero_caps, dev->sme.dbg_pmf_caps,
			 dev->sme.eapol_m1_early, (int)dev->sme.mfp_active, dev->sme.aid);
		/*
		 * WHY each auth frame was refused, and the evidence for the FCS
		 * assumption underneath it. An Open-System auth-response is 30 bytes
		 * of 802.11: mpdu=34 means an FCS is appended and stripping 4 is
		 * right; mpdu=30 means there is none and the strip eats the body,
		 * leaving blen=2 where mgmt_parse_auth needs 6.
		 */
		dev_info(dev->dev,
			 "connect: auth drops: parse=%u algo=%u txn=%u | last auth body_len=%u body=%8ph | rxwi: mpdu=%u payload=%u flen=%u decrypt=%u\n",
			 dev->sme.dbg_rx_auth_d_parse, dev->sme.dbg_rx_auth_d_algo,
			 dev->sme.dbg_rx_auth_d_txn,
			 dev->sme.dbg_rx_auth_blen, dev->sme.dbg_rx_auth_body0,
			 dev->dbg_auth_mpdu_len, dev->dbg_auth_payload_len,
			 dev->dbg_auth_flen, dev->dbg_auth_decrypt);
	}

	/*
	 * C22 §12.4.8.6: an SAE Commit or Confirm nobody answered goes out again. The CADENCE lives
	 * here because the core owns no clock (src/platform/platform.h (3), the same division the C15
	 * age bound settled); the POLICY -- which frame, how many times per phase, when the attempt
	 * dies -- is sme_sae_retx_tick()'s. That split is why this is eight lines: a glue-side opinion
	 * about phases is exactly the kind of thing that drifts from the core's.
	 *
	 * The deadline is armed only while the core says a frame of ours is outstanding, so an
	 * answered exchange costs no poll-time work and puts nothing extra on the air; and it is
	 * cleared, not merely ignored, when it stops saying so, so a connect that fails cannot inherit
	 * a stale deadline into the next attempt through this field.
	 */
	if (rf_2a4m1_sme_sae_retx_pending(&dev->sme)) {
		if (!dev->sae_retx_deadline) {
			dev->sae_retx_deadline = jiffies +
				msecs_to_jiffies(rf_2a4m1_sme_sae_retx_interval_ms());
		} else if (time_after(jiffies, dev->sae_retx_deadline)) {
			dev->sae_retx_deadline = jiffies +
				msecs_to_jiffies(rf_2a4m1_sme_sae_retx_interval_ms());
			rf_2a4m1_sme_sae_retx_tick(&dev->sme);
		}
	} else {
		dev->sae_retx_deadline = 0;
	}

	/* Printed when a counter MOVES, the way the bss-announce row is: a retransmission happens
	 * with no state change at all, so a row that only prints on a transition would report
	 * "the STA never re-asked" for a station that re-asked three times. The two numbers the
	 * row prints alongside the counters are the core's own, not literals, so the log cannot
	 * claim a cadence the build does not implement. */
	if (dev->sme.sae_retx_commit != dev->connect_last_retx_commit ||
	    dev->sme.sae_retx_confirm != dev->connect_last_retx_confirm ||
	    dev->sme.sae_retx_giveup != dev->connect_last_retx_giveup) {
		dev->connect_last_retx_commit = dev->sme.sae_retx_commit;
		dev->connect_last_retx_confirm = dev->sme.sae_retx_confirm;
		dev->connect_last_retx_giveup = dev->sme.sae_retx_giveup;
		dev_info(dev->dev,
			 "connect: sae retx: commit=%u confirm=%u giveup=%u | phase=%u try=%u send_confirm=%u (cadence %u ms, budget %u per phase)\n",
			 dev->sme.sae_retx_commit, dev->sme.sae_retx_confirm,
			 dev->sme.sae_retx_giveup, dev->sme.sae_phase,
			 dev->sme.sae_retx_try, dev->sme.sae_confirm_sc,
			 (unsigned int)rf_2a4m1_sme_sae_retx_interval_ms(),
			 (unsigned int)rf_2a4m1_sme_sae_retx_max());
	}

	/* The group-key event log, also driven from the RX path so a refusal after association is
	 * not invisible; see rf_2a4m1_sta_bip_note() for why it is edge-triggered. */
	rf_2a4m1_sta_bip_note(dev);

	if (dev->sme.state == RF_2A4M1_SME_CONNECTED || dev->sme.connected) {
		struct cfg80211_bss *bss;


		dev->connect_pending = false;
		if (!dev->connected_jiffies)
			dev->connected_jiffies = jiffies;
		/*
		 * The 4-way is done and the SME derived the PTK/GTK.  Program the
		 * MT7601U HW crypto key table from those keys (pairwise TK + GTK +
		 * BSSID) so the data plane is HW-encrypted/decrypted -- the SME ran
		 * the handshake itself, so this is the equivalent of the
		 * add_key/install a wpa_supplicant path would drive.  Process
		 * context (delayed work), so the register writes may sleep.
		 */
		if (!dev->hw_key_installed)
			rf_2a4m1_usb_install_hw_keys(dev);
		/*
		 * Falsifiable control: with the HW key now installed, fire the
		 * bogus-BSSID probe (a few HW-encrypted frames to an address no
		 * peer owns).  Their TX-status SUCCESS must be 0, proving a
		 * SUCCESS=1 on the real encrypted/cleartext path is a genuine ACK
		 * and not a stuck bit.  One-shot (guarded inside).
		 */
		rf_2a4m1_usb_bogus_bssid_probe(dev);
		/*
		 * Publish the AP's BSS to cfg80211 BEFORE reporting success and
		 * pass the referenced bss straight into cfg80211_connect_bss(),
		 * which consumes the reference (so it is NOT put here). With the
		 * bss supplied, cfg80211 skips its own BSSID+SSID lookup and the
		 * bss_not_found WARN (net/wireless/sme.c) it would otherwise hit.
		 * bss == NULL only on OOM: the call then degrades to a bssid-only
		 * result (the pre-fix behaviour), which is the right failure mode.
		 */
		bss = rf_2a4m1_publish_target_bss(dev);
		cfg80211_connect_bss(dev->ndev, dev->connect_bssid, bss, NULL, 0,
				     NULL, 0, WLAN_STATUS_SUCCESS, GFP_KERNEL,
				     NL80211_TIMEOUT_UNSPECIFIED);
		/*
		 * 4-way-offload contract: the driver advertises
		 * NL80211_EXT_FEATURE_4WAY_HANDSHAKE_STA_PSK and ran the WPA2/WPA3
		 * handshake itself, so tell cfg80211 the security association is
		 * complete.  Without this, a wpa_supplicant that offloaded the
		 * 4-way to us keeps the port unauthorized and never proceeds to
		 * DHCP.  Must follow the connect-result call above.
		 */
		rf_2a4m1_port_authorized(dev->ndev, dev->connect_bssid);
		dev->link_lost_seq = dev->sme.link_lost_seq;
		dev->sta_linked = true;
		return;
	}
	if (dev->sme.state == RF_2A4M1_SME_FAILED) {
		dev->connect_pending = false;
		cfg80211_connect_result(dev->ndev, dev->connect_bssid, NULL, 0,
					NULL, 0, WLAN_STATUS_UNSPECIFIED_FAILURE,
					GFP_KERNEL);
		return;
	}
	if (++dev->connect_polls > RF_2A4M1_CONNECT_MAX_POLLS) {
		dev->connect_pending = false;
		/*
		 * Report WHERE the FSM stalled. Without this the timeout is
		 * indistinguishable from "nothing happened": state names are
		 * 0=INIT 1=SCANNING 2=AUTHED 3=ASSOCED 4=4WAY 5=CONNECTED
		 * 6=FAILED. rx_packets tells TX-side vs RX-side failure apart.
		 */
		dev_info(dev->dev,
			 "connect: TIMEOUT after %u polls (%u ms); sme.state=%u connected=%d ptk=%d gtk=%d rx_urbs=%d rx_frames=%d rx_packets=%lu rx_errors=%lu rx_dropped=%lu\n",
			 dev->connect_polls,
			 dev->connect_polls * RF_2A4M1_CONNECT_POLL_MS,
			 dev->sme.state, dev->sme.connected,
			 dev->sme.ptk_installed, dev->sme.gtk_installed,
			 atomic_read(&dev->rx_urbs), atomic_read(&dev->rx_frames),
			 dev->ndev->stats.rx_packets, dev->ndev->stats.rx_errors,
			 dev->ndev->stats.rx_dropped);
		/* The ring on the leg that did NOT come up. A stall is precisely when the ring question has to be
		 * answerable from the artifact: if the 4-way stalled and the TX1 hardware index never moved, the
		 * C leg killed RX rather than fixing the break, and that distinction is the verdict.
		 */
		rf_2a4m1_print_rxfce(dev, "timeout");
		dev_info(dev->dev,
			 "connect: rx mgmt by subtype: beacon=%d probe_resp=%d auth=%d assoc_resp=%d probe_req=%d deauth=%d\n",
			 atomic_read(&dev->rx_mgmt_sub[8]),
			 atomic_read(&dev->rx_mgmt_sub[5]),
			 atomic_read(&dev->rx_mgmt_sub[11]),
			 atomic_read(&dev->rx_mgmt_sub[1]),
			 atomic_read(&dev->rx_mgmt_sub[4]),
			 atomic_read(&dev->rx_mgmt_sub[12]));
		dev_info(dev->dev,
			 "connect: TARGET %pM: probe_resp=%d auth=%d\n",
			 dev->connect_bssid,
			 atomic_read(&dev->rx_proberesp_target),
			 atomic_read(&dev->rx_auth_target));
		dev_info(dev->dev,
			 "connect: tx_calls=%d last_mpdu_len=%d (a valid 802.11 mgmt frame is >=24 B of header alone)\n",
			 atomic_read(&dev->tx_calls), atomic_read(&dev->tx_last_len));
		dev_info(dev->dev,
			 "connect: 4-way stages (final): m1_rx=%u m2_tx=%u m3_rx=%u m4_tx=%u bad_mic=%u ocv_fail=%u\n",
			 dev->sme.eapol_m1_rx, dev->sme.eapol_m2_tx,
			 dev->sme.eapol_m3_rx, dev->sme.eapol_m4_tx,
			 dev->sme.bad_mic, dev->sme.ocv_fail);
		/*
		 * The ring itself. segs>frames means the chip delivered frames we
		 * threw away; urb_errs>0 means the ring is being dismantled one
		 * URB at a time (RF_2A4M1_RX_URBS of them and RX is dead).
		 */
		dev_info(dev->dev,
			 "connect: rx by type: mgmt=%d ctrl=%d data=%d (data_to_us=%d eapol_rx=%d) -- data=0 means the MAC is not admitting data frames; data>0 with eapol_rx=0 means the AP never sent M1\n",
			 atomic_read(&dev->rx_type[0]),
			 atomic_read(&dev->rx_type[1]),
			 atomic_read(&dev->rx_type[2]),
			 atomic_read(&dev->rx_data_to_us),
			 atomic_read(&dev->rx_eapol));
		dev_info(dev->dev,
			 "connect: rx ring: segs=%d seg_max=%d urb_errs=%d last_err=%d (urbs=%d frames=%d of %d urbs x %d B)\n",
			 atomic_read(&dev->rx_segs), atomic_read(&dev->rx_seg_max),
			 atomic_read(&dev->rx_urb_errs),
			 atomic_read(&dev->rx_urb_last_err),
			 atomic_read(&dev->rx_urbs), atomic_read(&dev->rx_frames),
			 RF_2A4M1_RX_URBS, RF_2A4M1_RX_BUF_SZ);
		/*
		 * The intermittent-stall smoking gun.  sme.state can only return to
		 * SME_INIT mid-connect through the core's Deauth/Disassoc handler, so
		 * a nonzero sme.mgmt_prot_honored means a RECEIVED Deauth/Disassoc
		 * reset the connecting SME to INIT -- after which every target
		 * probe-response is ignored (the SCANNING->auth step is gated on
		 * SME_INIT != state) and the connect stalls with auth=0.  Pair it
		 * with the disassoc(10)/deauth(12) RX counts, which the subtype
		 * histogram above omits, to see which frame did it.
		 */
		dev_info(dev->dev,
			 "connect: mgmt-reset probe: disassoc_rx=%d deauth_rx=%d sme.mgmt_prot_honored=%u sme.mgmt_unprot_dropped=%u (honored>0 => a stray Deauth/Disassoc reset the SME to INIT mid-connect)\n",
			 atomic_read(&dev->rx_mgmt_sub[10]),
			 atomic_read(&dev->rx_mgmt_sub[12]),
			 dev->sme.mgmt_prot_honored, dev->sme.mgmt_unprot_dropped);
		/*
		 * Drain the MAC TX-status FIFO once and print the CLEARTEXT
		 * (connect-mgmt, pktid 1) ACK summary: this is what separates "our
		 * auth/assoc frames were radiated + ACK'd by the AP (success>0) but
		 * it never answered" from "they were never ACK'd (success=0), so the
		 * AP never saw them" -- the auth/assoc-TX-radiating candidate.  Only
		 * pktid-stamped frames post a report, so the 16-deep FIFO holds the
		 * handful of connect frames undrained until now (no periodic drain
		 * runs during connect, so this does not perturb the exchange).
		 */
		rf_2a4m1_usb_stat_report(dev);
		cfg80211_connect_timeout(dev->ndev, dev->connect_bssid, NULL, 0,
					 GFP_KERNEL, NL80211_TIMEOUT_UNSPECIFIED);
		return;
	}
	schedule_delayed_work(&dev->connect_work,
			      msecs_to_jiffies(RF_2A4M1_CONNECT_POLL_MS));
}

/* ================================================================== */
/* Scan (.scan): a glue-driven channel-hop sweep.                      */
/*                                                                     */
/* Scan is a pure radio operation (tune -> probe-TX -> beacon-harvest),  */
/* so it lives in the glue rather than the MAC core.  For each requested */
/* channel the sweep tunes the radio (the same HAL set_channel the       */
/* connect path uses), TXes a wildcard probe-request + one per requested */
/* SSID (unless the channel forbids radiation, IEEE80211_CHAN_NO_IR),    */
/* then dwells while the RX worker harvests beacons/probe-responses into  */
/* cfg80211's BSS table (rf_2a4m1_scan_rx_bss).  When the last channel is */
/* done -- or on abort -- cfg80211_scan_done() fires exactly once.       */
/* ================================================================== */

/*
 * Scan-mode RX harvest (called from the USB HAL's RX worker, process context).
 * While a scan dwells on a channel, hand every received beacon / probe-response
 * to cfg80211's BSS table so `iw scan` and SSID-driven connect see the whole
 * cell -- not only the AP a connect was handed.  cfg80211 dedups by BSSID+SSID
 * and keeps its own copy, so the reference inform returns is released at once.
 */
void rf_2a4m1_scan_rx_bss(struct rf_2a4m1_dev *dev, const u8 *frame, u16 len,
			  s8 rssi)
{
	struct ieee80211_channel *chan;
	struct cfg80211_bss *bss;
	u16 freq;

	bool pno_active;
	u64 pno_reqid = 0;

	if (len < 36)			/* 24 hdr + 12 fixed (tsf/bcn-int/cap) */
		return;

	spin_lock_bh(&dev->scan_lock);
	freq = rf_2a4m1_sweeping(dev) ? dev->scan_cur_freq : 0;
	spin_unlock_bh(&dev->scan_lock);
	spin_lock_bh(&dev->pno_lock);
	pno_active = dev->pno.active;
	pno_reqid = dev->pno.reqid;
	spin_unlock_bh(&dev->pno_lock);
	if (!freq && (pno_active ||
		      READ_ONCE(dev->ibss.state) == RF_2A4M1_IBSS_STATE_JOINED) &&
	    dev->cur_channel >= 1 && dev->cur_channel <= 14)
		freq = ieee80211_channel_to_frequency(dev->cur_channel,
						      NL80211_BAND_2GHZ);
	if (!freq)			/* no scan, PNO, or IBSS in flight */
		return;

	chan = ieee80211_get_channel(dev->wiphy, freq);
	if (!chan)
		return;

	/* Signal is mBm (wiphy signal type CFG80211_SIGNAL_TYPE_MBM): dBm * 100. */
	bss = cfg80211_inform_bss_frame(dev->wiphy, chan,
					(struct ieee80211_mgmt *)frame, len,
					(s32)rssi * 100, GFP_KERNEL);
	if (bss)
		cfg80211_put_bss(dev->wiphy, bss);

	if (pno_active) {
		const u8 *ies = frame + 36;
		size_t ie_len = len - 36;
		const u8 *ssid = NULL;
		size_t ssid_len = 0;
		size_t pos = 0;
		bool matched = false;

		while (pos + 2 <= ie_len) {
			u8 id = ies[pos];
			u8 elen = ies[pos + 1];

			if (pos + 2 + elen > ie_len)
				break;
			if (id == WLAN_EID_SSID) {
				ssid = ies + pos + 2;
				ssid_len = elen;
				break;
			}
			pos += 2 + elen;
		}
		spin_lock_bh(&dev->pno_lock);
		if (dev->pno.active) {
			matched = rf_2a4m1_pno_on_bss(&dev->pno, frame + 16,
						      ssid, ssid_len,
						      (u8)chan->hw_value, rssi);
			pno_reqid = dev->pno.reqid;
		}
		spin_unlock_bh(&dev->pno_lock);
		/* A sweep reports once, at its end: userspace picks from all it found, and would
		 * end the sweep by connecting to the first. */
		if (matched && READ_ONCE(dev->scan_sched))
			WRITE_ONCE(dev->pno_hit, true);
		else if (matched)
			cfg80211_sched_scan_results(dev->wiphy, pno_reqid);
	}
	/* IBSS beacon RX -> core §11.1.3.4 TSF merge FSM. */
	if (dev->ibss.state == RF_2A4M1_IBSS_STATE_JOINED &&
	    (get_unaligned_le16(frame + 34) & WLAN_CAPABILITY_IBSS)) {
		const u8 *ies = frame + 36;
		size_t ie_len = len - 36;
		const u8 *ssid = NULL;
		u8 ssid_len = 0;
		size_t pos = 0;
		rf_2a4m1_mac_addr pmac, pbssid;
		bool merged = false;
		u64 ptsf = get_unaligned_le64(frame + 24);

		while (pos + 2 <= ie_len) {
			u8 id = ies[pos];
			u8 elen = ies[pos + 1];

			if (pos + 2 + elen > ie_len)
				break;
			if (id == WLAN_EID_SSID && elen <= RF_2A4M1_IBSS_MAX_SSID_LEN) {
				ssid = ies + pos + 2;
				ssid_len = elen;
				break;
			}
			pos += 2 + elen;
		}
		if (ssid && ssid_len) {
			memcpy(pmac.a, frame + 10, ETH_ALEN);
			memcpy(pbssid.a, frame + 16, ETH_ALEN);
			mutex_lock(&dev->ibss_lock);
			if (dev->ibss.state == RF_2A4M1_IBSS_STATE_JOINED) {
				rf_2a4m1_ibss_on_beacon(&dev->ibss, &pmac, &pbssid,
							ssid, ssid_len, ptsf,
							(s8)rssi,
							jiffies_to_msecs(jiffies),
							&merged);
				if (merged) {
					rf_2a4m1_usb_set_bssid(dev, dev->ibss.bssid.a);
					if (dev->ndev && dev->wiphy && chan) {
						u8 ies[36];
						size_t ilen = 0;
						struct cfg80211_bss *bss;

						ies[ilen++] = WLAN_EID_SSID;
						ies[ilen++] = (u8)min_t(size_t, ssid_len, 32);
						if (ies[1] > 0) {
							memcpy(ies + ilen, ssid, ies[1]);
							ilen += ies[1];
						}
						bss = cfg80211_inform_bss(dev->wiphy, chan,
									  CFG80211_BSS_FTYPE_BEACON,
									  dev->ibss.bssid.a, 0,
									  WLAN_CAPABILITY_IBSS, 100,
									  ies, ilen, -5000, GFP_KERNEL);
						if (bss)
							cfg80211_put_bss(dev->wiphy, bss);
						cfg80211_ibss_joined(dev->ndev,
								     dev->ibss.bssid.a,
								     chan, GFP_KERNEL);
					}
				}
			}
			mutex_unlock(&dev->ibss_lock);
		}
	}
	if (READ_ONCE(dev->mesh_joined) && len >= 36 &&
	    ((frame[0] >> 4) & 0xf) == 8)
		rf_2a4m1_mesh_rx_beacon(dev, frame, len);
}

/*
 * ============ §9 IT-201: IS THE RECEIVER DEAF, OR IS THE PATH BLOCKED? ============
 *
 * §9 IT-197 measured rx_urbs=0 / rx_urb_errs=0 with the URBs demonstrably submitted, and
 * named exactly what it did NOT separate: "whether the radio receives nothing, or the MAC
 * does not forward what it receives to the USB RX endpoint".  These two counters split
 * that, because they count in the MAC/PHY, UPSTREAM of the FCE and of the USB endpoint:
 *
 *   MT_RX_STA_CNT1 [15:0] false_cca -- the PHY bumps it for medium energy above the CCA
 *                                      threshold that does NOT decode into a valid frame.
 *                                      It is live during an idle dwell, so it reports the
 *                                      RECEIVER, not the frame path.
 *   MT_RX_STA_CNT0 [15:0] crc_err / [31:16] phy_err -- secondary energy indicators.
 *
 *   false_cca ~= 0    the receiver hears nothing.  The loss is RF/BBP/channel -- at or
 *                     below the PHY, and every question about forwarding is moot.
 *   false_cca >> 0    the receiver is live and demodulating.  The loss is then strictly
 *                     between the MAC and the USB bulk-IN endpoint.
 *
 * ⚠️ THE INSTRUMENT IS VALIDATED, NOT ASSUMED, AND THE CONTROL IS ON THIS BENCH.  These
 * registers are CLEAR-ON-READ, so a bare post-dwell read reports "everything since some
 * other reader last touched it" -- which is why the sample is a PRIMED DELTA: read to zero
 * immediately after tuning, read again at the end of the dwell.  That is the same pattern
 * mt7601u's own per-channel survey uses (drivers/net/wireless/mediatek/mt7601u/debugfs.c,
 * mt7601u_survey_show).  Running that survey on a stock-firmware dongle in this enclosure
 * on 2026-08-31 returned false_cca 2..102 per 50 ms dwell across all 14 channels, peaking
 * on the occupied ones (ch6 = 89, ch10 = 77, ch11 = 102), with crc_err 0..6.  A free-running
 * sample on the same phy read false_cca 6802 and crc_err 302 over 5 s.  So on THIS silicon,
 * in THIS enclosure, "live" is hundreds-to-thousands per second and "deaf" is zero.  Nothing
 * here needs a magnitude judgement invented at read time.
 *
 * Nothing in this driver competes for the counters: MT_RX_STA_CNT0 is read exactly once, in
 * chip_init, and the stat worker drains MT_TX_STAT_FIFO only.  A competing periodic reader
 * would silently steal the counts and report a deaf radio, which is the failure this note
 * exists to make impossible to reproduce by accident.
 *
 * The census on the same line is READ-ONLY and arms nothing.  Its reference column is a live
 * stock-firmware dongle read through mt7601u's regidx/regval on 2026-08-31:
 *   USB_DMA_CFG  0x00e01c80   (ours writes the identical value -- agg tout 0x80, lmt 28,
 *                              RX_BULK_AGG_EN|RX_BULK_EN|TX_BULK_EN; not a difference)
 *   MAC_SYS_CTRL 0x0000000c   (ENABLE_TX|ENABLE_RX)
 *   RX_FILTR_CFG 0x00017f97   (ours writes 0x00000003 -- a REAL difference, but in the
 *                              PERMISSIVE direction: every bit DROPS a class, so 0x3 admits
 *                              a strict superset of what stock admits and cannot produce
 *                              zero.  Characterised, not changed, because changing it while
 *                              RX is zero would confound the next reading.)
 *   FRAME ring   hw=0 cpu=1   sampled three times across 10 s on a device whose crc_err and
 *                              false_cca were incrementing hard.  The 802.11 frame ring is
 *                              NEVER produced into, even on a working device saturated with
 *                              received frames -- so a consumer for it cannot recover a
 *                              frame that is never placed there.
 */
#define RF2A4M1_REG_USB_DMA_CFG		0x0238
#define RF2A4M1_REG_FRAME_RING_CPU_IDX	0x09b8
#define RF2A4M1_REG_FRAME_RING_HW_IDX	0x09bc
#define RF2A4M1_REG_MAC_SYS_CTRL	0x1004
#define RF2A4M1_REG_RX_FILTR_CFG	0x1400
#define RF2A4M1_REG_RX_STA_CNT0		0x1700
#define RF2A4M1_REG_RX_STA_CNT1		0x1704
#define RF2A4M1_REG_RX_STA_CNT2		0x1708
#define RF2A4M1_REG_TX_STA_CNT0		0x170c

/*
 * ⚠️ THE POSITIVE CONTROL ON THE COUNTER CHANNEL ITSELF (§9 IT-202).
 *
 * The first run of this census returned false_cca=0 AND crc_err=0 AND phy_err=0, with raw
 * words 0x00000000 / 0x00000000, on all thirteen channels.  That is the reading a deaf
 * receiver produces -- and it is ALSO, bit for bit, the reading a DEAD READOUT CHANNEL
 * produces.  This arc has been burned by exactly that ambiguity before: 0x410750 reads zero
 * on stock, was chosen as marker storage on that basis, and silently swallowed every write
 * (§9 IT-48).  "Reading zero says a register is unused, not that it is usable."
 *
 * The instrument was validated on a STOCK dongle through mt7601u's regidx/regval -- a
 * different driver and a different register-access path -- so it says nothing about whether
 * OUR reg-read reaches the MIB block.  MT_TX_STA_CNT0 settles it from inside the same run,
 * on the same block, four bytes away: the scan RADIATES probe requests (active scan,
 * n_ssids > 0), so a live MIB block must count them.
 *
 *   tx_cnt != 0, rx all zero    the MIB block is LIVE and the receiver is genuinely deaf.
 *                               The loss is at or below the PHY.
 *   tx_cnt == 0 too             the channel is not proven live; the rx reading is a NULL
 *                               PROBE and asserts nothing.  Not a deaf-receiver verdict.
 *
 * Reported as a raw word, never as a verdict, so the discrimination is made by the reader
 * against the evidence rather than encoded in a printk.
 */

/* Read the two RX MIB counters to zero.  Called right after a successful tune, so the
 * delta reported at the end of the dwell excludes the retune transient. */
static void rf_2a4m1_scan_rx_energy_prime(struct rf_2a4m1_dev *dev)
{
	(void)rf_2a4m1_reg_read(dev, RF2A4M1_REG_RX_STA_CNT0);
	(void)rf_2a4m1_reg_read(dev, RF2A4M1_REG_RX_STA_CNT1);
	(void)rf_2a4m1_reg_read(dev, RF2A4M1_REG_RX_STA_CNT2);
	(void)rf_2a4m1_reg_read(dev, RF2A4M1_REG_TX_STA_CNT0);
}

/* Report the dwell just finished, attributed to the channel it was actually taken on.
 * Raw register words are printed beside the decoded fields so a bad reading refutes
 * itself rather than looking like a measurement. */
static void rf_2a4m1_scan_rx_energy_report(struct rf_2a4m1_dev *dev, u16 freq)
{
	u32 c0 = rf_2a4m1_reg_read(dev, RF2A4M1_REG_RX_STA_CNT0);
	u32 c1 = rf_2a4m1_reg_read(dev, RF2A4M1_REG_RX_STA_CNT1);
	u32 c2 = rf_2a4m1_reg_read(dev, RF2A4M1_REG_RX_STA_CNT2);
	u32 tx = rf_2a4m1_reg_read(dev, RF2A4M1_REG_TX_STA_CNT0);
	u32 fcca = c1 & 0xffffu;
	u32 busy_ms = min_t(u32, RF_2A4M1_SCAN_DWELL_MS, fcca / 10u);

	if (freq) {
		spin_lock_bh(&dev->survey_lock);
		rf_2a4m1_survey_record_cca(&dev->survey, freq,
					   RF_2A4M1_SCAN_DWELL_MS, busy_ms, 0u,
					   false, 0);
		spin_unlock_bh(&dev->survey_lock);
	}

	dev_dbg(dev->dev,
		"  rxenergy: freq=%u false_cca=%u phy_err=%u crc_err=%u tx_ctl=0x%08x [raw cnt0=0x%08x cnt1=0x%08x cnt2=0x%08x]\n",
		freq, fcca, c0 >> 16, c0 & 0xffff, tx, c0, c1, c2);
}

/*
 * Complete the scan exactly once.  Swap scan_req out under the lock (so a racing
 * finisher -- the worker vs a teardown -- sees NULL and does nothing), then tell
 * cfg80211.  Idempotent: two callers can race and only one reports scan_done.
 */
/* Announce power-save enter/exit to the associated AP around an off-channel
 * background scan so the AP buffers downlink frames while we are away (S8-8). */
static void rf_2a4m1_scan_send_nullfunc(struct rf_2a4m1_dev *dev, bool ps)
{
	struct ieee80211_hdr_3addr hdr;
	struct rf_2a4m1_mpdu m;
	struct rf_2a4m1_tx_params tp;

	if (!dev->hal.ops || !dev->hal.ops->tx)
		return;
	memset(&hdr, 0, sizeof(hdr));
	hdr.frame_control = cpu_to_le16(IEEE80211_FTYPE_DATA |
					IEEE80211_STYPE_NULLFUNC |
					IEEE80211_FCTL_TODS |
					(ps ? IEEE80211_FCTL_PM : 0));
	memcpy(hdr.addr1, dev->sme.peer.a, ETH_ALEN);
	memcpy(hdr.addr2, dev->macaddr.a, ETH_ALEN);
	memcpy(hdr.addr3, dev->sme.peer.a, ETH_ALEN);
	memset(&tp, 0, sizeof(tp));
	tp.tid      = 0xff;
	tp.gen      = RF_2A4M1_HAL_GEN_LEGACY;
	tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
	tp.bw_mhz   = 20;
	tp.n_ss     = 1;
	tp.key_slot = 0xff;
	m.data = (u8 *)&hdr;
	m.len  = sizeof(hdr);
	m.cap  = sizeof(hdr);
	rf_2a4m1_hal_tx(&dev->hal, &m, &tp);
}

static void rf_2a4m1_scan_finish(struct rf_2a4m1_dev *dev, bool aborted)
{
	struct cfg80211_sched_scan_request *sched;
	struct cfg80211_scan_request *req;
	struct cfg80211_scan_info info = { .aborted = aborted };
	bool linked = dev->sta_linked && dev->connect_chan;
	u64 reqid;

	/* With scan_sched cleared .sched_scan_stop no longer waits for us: read it here only. */
	spin_lock_bh(&dev->scan_lock);
	req = dev->scan_req;
	sched = dev->scan_sched;
	reqid = sched ? sched->reqid : 0;
	dev->scan_req = NULL;
	dev->scan_sched = NULL;
	dev->scan_cur_freq = 0;
	spin_unlock_bh(&dev->scan_lock);
	if (req || sched) {
		/* Back to our AP's channel before anything is sent or reported. */
		if (linked && dev->state != RF_2A4M1_STATE_REMOVING) {
			struct rf_2a4m1_chan_def home = {
				.band       = RF_2A4M1_HAL_BAND_2G4,
				.center_mhz = dev->connect_chan->center_freq,
				.width_mhz  = 20,
			};
			int ret = dev->hal.ops->set_channel(&dev->hal, &home);

			if (ret)
				dev_err(dev->dev, "scan: return to %u MHz failed (%d)\n",
					home.center_mhz, ret);
			else
				rf_2a4m1_scan_send_nullfunc(dev, false);
		}
		rf_2a4m1_tx_resume(dev);
		if (req)
			cfg80211_scan_done(req, &info);
		else if (xchg(&dev->pno_hit, false))
			cfg80211_sched_scan_results(dev->wiphy, reqid);
	}
	if (sched)
		return;			/* every few seconds: not the report below */

	/*
	 * ============ §9 IT-197: WHERE DOES THE SCAN LOSE THE BEACONS? ============
	 *
	 * §9 IT-174 measured scan running, completing, and harvesting ZERO BSS while a control
	 * on the same silicon was ASSOCIATED to an AP on channel 6. §9 IT-190 refuted the
	 * strongest candidate (uncalibrated receiver) by binding the cal plane and changing
	 * nothing. Three modes remained undifferentiated: frames never reach the host, frames
	 * reach it but are not parsed, or frames are parsed but never become BSS entries.
	 *
	 * These counters already exist and already split those three -- they were simply never
	 * printed anywhere a scan could be read from. They are reported only on the
	 * connect-TIMEOUT path in this file, which a scan never takes.
	 *
	 *   rx_urbs == 0                  nothing arrives at the host AT ALL. The loss is at or
	 *                                 below the USB RX endpoint: RF, channel, or the MAC's
	 *                                 receive filter. Modes 2 and 3 become moot.
	 *   rx_urbs > 0, rx_frames == 0   bytes arrive and parsing rejects every one. The loss is
	 *                                 in the RX descriptor/frame decode, above the radio.
	 *   rx_frames > 0, BSS == 0       frames are parsed and never become BSS entries. The loss
	 *                                 is entirely above the radio, in the beacon/probe-resp
	 *                                 path into cfg80211.
	 *
	 * This is the same partition discipline the datapath arc used for "posted and lost versus
	 * never posted": the cheapest question that splits the field, asked before any candidate
	 * is preferred. It asserts NO cause -- it only says which third of the path to look in.
	 */
	dev_dbg(dev->dev,
		"  scanpart: rx_urbs=%d rx_submit=%d rx_subfail=%d rx_frames=%d rx_urb_errs=%d last_err=%d | netdev rx_packets=%lu rx_errors=%lu rx_dropped=%lu\n",
		atomic_read(&dev->rx_urbs), atomic_read(&dev->rx_urb_sub),
		atomic_read(&dev->rx_urb_sub_fail), atomic_read(&dev->rx_frames),
		atomic_read(&dev->rx_urb_errs), atomic_read(&dev->rx_urb_last_err),
		dev->ndev ? dev->ndev->stats.rx_packets : 0UL,
		dev->ndev ? dev->ndev->stats.rx_errors  : 0UL,
		dev->ndev ? dev->ndev->stats.rx_dropped : 0UL);
	dev_err(dev->dev,
		"  txbulk submit=%d complete=%d error=%d subfail=%d last=%d\n",
		atomic_read(&dev->tx_bulk_sub), atomic_read(&dev->tx_bulk_done),
		atomic_read(&dev->tx_bulk_err), atomic_read(&dev->tx_bulk_sub_fail),
		atomic_read(&dev->tx_bulk_last_status));

	/* §9 IT-201 census -- read-only, arms nothing.  Stock reference values are in the
	 * block comment above rf_2a4m1_scan_rx_energy_prime(). */
	dev_dbg(dev->dev,
		"  rxpath: USB_DMA_CFG=0x%08x MAC_SYS_CTRL=0x%08x RX_FILTR_CFG=0x%08x frame_ring hw=0x%08x cpu=0x%08x\n",
		rf_2a4m1_reg_read(dev, RF2A4M1_REG_USB_DMA_CFG),
		rf_2a4m1_reg_read(dev, RF2A4M1_REG_MAC_SYS_CTRL),
		rf_2a4m1_reg_read(dev, RF2A4M1_REG_RX_FILTR_CFG),
		rf_2a4m1_reg_read(dev, RF2A4M1_REG_FRAME_RING_HW_IDX),
		rf_2a4m1_reg_read(dev, RF2A4M1_REG_FRAME_RING_CPU_IDX));

	/* Park channel 6 (Daedaleus) and take a 200 ms MIB window. RX is already
	 * on from rx_ensure; arm_rx only sets the bit if a stop cleared it. A linked
	 * station is not parked: it has to stay on its AP's channel. */
	rf_2a4m1_front_snapshot(dev, aborted ? "post-scan-abort" : "post-scan",
				linked ? dev->cur_channel : 6, !linked, true);
	if (!aborted)
		rf_2a4m1_regdump(dev);
}

/* Supported-rates element advertised in our probe-requests: 802.11b CCK
 * (1/2/5.5/11 Mbps, first four marked basic) + 802.11g OFDM 6/9/12/18.  Mirrors
 * the core SME's sme_supp_rates so a scan probe looks like a connect probe. */
static const u8 rf_2a4m1_scan_supp_rates[8] = {
	0x82, 0x84, 0x8b, 0x96, 0x0c, 0x12, 0x18, 0x24,
};

/*
 * Radiate the probe-requests for one channel: a broadcast wildcard every AP
 * answers, plus a directed probe for each non-wildcard SSID the request named
 * (so a hidden-SSID AP answers too).  Each carries the scan request's extra IEs.
 * The stack frame is copied into a heap DMA buffer inside the HAL tx op, so it
 * never reaches a USB transfer directly.
 */
static void rf_2a4m1_scan_tx_probes(struct rf_2a4m1_dev *dev,
				    const struct cfg80211_ssid *ssids, int n_ssids,
				    const u8 *ie, size_t req_ie_len)
{
	static const rf_2a4m1_mac_addr bcast = {
		{ 0xff, 0xff, 0xff, 0xff, 0xff, 0xff }
	};
	u8 buf[RF_2A4M1_SCAN_PROBE_MAX];
	struct rf_2a4m1_tx_params tp;
	size_t ie_len = min_t(size_t, req_ie_len, RF_2A4M1_SCAN_IE_MAX);
	int i;

	/* Cleartext (WIV) OFDM-6M mgmt, mirroring the core SME's mgmt tx_params. */
	memset(&tp, 0, sizeof(tp));
	tp.wcid     = 0xff;
	tp.ac       = 1;			/* AC_BE */
	tp.tid      = 0xff;			/* mgmt -> QSEL_MGMT treatment */
	tp.gen      = RF_2A4M1_HAL_GEN_LEGACY;
	tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;	/* 6 Mbps: interop-safe mgmt rate */
	tp.bw_mhz   = 20;
	tp.n_ss     = 1;
	tp.key_slot = 0xff;

	/* i == 0 is the wildcard; i >= 1 walks ssids[] for directed probes. */
	for (i = 0; i <= n_ssids; i++) {
		const u8 *ssid = NULL;
		u8 ssid_len = 0;
		struct rf_2a4m1_mpdu m;
		size_t n;

		if (i > 0) {
			ssid_len = ssids[i - 1].ssid_len;
			if (!ssid_len)
				continue;	/* wildcard already sent at i == 0 */
			ssid = ssids[i - 1].ssid;
		}

		n = rf_2a4m1_mgmt_build_probe_req(buf, sizeof(buf), &bcast,
						  &dev->macaddr, &bcast,
						  0 /* seq: don't care for a probe */,
						  ssid, ssid_len,
						  rf_2a4m1_scan_supp_rates,
						  sizeof(rf_2a4m1_scan_supp_rates));
		if (!n)
			continue;
		if (ie_len && n + ie_len <= sizeof(buf)) {
			memcpy(buf + n, ie, ie_len);
			n += ie_len;
		}

		m.data = buf;
		m.len  = (u16)n;
		m.cap  = sizeof(buf);
		rf_2a4m1_hal_tx(&dev->hal, &m, &tp);
	}
}

/*
 * The channel-hop sweep, one channel per tick.  Reschedules itself after the
 * dwell to advance to the next channel; harvesting happens off the RX path in
 * between (rf_2a4m1_scan_rx_bss keyed on scan_cur_freq).
 */
static void rf_2a4m1_scan_worker(struct work_struct *w)
{
	struct rf_2a4m1_dev *dev =
		container_of(to_delayed_work(w), struct rf_2a4m1_dev, scan_work);
	struct cfg80211_sched_scan_request *sched;
	struct cfg80211_scan_request *req;
	struct ieee80211_channel *chan;
	struct rf_2a4m1_chan_def cd;
	unsigned int idx;
	int tuned;

	/* Whoever ends the sweep from outside waits for this work first, so both stay valid. */
	spin_lock_bh(&dev->scan_lock);
	req = dev->scan_req;
	sched = dev->scan_sched;
	idx = dev->scan_chan_idx;
	spin_unlock_bh(&dev->scan_lock);

	if (!req && !sched)
		return;				/* already finished / aborted */
	if (dev->state == RF_2A4M1_STATE_REMOVING || dev->scan_aborted) {
		rf_2a4m1_scan_finish(dev, true);
		return;
	}
	/* §9 IT-201: report the dwell that just ended, BEFORE scan_cur_freq is overwritten
	 * (or cleared by scan_finish), so every sample is attributed to the channel it was
	 * actually taken on.  A dwell on an untuned channel left scan_cur_freq 0 and is
	 * deliberately not reported -- there is no channel to attribute it to. */
	if (dev->scan_cur_freq)
		rf_2a4m1_scan_rx_energy_report(dev, dev->scan_cur_freq);

	if (idx >= (req ? req->n_channels : sched->n_channels)) {
		rf_2a4m1_scan_finish(dev, false);	/* swept every channel */
		return;
	}

	/* Before leaving our operating channel on a background scan, tell the AP
	 * we are entering power save so it buffers downlink frames (S8-8). */
	if (idx == 0 && dev->sta_linked && dev->state != RF_2A4M1_STATE_REMOVING) {
		rf_2a4m1_scan_send_nullfunc(dev, true);
		msleep(5);
	}

	chan = req ? req->channels[idx] : sched->channels[idx];
	cd.band	       = RF_2A4M1_HAL_BAND_2G4;
	cd.center_mhz  = chan->center_freq;
	cd.center2_mhz = 0;
	cd.width_mhz   = 20;
	cd.primary_idx = 0;
	/* U-Boot scan.c sets MT7601U_STATE_SCANNING around phy_set_channel,
	 * which is what lets HOP_AGC rewrite BBP R66. The connect tune does not. */
	dev->scanning = true;
	tuned = dev->hal.ops->set_channel(&dev->hal, &cd);
	dev->scanning = false;

	/* Only attribute harvested BSSes to a channel we actually tuned to. */
	spin_lock_bh(&dev->scan_lock);
	dev->scan_cur_freq = (tuned == 0) ? chan->center_freq : 0;
	dev->scan_chan_idx = idx + 1;
	spin_unlock_bh(&dev->scan_lock);

	/* Prime the clear-on-read MIB counters for the dwell that starts now, after the
	 * retune, so the transient is not counted against this channel. */
	if (tuned == 0)
		rf_2a4m1_scan_rx_energy_prime(dev);

	/* Active probe only where the request is active (n_ssids > 0) and the
	 * regulatory rules permit initiating radiation on this channel. */
	if (tuned == 0 && (req ? req->n_ssids : sched->n_ssids) > 0 &&
	    !(chan->flags & IEEE80211_CHAN_NO_IR)) {
		if (req)
			rf_2a4m1_scan_tx_probes(dev, req->ssids, req->n_ssids, req->ie,
						req->ie_len);
		else
			rf_2a4m1_scan_tx_probes(dev, sched->ssids, sched->n_ssids, sched->ie,
						sched->ie_len);
	}

	schedule_delayed_work(&dev->scan_work,
			      msecs_to_jiffies(RF_2A4M1_SCAN_DWELL_MS));
}

/* Abort an in-flight scan and complete it, for teardown (interface down, .disconnect,
 * remove). Always waits for the worker: rf_2a4m1_scan_finish() clears scan_req first and
 * then keeps using dev, so a NULL scan_req does not mean the worker is done. */
static void rf_2a4m1_scan_stop(struct rf_2a4m1_dev *dev)
{
	bool running;

	spin_lock_bh(&dev->scan_lock);
	dev->scan_aborted = true;
	spin_unlock_bh(&dev->scan_lock);
	cancel_delayed_work_sync(&dev->scan_work);
	spin_lock_bh(&dev->scan_lock);
	running = rf_2a4m1_sweeping(dev);
	spin_unlock_bh(&dev->scan_lock);
	if (running)
		rf_2a4m1_scan_finish(dev, true);
}

/* ================================================================== */
/* cfg80211 ops.                                                      */
/* ================================================================== */
/* A sweep would hop under the handshake, an active ROC, or take our own network off its channel. */
static bool rf_2a4m1_sweep_may_start(struct rf_2a4m1_dev *dev)
{
	return dev->state != RF_2A4M1_STATE_REMOVING && !READ_ONCE(dev->suspended) &&
	       !dev->connect_pending && !dev->ap_up && !READ_ONCE(dev->roc_active) &&
	       READ_ONCE(dev->ibss.state) != RF_2A4M1_IBSS_STATE_JOINED &&
	       !READ_ONCE(dev->mesh_joined) && !rf_2a4m1_sweeping(dev);
}

static int rf_2a4m1_sweep_start(struct rf_2a4m1_dev *dev, struct cfg80211_scan_request *req,
				struct cfg80211_sched_scan_request *sched)
{
	int ret;

	spin_lock_bh(&dev->scan_lock);
	if (!rf_2a4m1_sweep_may_start(dev)) {
		spin_unlock_bh(&dev->scan_lock);
		return -EBUSY;
	}
	dev->scan_req	   = req;
	dev->scan_sched	   = sched;
	dev->scan_chan_idx = 0;
	dev->scan_cur_freq = 0;
	dev->scan_aborted  = false;
	spin_unlock_bh(&dev->scan_lock);

	/*
	 * A scan must hear beacons, which needs the RX ring armed + MAC RX
	 * enabled.  Normally that first happens at connect time (the SME's
	 * hal_start), so bring RX up now (idempotent) -- otherwise a standalone
	 * `iw scan` before any association would sweep a deaf radio and report
	 * nothing.  On failure, unwind the scan state and surface the error.
	 */
	ret = rf_2a4m1_usb_rx_ensure(dev);
	if (ret) {
		spin_lock_bh(&dev->scan_lock);
		dev->scan_req = NULL;
		dev->scan_sched = NULL;
		spin_unlock_bh(&dev->scan_lock);
		dev_warn(dev->dev, "scan: RX bring-up failed (%d)\n", ret);
		return ret;
	}
	/* Data sent on another channel is lost; scan_finish opens the queue again. */
	if (dev->sta_linked)
		netif_stop_queue(dev->ndev);
	schedule_delayed_work(&dev->scan_work, 0);
	return 0;
}

static int rf_2a4m1_cfg_scan(struct wiphy *wiphy,
			     struct cfg80211_scan_request *req)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	int ret;

	if (dev->state == RF_2A4M1_STATE_REMOVING)
		return -ENODEV;
	if (READ_ONCE(dev->scan_sched))
		rf_2a4m1_scan_stop(dev);	/* somebody waits for this one; that one comes again */
	ret = rf_2a4m1_sweep_start(dev, req, NULL);
	if (ret)
		return ret;
	dev_info(dev->dev, "scan: %u channels, %u ssids, %zu ie bytes\n",
		 req->n_channels, req->n_ssids, req->ie_len);
	return 0;
}

/*
 * Optional WPA2 passphrase for the in-driver PSK->PMK derivation.
 *
 * Empty by default: the standard cfg80211 4-way-offload path supplies the
 * pre-derived 32-B PMK in conn->crypto.psk (user space already ran PBKDF2 over
 * passphrase+SSID), which rf_2a4m1_connect_derive_pmk() uses directly.  When a
 * raw passphrase IS set here, the PMK is instead derived in-driver with the
 * PBKDF2 primitive: PMK = PBKDF2-HMAC-SHA1(passphrase, SSID, 4096, 32),
 * the IEEE 802.11i WPA2-PSK derivation.
 */
static char *rf_2a4m1_psk_passphrase;
module_param_named(passphrase, rf_2a4m1_psk_passphrase, charp, 0600);
MODULE_PARM_DESC(passphrase,
	"optional WPA2 passphrase; when set, PMK = PBKDF2-HMAC-SHA1(passphrase, SSID, 4096, 32)");

/*
 * WPA3-SAE passphrase for the in-driver Dragonfly exchange.
 *
 * Needed because wpa_supplicant 2.10 has no way to give it to us: its
 * wpa_driver_connect_params carries no sae_pwd (the only sae_pwd in that tree
 * is src/common/sae.c's own state), so NL80211_ATTR_SAE_PASSWORD is never put
 * on the connect -- measured: the connect arrived with crypto.sae_pwd NULL and
 * the SME went out on Open System auth (hostapd: "auth_alg=0 auth_transaction=1
 * ... authentication OK (open system)"), and the assoc that followed was
 * rejected status_code=1 by an MFP-required SAE-only BSS. The raw key therefore
 * comes from the same place this driver's WPA2 raw passphrase comes from.
 *
 * When a future user space DOES send crypto.sae_pwd, that wins (see
 * rf_2a4m1_connect_sae_pick()); the parameter is the fallback, not the only
 * path. Only the length is ever logged.
 */
static char *rf_2a4m1_sae_passphrase;
module_param_named(sae_passphrase, rf_2a4m1_sae_passphrase, charp, 0600);
/* C17: which SAE password-element method the STA uses. 0 = follow the AP's RSNXE H2E bit
 * (the correct behaviour); 1 = pin H2E (Commit status 126), 2 = pin hunt-and-peck (0). Only
 * for an interop arm against an AP whose advertisement we are reading wrong -- the value is
 * echoed in the `connect: sae:` breadcrumb as `pwe my=/ap=` so an arm is auditable.
 */
static int rf_2a4m1_sae_h2e;
module_param_named(sae_h2e, rf_2a4m1_sae_h2e, int, 0644);
MODULE_PARM_DESC(sae_passphrase,
	"WPA3-SAE passphrase for in-driver Dragonfly (used when user space sends no SAE password)");

/*
 * Is this connect an SAE connect? cfg80211 copies NL80211_ATTR_AKM_SUITES
 * straight into crypto.akm_suites[] (nl80211.c: memcpy(settings->akm_suites,
 * data, len)) and wpa_supplicant fills it from its key_mgmt selection
 * (driver_nl80211.c wpa_key_mgmt_to_suites: suites[n++] = RSN_AUTH_KEY_MGMT_SAE).
 * The element is a 4-octet suite selector in network order stuffed into a u32,
 * and its byte order has been both spellings in the field's history, so compare
 * the octets both ways rather than betting on one.
 */
static bool rf_2a4m1_conn_akm_sae(const struct cfg80211_connect_params *conn)
{
	static const u8 sae_be[4] = { 0x00, 0x0f, 0xac, 0x08 };
	static const u8 sae_le[4] = { 0x08, 0xac, 0x0f, 0x00 };
	int i;

	for (i = 0; i < conn->crypto.n_akm_suites; i++) {
		u8 sel[4];

		put_unaligned_le32(conn->crypto.akm_suites[i], sel);
		if (!memcmp(sel, sae_be, 4) || !memcmp(sel, sae_le, 4))
			return true;
	}
	return false;
}

/*
 * Resolve the WPA2 PMK the 4-way handshake needs from the connect request.
 * Returns true and fills pmk[] on success; false for an open network (no PMK).
 */
static bool rf_2a4m1_connect_derive_pmk(const struct cfg80211_connect_params *conn,
					u8 pmk[RF_2A4M1_SME_PMK_LEN])
{
	/*
	 * (1) Raw-passphrase path (module param): derive the PMK in-driver with
	 *     the PBKDF2 primitive -- PMK = PBKDF2-HMAC-SHA1(passphrase,
	 *     SSID, 4096, 32), the IEEE 802.11i WPA2-PSK derivation.  Takes
	 *     precedence when a passphrase + SSID are present.
	 */
	if (rf_2a4m1_psk_passphrase && rf_2a4m1_psk_passphrase[0] &&
	    conn->ssid && conn->ssid_len) {
		rf_2a4m1_pbkdf2_hmac_sha1((const u8 *)rf_2a4m1_psk_passphrase,
					  strlen(rf_2a4m1_psk_passphrase),
					  conn->ssid, conn->ssid_len, 4096,
					  pmk, RF_2A4M1_SME_PMK_LEN);
		return true;
	}
	/*
	 * (2) Standard cfg80211 4-way-offload path: crypto.psk IS the 32-B WPA2
	 *     PMK (user space already ran PBKDF2 over passphrase+SSID).  Use it
	 *     directly.  cfg80211's connect params carry no WPA2 *raw* passphrase
	 *     field (the only passphrase field, crypto.sae_pwd, is WPA3-SAE, which
	 *     derives its PMK via Dragonfly, not PBKDF2), so this pre-derived key
	 *     is the source on the standard path; the module param above is the
	 *     raw-passphrase alternative.  TODO: a private attr/ioctl to
	 *     carry a WPA2 raw passphrase from user space.
	 */
	if (conn->crypto.psk) {
		memcpy(pmk, conn->crypto.psk, RF_2A4M1_SME_PMK_LEN);
		return true;
	}
	return false;			/* open network: no PMK (no 4-way) */
}

/*
 * WPA3-SAE: hand the SME the raw passphrase cfg80211 carried in
 * conn->crypto.sae_pwd and select the SAE AKM, which is what makes the emitted
 * SME take its Dragonfly branch (rf_2a4m1_sme_sae_tx_commit /
 * rf_2a4m1_sme_sae_rx_auth / rf_2a4m1_sme_sae_tx_confirm -- already in the
 * generated closure, dead code until akm says SAE).  This mirrors the core's own
 * sme_set_sae(), which is not in the exposure
 * contract: same fields, same order, and SAE implies MFP so the local policy is
 * REQUIRED.  The password is never logged -- only its length.
 *
 * The 4-way then runs in-driver off the SAE PMK (the SME's own EAPOL machine),
 * and the IGTK arrives in the AP's KDE, so PMF receive on the station does not
 * depend on a user-space .add_key.
 */
static void rf_2a4m1_connect_sae_setup(struct rf_2a4m1_dev *dev,
				       const struct cfg80211_connect_params *conn)
{
	struct rf_2a4m1_sme *s = &dev->sme;
	const u8 *pw;
	size_t pw_len;
	const char *src;
	u8 len;

	if (conn->crypto.sae_pwd && conn->crypto.sae_pwd_len) {
		pw = conn->crypto.sae_pwd;
		pw_len = conn->crypto.sae_pwd_len;
		src = "nl80211 attr";
	} else {
		pw = (const u8 *)rf_2a4m1_sae_passphrase;
		pw_len = strlen(rf_2a4m1_sae_passphrase);
		src = "module param";
	}
	if (!pw_len) {
		dev_warn(dev->dev, "connect: SAE requested but no passphrase available\n");
		return;
	}
	len = pw_len > sizeof(s->sae_pw) ? (u8)sizeof(s->sae_pw) : (u8)pw_len;

	memcpy(s->sae_pw, pw, len);
	s->sae_pw_len = len;
	s->akm = RF_2A4M1_SME_AKM_SAE;
	s->sae_phase = 0;
	s->sae_ok = false;
	s->owe_ok = false;
	s->owe_kp_ok = false;
	rf_2a4m1_sme_set_pmf(s, RF_2A4M1_PMF_MODE_REQUIRED);
	dev_info(dev->dev,
		 "connect: SAE station (akm=sae, pmf=required, pw_len=%u, src=%s)\n",
		 len, src);
}

/* True when an SAE exchange can actually be run: a password from either home. */
static bool rf_2a4m1_connect_sae_pick(const struct cfg80211_connect_params *conn)
{
	if (conn->crypto.sae_pwd && conn->crypto.sae_pwd_len)
		return true;
	return rf_2a4m1_conn_akm_sae(conn) && rf_2a4m1_sae_passphrase &&
	       rf_2a4m1_sae_passphrase[0];
}

/* Adopt the RSNE the supplicant negotiated for the (Re)Assoc-Req, and make the SME's AKM agree with
 * the connect request rather than with whether we happen to hold a passphrase.
 *
 * Two holes, one fix, both measured on air 2026-11-05 (IT-243). (1) The connect request carried the
 * negotiated RSNE in NL80211_ATTR_IE -- wpa_supplicant -dd printed it: `IEs - hexdump(len=47): 30 1a
 * 01 00 00 0f ac 04 01 00 00 0f ac 04 01 00 00 0f ac 08 80 00 ...` beside `* akm=0xfac08` -- and this
 * driver read conn->ie nowhere, so the negotiation was dropped and the SME built its own. (2) The
 * SME's AKM came from s->akm, whose only SAE writer is rf_2a4m1_connect_sae_setup(), and that runs
 * only when the DRIVER can run SAE (an sae_pwd attribute or the sae_passphrase module param); the rig
 * does a bare `insmod`, so s->akm stayed SME_AKM_PSK from sme_init()'s memset. Net effect: a station
 * whose connect said SAE put AKM 00-0F-AC-02 on the air and hostapd refused it --
 * "Invalid WPA key mgmt (0x2) from <sta>" -- after completing SAE with us.
 *
 * Advertising the negotiated AKM needs no passphrase: the supplicant already did Dragonfly. The
 * passphrase stays required for what it actually gates -- the DRIVER performing SAE.
 */
static void rf_2a4m1_adopt_supplicant_rsne(struct rf_2a4m1_dev *dev,
					   const struct cfg80211_connect_params *conn)
{
	const u8 *p = conn->ie;
	size_t left = conn->ie_len;

	while (p && left >= 2) {
		u8 id = p[0], len = p[1];

		if (left < (size_t)2 + len)
			break;                 /* truncated tail: stop, never read past it */
		if (id == 48 /* WLAN_EID_RSN */) {
			struct rf_2a4m1_pmf_rsne_info rinfo;

			rf_2a4m1_sme_set_assoc_rsne(&dev->sme, p, (size_t)2 + len);
			if (rf_2a4m1_pmf_rsne_parse_suites(p, (size_t)2 + len, &rinfo) &&
			    rinfo.has_group_mgmt &&
			    (rinfo.group_mgmt_cipher == RF_2A4M1_PMF_BIP_CMAC128 ||
			     rinfo.group_mgmt_cipher == RF_2A4M1_PMF_BIP_GMAC128 ||
			     rinfo.group_mgmt_cipher == RF_2A4M1_PMF_BIP_GMAC256 ||
			     rinfo.group_mgmt_cipher == RF_2A4M1_PMF_BIP_CMAC256))
				dev->sme.bip_suite = rinfo.group_mgmt_cipher;
			dev_info(dev->dev,
				 "connect: assoc RSNE adopted verbatim from the connect request (%u B)\n",
				 (unsigned)(2 + len));
			return;
		}
		p += 2 + len;
		left -= 2 + len;
	}

	/* No RSNE in the request: fall back to the AKM list the connect carried -- NOT to whether we
	 * hold a passphrase, which is the mistake that made this bug. */
	if (rf_2a4m1_conn_akm_sae(conn)) {
		rf_2a4m1_sme_set_akm(&dev->sme, RF_2A4M1_SME_AKM_SAE);
		dev_info(dev->dev,
			 "connect: assoc AKM = SAE from the connect request akm_suites (no IE handed down; supplicant runs SAE)\n");
	}
}

static int rf_2a4m1_cfg_connect(struct wiphy *wiphy, struct net_device *ndev,
				struct cfg80211_connect_params *conn)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	rf_2a4m1_mac_addr peer;
	u8 pmk[RF_2A4M1_SME_PMK_LEN] = { 0 };
	int ret;
	const u8 *bssid = conn->bssid ? conn->bssid : conn->bssid_hint;
	struct ieee80211_channel *chan =
		conn->channel ? conn->channel : conn->channel_hint;
	struct cfg80211_bss *sel = NULL;
	bool have_pmk;
	bool sae;

	if (dev->state == RF_2A4M1_STATE_REMOVING)
		return -ENODEV;

	/* No poll from an earlier attempt may touch the SME while this one rebuilds it. */
	dev->connect_pending = false;
	cancel_delayed_work_sync(&dev->connect_work);
	rf_2a4m1_scan_stop(dev);	/* a sweep would hop under the handshake */

	/*
	 * Resolve the target BSS.  `iw connect <BSSID>` pins conn->bssid + channel
	 * (both non-NULL -> used directly, the connect path unchanged).  But
	 * wpa_supplicant / NetworkManager driving this FullMAC .connect by SSID
	 * typically pass a bssid_hint + channel_hint (or, for a roam-free network
	 * block, neither) rather than a pinned BSSID -- so fall back to the hint,
	 * then to a lookup of the SSID in the BSS table the scan just populated.
	 * This is what lets a scan feed the normal (SSID-driven) connect path.
	 */
	if (!bssid || !chan) {
		sel = cfg80211_get_bss(wiphy, chan, bssid, conn->ssid,
				       conn->ssid_len, IEEE80211_BSS_TYPE_ESS,
				       IEEE80211_PRIVACY_ANY);
		if (sel) {
			if (!bssid)
				bssid = sel->bssid;
			if (!chan)
				chan = sel->channel;
		}
	}
	if (!bssid) {
		if (sel)
			cfg80211_put_bss(wiphy, sel);
		dev_warn(dev->dev,
			 "connect: no BSSID/hint given and SSID not in scan results\n");
		return -EINVAL;
	}
	memcpy(peer.a, bssid, RF_2A4M1_ETH_ALEN);
	memcpy(dev->connect_bssid, bssid, RF_2A4M1_ETH_ALEN);
	/*
	 * sel can be released now: the BSSID is copied out, and chan is a persistent
	 * wiphy channel pointer (not owned by the bss reference).
	 */
	if (sel)
		cfg80211_put_bss(wiphy, sel);

	/*
	 * Tune the chip to the target BSS's channel BEFORE starting the SME.
	 * Chip init leaves the radio on its default channel, and nothing else in
	 * the connect path programs it -- so without this the STA transmits auth
	 * on the wrong channel, the AP (on another) never hears it, and the
	 * connect just times out with the AP logging nothing at all.
	 */
	if (chan) {
		struct rf_2a4m1_chan_def cd = {
			.band       = RF_2A4M1_HAL_BAND_2G4,
			.center_mhz = chan->center_freq,
			.width_mhz  = 20,
		};
		int cret = dev->hal.ops->set_channel(&dev->hal, &cd);

		if (cret < 0) {
			dev_err(dev->dev, "connect: set_channel %u MHz failed (%d)\n",
				chan->center_freq, cret);
			return cret;
		}
		dev_info(dev->dev, "connect: tuned to %u MHz (channel %d)\n",
			 chan->center_freq, dev->cur_channel);
	}

	/* Derive the real WPA2 PMK from the connect request (replaces the former
	 * zero PMK) so the 4-way computes real, secret PTK/GTK session keys.
	 * SAE is the exception: its PMK is the Dragonfly exchange's own output
	 * (rf_2a4m1_sme_sae_enter_authed copies it out of the SAE session), so a
	 * PBKDF2 PMK must NOT be planted for an SAE connect. */
	sae = rf_2a4m1_connect_sae_pick(conn);
	have_pmk = sae ? false : rf_2a4m1_connect_derive_pmk(conn, pmk);
	if (conn->crypto.sae_pwd && conn->crypto.sae_pwd_len)
		dev_info(dev->dev,
			 "connect: akm=SAE via nl80211 (n_akm_suites=%u, pw_len=%u)\n",
			 conn->crypto.n_akm_suites, conn->crypto.sae_pwd_len);
	else if (rf_2a4m1_conn_akm_sae(conn))
		dev_info(dev->dev,
			 "connect: akm=SAE via akm_suites (n=%u), passphrase from module param\n",
			 conn->crypto.n_akm_suites);

	/*
	 * Initialize the SME with the REAL crypto vtable (rf_2a4m1_sme_crypto_real,
	 * the core's own complete five-slot plug -- the 4-way derives real keys,
	 * and .data_crypt is no longer a NULL slot) seeded with the derived PMK, bind the
	 * kernel USB HAL (which arms the RX ring + enables MAC RX via ops->start),
	 * set the peer, and start the connect state machine (scan->auth->assoc->
	 * 4-way).  The FSM then advances as the AP's frames arrive over the HAL RX
	 * path; the connect_work poll below fires the cfg80211 completion when it
	 * reaches CONNECTED (or times out).
	 *
	 * TODO: reaching CONNECTED requires the chip to actually receive
	 * the AP's auth/assoc/EAPOL frames - i.e. working silicon with the chip
	 * bring-up applied (probe) and a reachable AP.  In sim/compile terms the
	 * poll will time out; the up-call path is wired, not the on-air exchange.
	 */
	/* Bring RX up before taking sme_lock. The SME's hal_start would do it otherwise, and its
	 * failure path waits for rx_work, which takes sme_lock. */
	ret = rf_2a4m1_usb_rx_ensure(dev);
	if (ret) {
		memzero_explicit(pmk, sizeof(pmk));
		return ret;
	}
	rf_2a4m1_ba_hold_flush(dev);
	rf_2a4m1_tx_amsdu_flush(dev, true);

	mutex_lock(&dev->sme_lock);
	dev->sta_linked = false;
	WRITE_ONCE(dev->sta_in_ps, false);
	dev->hw_key_installed = false;
	dev->sta_protected = have_pmk || sae;
	rf_2a4m1_sme_init(&dev->sme, RF_2A4M1_SME_ROLE_STA, &dev->macaddr,
			  pmk, &rf_2a4m1_sme_crypto_real, 0);
	memzero_explicit(pmk, sizeof(pmk));
	/* Select host-offloaded GCMP-128 / GCMP-256 when requested by nl80211. */
	if (conn->crypto.n_ciphers_pairwise > 0) {
		if (conn->crypto.ciphers_pairwise[0] == WLAN_CIPHER_SUITE_GCMP)
			rf_2a4m1_sme_set_pairwise_cipher(&dev->sme,
							 RF_2A4M1_PMF_CIPHER_GCMP128);
		else if (conn->crypto.ciphers_pairwise[0] == WLAN_CIPHER_SUITE_GCMP_256)
			rf_2a4m1_sme_set_pairwise_cipher(&dev->sme,
							 RF_2A4M1_PMF_CIPHER_GCMP256);
	}
	if (conn->crypto.cipher_group == WLAN_CIPHER_SUITE_GCMP)
		dev->sta_group_cipher = RF_2A4M1_PMF_CIPHER_GCMP128;
	else if (conn->crypto.cipher_group == WLAN_CIPHER_SUITE_GCMP_256)
		dev->sta_group_cipher = RF_2A4M1_PMF_CIPHER_GCMP256;
	else
		dev->sta_group_cipher = RF_2A4M1_PMF_CIPHER_CCMP128;
	atomic64_set(&dev->sw_tx_pn, 0);
	/* After sme_init, which clears the whole SME: set before it, sae_h2e had no effect. */
	dev->sme.sae_h2e_mode = (u8)rf_2a4m1_sae_h2e;
	/* 0xffff, not 0: a zero-init made `ap=0` (the AP used hunt-and-peck) unreadable from
	 * `ap=0` (no AP Commit ever reached the store) -- and 0 is a legal status value.
	 */
	dev->sme.dbg_ap_commit_status = 0xffff;
	ret = rf_2a4m1_sme_bind_hal(&dev->sme, &dev->hal);
	if (ret != RF_2A4M1_S8021X_OK) {
		dev_err(dev->dev, "connect: sme_bind_hal failed (%d)\n", ret);
		mutex_unlock(&dev->sme_lock);
		return -EIO;
	}
	rf_2a4m1_sme_set_peer(&dev->sme, &peer);
	rf_2a4m1_sme_set_action_rx(&dev->sme, rf_2a4m1_sme_action_rx_cb, dev);
	rf_2a4m1_sme_set_tx_pn(&dev->sme, rf_2a4m1_sme_tx_pn_cb, dev);
	rf_2a4m1_cqm_reset_link(&dev->cqm);
	if (conn->ie && conn->ie_len >= 2) {
		u8 aies[sizeof(dev->sme.assoc_ies)];
		size_t pos = 0, out_n = 0;
		bool has_mde = false;
		u16 mdid = 0;

		while (pos + 2 <= conn->ie_len) {
			u8 id = conn->ie[pos];
			u8 elen = conn->ie[pos + 1];

			if (pos + 2 + elen > conn->ie_len)
				break;
			if (id == 54 && elen >= 2) {
				mdid = get_unaligned_le16(conn->ie + pos + 2);
				has_mde = true;
			}
			if ((id == 54 || id == 55 || id == 59 || id == 70 ||
			     id == 127) && elen > 0 &&
			    out_n + 2 + elen <= sizeof(aies)) {
				memcpy(aies + out_n, conn->ie + pos, 2 + elen);
				out_n += 2 + elen;
			}
			pos += 2 + elen;
		}
		rf_2a4m1_sme_set_assoc_ies(&dev->sme, aies, out_n);
		if (has_mde) {
			memset(&dev->sme_ft, 0, sizeof(dev->sme_ft));
			rf_2a4m1_sme_ft_attach(&dev->sme, &dev->sme_ft);
			rf_2a4m1_sme_set_ft(&dev->sme, mdid,
					    conn->ssid, conn->ssid_len,
					    dev->connect_bssid, ETH_ALEN);
			dev->ft_mdid = mdid;
		}
	}
	/* AFTER sme_init (which memsets the SME) and BEFORE connect_start arms the state machine:
	 * adopt what the supplicant negotiated. See rf_2a4m1_adopt_supplicant_rsne(). */
	rf_2a4m1_adopt_supplicant_rsne(dev, conn);
	/*
	 * Hand the SME the SSID cfg80211 asked us to join, BEFORE connect_start
	 * arms the state machine -- the Assoc Request's SSID element is built from
	 * s->ssid, and an AP rejects an assoc whose SSID element is not its own.
	 *
	 * The SME has a second way to learn it (rx_bss_announce adopts the SSID of
	 * a beacon heard while SCANNING), and that path is what made this omission
	 * survive: it is a real fallback for a wildcard connect, so the field is not
	 * always empty and the bug is not always visible. It does not cover a
	 * directed connect that reaches auth without having parsed a beacon, which
	 * is what this driver does -- it resolves the BSSID up-front and builds
	 * the BSS for cfg80211 rather than adopting one. Measured on silicon
	 * (§9 IT-224): auth PASSED, assoc came back status=1, and because the AP was
	 * ours its log named the cause -- "Station tried to associate with unknown
	 * SSID ''". Reproduced across two STAs.
	 *
	 * Bounded to MGMT_SSID_MAX by the setter, which drops an over-length SSID
	 * rather than truncating it; conn->ssid_len is already <= 32 from cfg80211.
	 */
	rf_2a4m1_sme_set_ssid(&dev->sme, conn->ssid, (u8)conn->ssid_len);
	/* SAE must be armed before connect_start: the FSM picks its auth branch
	 * from s->akm the first time it transmits, and SAE's Commit needs s->ssid
	 * (the PT is derived over identifier+SSID+password). */
	if (sae)
		rf_2a4m1_connect_sae_setup(dev, conn);
	rf_2a4m1_sme_timers_init(&dev->sme_timers, &dev->sme, rf_2a4m1_sme_sa_query_tick);
	rf_2a4m1_sme_set_time_ms(&dev->sme, rf_2a4m1_plat_time_ms());
	ret = rf_2a4m1_sme_connect_start(&dev->sme);
	if (ret != RF_2A4M1_S8021X_OK) {
		dev_err(dev->dev, "connect: sme_connect_start failed (%d)\n", ret);
		mutex_unlock(&dev->sme_lock);
		return -EIO;
	}
	rf_2a4m1_sme_timers_sync(&dev->sme_timers, rf_2a4m1_plat_time_ms());

	/* dev->connect_bssid was already set from the resolved BSSID above. */
	dev->connect_polls = 0;

	/*
	 * Remember the target's SSID + channel so the completion can publish its
	 * BSS to cfg80211 (cfg80211 matches the BSS on BSSID + SSID), and clear
	 * any beacon captured for a previous connect so the RX worker starts this
	 * one fresh. Do this before arming connect_pending, which gates capture.
	 */
	dev->connect_ssid_len = min_t(size_t, conn->ssid_len,
				      sizeof(dev->connect_ssid));
	if (conn->ssid && dev->connect_ssid_len)
		memcpy(dev->connect_ssid, conn->ssid, dev->connect_ssid_len);
	dev->connect_chan = chan;
	spin_lock(&dev->bss_frame_lock);
	dev->bss_frame_len = 0;
	dev->bss_frame_rssi = -60;	/* placeholder until a target beacon is heard */
	spin_unlock(&dev->bss_frame_lock);

	/* Start the link stats fresh: last connect's signal/rate must not leak
	 * into this one's get_station before a single frame has been heard. */
	spin_lock_bh(&dev->link_lock);
	dev->peer_rssi_valid = false;
	dev->peer_rxrate_valid = false;
	dev->peer_txrate_valid = false;
	spin_unlock_bh(&dev->link_lock);
	dev->connected_jiffies = 0;
	/* C22: a fresh attempt starts with no outstanding SAE frame and with the retransmit row
	 * free to print this attempt's counters. Without the snapshot reset a second attempt that
	 * retransmitted exactly as many times as the first would print nothing at all -- the row
	 * triggers on a CHANGE. */
	dev->sae_retx_deadline = 0;
	dev->connect_last_retx_commit = 0;
	dev->connect_last_retx_confirm = 0;
	dev->connect_last_retx_giveup = 0;

	dev->connect_pending = true;
	mutex_unlock(&dev->sme_lock);
	schedule_delayed_work(&dev->connect_work,
			      msecs_to_jiffies(RF_2A4M1_CONNECT_POLL_MS));

	dev_info(dev->dev, "connect: started SME to %pM (%s; real 4-way crypto; polling for completion)\n",
		 dev->connect_bssid, have_pmk ? "WPA2 PMK derived" : "open/no-PMK");
	return 0;
}

static int rf_2a4m1_cfg_disconnect(struct wiphy *wiphy, struct net_device *ndev,
				   u16 reason_code)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	dev->connect_pending = false;
	dev->sae_retx_deadline = 0;	/* C22: a disconnected STA times nothing */
	/* Sync: a poll still running would report "connected" or load keys after this returns.
	 * The worker takes no wiphy, wdev or rtnl lock, so waiting here is safe. */
	cancel_delayed_work_sync(&dev->connect_work);
	rf_2a4m1_ba_hold_flush(dev);
	mutex_lock(&dev->sme_lock);
	rf_2a4m1_sme_timers_cancel_all(&dev->sme_timers);
	mutex_unlock(&dev->sme_lock);
	/* A scan should not be live during a disconnect (cfg80211 serializes the
	 * two), but abort one defensively so no sweep outlives the link. */
	rf_2a4m1_roc_cancel_all(dev);
	rf_2a4m1_scan_stop(dev);
	/*
	 * The encrypted-data-plane tally: tx_ccmp = frames HW-encrypted + radiated,
	 * rx_protected = Protected data frames received, rx_decrypt_ok =
	 * HW-decrypted-OK (RXINFO.DECRYPT), rx_mic_err = ICV/MIC decrypt failures.
	 * decrypt_ok > 0 proves the RX traffic was HW-decrypted, not software CCMP.
	 */
	dev_info(dev->dev,
		 "hwcrypto counters at disconnect: tx_ccmp=%d rx_protected=%d rx_decrypt_ok=%d rx_mic_err=%d rx_dhcp_reply=%d\n",
		 atomic_read(&dev->tx_data_ccmp),
		 atomic_read(&dev->rx_data_protected),
		 atomic_read(&dev->rx_data_decrypt_ok),
		 atomic_read(&dev->rx_mic_err),
		 atomic_read(&dev->rx_dhcp_reply));
	/* IT-249: the L2 pad census, printed by name. The STRIP always follows the descriptor's
	 * L2PAD flag, as upstream's own mt7601u driver does (dma.c:43-49); what these counters
	 * separate is where the descriptor and the buffer DISAGREE about that flag:
	 *   odd_nozero  the chip asserted L2PAD and the two octets the pad should occupy are
	 *               not the zeros the TX-side mt76_insert_hdr_pad() writes
	 *   odd_align   it asserted L2PAD on a header that was already 4-byte aligned
	 * Both are still stripped -- refusing where the chip says it padded leaves 2 pad octets
	 * in front of the payload and drops the frame, which is how a guard becomes a defect. The
	 * reason this round does not simply trust the flag the way upstream does is that this
	 * firmware sets it on frames whose pad octets are not there: that is what the boot's
	 * census showed, and it is invisible from the stack's counters, so both cases are counted
	 * and the long ones are dumped raw by the per-frame `rxdiag l2pad:` row. */
	dev_info(dev->dev,
		 "rxdiag l2pad verdicts: stripped=%u odd_align=%u odd_nozero=%u refuse_short=%u dumped=%u\n",
		 (unsigned int)atomic_read(&dev->rx_l2pad_removed),
		 (unsigned int)atomic_read(&dev->rx_l2pad_odd_align),
		 (unsigned int)atomic_read(&dev->rx_l2pad_odd_nozero),
		 (unsigned int)atomic_read(&dev->rx_l2pad_refuse_short),
		 (unsigned int)atomic_read(&dev->rx_l2pad_dumped));
	/*
	 * RX STAGE LADDER, in path order, so a collapse between two adjacent
	 * numbers names the stage that loses the frames. Without this the only
	 * available statement is "8 MB was served and 11 packets reached the
	 * netdev", which localises nothing. skb_fail and seg_break are the two
	 * drops that were previously SILENT -- a GFP_ATOMIC allocation failing
	 * under exactly the memory pressure a sustained stream creates, and a
	 * malformed length aborting the walk so the whole remainder of an
	 * aggregated transfer is discarded. Both look like dead air from outside.
	 */
	dev_info(dev->dev,
		 "rx stage ladder: urbs=%d urb_errs=%d segs=%d seg_break=%d skb_fail=%d unwrap_fail=%d rxwi_fail=%d frames=%d mgmt=%d data=%d consumed=%d delivered=%d\n",
		 atomic_read(&dev->rx_urbs),
		 atomic_read(&dev->rx_urb_errs),
		 atomic_read(&dev->rx_segs),
		 atomic_read(&dev->rx_seg_break),
		 atomic_read(&dev->rx_skb_fail),
		 atomic_read(&dev->rx_unwrap_fail),
		 atomic_read(&dev->rx_rxwi_fail),
		 atomic_read(&dev->rx_frames),
		 atomic_read(&dev->rx_type[0]),
		 atomic_read(&dev->rx_type[2]),
		 atomic_read(&dev->rx_netdev_ok),
		 atomic_read(&dev->rx_nd_delivered));
	/*
	 * THE decisive line: per-class TX ACK success read from MT_TX_STAT_FIFO.
	 * ENCRYPTED success>0 => the AP ACKs our HW-encrypted frames (wall is L3);
	 * ENCRYPTED success=0 while CLEARTEXT success>0 => the HW-encrypt is the
	 * bug; BOGUS success must be 0 for the measurement to mean anything.
	 */
	rf_2a4m1_usb_stat_report(dev);
	mutex_lock(&dev->sme_lock);
	dev->sta_linked = false;
	WRITE_ONCE(dev->sta_in_ps, false);
	dev->hw_key_installed = false;
	memzero_explicit(dev->hw_tk, sizeof(dev->hw_tk));
	memzero_explicit(dev->hw_gtk, sizeof(dev->hw_gtk));
	rf_2a4m1_tdls_clear_all(dev);
	rf_2a4m1_tx_amsdu_flush(dev, true);
	spin_lock_bh(&dev->qos_map_lock);
	WRITE_ONCE(dev->qos_map_valid, false);
	spin_unlock_bh(&dev->qos_map_lock);
	spin_lock_bh(&dev->wow_lock);
	memzero_explicit(dev->wow_kek, sizeof(dev->wow_kek));
	memzero_explicit(dev->wow_kck, sizeof(dev->wow_kck));
	memzero_explicit(dev->wow_cfg_buf, sizeof(dev->wow_cfg_buf));
	dev->wow_replay_ctr = 0;
	dev->wow_cfg_len = 0;
	dev->wow_rekey_valid = false;
	spin_unlock_bh(&dev->wow_lock);
	dev->ft_ies_valid = false;
	dev->ft_ies_len = 0;
	dev->ft_mdid = 0;
	memzero_explicit(dev->ft_ies, sizeof(dev->ft_ies));
	memzero_explicit(&dev->sme_ft, sizeof(dev->sme_ft));
	rf_2a4m1_sme_tx_protected_deauth(&dev->sme, reason_code);
	mutex_unlock(&dev->sme_lock);
	cfg80211_disconnected(ndev, reason_code, NULL, 0, true, GFP_KERNEL);
	return 0;
}

static int rf_2a4m1_cfg_add_key(struct wiphy *wiphy, rf_2a4m1_cfg_dev *cdev,
				RF_2A4M1_KEY_LINK_ID_PARAM
				u8 key_index, rf_2a4m1_key_type type,
				const u8 *mac_addr, struct key_params *params)
{
	struct net_device *ndev = rf_2a4m1_cfg_ndev(cdev);
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	struct rf_2a4m1_key k;

	RF_2A4M1_KEY_LINK_ID_UNUSED;
	if (!RF_2A4M1_KEY_TYPE_OK(type))
		return -EOPNOTSUPP;
	if (!params || params->key_len < 0)
		return -EINVAL;
	memset(&k, 0, sizeof(k));
	k.type    = RF_2A4M1_KEY_PAIRWISE(type) ? 1 : 0;
	k.cipher  = params->cipher & 0xff;
	k.key_id  = key_index;
	if (params->key) {
		k.key_len = min_t(int, params->key_len, (int)sizeof(k.material));
		memcpy(k.material, params->key, k.key_len);
	}
	if (mac_addr)
		memcpy(k.peer.a, mac_addr, RF_2A4M1_ETH_ALEN);

	/* STA-mode pairwise key for a non-AP peer = 802.11z TDLS TPK. */
	if (ndev->ieee80211_ptr &&
	    rf_2a4m1_iftype_is_sta(ndev->ieee80211_ptr->iftype) &&
	    RF_2A4M1_KEY_PAIRWISE(type) && mac_addr &&
	    !ether_addr_equal(mac_addr, dev->connect_bssid) &&
	    params->cipher == WLAN_CIPHER_SUITE_CCMP &&
	    params->key && params->key_len == 16) {
		int ti, free_i = -1;

		spin_lock_bh(&dev->tdls_lock);
		for (ti = 0; ti < RF_2A4M1_TDLS_MAX_PEERS; ti++) {
			if (dev->tdls_peers[ti].used &&
			    ether_addr_equal(dev->tdls_peers[ti].mac, mac_addr)) {
				free_i = ti;
				break;
			}
			if (!dev->tdls_peers[ti].used && free_i < 0)
				free_i = ti;
		}
		/* The same key again keeps its packet numbers: restarting them repeats nonces. */
		if (free_i >= 0 &&
		    !(dev->tdls_peers[free_i].used && dev->tdls_peers[free_i].tpk_valid &&
		      !crypto_memneq(dev->tdls_peers[free_i].tpk, params->key, 16))) {
			dev->tdls_peers[free_i].used = true;
			ether_addr_copy(dev->tdls_peers[free_i].mac, mac_addr);
			memcpy(dev->tdls_peers[free_i].tpk, params->key, 16);
			dev->tdls_peers[free_i].tpk_valid = true;
			dev->tdls_peers[free_i].tx_pn = 0;
			memset(&dev->tdls_peers[free_i].rx_replay, 0,
			       sizeof(dev->tdls_peers[free_i].rx_replay));
		}
		spin_unlock_bh(&dev->tdls_lock);
		memzero_explicit(&k, sizeof(k));
		return free_i >= 0 ? 0 : -ENOSPC;
	}

	/* Downward face: program the key through the kernel USB HAL. */
	if (ndev->ieee80211_ptr &&
	    rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype))
		rf_2a4m1_ap_keyop_reset(dev);
	if (dev->hal.ops && dev->hal.ops->set_key) {
		int ret = dev->hal.ops->set_key(&dev->hal, key_index, &k);

		memzero_explicit(&k, sizeof(k));
		if (ndev->ieee80211_ptr &&
		    rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype))
			rf_2a4m1_ap_keyop_log(dev, "add_key", key_index);
		return ret;
	}
	memzero_explicit(&k, sizeof(k));
	if (ndev->ieee80211_ptr &&
	    rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype))
		rf_2a4m1_ap_keyop_log(dev, "add_key", key_index);
	return 0;
}

static int rf_2a4m1_cfg_get_key(struct wiphy *wiphy, rf_2a4m1_cfg_dev *cdev,
				RF_2A4M1_KEY_LINK_ID_PARAM
				u8 key_index, rf_2a4m1_key_type type,
				const u8 *mac_addr, void *cookie,
				void (*callback)(void *cookie,
						 struct key_params *params))
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	struct key_params params;
	u8 seq[6];
	u64 ipn;
	int i;

	RF_2A4M1_KEY_LINK_ID_UNUSED;
	(void)cdev;
	(void)mac_addr;
	if (!callback)
		return -EINVAL;
	if (!RF_2A4M1_KEY_TYPE_OK(type) || RF_2A4M1_KEY_PAIRWISE(type))
		return -ENOENT;
	if ((key_index == 4 || key_index == 5) && dev->ap_igtk_valid[key_index - 4])
		ipn = READ_ONCE(dev->ap_igtk_ipn);
	else if (dev->ap_gtk_valid && dev->ap_gtk_id == key_index &&
		 (dev->ap_gtk_cipher == RF_2A4M1_PMF_CIPHER_GCMP128 ||
		  dev->ap_gtk_cipher == RF_2A4M1_PMF_CIPHER_GCMP256))
		ipn = READ_ONCE(dev->ap_gtk_tx_pn);	/* with CCMP the chip counts */
	else
		return -ENOENT;
	memset(&params, 0, sizeof(params));
	for (i = 0; i < 6; i++)
		seq[i] = (u8)(ipn >> (8 * i));
	params.seq = seq;
	params.seq_len = sizeof(seq);
	callback(cookie, &params);
	return 0;
}

static int rf_2a4m1_cfg_del_key(struct wiphy *wiphy, rf_2a4m1_cfg_dev *cdev,
				RF_2A4M1_KEY_LINK_ID_PARAM
				u8 key_index, rf_2a4m1_key_type type,
				const u8 *mac_addr)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	struct rf_2a4m1_key k;

	RF_2A4M1_KEY_LINK_ID_UNUSED;
	if (!RF_2A4M1_KEY_TYPE_OK(type))
		return -EOPNOTSUPP;
	memset(&k, 0, sizeof(k));	/* cipher 0 = clear the slot */
	k.type = RF_2A4M1_KEY_PAIRWISE(type) ? 1 : 0;
	k.key_id = key_index;
	if (mac_addr) {
		int ti;

		spin_lock_bh(&dev->tdls_lock);
		for (ti = 0; ti < RF_2A4M1_TDLS_MAX_PEERS; ti++) {
			if (dev->tdls_peers[ti].used &&
			    ether_addr_equal(dev->tdls_peers[ti].mac, mac_addr)) {
				memzero_explicit(dev->tdls_peers[ti].tpk, 16);
				dev->tdls_peers[ti].tpk_valid = false;
				dev->tdls_peers[ti].tx_pn = 0;
				break;
			}
		}
		spin_unlock_bh(&dev->tdls_lock);
		memcpy(k.peer.a, mac_addr, RF_2A4M1_ETH_ALEN);
	}
	if (dev->hal.ops && dev->hal.ops->set_key)
		return dev->hal.ops->set_key(&dev->hal, key_index, &k);
	return 0;
}

static int rf_2a4m1_cfg_set_default_key(struct wiphy *wiphy,
					struct net_device *ndev,
					RF_2A4M1_KEY_LINK_ID_PARAM
					u8 key_index, bool unicast,
					bool multicast)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	RF_2A4M1_KEY_LINK_ID_UNUSED;
	(void)unicast;
	(void)multicast;
	/* This silicon has one default-key slot. The call writes no register.
	 * The line still names the group WCID TX key id after the call. */
	if (ndev->ieee80211_ptr &&
	    rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype)) {
		rf_2a4m1_ap_keyop_reset(dev);
		rf_2a4m1_ap_keyop_log(dev, "set_default_key", key_index);
	}
	return 0;
}

static int rf_2a4m1_cfg_set_default_mgmt_key(struct wiphy *wiphy,
					     rf_2a4m1_cfg_dev *cdev,
					     RF_2A4M1_KEY_LINK_ID_PARAM
					     u8 key_index)
{
	struct net_device *ndev = rf_2a4m1_cfg_ndev(cdev);
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	int ret;

	RF_2A4M1_KEY_LINK_ID_UNUSED;
	rf_2a4m1_ap_keyop_reset(dev);
	ret = rf_2a4m1_ap_set_default_mgmt_key(dev, key_index);
	if (ndev->ieee80211_ptr &&
	    rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype))
		rf_2a4m1_ap_keyop_log(dev, "set_default_mgmt_key", key_index);
	return ret;
}

static int rf_2a4m1_cfg_change_iface(struct wiphy *wiphy,
				     struct net_device *ndev,
				     enum nl80211_iftype type,
				     struct vif_params *params)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);

	if (ndev == dev->aux_mon_ndev)
		return (type == NL80211_IFTYPE_MONITOR) ? 0 : -EOPNOTSUPP;
	if (type == NL80211_IFTYPE_MONITOR && dev->aux_mon_ndev)
		return -EBUSY;
	if (type != NL80211_IFTYPE_STATION &&
	    type != NL80211_IFTYPE_AP &&
	    type != NL80211_IFTYPE_MONITOR &&
	    type != NL80211_IFTYPE_ADHOC &&
	    type != NL80211_IFTYPE_MESH_POINT &&
	    type != NL80211_IFTYPE_P2P_CLIENT &&
	    type != NL80211_IFTYPE_P2P_GO)
		return -EOPNOTSUPP;
	if (params && params->use_4addr > 0 && !rf_2a4m1_iftype_is_sta(type))
		return -EOPNOTSUPP;
	rf_2a4m1_roc_cancel_all(dev);
	if (type != NL80211_IFTYPE_ADHOC)
		rf_2a4m1_ibss_stop(dev);
	if (type != NL80211_IFTYPE_MESH_POINT)
		rf_2a4m1_mesh_stop(dev);
	ndev->ieee80211_ptr->iftype = type;
	if (params && params->use_4addr >= 0)
		dev->wdev.use_4addr = (params->use_4addr != 0);
	else if (!rf_2a4m1_iftype_is_sta(type))
		dev->wdev.use_4addr = false;
	ndev->type = (type == NL80211_IFTYPE_MONITOR) ?
		ARPHRD_IEEE80211_RADIOTAP : ARPHRD_ETHER;
	rf_2a4m1_apply_rx_filter(dev, type == NL80211_IFTYPE_MONITOR ||
				      READ_ONCE(dev->aux_mon_up));
	return 0;
}

static int rf_2a4m1_aux_mon_open(struct net_device *ndev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);
	int ret;

	if (!dev || dev->state == RF_2A4M1_STATE_REMOVING)
		return -ENODEV;
	ret = rf_2a4m1_usb_rx_ensure(dev);
	if (ret)
		return ret;
	spin_lock_bh(&dev->aux_mon_lock);
	WRITE_ONCE(dev->aux_mon_up, true);
	if (dev->mvif_mon_id >= 0)
		rf_2a4m1_multivif_set_active(&dev->mvif, (u8)dev->mvif_mon_id, true);
	spin_unlock_bh(&dev->aux_mon_lock);
	rf_2a4m1_apply_rx_filter(dev, true);
	netif_carrier_on(ndev);
	netif_start_queue(ndev);
	return 0;
}

static int rf_2a4m1_aux_mon_stop(struct net_device *ndev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);

	netif_stop_queue(ndev);
	netif_carrier_off(ndev);
	if (!dev)
		return 0;
	spin_lock_bh(&dev->aux_mon_lock);
	WRITE_ONCE(dev->aux_mon_up, false);
	if (dev->mvif_mon_id >= 0)
		rf_2a4m1_multivif_set_active(&dev->mvif, (u8)dev->mvif_mon_id, false);
	spin_unlock_bh(&dev->aux_mon_lock);
	rf_2a4m1_apply_rx_filter(dev, dev->wdev.iftype == NL80211_IFTYPE_MONITOR);
	return 0;
}

static netdev_tx_t rf_2a4m1_aux_mon_xmit(struct sk_buff *skb,
					 struct net_device *ndev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);

	if (dev && dev->hw_inited && !READ_ONCE(dev->suspended) &&
	    dev->state != RF_2A4M1_STATE_REMOVING &&
	    skb_linearize(skb) == 0 &&
	    rf_2a4m1_usb_monitor_tx(dev, skb->data, skb->len) == 0) {
		ndev->stats.tx_packets++;
		ndev->stats.tx_bytes += skb->len;
	} else {
		ndev->stats.tx_dropped++;
	}
	dev_kfree_skb(skb);
	return NETDEV_TX_OK;
}

static const struct net_device_ops rf_2a4m1_aux_mon_netdev_ops = {
	.ndo_open	= rf_2a4m1_aux_mon_open,
	.ndo_stop	= rf_2a4m1_aux_mon_stop,
	.ndo_start_xmit	= rf_2a4m1_aux_mon_xmit,
};

static struct wireless_dev *rf_2a4m1_cfg_add_iface(struct wiphy *wiphy,
						   const char *name,
						   unsigned char name_assign_type,
						   enum nl80211_iftype type,
						   struct vif_params *params)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	struct rf_2a4m1_aux_priv *priv;
	struct net_device *ndev;
	int ret, vid;

	(void)params;
	if (!dev || dev->state == RF_2A4M1_STATE_REMOVING)
		return ERR_PTR(-ENODEV);
	if (type != NL80211_IFTYPE_MONITOR)
		return ERR_PTR(-EOPNOTSUPP);
	if (dev->aux_mon_ndev || dev->wdev.iftype == NL80211_IFTYPE_MONITOR)
		return ERR_PTR(-EBUSY);

	ndev = alloc_netdev(sizeof(*priv), name, name_assign_type, ether_setup);
	if (!ndev)
		return ERR_PTR(-ENOMEM);

	priv = rf_2a4m1_aux_from_ndev(ndev);
	priv->dev = dev;
	ndev->needs_free_netdev = true;
	ndev->type = ARPHRD_IEEE80211_RADIOTAP;
	ndev->netdev_ops = &rf_2a4m1_aux_mon_netdev_ops;
	SET_NETDEV_DEV(ndev, wiphy_dev(wiphy));
	eth_hw_addr_set(ndev, dev->macaddr.a);

	priv->wdev.wiphy = wiphy;
	priv->wdev.netdev = ndev;
	priv->wdev.iftype = NL80211_IFTYPE_MONITOR;
	ndev->ieee80211_ptr = &priv->wdev;

	ret = cfg80211_register_netdevice(ndev);
	if (ret) {
		free_netdev(ndev);
		return ERR_PTR(ret);
	}

	spin_lock_bh(&dev->aux_mon_lock);
	dev->aux_mon_ndev = ndev;
	WRITE_ONCE(dev->aux_mon_up, false);
	vid = rf_2a4m1_multivif_add(&dev->mvif, RF_2A4M1_VIF_TYPE_MONITOR,
				    &dev->macaddr, dev->cur_channel ? dev->cur_channel : 1,
				    dev->cur_bw ? dev->cur_bw : 20, 0);
	dev->mvif_mon_id = vid;
	if (vid >= 0)
		rf_2a4m1_multivif_set_active(&dev->mvif, (u8)vid, false);
	spin_unlock_bh(&dev->aux_mon_lock);

	return &priv->wdev;
}

static int rf_2a4m1_cfg_del_iface(struct wiphy *wiphy,
				  struct wireless_dev *wdev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	struct net_device *ndev;

	if (!dev || !wdev || !wdev->netdev || wdev->netdev != dev->aux_mon_ndev)
		return -EINVAL;

	spin_lock_bh(&dev->aux_mon_lock);
	WRITE_ONCE(dev->aux_mon_up, false);
	ndev = dev->aux_mon_ndev;
	dev->aux_mon_ndev = NULL;
	if (dev->mvif_mon_id >= 0) {
		rf_2a4m1_multivif_del(&dev->mvif, (u8)dev->mvif_mon_id);
		dev->mvif_mon_id = -1;
	}
	spin_unlock_bh(&dev->aux_mon_lock);

	if (ndev)
		cfg80211_unregister_netdevice(ndev);
	rf_2a4m1_apply_rx_filter(dev, dev->wdev.iftype == NL80211_IFTYPE_MONITOR);
	return 0;
}

static int rf_2a4m1_cfg_set_monitor_channel(struct wiphy *wiphy,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 12, 101)
					    struct net_device *ndev,
#endif
					    struct cfg80211_chan_def *chandef)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 12, 101)
	struct net_device *ndev = dev->aux_mon_ndev ? dev->aux_mon_ndev : dev->ndev;
#endif
	int ch;

	if (!chandef || !chandef->chan)
		return -EINVAL;
	if (chandef->chan->band != NL80211_BAND_2GHZ)
		return -EINVAL;
	if (!ndev || !ndev->ieee80211_ptr ||
	    ndev->ieee80211_ptr->iftype != NL80211_IFTYPE_MONITOR)
		return -EOPNOTSUPP;
	if (ndev == dev->aux_mon_ndev &&
	    (dev->sta_linked || dev->ap_up ||
	     dev->ibss.state != 0 || dev->mesh_joined))
		return -EBUSY;
	if (!dev->hw_inited || !dev->ee.valid)
		return -ENODEV;
	ch = ieee80211_frequency_to_channel(chandef->chan->center_freq);
	return rf_2a4m1_do_set_channel_bw(dev, ch,
					  chandef->width == NL80211_CHAN_WIDTH_40 ? 40 : 20,
					  chandef->center_freq1 < chandef->chan->center_freq);
}

/*
 * Fill a cfg80211 rate_info from the MT7601U's per-frame PHY / MCS / BW / SGI.
 * For an HT frame cfg80211 computes the bitrate from the MCS itself; for a
 * legacy frame the RXWI/TX-status carries a hardware rate index, mapped here to
 * the 802.11b/g rate (units of 100 kbps) exactly as the mainline mt7601u driver
 * decodes it (mt76_mac_process_rate).  1T1R silicon, so a single spatial stream.
 */
static void rf_2a4m1_fill_rate(struct rate_info *ri, u8 hal_phy, u16 mcs,
			       u16 bw_mhz, bool sgi)
{
	/* mt76 rate-index -> rate*100kbps for the 2.4 GHz legacy tables. */
	static const u16 ofdm_rate[8] = { 60, 90, 120, 180, 240, 360, 480, 540 };
	static const u16 cck_rate[4]  = { 10, 20, 55, 110 };

	memset(ri, 0, sizeof(*ri));

	switch (hal_phy) {
	case RF_2A4M1_HAL_PHY_HT:
		ri->flags = RATE_INFO_FLAGS_MCS;
		ri->mcs   = (u8)(mcs & 0x7);	/* 1T1R MT7601U: MCS 0..7 */
		ri->bw    = (bw_mhz == 40) ? RATE_INFO_BW_40 : RATE_INFO_BW_20;
		if (sgi)
			ri->flags |= RATE_INFO_FLAGS_SHORT_GI;
		break;
	case RF_2A4M1_HAL_PHY_OFDM:
		ri->bw     = RATE_INFO_BW_20;
		ri->legacy = ofdm_rate[mcs & 0x7];
		break;
	case RF_2A4M1_HAL_PHY_CCK:
	default: {
		u16 idx = mcs;

		if (idx >= 8)		/* high bit flags short preamble */
			idx -= 8;
		if (idx >= 4)
			idx = 0;
		ri->bw     = RATE_INFO_BW_20;
		ri->legacy = cck_rate[idx];
		break;
	}
	}
}

/*
 * Populate a station_info for the connected AP from what the RX path + the
 * TX-status FIFO actually measured this link.  Sets the `filled` mask bit for a
 * field ONLY when a real value backs it -- an unpopulated field stays 0 with its
 * bit clear (no fabricated signal / rate).
 */
static void rf_2a4m1_fill_station(struct rf_2a4m1_dev *dev,
				  struct station_info *sinfo)
{
	bool rssi_valid, rxrate_valid, txrate_valid;
	u16 rx_mcs, rx_bw, tx_word;
	u8 rx_phy;
	bool rx_sgi;
	s8 rssi;

	sinfo->filled = 0;

	/* netdev already counts the bridged data plane -- report it verbatim. */
	sinfo->tx_bytes   = dev->ndev->stats.tx_bytes;
	sinfo->rx_bytes   = dev->ndev->stats.rx_bytes;
	sinfo->tx_packets = dev->ndev->stats.tx_packets;
	sinfo->rx_packets = dev->ndev->stats.rx_packets;
	sinfo->filled |= BIT_ULL(NL80211_STA_INFO_TX_BYTES64) |
			 BIT_ULL(NL80211_STA_INFO_RX_BYTES64) |
			 BIT_ULL(NL80211_STA_INFO_TX_PACKETS) |
			 BIT_ULL(NL80211_STA_INFO_RX_PACKETS);

	if (dev->connected_jiffies) {
		sinfo->connected_time =
			(u32)((jiffies - dev->connected_jiffies) / HZ);
		sinfo->filled |= BIT_ULL(NL80211_STA_INFO_CONNECTED_TIME);
	}

	spin_lock_bh(&dev->link_lock);
	rssi_valid   = dev->peer_rssi_valid;
	rssi         = dev->peer_rssi;
	rxrate_valid = dev->peer_rxrate_valid;
	rx_mcs       = dev->peer_rx_mcs;
	rx_phy       = dev->peer_rx_phy_mode;
	rx_bw        = dev->peer_rx_bw_mhz;
	rx_sgi       = dev->peer_rx_sgi;
	txrate_valid = dev->peer_txrate_valid;
	tx_word      = dev->peer_tx_rate_word;
	spin_unlock_bh(&dev->link_lock);

	if (rssi_valid) {
		sinfo->signal = rssi;
		sinfo->filled |= BIT_ULL(NL80211_STA_INFO_SIGNAL);
	}

	if (rxrate_valid) {
		rf_2a4m1_fill_rate(&sinfo->rxrate, rx_phy, rx_mcs, rx_bw, rx_sgi);
		sinfo->filled |= BIT_ULL(NL80211_STA_INFO_RX_BITRATE);
	}

	if (txrate_valid) {
		u8 mtphy = (tx_word & MT_RATE_PHY_MASK) >>
			   MT_RATE_PHY_SHIFT;
		u8 hal_phy = (mtphy == MT_PHY_TYPE_CCK)  ? RF_2A4M1_HAL_PHY_CCK :
			     (mtphy == MT_PHY_TYPE_OFDM) ? RF_2A4M1_HAL_PHY_OFDM :
								    RF_2A4M1_HAL_PHY_HT;

		rf_2a4m1_fill_rate(&sinfo->txrate, hal_phy,
				   tx_word & MT_RATE_MCS_MASK,
				   (tx_word & MT_RATE_BW_40) ? 40 : 20,
				   (tx_word & MT_RATE_SGI) != 0);
		sinfo->filled |= BIT_ULL(NL80211_STA_INFO_TX_BITRATE);
	}
}

/* True once the managed-STA link to the AP is up (a peer exists to report). */
static bool rf_2a4m1_link_up(struct rf_2a4m1_dev *dev)
{
	return dev->sme.state == RF_2A4M1_SME_CONNECTED || dev->sme.connected;
}

static int rf_2a4m1_ap_fill_sta(struct rf_2a4m1_dev *dev, int idx,
			       struct station_info *sinfo)
{
	unsigned long last = READ_ONCE(dev->ap_sta_last_rx[idx]);
	unsigned long assoc = READ_ONCE(dev->ap_sta_assoc_jif[idx]);

	sinfo->filled = 0;
	sinfo->inactive_time = jiffies_to_msecs(jiffies - last);
	sinfo->filled |= BIT_ULL(NL80211_STA_INFO_INACTIVE_TIME);
	if (assoc) {
		sinfo->connected_time =
			jiffies_to_msecs(jiffies - assoc) / 1000u;
		sinfo->filled |= BIT_ULL(NL80211_STA_INFO_CONNECTED_TIME);
	}
	if (idx >= 0 && idx < RF_2A4M1_AIRTIME_MAX_STAS) {
		u64 tx_us = 0, rx_us = 0;
		u64 rx_pkts, rx_bytes, tx_pkts, tx_bytes;
		u16 wt = 0;
		s8 rssi;
		bool rssi_ok, rxr_ok, txr_ok, rx_sgi, tx_sgi;
		u8 rx_phy, rx_mcs, rx_bw, tx_phy, tx_mcs, tx_bw;
		int ac;

		spin_lock_bh(&dev->ap_airtime_lock);
		if (dev->ap_airtime.stas[idx].in_use) {
			wt = dev->ap_airtime.stas[idx].weight;
			for (ac = 0; ac < RF_2A4M1_AIRTIME_NUM_AC; ac++) {
				tx_us += dev->ap_airtime.stas[idx].tx_airtime_us[ac];
				rx_us += dev->ap_airtime.stas[idx].rx_airtime_us[ac];
			}
		}
		rssi_ok = dev->ap_sta_rssi_valid[idx];
		rssi = dev->ap_sta_rssi[idx];
		rx_pkts = dev->ap_sta_rx_packets[idx];
		rx_bytes = dev->ap_sta_rx_bytes[idx];
		tx_pkts = dev->ap_sta_tx_packets[idx];
		tx_bytes = dev->ap_sta_tx_bytes[idx];
		rxr_ok = dev->ap_sta_rxrate_valid[idx];
		rx_phy = dev->ap_sta_rx_phy[idx];
		rx_mcs = dev->ap_sta_rx_mcs[idx];
		rx_bw = dev->ap_sta_rx_bw[idx];
		rx_sgi = dev->ap_sta_rx_sgi[idx];
		txr_ok = dev->ap_sta_txrate_valid[idx];
		tx_phy = dev->ap_sta_tx_phy[idx];
		tx_mcs = dev->ap_sta_tx_mcs[idx];
		tx_bw = dev->ap_sta_tx_bw[idx];
		tx_sgi = dev->ap_sta_tx_sgi[idx];
		spin_unlock_bh(&dev->ap_airtime_lock);

		sinfo->rx_packets = (u32)rx_pkts;
		sinfo->rx_bytes = rx_bytes;
		sinfo->tx_packets = (u32)tx_pkts;
		sinfo->tx_bytes = tx_bytes;
		sinfo->filled |= BIT_ULL(NL80211_STA_INFO_RX_PACKETS) |
				 BIT_ULL(NL80211_STA_INFO_RX_BYTES64) |
				 BIT_ULL(NL80211_STA_INFO_TX_PACKETS) |
				 BIT_ULL(NL80211_STA_INFO_TX_BYTES64);
		if (rssi_ok) {
			sinfo->signal = rssi;
			sinfo->filled |= BIT_ULL(NL80211_STA_INFO_SIGNAL);
		}
		if (rxr_ok) {
			rf_2a4m1_fill_rate(&sinfo->rxrate, rx_phy, rx_mcs,
					   rx_bw, rx_sgi);
			sinfo->filled |= BIT_ULL(NL80211_STA_INFO_RX_BITRATE);
		}
		if (txr_ok) {
			rf_2a4m1_fill_rate(&sinfo->txrate, tx_phy, tx_mcs,
					   tx_bw, tx_sgi);
			sinfo->filled |= BIT_ULL(NL80211_STA_INFO_TX_BITRATE);
		}
		if (wt) {
			sinfo->airtime_weight = wt;
			sinfo->filled |= BIT_ULL(NL80211_STA_INFO_AIRTIME_WEIGHT);
			sinfo->tx_duration = tx_us;
			sinfo->filled |= BIT_ULL(NL80211_STA_INFO_TX_DURATION);
			sinfo->rx_duration = rx_us;
			sinfo->filled |= BIT_ULL(NL80211_STA_INFO_RX_DURATION);
		}
	}
	return 0;
}

static int rf_2a4m1_ap_find_sta(struct rf_2a4m1_dev *dev, const u8 *mac)
{
	int i;

	if (!mac)
		return -1;
	for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++) {
		if (dev->ap_sta_used[i] &&
		    ether_addr_equal(dev->ap_sta_addr[i], mac))
			return i;
	}
	return -1;
}

static int rf_2a4m1_mesh_fill_sta(const struct rf_2a4m1_mesh_peer *p,
				  struct station_info *sinfo)
{
	u8 plink = NL80211_PLINK_LISTEN;

	switch (p->state) {
	case RF_2A4M1_MESH_MPM_OPN_SNT:  plink = NL80211_PLINK_OPN_SNT; break;
	case RF_2A4M1_MESH_MPM_OPN_RCVD: plink = NL80211_PLINK_OPN_RCVD; break;
	case RF_2A4M1_MESH_MPM_CNF_RCVD: plink = NL80211_PLINK_CNF_RCVD; break;
	case RF_2A4M1_MESH_MPM_ESTAB:    plink = NL80211_PLINK_ESTAB; break;
	case RF_2A4M1_MESH_MPM_HOLDING:  plink = NL80211_PLINK_HOLDING; break;
	default:                         plink = NL80211_PLINK_LISTEN; break;
	}
	sinfo->filled = BIT_ULL(NL80211_STA_INFO_PLINK_STATE) |
			BIT_ULL(NL80211_STA_INFO_LLID);
	sinfo->plink_state = plink;
	sinfo->llid = p->local_link_id;
	if (p->have_peer_link_id) {
		sinfo->plid = p->peer_link_id;
		sinfo->filled |= BIT_ULL(NL80211_STA_INFO_PLID);
	}
	return 0;
}

static int rf_2a4m1_cfg_get_station(struct wiphy *wiphy,
				    rf_2a4m1_cfg_dev *cdev,
				    const u8 *mac,
				    struct station_info *sinfo)
{
	struct net_device *ndev = rf_2a4m1_cfg_ndev(cdev);
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	int idx;

	if (ndev && ndev->ieee80211_ptr &&
	    ndev->ieee80211_ptr->iftype == NL80211_IFTYPE_MESH_POINT) {
		int i, ret = -ENOENT;

		mutex_lock(&dev->mesh_lock);
		for (i = 0; i < RF_2A4M1_MESH_MAX_PEERS; i++) {
			if (dev->mesh_peer_used[i] &&
			    ether_addr_equal(dev->mesh_peers[i].peer.a, mac)) {
				ret = rf_2a4m1_mesh_fill_sta(&dev->mesh_peers[i],
							     sinfo);
				break;
			}
		}
		mutex_unlock(&dev->mesh_lock);
		return ret;
	}

	/*
	 * AP mode used to fall through to the managed-STA lookup and return
	 * -ENOENT. hostapd treats that as a lost driver entry and
	 * disassociates the station for inactivity.
	 */
	if (ndev && ndev->ieee80211_ptr &&
	    rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype)) {
		idx = rf_2a4m1_ap_find_sta(dev, mac);
		if (idx < 0)
			return -ENOENT;
		return rf_2a4m1_ap_fill_sta(dev, idx, sinfo);
	}

	/* The only station on a managed-STA interface is the AP. */
	if (!rf_2a4m1_link_up(dev) ||
	    !ether_addr_equal(mac, dev->connect_bssid))
		return -ENOENT;

	rf_2a4m1_fill_station(dev, sinfo);
	return 0;
}

/*
 * A cfg80211 FullMAC driver gets no mac80211 default, so `iw station dump` needs
 * this op explicitly -- without it the dump returns EOPNOTSUPP.  A managed STA
 * has exactly one station (the AP), reported at index 0.
 */
static int rf_2a4m1_cfg_dump_station(struct wiphy *wiphy,
				     rf_2a4m1_cfg_dev *cdev, int idx,
				     u8 *mac, struct station_info *sinfo)
{
	struct net_device *ndev = rf_2a4m1_cfg_ndev(cdev);
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	int i, n = 0;

	if (ndev && ndev->ieee80211_ptr &&
	    ndev->ieee80211_ptr->iftype == NL80211_IFTYPE_MESH_POINT) {
		int ret = -ENOENT;

		mutex_lock(&dev->mesh_lock);
		for (i = 0; i < RF_2A4M1_MESH_MAX_PEERS; i++) {
			if (!dev->mesh_peer_used[i])
				continue;
			if (n == idx) {
				ether_addr_copy(mac, dev->mesh_peers[i].peer.a);
				ret = rf_2a4m1_mesh_fill_sta(&dev->mesh_peers[i],
							     sinfo);
				break;
			}
			n++;
		}
		mutex_unlock(&dev->mesh_lock);
		return ret;
	}

	if (ndev && ndev->ieee80211_ptr &&
	    rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype)) {
		for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++) {
			if (!dev->ap_sta_used[i])
				continue;
			if (n == idx) {
				ether_addr_copy(mac, dev->ap_sta_addr[i]);
				return rf_2a4m1_ap_fill_sta(dev, i, sinfo);
			}
			n++;
		}
		return -ENOENT;
	}

	if (idx != 0 || !rf_2a4m1_link_up(dev))
		return -ENOENT;

	ether_addr_copy(mac, dev->connect_bssid);
	rf_2a4m1_fill_station(dev, sinfo);
	return 0;
}

static int rf_2a4m1_cfg_start_ap(struct wiphy *wiphy, struct net_device *ndev,
				 struct cfg80211_ap_settings *settings)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);

	(void)wiphy;
	if (!ndev->ieee80211_ptr ||
	    !rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype))
		return -EOPNOTSUPP;
	rf_2a4m1_scan_stop(dev);	/* a sweep would leave the AP on its last channel */
	return rf_2a4m1_ap_start(dev, ndev, settings);
}

static int rf_2a4m1_cfg_change_beacon(struct wiphy *wiphy,
				      struct net_device *ndev,
				      rf_2a4m1_ap_update *info)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);

	(void)wiphy;
	if (!info)
		return -EINVAL;
	return rf_2a4m1_ap_change_beacon(dev, rf_2a4m1_ap_update_beacon(info));
}

static int rf_2a4m1_cfg_channel_switch(struct wiphy *wiphy,
				       struct net_device *ndev,
				       struct cfg80211_csa_settings *params)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);
	int ch, ret;

	(void)wiphy;
	if (!dev || !params || !params->chandef.chan)
		return -EINVAL;
	if (!dev->ap_up)
		return -EOPNOTSUPP;
	if (params->chandef.chan->band != NL80211_BAND_2GHZ)
		return -EINVAL;
	ch = ieee80211_frequency_to_channel(params->chandef.chan->center_freq);
	if (ch < 1 || ch > 14)
		return -EINVAL;
	ret = rf_2a4m1_do_set_channel_bw(dev, ch,
					 params->chandef.width == NL80211_CHAN_WIDTH_40 ? 40 : 20,
					 params->chandef.center_freq1 < params->chandef.chan->center_freq);
	if (ret)
		return ret;
	ret = rf_2a4m1_ap_change_beacon(dev, &params->beacon_after);
	if (ret)
		return ret;
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 3, 0) && LINUX_VERSION_CODE < KERNEL_VERSION(6, 9, 0)
	cfg80211_ch_switch_notify(ndev, &params->chandef, 0, 0);
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(5, 19, 0)
	cfg80211_ch_switch_notify(ndev, &params->chandef, 0);
#else
	cfg80211_ch_switch_notify(ndev, &params->chandef);
#endif
	return 0;
}

static int rf_2a4m1_cfg_set_wiphy_params(struct wiphy *wiphy,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 17, 0)
					 int radio_idx,
#endif
					 u32 changed)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 17, 0)
	(void)radio_idx;
#endif
	if (!dev)
		return -EINVAL;
	if ((changed & WIPHY_PARAM_FRAG_THRESHOLD) &&
	    wiphy->frag_threshold != (u32)-1 &&
	    wiphy->frag_threshold < 2346u)
		return -EOPNOTSUPP;
	if (changed & WIPHY_PARAM_RTS_THRESHOLD) {
		dev->rts_threshold = wiphy->rts_threshold;
		rf_2a4m1_usb_apply_rts_threshold(dev, dev->rts_threshold);
	}
	if (changed & WIPHY_PARAM_FRAG_THRESHOLD)
		dev->frag_threshold = wiphy->frag_threshold;
	return 0;
}

void rf_2a4m1_sta_tx_null_pm(struct rf_2a4m1_dev *dev, bool ps)
{
	u8 null_f[24];

	if (!dev || !dev->ndev || !dev->sta_linked)
		return;
	memset(null_f, 0, sizeof(null_f));
	/* Data(2) | Null(4) = 0x48; ToDS=1 (0x01) | PM=(ps ? 0x10 : 0x00). */
	null_f[0] = 0x48;
	null_f[1] = 0x01 | (ps ? 0x10 : 0x00);
	memcpy(null_f + 4, dev->connect_bssid, ETH_ALEN);
	memcpy(null_f + 10, dev->ndev->dev_addr, ETH_ALEN);
	memcpy(null_f + 16, dev->connect_bssid, ETH_ALEN);
	(void)rf_2a4m1_ap_mgmt_submit(dev, null_f, sizeof(null_f), false);
}

static void rf_2a4m1_roc_finish(struct rf_2a4m1_dev *dev, bool notify)
{
	struct ieee80211_channel *chan;
	u64 cookie;
	int saved_ch;
	u8 saved_bw;
	bool saved_ext_below;
	bool was_offchan_sta;

	if (!READ_ONCE(dev->roc_active))
		return;
	chan = dev->roc_chan;
	cookie = dev->roc_cookie;
	saved_ch = dev->roc_saved_ch;
	saved_bw = dev->roc_saved_bw;
	saved_ext_below = dev->roc_saved_ext_below;
	was_offchan_sta = dev->roc_offchan_sta;

	/* Restore operating channel/width and wake AP/TX queue BEFORE clearing
	 * roc_active so no concurrent TX or new ROC races while off-channel. */
	if (saved_ch >= 1 && saved_ch <= 14 &&
	    (saved_ch != dev->cur_channel || saved_bw != dev->cur_bw ||
	     saved_ext_below != dev->cur_ext_below))
		(void)rf_2a4m1_do_set_channel_bw(dev, saved_ch, saved_bw,
						 saved_ext_below);
	if (was_offchan_sta) {
		rf_2a4m1_sta_tx_null_pm(dev, false);
		if (dev->ndev && netif_running(dev->ndev))
			netif_wake_queue(dev->ndev);
	}
	dev->roc_chan = NULL;
	dev->roc_offchan_sta = false;
	WRITE_ONCE(dev->roc_active, false);
	if (notify && chan && dev->ndev)
		cfg80211_remain_on_channel_expired(&dev->wdev, cookie, chan,
						   GFP_KERNEL);
}

static void rf_2a4m1_roc_cancel_all(struct rf_2a4m1_dev *dev)
{
	if (!dev)
		return;
	cancel_delayed_work_sync(&dev->roc_work);
	rf_2a4m1_roc_finish(dev, true);
}

void rf_2a4m1_roc_work(struct work_struct *w)
{
	struct rf_2a4m1_dev *dev =
		container_of(to_delayed_work(w), struct rf_2a4m1_dev, roc_work);

	rf_2a4m1_roc_finish(dev, true);
}

#if LINUX_VERSION_CODE < KERNEL_VERSION(7, 3, 0)
static u64 rf_2a4m1_next_cookie(struct rf_2a4m1_dev *dev);
#endif

static int rf_2a4m1_do_roc(struct rf_2a4m1_dev *dev, struct wireless_dev *wdev,
			   struct ieee80211_channel *chan, unsigned int duration,
			   u64 cookie)
{
	int ch, ret;
	bool offchan_sta = false;

	if (!dev || !wdev || !chan)
		return -EINVAL;
	if (chan->band != NL80211_BAND_2GHZ)
		return -EINVAL;
	if (READ_ONCE(dev->roc_active) || rf_2a4m1_sweeping(dev) || dev->connect_pending)
		return -EBUSY;
	ch = ieee80211_frequency_to_channel(chan->center_freq);
	if (ch < 1 || ch > 14)
		return -EINVAL;
	if (dev->ap_up && ch != dev->cur_channel)
		return -EBUSY;
	dev->roc_saved_ch = dev->cur_channel;
	dev->roc_saved_bw = dev->cur_bw ? dev->cur_bw : 20;
	dev->roc_saved_ext_below = dev->cur_ext_below;
	if (dev->sta_linked && ch != dev->cur_channel) {
		if (dev->ndev)
			netif_stop_queue(dev->ndev);
		rf_2a4m1_sta_tx_null_pm(dev, true);
		/* Give the async Null-Data PM=1 frame time to transmit on the
		 * home channel before tuning the radio off-channel. */
		usleep_range(2000, 3000);
		offchan_sta = true;
	}
	ret = rf_2a4m1_do_set_channel(dev, ch);
	if (ret) {
		if (offchan_sta) {
			rf_2a4m1_sta_tx_null_pm(dev, false);
			if (dev->ndev && netif_running(dev->ndev))
				netif_wake_queue(dev->ndev);
		}
		return ret;
	}
	dev->roc_chan = chan;
	dev->roc_cookie = cookie;
	dev->roc_offchan_sta = offchan_sta;
	WRITE_ONCE(dev->roc_active, true);
	cfg80211_ready_on_channel(wdev, cookie, chan, duration, GFP_KERNEL);
	schedule_delayed_work(&dev->roc_work, msecs_to_jiffies(duration ? duration : 10));
	return 0;
}

/* The cookie comes from cfg80211 since 7.3; 7.2 added rx_addr, which only a driver with
 * NL80211_EXT_FEATURE_ROC_ADDR_FILTER is given. */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(7, 3, 0)
static int rf_2a4m1_cfg_remain_on_channel(struct wiphy *wiphy,
					  struct wireless_dev *wdev,
					  struct ieee80211_channel *chan,
					  unsigned int duration, u64 cookie,
					  const u8 *rx_addr)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	return rf_2a4m1_do_roc(dev, wdev, chan, duration, cookie);
}
#elif LINUX_VERSION_CODE >= KERNEL_VERSION(7, 2, 0)
static int rf_2a4m1_cfg_remain_on_channel(struct wiphy *wiphy,
					  struct wireless_dev *wdev,
					  struct ieee80211_channel *chan,
					  unsigned int duration, u64 *cookie,
					  const u8 *rx_addr)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	*cookie = rf_2a4m1_next_cookie(dev);
	return rf_2a4m1_do_roc(dev, wdev, chan, duration, *cookie);
}
#else
static int rf_2a4m1_cfg_remain_on_channel(struct wiphy *wiphy,
					  struct wireless_dev *wdev,
					  struct ieee80211_channel *chan,
					  unsigned int duration, u64 *cookie)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	*cookie = rf_2a4m1_next_cookie(dev);
	return rf_2a4m1_do_roc(dev, wdev, chan, duration, *cookie);
}
#endif

static int rf_2a4m1_cfg_cancel_roc(struct wiphy *wiphy,
				   struct wireless_dev *wdev, u64 cookie)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	if (!dev || !wdev)
		return -EINVAL;
	if (!READ_ONCE(dev->roc_active) || dev->roc_cookie != cookie)
		return -ENOENT;
	rf_2a4m1_roc_cancel_all(dev);
	return 0;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 0, 0)
static int rf_2a4m1_cfg_stop_ap(struct wiphy *wiphy, struct net_device *ndev,
				unsigned int link_id)
#else
static int rf_2a4m1_cfg_stop_ap(struct wiphy *wiphy, struct net_device *ndev)
#endif
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);

	(void)wiphy;
	return rf_2a4m1_ap_stop(dev);
}

static inline const struct ieee80211_ht_cap *
rf_2a4m1_sta_ht_capa(const struct station_parameters *params)
{
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 0, 0)
	return params ? params->link_sta_params.ht_capa : NULL;
#else
	return params ? params->ht_capa : NULL;
#endif
}

/* hostapd's ap_isolate: stations may not reach each other through us. */
static int rf_2a4m1_cfg_change_bss(struct wiphy *wiphy, struct net_device *ndev,
				   struct bss_parameters *params)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);

	(void)wiphy;
	if (!dev || params->ap_isolate < 0)	/* the only parameter we have a use for */
		return -EOPNOTSUPP;
	WRITE_ONCE(dev->ap_isolate, params->ap_isolate != 0);
	return 0;
}

static int rf_2a4m1_cfg_add_station(struct wiphy *wiphy,
				    rf_2a4m1_cfg_dev *cdev, const u8 *mac,
				    struct station_parameters *params)
{
	struct net_device *ndev = rf_2a4m1_cfg_ndev(cdev);
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);
	int ret;

	(void)wiphy;
	ret = rf_2a4m1_ap_add_sta(dev, mac);
	if (ret)
		return ret;
	/* The AID is the ONLY thing that ties this slot to the bit the beacon's TIM must
	 * carry for it; hostapd allocates AIDs, not us, so it has to come from here or
	 * power save cannot work at all. */
	if (params && params->aid)
		rf_2a4m1_ap_sta_aid(dev, mac, params->aid);
	if (params && (params->sta_flags_mask & BIT(NL80211_STA_FLAG_AUTHORIZED)))
		rf_2a4m1_ap_sta_auth(dev, mac,
				     !!(params->sta_flags_set &
					BIT(NL80211_STA_FLAG_AUTHORIZED)));
	if (params && (params->sta_flags_mask & BIT(NL80211_STA_FLAG_MFP)))
		rf_2a4m1_ap_sta_mfp(dev, mac,
				    !!(params->sta_flags_set & BIT(NL80211_STA_FLAG_MFP)));
	if (params && params->airtime_weight)
		rf_2a4m1_ap_sta_airtime_weight(dev, mac, params->airtime_weight);
	if (params)
		rf_2a4m1_ap_sta_caps(
			dev, mac,
			!!(params->sta_flags_mask & BIT(NL80211_STA_FLAG_WME)),
			!!(params->sta_flags_set & BIT(NL80211_STA_FLAG_WME)),
			rf_2a4m1_sta_ht_capa(params));
	return 0;
}

static int rf_2a4m1_cfg_del_station(struct wiphy *wiphy,
				    rf_2a4m1_cfg_dev *cdev,
				    struct station_del_parameters *params)
{
	struct net_device *ndev = rf_2a4m1_cfg_ndev(cdev);
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);

	(void)wiphy;
	if (!params)
		return -EINVAL;
	return rf_2a4m1_ap_del_sta(dev, params->mac);
}

static int rf_2a4m1_cfg_change_station(struct wiphy *wiphy,
				       rf_2a4m1_cfg_dev *cdev, const u8 *mac,
				       struct station_parameters *params)
{
	struct net_device *ndev = rf_2a4m1_cfg_ndev(cdev);
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);
	int ret;

	(void)wiphy;
	/* wpa_supplicant also sends SET_STATION for the AP it joined. That peer lives in the
	 * station WCID; giving it an AP slot would put one MAC in two WCIDs. */
	if (!rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype))
		return 0;
	/* ap_slot reuses the WCID when this MAC is already installed. */
	ret = rf_2a4m1_ap_add_sta(dev, mac);
	if (ret)
		return ret;
	if (params && params->aid)
		rf_2a4m1_ap_sta_aid(dev, mac, params->aid);
	if (params && (params->sta_flags_mask & BIT(NL80211_STA_FLAG_AUTHORIZED)))
		rf_2a4m1_ap_sta_auth(dev, mac,
				     !!(params->sta_flags_set &
					BIT(NL80211_STA_FLAG_AUTHORIZED)));
	if (params && (params->sta_flags_mask & BIT(NL80211_STA_FLAG_MFP)))
		rf_2a4m1_ap_sta_mfp(dev, mac,
				    !!(params->sta_flags_set & BIT(NL80211_STA_FLAG_MFP)));
	if (params && params->airtime_weight)
		rf_2a4m1_ap_sta_airtime_weight(dev, mac, params->airtime_weight);
	if (params)
		rf_2a4m1_ap_sta_caps(
			dev, mac,
			!!(params->sta_flags_mask & BIT(NL80211_STA_FLAG_WME)),
			!!(params->sta_flags_set & BIT(NL80211_STA_FLAG_WME)),
			rf_2a4m1_sta_ht_capa(params));
	return 0;
}

static bool rf_2a4m1_ap_mgmt_take(struct rf_2a4m1_dev *dev, u64 cookie,
				  bool oldest_fifo,
				  struct rf_2a4m1_ap_mgmt_pend *out)
{
	unsigned long flags;
	int i;
	bool found = false;

	spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
	for (i = 0; i < RF_2A4M1_AP_MGMT_PEND; i++) {
		struct rf_2a4m1_ap_mgmt_pend *s = &dev->ap_mgmt_pend[i];

		if (!s->used)
			continue;
		if (oldest_fifo) {
			if (!s->expect_fifo)
				continue;
		} else if (s->cookie != cookie) {
			continue;
		}
		*out = *s;
		s->used = false;
		s->buf = NULL;
		found = true;
		break;
	}
	spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
	return found;
}

static void rf_2a4m1_ap_mgmt_untrack(struct rf_2a4m1_dev *dev, u64 cookie)
{
	struct rf_2a4m1_ap_mgmt_pend slot;

	if (!rf_2a4m1_ap_mgmt_take(dev, cookie, false, &slot))
		return;
	kfree(slot.buf);
}

#if LINUX_VERSION_CODE < KERNEL_VERSION(7, 3, 0)
static u64 rf_2a4m1_next_cookie(struct rf_2a4m1_dev *dev)
{
	unsigned long flags;
	u64 c;

	spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
	if (++dev->ap_mgmt_cookie == 0)
		dev->ap_mgmt_cookie = 1;
	c = dev->ap_mgmt_cookie;
	spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
	return c;
}
#endif

int rf_2a4m1_ap_mgmt_track(struct rf_2a4m1_dev *dev, const u8 *buf, u16 len,
			   bool expect_fifo, u64 cookie)
{
	struct rf_2a4m1_ap_mgmt_pend *s;
	unsigned long flags;
	u8 *copy;
	int i, slot = -1;

	if (!dev || !buf || !len || !cookie)
		return -EINVAL;
	copy = kmemdup(buf, len, GFP_KERNEL);
	if (!copy)
		return -ENOMEM;
	spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
	for (i = 0; i < RF_2A4M1_AP_MGMT_PEND; i++) {
		if (!dev->ap_mgmt_pend[i].used) {
			slot = i;
			break;
		}
	}
	if (slot < 0) {
		spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
		rf_2a4m1_ap_mgmt_tx_age(dev);
		spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
		for (i = 0; i < RF_2A4M1_AP_MGMT_PEND; i++) {
			if (!dev->ap_mgmt_pend[i].used) {
				slot = i;
				break;
			}
		}
		if (slot < 0) {
			spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
			kfree(copy);
			return -ENOSPC;
		}
	}
	s = &dev->ap_mgmt_pend[slot];
	s->used = true;
	s->expect_fifo = expect_fifo;
	s->cookie = cookie;
	s->buf = copy;
	s->len = len;
	s->submitted_jiffies = jiffies;
	spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
	return 0;
}

void rf_2a4m1_ap_mgmt_tx_done(struct rf_2a4m1_dev *dev, u64 cookie, bool ack)
{
	struct rf_2a4m1_ap_mgmt_pend slot;

	if (!dev || !rf_2a4m1_ap_mgmt_take(dev, cookie, cookie == 0, &slot))
		return;
	if (dev->ndev)
		cfg80211_mgmt_tx_status(&dev->wdev, slot.cookie, slot.buf,
					slot.len, ack, GFP_KERNEL);
	dev_info(dev->dev, "apmgmt tx status cookie=%llu ack=%d len=%u\n",
		 (unsigned long long)slot.cookie, ack, slot.len);
	kfree(slot.buf);
}

bool rf_2a4m1_ap_mgmt_pending(struct rf_2a4m1_dev *dev, u64 cookie)
{
	unsigned long flags;
	bool found = false;
	int i;

	if (!dev)
		return false;
	spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
	for (i = 0; i < RF_2A4M1_AP_MGMT_PEND; i++) {
		if (dev->ap_mgmt_pend[i].used &&
		    dev->ap_mgmt_pend[i].cookie == cookie) {
			found = true;
			break;
		}
	}
	spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
	return found;
}

void rf_2a4m1_ap_mgmt_tx_flush(struct rf_2a4m1_dev *dev)
{
	struct rf_2a4m1_ap_mgmt_pend slots[RF_2A4M1_AP_MGMT_PEND];
	unsigned long flags;
	int i, n = 0;

	if (!dev)
		return;
	spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
	for (i = 0; i < RF_2A4M1_AP_MGMT_PEND; i++) {
		if (!dev->ap_mgmt_pend[i].used)
			continue;
		slots[n++] = dev->ap_mgmt_pend[i];
		dev->ap_mgmt_pend[i].used = false;
		dev->ap_mgmt_pend[i].buf = NULL;
	}
	spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
	for (i = 0; i < n; i++) {
		if (dev->ndev)
			cfg80211_mgmt_tx_status(&dev->wdev, slots[i].cookie,
						slots[i].buf, slots[i].len,
						false, GFP_KERNEL);
		dev_info(dev->dev,
			 "apmgmt tx status cookie=%llu ack=0 len=%u\n",
			 (unsigned long long)slots[i].cookie, slots[i].len);
		kfree(slots[i].buf);
	}
}

bool rf_2a4m1_ap_mgmt_tx_age(struct rf_2a4m1_dev *dev)
{
	struct rf_2a4m1_ap_mgmt_pend aged[RF_2A4M1_AP_MGMT_PEND];
	unsigned long flags, now = jiffies;
	unsigned long ttl = msecs_to_jiffies(RF_2A4M1_AP_MGMT_TIMEOUT_MS);
	bool still_pending = false;
	int i, n = 0;

	if (!dev)
		return false;
	spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
	for (i = 0; i < RF_2A4M1_AP_MGMT_PEND; i++) {
		struct rf_2a4m1_ap_mgmt_pend *s = &dev->ap_mgmt_pend[i];

		if (!s->used)
			continue;
		if (time_after(now, s->submitted_jiffies + ttl)) {
			aged[n++] = *s;
			s->used = false;
			s->buf = NULL;
		} else {
			still_pending = true;
		}
	}
	spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
	for (i = 0; i < n; i++) {
		if (dev->ndev)
			cfg80211_mgmt_tx_status(&dev->wdev, aged[i].cookie,
						aged[i].buf, aged[i].len,
						false, GFP_KERNEL);
		dev_info_ratelimited(dev->dev,
			 "apmgmt tx aged out cookie=%llu ack=0 len=%u\n",
			 (unsigned long long)aged[i].cookie, aged[i].len);
		kfree(aged[i].buf);
	}
	return still_pending;
}

static const char *rf_2a4m1_ap_rxact_how(int rr, u8 prot)
{
	if (rr > 0)
		return "decrypted";
	if (rr < 0)
		return "drop";
	if (prot)
		return "still-enc";
	return "clear";
}

static u8 rf_2a4m1_ap_rxact_how_id(int rr, u8 prot)
{
	if (rr > 0)
		return 1;
	if (rr < 0)
		return 2;
	if (prot)
		return 3;
	return 0;
}

/* Category is read only from a plaintext body. Offset 24 of a still-protected
 * frame is the CCMP header, not the action category. */
static void rf_2a4m1_ap_rxact_note(struct rf_2a4m1_dev *dev, const u8 *plain,
				   u16 plain_len, u8 prot, int rr, int delivered)
{
	struct rf_2a4m1_ap_rxact *slot;
	unsigned long flags;
	u8 cat = 0xff, action = 0xff, tid_ok = 0, tid0 = 0, tid1 = 0;
	u8 how = rf_2a4m1_ap_rxact_how_id(rr, prot);
	const char *how_s = rf_2a4m1_ap_rxact_how(rr, prot);
	int cfg = delivered >= 0;

	if ((how == 0 || how == 1) && plain && plain_len >= 26) {
		cat = plain[24];
		action = plain[25];
		if (cat == 8 && plain_len >= 28) {
			tid_ok = 1;
			tid0 = plain[26];
			tid1 = plain[27];
		}
	}
	spin_lock_irqsave(&dev->ap_rxact_lock, flags);
	slot = &dev->ap_rxact[dev->ap_rxact_pos];
	slot->cat = cat;
	slot->action = action;
	slot->prot = prot;
	slot->how = how;
	slot->cfg = cfg ? 1u : 0u;
	slot->delivered = (delivered > 0) ? 1u : 0u;
	slot->tid_ok = tid_ok;
	slot->tid0 = tid0;
	slot->tid1 = tid1;
	dev->ap_rxact_pos = (dev->ap_rxact_pos + 1) % RF_2A4M1_AP_RXACT_N;
	if (dev->ap_rxact_len < RF_2A4M1_AP_RXACT_N)
		dev->ap_rxact_len++;
	dev->ap_rxact_total++;
	spin_unlock_irqrestore(&dev->ap_rxact_lock, flags);
	if (cat == 0xff)
		dev_info(dev->dev,
			 "ap rx act cat=na act=na prot=%u how=%s cfg=%d delivered=%d tid=na\n",
			 prot, how_s, cfg, delivered > 0);
	else if (tid_ok)
		dev_info(dev->dev,
			 "ap rx act cat=%u act=%u prot=%u how=%s cfg=%d delivered=%d tid=%02x%02x\n",
			 cat, action, prot, how_s, cfg, delivered > 0,
			 tid0, tid1);
	else
		dev_info(dev->dev,
			 "ap rx act cat=%u act=%u prot=%u how=%s cfg=%d delivered=%d tid=na\n",
			 cat, action, prot, how_s, cfg, delivered > 0);
}

void rf_2a4m1_ap_rx_mgmt(struct rf_2a4m1_dev *dev, const u8 *frame, u16 len,
			 int sig_dbm)
{
	struct wireless_dev *wdev;
	int ch, freq;
	u8 sub;
	bool delivered = false;
	u8 *opened = NULL;

	if (!dev || !dev->ap_up || !dev->ndev || !frame || len < 24)
		return;
	wdev = dev->ndev->ieee80211_ptr;
	if (!wdev || !rf_2a4m1_iftype_is_ap(wdev->iftype))
		return;
	sub = (frame[0] >> 4) & 0xf;
	ch = dev->cur_channel;
	if (ch < 1 || ch > 13)
		ch = 6;
	freq = ieee80211_channel_to_frequency(ch, NL80211_BAND_2GHZ);
	/*
	 * Beacon, subtype 8. hostapd 2.10 registers NL80211_CMD_REGISTER_BEACONS
	 * before it will set our beacon, and the kernel accepts that command
	 * only when WIPHY_FLAG_REPORTS_OBSS is set. A foreign BSSID is handed
	 * to that socket. Our own beacon is not an OBSS beacon.
	 */
	if (sub == (IEEE80211_STYPE_BEACON >> 4)) {
		if (!ether_addr_equal(frame + 16, dev->macaddr.a))
			cfg80211_report_obss_beacon(wdev->wiphy, frame, len,
						    freq, sig_dbm);
		return;
	}
	/* addr2 is the transmitter. A foreign probe does not match a STA slot. */
	rf_2a4m1_ap_note_rx(dev, frame + 10);
	{
		u16 olen = 0;
		/* Protected is FC bit 14, IEEE80211_FCTL_PROTECTED (0x4000). */
		u8 prot = (frame[1] & (IEEE80211_FCTL_PROTECTED >> 8)) ? 1u : 0u;
		int rr = rf_2a4m1_ap_pmf_rx_open(dev, frame, len, &opened, &olen);
		const char *how = rf_2a4m1_ap_rxact_how(rr, prot);
		unsigned int kept = 0;
		bool act = sub == (IEEE80211_STYPE_ACTION >> 4);
		bool from_sta = rf_2a4m1_ap_sta_known(dev, frame + 10);
		const u8 *body = NULL;
		u16 body_len = 0;

		if (rr >= 0 && (RF_2A4M1_AP_RX_STYPE_MASK & (1u << sub)))
			kept = 1;
		/* Probe requests are not the associated station and wrap the log. */
		if (sub != (IEEE80211_STYPE_PROBE_REQ >> 4))
			dev_info(dev->dev,
				 "ap rx bc sub=%u prot=%u how=%s kept=%u\n",
				 sub, prot, how, kept);
		if (rr < 0) {
			if (act && (from_sta || prot))
				rf_2a4m1_ap_rxact_note(dev, NULL, 0, prot, rr, -1);
			return;
		}
		if (rr > 0) {
			frame = opened;
			len = olen;
			sub = (frame[0] >> 4) & 0xf;
		}
		if (!(prot && rr == 0)) {
			body = frame;
			body_len = len;
		}
		if (!(RF_2A4M1_AP_RX_STYPE_MASK & (1u << sub))) {
			if (act && (from_sta || prot))
				rf_2a4m1_ap_rxact_note(dev, body, body_len, prot,
						       rr, -1);
			kfree(opened);
			return;
		}
		delivered = cfg80211_rx_mgmt(wdev, freq, sig_dbm, frame, len, 0);
		if (act && (from_sta || prot))
			rf_2a4m1_ap_rxact_note(dev, body, body_len, prot, rr,
					       delivered ? 1 : 0);
	}
	if (sub == (IEEE80211_STYPE_PROBE_REQ >> 4)) {
		static atomic_t probe_n = ATOMIC_INIT(0);

		if (atomic_inc_return(&probe_n) <= 8)
			dev_info(dev->dev,
				 "ap rx probe-req len=%u sig=%d delivered=%d sa=%pM\n",
				 len, sig_dbm, delivered, frame + 10);
		kfree(opened);
		return;
	}
	dev_info(dev->dev,
		 "ap rx mgmt sub=%u len=%u sig=%d delivered=%d sa=%pM\n",
		 sub, len, sig_dbm, delivered, frame + 10);
	kfree(opened);
}

static void rf_2a4m1_note_mgmt_stypes(struct wireless_dev *wdev, u32 stypes)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(wdev->netdev);

	dev->ap_mgmt_stypes = stypes;
	if (rf_2a4m1_iftype_is_ap(wdev->iftype) && dev->ap_up)
		rf_2a4m1_ap_open_rx_filter(dev, stypes);
	else
		dev_info(dev->dev, "ap mgmt reg stypes=0x%08x ap_up=%d\n",
			 stypes, dev->ap_up);
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 8, 0)
static void rf_2a4m1_cfg_update_mgmt_regs(struct wiphy *wiphy,
					  struct wireless_dev *wdev,
					  struct mgmt_frame_regs *upd)
{
	(void)wiphy;
	if (wdev && wdev->netdev && upd)
		rf_2a4m1_note_mgmt_stypes(wdev, upd->interface_stypes);
}
#else
/*
 * One call for each registration, and several can be for the same frame type. So the end
 * of one does not show that the type is unused, and it stays on: the cost is a frame that
 * cfg80211 then drops.
 */
static void rf_2a4m1_cfg_mgmt_frame_register(struct wiphy *wiphy,
					     struct wireless_dev *wdev,
					     u16 frame_type, bool reg)
{
	(void)wiphy;
	if (wdev && wdev->netdev && reg)
		rf_2a4m1_note_mgmt_stypes(wdev,
					  rf_2a4m1_from_ndev(wdev->netdev)->ap_mgmt_stypes |
					  BIT((frame_type & IEEE80211_FCTL_STYPE) >> 4));
}
#endif

/* The SME's protected management frames draw from the counter the GCMP data path uses. */
u64 rf_2a4m1_sme_tx_pn_cb(void *ctx)
{
	struct rf_2a4m1_dev *dev = ctx;

	return (u64)atomic64_inc_return(&dev->sw_tx_pn);
}

void rf_2a4m1_sme_action_rx_cb(void *ctx, const u8 *hdr, const u8 *body,
			       size_t len)
{
	struct rf_2a4m1_dev *dev = ctx;
	struct wireless_dev *wdev;
	u8 *f;
	int freq;

	if (!dev || !dev->ndev || !hdr || !body || len == 0)
		return;
	wdev = dev->ndev->ieee80211_ptr;
	if (!wdev || !rf_2a4m1_iftype_is_sta(wdev->iftype))
		return;
	if (!(READ_ONCE(dev->ap_mgmt_stypes) & BIT(IEEE80211_STYPE_ACTION >> 4)))
		return;
	f = kmalloc(24 + len, GFP_KERNEL);
	if (!f)
		return;
	memcpy(f, hdr, 24);
	f[1] &= (u8)~0x40;
	memcpy(f + 24, body, len);
	freq = dev->connect_chan ? dev->connect_chan->center_freq : 2412;
	cfg80211_rx_mgmt(wdev, freq,
			 dev->peer_rssi_valid ? (int)dev->peer_rssi : 0,
			 f, 24 + len, 0);
	kfree(f);
}

/* Non-AP / unconnected STA management RX: strictly Probe-Req and unprotected
 * Public Action (cat 4, e.g. DPP/P2P/GAS during ROC). Connected-AP Action
 * frames go exclusively through core SME (rf_2a4m1_sme_action_rx_cb) so
 * mgmt_rx_pn replay, mfp_active drop, and action_rx_sc dedup are enforced. */
void rf_2a4m1_sta_rx_mgmt(struct rf_2a4m1_dev *dev, const u8 *frame, u16 len,
			  int rssi_dbm)
{
	struct wireless_dev *wdev;
	u8 sub;
	int freq;

	if (!dev || !dev->ndev || !frame || len < 24)
		return;
	wdev = dev->ndev->ieee80211_ptr;
	if (!wdev || !rf_2a4m1_iftype_is_sta(wdev->iftype))
		return;
	sub = (frame[0] >> 4) & 0x0f;
	if (!(READ_ONCE(dev->ap_mgmt_stypes) & (1u << sub)))
		return;
	if (!ether_addr_equal(frame + 4, dev->ndev->dev_addr) &&
	    !is_multicast_ether_addr(frame + 4))
		return;
	if (sub == (IEEE80211_STYPE_ACTION >> 4)) {
		if ((frame[1] & 0x40) || len < 25 ||
		    frame[24] != WLAN_CATEGORY_PUBLIC)
			return;
		if (dev->sme.state == RF_2A4M1_SME_CONNECTED &&
		    ether_addr_equal(frame + 4, dev->ndev->dev_addr) &&
		    ether_addr_equal(frame + 10, dev->connect_bssid))
			return;
	} else if (sub != (IEEE80211_STYPE_PROBE_REQ >> 4)) {
		return;
	}
	if (READ_ONCE(dev->roc_active) && dev->roc_chan)
		freq = dev->roc_chan->center_freq;
	else if (dev->connect_chan)
		freq = dev->connect_chan->center_freq;
	else
		freq = 2412;
	cfg80211_rx_mgmt(wdev, freq, rssi_dbm, frame, len, 0);
}

static int rf_2a4m1_mgmt_tx(struct wireless_dev *wdev,
			    struct cfg80211_mgmt_tx_params *params, u64 c)
{
	struct rf_2a4m1_dev *dev;
	bool no_ack;
	bool is_sta;
	int ret, i;

	if (!wdev || !wdev->netdev || !params || !params->buf)
		return -EINVAL;
	is_sta = rf_2a4m1_iftype_is_sta(wdev->iftype);
	if (!rf_2a4m1_iftype_is_ap(wdev->iftype) && !is_sta)
		return -EOPNOTSUPP;
	if (params->len < 24 || params->len > 2048)
		return -EINVAL;
	dev = rf_2a4m1_from_ndev(wdev->netdev);
	if (is_sta) {
		u8 sub = (params->buf[0] >> 4) & 0x0f;

		/* Connected-AP Action frames go through core SME so TX sequence
		 * numbering and MFP CCMP protection live in one place. */
		if ((params->buf[0] & 0x0c) == 0 &&
		    sub == (IEEE80211_STYPE_ACTION >> 4) &&
		    params->len > 24 &&
		    ether_addr_equal(params->buf + 4, dev->connect_bssid)) {
			int rc;

			mutex_lock(&dev->sme_lock);
			if (dev->sme.state == RF_2A4M1_SME_CONNECTED)
				rc = rf_2a4m1_sme_tx_action_body(
					&dev->sme, params->buf + 24,
					params->len - 24);
			else
				rc = RF_2A4M1_S8021X_ERR_STATE;
			mutex_unlock(&dev->sme_lock);
			ret = (rc == RF_2A4M1_S8021X_OK) ? 0
			      : (rc == RF_2A4M1_S8021X_ERR_INVAL ? -EMSGSIZE : -ENOTCONN);
		} else {
			no_ack = params->dont_wait_for_ack ||
				 is_multicast_ether_addr(params->buf + 4);
			ret = rf_2a4m1_ap_mgmt_submit(dev, params->buf,
						      params->len, no_ack);
		}
		cfg80211_mgmt_tx_status(wdev, c, params->buf, params->len,
					ret == 0, GFP_KERNEL);
		return ret;
	}
	{
		u8 *pmf = NULL;
		size_t pmf_len = 0;
		const u8 *txb = params->buf;
		size_t txl = params->len;
		int pr = rf_2a4m1_ap_pmf_tx_prepare(dev, params->buf,
						    params->len, &pmf,
						    &pmf_len);

		if (pr < 0)
			return pr;
		if (pr > 0) {
			txb = pmf;
			txl = pmf_len;
		}
		no_ack = params->dont_wait_for_ack ||
			 is_multicast_ether_addr(params->buf + 4);
		if (txl > 2048) {
			kfree(pmf);
			return -EMSGSIZE;
		}
		ret = rf_2a4m1_ap_mgmt_track(dev, txb, (u16)txl, !no_ack, c);
		if (ret) {
			kfree(pmf);
			return ret;
		}
		ret = rf_2a4m1_ap_mgmt_submit(dev, txb, txl, no_ack);
		kfree(pmf);
	}
	if (ret) {
		rf_2a4m1_ap_mgmt_untrack(dev, c);
		return ret;
	}
	if (no_ack) {
		rf_2a4m1_ap_mgmt_tx_done(dev, c, true);
		return 0;
	}
	for (i = 0; i < 8; i++) {
		if (!rf_2a4m1_ap_mgmt_pending(dev, c))
			return 0;
		msleep(5);
		rf_2a4m1_tx_status_poll(dev);
	}
	return 0;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(7, 3, 0)
static int rf_2a4m1_cfg_mgmt_tx(struct wiphy *wiphy, struct wireless_dev *wdev,
				struct cfg80211_mgmt_tx_params *params, u64 cookie)
{
	return rf_2a4m1_mgmt_tx(wdev, params, cookie);
}
#else
static int rf_2a4m1_cfg_mgmt_tx(struct wiphy *wiphy, struct wireless_dev *wdev,
				struct cfg80211_mgmt_tx_params *params, u64 *cookie)
{
	*cookie = rf_2a4m1_next_cookie(rf_2a4m1_from_wiphy(wiphy));
	return rf_2a4m1_mgmt_tx(wdev, params, *cookie);
}
#endif

void rf_2a4m1_ap_probe_done(struct rf_2a4m1_dev *dev, bool acked)
{
	unsigned long flags;
	u64 cookie;
	u8 addr[ETH_ALEN];

	if (!dev)
		return;
	spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
	if (!dev->probe_pending) {
		spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
		return;
	}
	dev->probe_pending = false;
	cookie = dev->probe_cookie;
	ether_addr_copy(addr, dev->probe_addr);
	spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
	if (dev->ndev)
		rf_2a4m1_probe_status(dev->ndev, addr, cookie, acked);
	dev_info(dev->dev, "ap probe status cookie=%llu ack=%d da=%pM\n",
		 (unsigned long long)cookie, acked, addr);
}

static int rf_2a4m1_probe_peer(struct net_device *ndev, const u8 *peer, u64 c)
{
	struct rf_2a4m1_dev *dev;
	unsigned long flags;
	int ret, i;

	if (!ndev || !peer)
		return -EINVAL;
	dev = rf_2a4m1_from_ndev(ndev);
	if (!dev->ap_up)
		return -ENETDOWN;
	spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
	if (dev->probe_pending) {
		spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
		return -EBUSY;
	}
	ether_addr_copy(dev->probe_addr, peer);
	dev->probe_cookie = c;
	dev->probe_pending = true;
	spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);

	ret = rf_2a4m1_ap_qos_null_tx(dev, peer);
	if (ret) {
		spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
		if (dev->probe_pending && dev->probe_cookie == c)
			dev->probe_pending = false;
		spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
		return ret;
	}
	for (i = 0; i < 8; i++) {
		bool pending;

		spin_lock_irqsave(&dev->ap_mgmt_lock, flags);
		pending = dev->probe_pending && dev->probe_cookie == c;
		spin_unlock_irqrestore(&dev->ap_mgmt_lock, flags);
		if (!pending)
			return 0;
		msleep(5);
		rf_2a4m1_tx_status_poll(dev);
	}
	return 0;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(7, 3, 0)
static int rf_2a4m1_cfg_probe_peer(struct wiphy *wiphy, struct net_device *ndev,
				   const u8 *peer, u64 cookie)
{
	int ret;

	/*
	 * 7.4 dropped the wiphy mutex around this call. Without it a probe that
	 * starts beside .stop_ap is left pending after the flush there, and every
	 * later probe gets -EBUSY.
	 */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(7, 4, 0)
	wiphy_lock(wiphy);
#endif
	ret = rf_2a4m1_probe_peer(ndev, peer, cookie);
#if LINUX_VERSION_CODE >= KERNEL_VERSION(7, 4, 0)
	wiphy_unlock(wiphy);
#endif
	return ret;
}
#else
static int rf_2a4m1_cfg_probe_client(struct wiphy *wiphy, struct net_device *ndev,
				     const u8 *peer, u64 *cookie)
{
	*cookie = rf_2a4m1_next_cookie(rf_2a4m1_from_wiphy(wiphy));
	return rf_2a4m1_probe_peer(ndev, peer, *cookie);
}
#endif

static const struct ieee80211_txrx_stypes rf_2a4m1_mgmt_stypes[NUM_NL80211_IFTYPES] = {
	[NL80211_IFTYPE_STATION] = {
		.tx = 0xffff,
		.rx = BIT(IEEE80211_STYPE_ACTION >> 4) |
		      BIT(IEEE80211_STYPE_PROBE_REQ >> 4),
	},
	[NL80211_IFTYPE_P2P_CLIENT] = {
		.tx = 0xffff,
		.rx = BIT(IEEE80211_STYPE_ACTION >> 4) |
		      BIT(IEEE80211_STYPE_PROBE_REQ >> 4),
	},
	[NL80211_IFTYPE_AP] = {
		.tx = 0xffff,
		.rx = (u16)RF_2A4M1_AP_RX_STYPE_MASK,
	},
	[NL80211_IFTYPE_P2P_GO] = {
		.tx = 0xffff,
		.rx = (u16)RF_2A4M1_AP_RX_STYPE_MASK,
	},
};

static int rf_2a4m1_cfg_set_power_mgmt(struct wiphy *wiphy,
				       struct net_device *ndev,
				       bool enabled, int timeout)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	(void)ndev;
	WRITE_ONCE(dev->ps_enabled, enabled);
	WRITE_ONCE(dev->ps_timeout, timeout);
	if (!enabled && READ_ONCE(dev->sta_in_ps) && dev->sta_linked) {
		rf_2a4m1_sta_tx_null_pm(dev, false);
		WRITE_ONCE(dev->sta_in_ps, false);
	} else if (enabled && dev->sta_linked && !READ_ONCE(dev->sta_in_ps) &&
		   timeout == 0 && !dev->roc_active && !rf_2a4m1_sweeping(dev)) {
		rf_2a4m1_sta_tx_null_pm(dev, true);
		WRITE_ONCE(dev->sta_in_ps, true);
	}
	dev_dbg(dev->dev, "power_mgmt: enabled=%d timeout=%d\n", enabled, timeout);
	return 0;
}

static int rf_2a4m1_cfg_get_tx_power(struct wiphy *wiphy,
				     struct wireless_dev *wdev,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 17, 0)
				     int radio_idx,
#endif
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 14, 0)
				     unsigned int link_id,
#endif
				     int *dbm)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	int pwr = 20;

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 17, 0)
	(void)radio_idx;
#endif
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 14, 0)
	(void)link_id;
#endif
	(void)wdev;
	u8 ch = dev->cur_channel ? (u8)dev->cur_channel
		: (dev->connect_chan ? (u8)dev->connect_chan->hw_value : 1u);

	if (dev->connect_chan) {
		pwr = dev->connect_chan->max_reg_power
			? (int)dev->connect_chan->max_reg_power
			: (int)dev->connect_chan->max_power;
	} else if (rf_2a4m1_band_2ghz.n_channels > 0) {
		pwr = rf_2a4m1_band_2ghz.channels[0].max_reg_power
			? (int)rf_2a4m1_band_2ghz.channels[0].max_reg_power
			: (int)rf_2a4m1_band_2ghz.channels[0].max_power;
	}
	mutex_lock(&dev->txpwr_lock);
	rf_2a4m1_txpwr_set_reg_chan(&dev->txpwr, ch, pwr * 4);
	*dbm = rf_2a4m1_txpwr_resolve_qdbm(&dev->txpwr, ch, 0) / 4;
	mutex_unlock(&dev->txpwr_lock);
	return 0;
}

static int rf_2a4m1_cfg_set_tx_power(struct wiphy *wiphy,
				     struct wireless_dev *wdev,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 17, 0)
				     int radio_idx,
#endif
				     enum nl80211_tx_power_setting type,
				     int mbm)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 17, 0)
	(void)radio_idx;
#endif
	(void)wdev;
	switch (type) {
	case NL80211_TX_POWER_AUTOMATIC:
		mutex_lock(&dev->txpwr_lock);
		dev->tx_power_limited = false;
		rf_2a4m1_txpwr_set_user(&dev->txpwr, RF_2A4M1_TXPWR_MODE_AUTO, 0);
		rf_2a4m1_usb_apply_tx_power_locked(dev);
		mutex_unlock(&dev->txpwr_lock);
		return 0;
	case NL80211_TX_POWER_LIMITED:
		mutex_lock(&dev->txpwr_lock);
		dev->tx_power_limited = true;
		dev->tx_power_limit_dbm = clamp_t(int, MBM_TO_DBM(mbm), 0, 20);
		rf_2a4m1_txpwr_set_user(&dev->txpwr, RF_2A4M1_TXPWR_MODE_LIMIT,
					dev->tx_power_limit_dbm * 4);
		rf_2a4m1_usb_apply_tx_power_locked(dev);
		mutex_unlock(&dev->txpwr_lock);
		return 0;
	case NL80211_TX_POWER_FIXED:
		mutex_lock(&dev->txpwr_lock);
		dev->tx_power_limited = true;
		dev->tx_power_limit_dbm = clamp_t(int, MBM_TO_DBM(mbm), 0, 20);
		rf_2a4m1_txpwr_set_user(&dev->txpwr, RF_2A4M1_TXPWR_MODE_FIXED,
					dev->tx_power_limit_dbm * 4);
		rf_2a4m1_usb_apply_tx_power_locked(dev);
		mutex_unlock(&dev->txpwr_lock);
		return 0;
	default:
		return -EINVAL;
	}
}

static int rf_2a4m1_cfg_get_channel(struct wiphy *wiphy,
				    struct wireless_dev *wdev,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 19, 0)
				    unsigned int link_id,
#endif
				    struct cfg80211_chan_def *chandef)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	struct ieee80211_channel *chan = NULL;
	int freq;

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 19, 0)
	(void)link_id;
#endif
	(void)wdev;
	if (dev->cur_channel > 0) {
		freq = ieee80211_channel_to_frequency(dev->cur_channel,
						      NL80211_BAND_2GHZ);
		if (freq)
			chan = ieee80211_get_channel(wiphy, freq);
	}
	if (!chan)
		chan = dev->connect_chan;
	if (!chan)
		return -ENODATA;
	if (dev->cur_bw == 40)
		cfg80211_chandef_create(chandef, chan,
					dev->cur_ext_below
						? NL80211_CHAN_HT40MINUS
						: NL80211_CHAN_HT40PLUS);
	else
		cfg80211_chandef_create(chandef, chan,
					(dev->sta_linked || dev->ap_up)
						? NL80211_CHAN_HT20
						: NL80211_CHAN_NO_HT);
	return 0;
}

static int rf_2a4m1_cfg_dump_survey(struct wiphy *wiphy,
				    struct net_device *ndev,
				    int idx, struct survey_info *survey)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	struct ieee80211_supported_band *sband = wiphy->bands[NL80211_BAND_2GHZ];
	struct ieee80211_channel *chan;
	const struct rf_2a4m1_channel_survey *s;

	(void)ndev;
	if (!sband || idx < 0 || idx >= (int)sband->n_channels)
		return -ENOENT;
	chan = &sband->channels[idx];
	memset(survey, 0, sizeof(*survey));
	survey->channel = chan;
	spin_lock_bh(&dev->survey_lock);
	s = rf_2a4m1_survey_get(&dev->survey, (u16)chan->center_freq);
	if (s) {
		if (s->time_active_ms) {
			survey->time = s->time_active_ms;
			survey->filled |= SURVEY_INFO_TIME;
			survey->time_busy = s->time_busy_ms;
			survey->filled |= SURVEY_INFO_TIME_BUSY;
		}
		if (s->time_rx_ms) {
			survey->time_rx = s->time_rx_ms;
			survey->filled |= SURVEY_INFO_TIME_RX;
		}
		if (s->time_tx_ms) {
			survey->time_tx = s->time_tx_ms;
			survey->filled |= SURVEY_INFO_TIME_TX;
		}
		if (s->have_noise) {
			survey->noise = s->noise_dbm;
			survey->filled |= SURVEY_INFO_NOISE_DBM;
		}
	}
	spin_unlock_bh(&dev->survey_lock);
	if (dev->cur_channel > 0 && chan->hw_value == dev->cur_channel)
		survey->filled |= SURVEY_INFO_IN_USE;
	return 0;
}

static const char rf_2a4m1_ethtool_stat_names[][ETH_GSTRING_LEN] = {
	"tx_bulk_sub",
	"tx_bulk_done",
	"tx_bulk_err",
	"tx_bulk_sub_fail",
	"tx_inflight",
	"tx_q_stops",
	"rx_urb_sub",
	"rx_urb_errs",
	"rx_netdev_ok",
	"rx_nd_delivered",
	"rx_nd_drop_kmalloc",
	"rx_nd_drop_ccmp",
	"rx_nd_drop_skb",
	"rx_nd_ccmp_replay",
	"rx_nd_ccmp_mic",
	"rx_data_protected",
	"rx_data_decrypt_ok",
	"rx_mic_err",
	"txs_reports",
	"txs_valid_enc",
	"txs_success_enc",
	"tx_rc_mcs",
	"rx_ba_in",
	"rx_ba_dup",
	"rx_ba_timeout",
	"rx_ba_evict",
	"ap_tx_airtime_us",
	"ap_rx_airtime_us",
};

static void rf_2a4m1_ethtool_get_drvinfo(struct net_device *ndev,
					 struct ethtool_drvinfo *info)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);

	strscpy(info->driver, "rf-2a4m1", sizeof(info->driver));
	strscpy(info->version, RF_2A4M1_VERSION, sizeof(info->version));
	if (dev && dev->udev)
		usb_make_path(dev->udev, info->bus_info, sizeof(info->bus_info));
}

static int rf_2a4m1_ethtool_get_sset_count(struct net_device *ndev, int sset)
{
	(void)ndev;
	if (sset == ETH_SS_STATS)
		return ARRAY_SIZE(rf_2a4m1_ethtool_stat_names);
	return -EOPNOTSUPP;
}

static void rf_2a4m1_ethtool_get_strings(struct net_device *ndev, u32 sset,
					 u8 *data)
{
	(void)ndev;
	if (sset == ETH_SS_STATS)
		memcpy(data, rf_2a4m1_ethtool_stat_names,
		       sizeof(rf_2a4m1_ethtool_stat_names));
}

static void rf_2a4m1_ethtool_get_stats(struct net_device *ndev,
				       struct ethtool_stats *stats, u64 *data)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_ndev(ndev);
	int i = 0;

	(void)stats;
	if (!dev)
		return;
	data[i++] = (u64)(u32)atomic_read(&dev->tx_bulk_sub);
	data[i++] = (u64)(u32)atomic_read(&dev->tx_bulk_done);
	data[i++] = (u64)(u32)atomic_read(&dev->tx_bulk_err);
	data[i++] = (u64)(u32)atomic_read(&dev->tx_bulk_sub_fail);
	data[i++] = (u64)(u32)atomic_read(&dev->tx_inflight);
	data[i++] = (u64)(u32)atomic_read(&dev->tx_q_stops);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_urb_sub);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_urb_errs);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_netdev_ok);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_nd_delivered);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_nd_drop_kmalloc);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_nd_drop_ccmp);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_nd_drop_skb);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_nd_ccmp_replay);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_nd_ccmp_mic);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_data_protected);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_data_decrypt_ok);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_mic_err);
	data[i++] = (u64)(u32)atomic_read(&dev->txs_reports);
	data[i++] = (u64)(u32)atomic_read(&dev->txs_valid[RF_2A4M1_PID_ENCRYPTED]);
	data[i++] = (u64)(u32)atomic_read(&dev->txs_success[RF_2A4M1_PID_ENCRYPTED]);
	spin_lock_bh(&dev->link_lock);
	data[i++] = (u64)dev->tx_rc.cur_mcs;
	spin_unlock_bh(&dev->link_lock);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_ba_in);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_ba_dup);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_ba_timeout);
	data[i++] = (u64)(u32)atomic_read(&dev->rx_ba_evict);
	spin_lock_bh(&dev->ap_airtime_lock);
	data[i++] = (u64)dev->ap_airtime.total_tx_us;
	data[i++] = (u64)dev->ap_airtime.total_rx_us;
	spin_unlock_bh(&dev->ap_airtime_lock);
}

static int rf_2a4m1_cfg_set_pmksa(struct wiphy *wiphy,
				  struct net_device *ndev,
				  struct cfg80211_pmksa *pmksa)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	static const u8 zero_pmk[32] = { 0 };
	const u8 *pmk;
	size_t pmk_len;
	u8 akm;
	u64 lifetime_ms;
	int rc;

	if (!dev || !pmksa || !pmksa->bssid || !pmksa->pmkid)
		return -EINVAL;

	if (pmksa->pmk && pmksa->pmk_len > 0) {
		if (pmksa->pmk_len > PMKSA_PMK_MAX_LEN)
			return -EINVAL;
		pmk = pmksa->pmk;
		pmk_len = pmksa->pmk_len;
		akm = 1;	/* PMKSA_AKM_PSK */
	} else {
		pmk = zero_pmk;
		pmk_len = sizeof(zero_pmk);
		akm = 0;	/* PMKSA_AKM_NONE */
	}
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 7, 0)
	lifetime_ms = (u64)pmksa->pmk_lifetime * 1000ULL;
#else
	lifetime_ms = 0;	/* not told before 5.7 */
#endif

	mutex_lock(&dev->pmksa_lock);
	rc = rf_2a4m1_pmksa_add(&dev->pmksa, pmksa->bssid, pmksa->pmkid,
				pmk, pmk_len, akm,
				rf_2a4m1_plat_time_ms(), lifetime_ms);
	mutex_unlock(&dev->pmksa_lock);
	return rc == 0 ? 0 : -EINVAL;
}

static int rf_2a4m1_cfg_del_pmksa(struct wiphy *wiphy,
				  struct net_device *ndev,
				  struct cfg80211_pmksa *pmksa)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	bool removed;

	if (!dev || !pmksa || !pmksa->bssid)
		return -EINVAL;

	mutex_lock(&dev->pmksa_lock);
	removed = rf_2a4m1_pmksa_del(&dev->pmksa, pmksa->bssid, pmksa->pmkid);
	mutex_unlock(&dev->pmksa_lock);
	return removed ? 0 : -ENOENT;
}

static int rf_2a4m1_cfg_flush_pmksa(struct wiphy *wiphy,
				    struct net_device *ndev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	if (!dev)
		return -EINVAL;

	mutex_lock(&dev->pmksa_lock);
	rf_2a4m1_pmksa_flush(&dev->pmksa);
	mutex_unlock(&dev->pmksa_lock);
	return 0;
}

static int rf_2a4m1_cfg_set_bitrate_mask(struct wiphy *wiphy,
					 struct net_device *ndev,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 0, 0)
					 unsigned int link_id,
#endif
					 const u8 *peer,
					 const struct cfg80211_bitrate_mask *mask)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	u8 mcs_mask;
	u32 leg_mask;

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 0, 0)
	(void)link_id;
#endif
	(void)ndev;
	(void)peer;
	if (!dev || !mask)
		return -EINVAL;
	mcs_mask = mask->control[NL80211_BAND_2GHZ].ht_mcs[0];
	leg_mask = mask->control[NL80211_BAND_2GHZ].legacy & 0xfffu;
	if (!mcs_mask && !leg_mask)
		return -EINVAL;
	spin_lock_bh(&dev->link_lock);
	dev->tx_mcs_mask = mcs_mask;
	dev->tx_legacy_mask = leg_mask;
	if (mcs_mask && !(mcs_mask & BIT(dev->tx_rc.cur_mcs & 7u))) {
		int hi = fls(mcs_mask) - 1;
		dev->tx_rc.cur_mcs = (hi >= 0) ? (u8)hi : 0u;
	}
	spin_unlock_bh(&dev->link_lock);
	return 0;
}

static int rf_2a4m1_cfg_set_antenna(struct wiphy *wiphy,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 17, 0)
				    int radio_idx,
#endif
				    u32 tx_ant, u32 rx_ant)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 17, 0)
	(void)radio_idx;
#endif
	if (!dev || tx_ant != 1u || rx_ant != 1u)
		return -EINVAL;
	dev->tx_ant_mask = tx_ant;
	dev->rx_ant_mask = rx_ant;
	return 0;
}

static int rf_2a4m1_cfg_get_antenna(struct wiphy *wiphy,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 17, 0)
				    int radio_idx,
#endif
				    u32 *tx_ant, u32 *rx_ant)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 17, 0)
	(void)radio_idx;
#endif
	if (!dev || !tx_ant || !rx_ant)
		return -EINVAL;
	*tx_ant = dev->tx_ant_mask ? dev->tx_ant_mask : 1u;
	*rx_ant = dev->rx_ant_mask ? dev->rx_ant_mask : 1u;
	return 0;
}

static int rf_2a4m1_cfg_set_cqm_rssi_config(struct wiphy *wiphy,
					    struct net_device *ndev,
					    s32 rssi_thold, u32 rssi_hyst)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	(void)ndev;
	if (!dev)
		return -EINVAL;
	rf_2a4m1_cqm_set_rssi_config(&dev->cqm, rssi_thold, rssi_hyst);
	return 0;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 11, 0)
static const struct cfg80211_sar_freq_ranges rf_2a4m1_sar_ranges[] = {
	{ .start_freq = 2402, .end_freq = 2482 },
};

static const struct cfg80211_sar_capa rf_2a4m1_sar_capa = {
	.type = NL80211_SAR_TYPE_POWER,
	.num_freq_ranges = ARRAY_SIZE(rf_2a4m1_sar_ranges),
	.freq_ranges = rf_2a4m1_sar_ranges,
};

static int rf_2a4m1_cfg_set_sar_specs(struct wiphy *wiphy,
				      struct cfg80211_sar_specs *sar)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	u32 i;

	if (!dev || !sar || sar->type != NL80211_SAR_TYPE_POWER)
		return -EINVAL;
	mutex_lock(&dev->txpwr_lock);
	for (i = 0; i < sar->num_sub_specs; i++) {
		if (sar->sub_specs[i].freq_range_index == 0)
			rf_2a4m1_txpwr_set_sar(&dev->txpwr,
					       RF_2A4M1_TXPWR_BAND_2G, true,
					       sar->sub_specs[i].power);
	}
	rf_2a4m1_usb_apply_tx_power_locked(dev);
	mutex_unlock(&dev->txpwr_lock);
	return 0;
}
#endif

static const struct ethtool_ops rf_2a4m1_ethtool_ops = {
	.get_drvinfo		= rf_2a4m1_ethtool_get_drvinfo,
	.get_sset_count		= rf_2a4m1_ethtool_get_sset_count,
	.get_strings		= rf_2a4m1_ethtool_get_strings,
	.get_ethtool_stats	= rf_2a4m1_ethtool_get_stats,
};

/* cfg80211 frees the request once this is over. */
static void rf_2a4m1_pno_cancel_all(struct rf_2a4m1_dev *dev)
{
	spin_lock_bh(&dev->pno_lock);
	rf_2a4m1_pno_stop(&dev->pno);
	spin_unlock_bh(&dev->pno_lock);
	cancel_delayed_work_sync(&dev->pno_work);
	if (READ_ONCE(dev->scan_sched))
		rf_2a4m1_scan_stop(dev);
	dev->pno_req = NULL;
}

/* The wiphy mutex keeps .scan, .connect and .start_ap out. .sched_scan_stop holds it while it
 * waits for the work, so the work only ever tries it. */
static bool rf_2a4m1_pno_trylock(struct wiphy *wiphy)
{
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 12, 0)
	return mutex_trylock(&wiphy->mtx);
#else
	return rtnl_trylock();
#endif
}

static void rf_2a4m1_pno_unlock(struct wiphy *wiphy)
{
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 12, 0)
	mutex_unlock(&wiphy->mtx);
#else
	rtnl_unlock();
#endif
}

void rf_2a4m1_pno_work(struct work_struct *w)
{
	struct rf_2a4m1_dev *dev =
		container_of(to_delayed_work(w), struct rf_2a4m1_dev, pno_work);
	struct cfg80211_sched_scan_request *req = NULL;
	u32 next_ms = 1000;		/* the radio is in use: soon again */

	if (dev->state == RF_2A4M1_STATE_REMOVING || READ_ONCE(dev->suspended) ||
	    !READ_ONCE(dev->pno.active))
		return;
	if (!rf_2a4m1_pno_trylock(dev->wiphy))
		goto again;
	if (rf_2a4m1_sweep_may_start(dev)) {
		spin_lock_bh(&dev->pno_lock);
		if (dev->pno.active) {
			req = dev->pno_req;
			next_ms = rf_2a4m1_pno_next_interval_ms(&dev->pno);
			if (next_ms)
				rf_2a4m1_pno_clear_results(&dev->pno);
			else
				rf_2a4m1_pno_stop(&dev->pno);
		}
		spin_unlock_bh(&dev->pno_lock);
		if (req && next_ms)
			(void)rf_2a4m1_sweep_start(dev, NULL, req);
		else if (req)
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 12, 0)
			cfg80211_sched_scan_stopped_locked(dev->wiphy, req->reqid);
#else
			cfg80211_sched_scan_stopped_rtnl(dev->wiphy, req->reqid);
#endif
	}
	rf_2a4m1_pno_unlock(dev->wiphy);
again:
	if (next_ms && READ_ONCE(dev->pno.active) && dev->state != RF_2A4M1_STATE_REMOVING &&
	    !READ_ONCE(dev->suspended))
		schedule_delayed_work(&dev->pno_work, msecs_to_jiffies(next_ms));
}

static int rf_2a4m1_cfg_sched_scan_start(struct wiphy *wiphy,
					 struct net_device *ndev,
					 struct cfg80211_sched_scan_request *req)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	int i;

	(void)ndev;
	if (!dev || !req)
		return -EINVAL;
	if (dev->state == RF_2A4M1_STATE_REMOVING)
		return -ENODEV;
	spin_lock_bh(&dev->pno_lock);
	if (dev->pno.active) {
		spin_unlock_bh(&dev->pno_lock);
		return -EBUSY;
	}
	rf_2a4m1_pno_init(&dev->pno);
	for (i = 0; i < req->n_match_sets && i < (int)RF_2A4M1_PNO_MAX_MATCHSETS; i++) {
		s32 th = req->match_sets[i].rssi_thold;

		rf_2a4m1_pno_add_matchset(&dev->pno,
					  req->match_sets[i].ssid.ssid,
					  req->match_sets[i].ssid.ssid_len,
					  th != NL80211_SCAN_RSSI_THOLD_OFF,
					  th);
	}
	if (req->n_scan_plans > 0 && req->scan_plans) {
		for (i = 0; i < req->n_scan_plans && i < (int)RF_2A4M1_PNO_MAX_PLANS; i++) {
			u32 iv_ms = req->scan_plans[i].interval * 1000u;

			if (!iv_ms)
				iv_ms = 10000u;
			rf_2a4m1_pno_add_plan(&dev->pno, iv_ms,
					      req->scan_plans[i].iterations);
		}
	} else {
		rf_2a4m1_pno_add_plan(&dev->pno, 10000u, 0);
	}
	if (!rf_2a4m1_pno_start(&dev->pno, req->reqid,
				req->min_rssi_thold != NL80211_SCAN_RSSI_THOLD_OFF,
				req->min_rssi_thold)) {
		spin_unlock_bh(&dev->pno_lock);
		return -EINVAL;
	}
	dev->pno_req = req;
	dev->pno_hit = false;
	spin_unlock_bh(&dev->pno_lock);
	schedule_delayed_work(&dev->pno_work, req->delay * HZ);
	return 0;
}

static int rf_2a4m1_cfg_sched_scan_stop(struct wiphy *wiphy,
					struct net_device *ndev, u64 reqid)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	(void)ndev;
	if (!dev)
		return -EINVAL;
	if (!READ_ONCE(dev->pno.active) || dev->pno.reqid != reqid)
		return -ENOENT;
	rf_2a4m1_pno_cancel_all(dev);
	return 0;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 5, 0)
static int rf_2a4m1_cfg_tdls_mgmt(struct wiphy *wiphy, struct net_device *ndev,
				  const u8 *peer, int link_id,
				  u8 action_code, u8 dialog_token,
				  u16 status_code, u32 peer_capability,
				  bool initiator, const u8 *buf, size_t len)
#else
static int rf_2a4m1_cfg_tdls_mgmt(struct wiphy *wiphy, struct net_device *ndev,
				  const u8 *peer, u8 action_code,
				  u8 dialog_token, u16 status_code,
				  u32 peer_capability, bool initiator,
				  const u8 *buf, size_t len)
#endif
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	u8 *pkt;
	size_t o = 0;
	int ret;

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 5, 0)
	(void)link_id;
#endif
	(void)peer_capability;
	(void)initiator;
	if (!dev || !ndev || !peer)
		return -EINVAL;
	if (!ndev->ieee80211_ptr ||
	    !rf_2a4m1_iftype_is_sta(ndev->ieee80211_ptr->iftype) ||
	    !dev->sta_linked)
		return -ENOTCONN;
	if (len > 1400)
		return -EMSGSIZE;

	/* TDLS Discovery Response goes directly as a Public Action mgmt frame
	 * (IEEE 802.11z §9.6.8.14); all other TDLS frames tunnel through the AP
	 * as EtherType 0x890D Data frames (§11.21.1). */
	if (action_code == WLAN_PUB_ACTION_TDLS_DISCOVER_RES) {
		size_t flen = 24 + 3 + len;

		pkt = kzalloc(flen, GFP_KERNEL);
		if (!pkt)
			return -ENOMEM;
		pkt[0] = IEEE80211_FTYPE_MGMT | IEEE80211_STYPE_ACTION;
		ether_addr_copy(pkt + 4, peer);
		ether_addr_copy(pkt + 10, ndev->dev_addr);
		ether_addr_copy(pkt + 16, dev->connect_bssid);
		o = 24;
		pkt[o++] = WLAN_CATEGORY_PUBLIC;
		pkt[o++] = WLAN_PUB_ACTION_TDLS_DISCOVER_RES;
		pkt[o++] = dialog_token;
		if (buf && len) {
			memcpy(pkt + o, buf, len);
			o += len;
		}
		ret = rf_2a4m1_ap_mgmt_submit(dev, pkt, o, false);
		kfree(pkt);
		return ret;
	}

	pkt = kmalloc(ETH_HLEN + 6 + len, GFP_KERNEL);
	if (!pkt)
		return -ENOMEM;
	ether_addr_copy(pkt, peer);
	ether_addr_copy(pkt + ETH_ALEN, ndev->dev_addr);
	pkt[12] = 0x89;
	pkt[13] = 0x0d;				/* ETH_P_TDLS (0x890D) */
	o = ETH_HLEN;
	pkt[o++] = 2;				/* Payload Type = TDLS */
	pkt[o++] = WLAN_CATEGORY_TDLS;
	pkt[o++] = action_code;
	switch (action_code) {
	case WLAN_TDLS_SETUP_RESPONSE:
	case WLAN_TDLS_SETUP_CONFIRM:
		put_unaligned_le16(status_code, pkt + o);
		o += 2;
		pkt[o++] = dialog_token;
		break;
	case WLAN_TDLS_TEARDOWN:
		put_unaligned_le16(status_code, pkt + o);
		o += 2;
		break;
	default:
		pkt[o++] = dialog_token;
		break;
	}
	if (buf && len) {
		memcpy(pkt + o, buf, len);
		o += len;
	}
	ret = rf_2a4m1_usb_hw_data_tx(dev, pkt, (unsigned int)o);
	kfree(pkt);
	return ret;
}

void rf_2a4m1_wow_wakeup_fire(struct rf_2a4m1_dev *dev,
			      const struct rf_2a4m1_fw_wow_wakeup *wu)
{
	if (!dev || !wu || !wu->trigger)
		return;
	if (dev->udev)
		pm_wakeup_event(&dev->udev->dev, 0);
#ifdef CONFIG_PM
	{
		struct cfg80211_wowlan_wakeup cw;

		memset(&cw, 0, sizeof(cw));
		cw.pattern_idx = -1;
		if (wu->trigger & RF_2A4M1_FW_WOW_TRIG_DISCONNECT)
			cw.disconnect = true;
		if (wu->trigger & RF_2A4M1_FW_WOW_TRIG_MAGIC_PKT)
			cw.magic_pkt = true;
		if (wu->trigger & RF_2A4M1_FW_WOW_TRIG_PATTERNS)
			cw.pattern_idx = wu->pattern_idx;
		if (wu->trigger & RF_2A4M1_FW_WOW_TRIG_EAP_IDENT_REQ)
			cw.eap_identity_req = true;
		if (wu->trigger & RF_2A4M1_FW_WOW_TRIG_4WAY_HANDSHAKE)
			cw.four_way_handshake = true;
		if (wu->trigger & RF_2A4M1_FW_WOW_TRIG_GTK_REKEY_FAIL)
			cw.gtk_rekey_failure = true;
		if (dev->ndev)
			cfg80211_report_wowlan_wakeup(&dev->wdev, &cw, GFP_ATOMIC);
	}
#endif
}

#ifdef CONFIG_PM
static const struct wiphy_wowlan_support rf_2a4m1_wowlan_support = {
	.flags = WIPHY_WOWLAN_DISCONNECT |
		 WIPHY_WOWLAN_MAGIC_PKT |
		 WIPHY_WOWLAN_EAP_IDENTITY_REQ |
		 WIPHY_WOWLAN_4WAY_HANDSHAKE |
		 WIPHY_WOWLAN_SUPPORTS_GTK_REKEY |
		 WIPHY_WOWLAN_GTK_REKEY_FAILURE,
	.n_patterns = RF_2A4M1_FW_WOW_MAX_PATTERNS,
	.pattern_min_len = 1,
	.pattern_max_len = RF_2A4M1_FW_WOW_MAX_PAT_LEN,
	.max_pkt_offset = 64,
};

static int rf_2a4m1_cfg_set_rekey_data(struct wiphy *wiphy,
				       struct net_device *ndev,
				       struct cfg80211_gtk_rekey_data *data)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	(void)ndev;
	if (!dev || !data || !data->kek || !data->kck || !data->replay_ctr)
		return -EINVAL;
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0)
	/* Firmware WoWLAN rekey wire format (FW_WOW_CFG_KEY_LEN) is 128-bit KEK/KCK. */
	if (data->kek_len != 16 || data->kck_len != 16)
		return -EOPNOTSUPP;
#endif
	spin_lock_bh(&dev->wow_lock);
	memcpy(dev->wow_kek, data->kek, 16);
	memcpy(dev->wow_kck, data->kck, 16);
	dev->wow_replay_ctr = get_unaligned_be64(data->replay_ctr);
	dev->wow_rekey_valid = true;
	spin_unlock_bh(&dev->wow_lock);
	return 0;
}

static int rf_2a4m1_cfg_suspend(struct wiphy *wiphy,
				struct cfg80211_wowlan *wow)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	struct rf_2a4m1_fw_ctrl_wow_pmf pmf;
	u8 igtk_buf[16], bigtk_buf[16];
	bool mfp_active = false, have_pmf = false;
	u32 trigs = 0;
	int i;

	if (!dev)
		return -EINVAL;
	if (!wow) {
		spin_lock_bh(&dev->wow_lock);
		rf_2a4m1_fw_wow_pat_disarm(&dev->wow);
		memzero_explicit(dev->wow_cfg_buf, sizeof(dev->wow_cfg_buf));
		dev->wow_cfg_len = 0;
		spin_unlock_bh(&dev->wow_lock);
		return 0;
	}
	/* Snapshot SME PMF state under sme_lock before taking wow_lock (spinlock).
	 * FW_CMD_WOW_CONFIG only carries 16-byte BIP-CMAC-128 IGTK/BIGTK. */
	memset(&pmf, 0, sizeof(pmf));
	memset(igtk_buf, 0, sizeof(igtk_buf));
	memset(bigtk_buf, 0, sizeof(bigtk_buf));
	mutex_lock(&dev->sme_lock);
	mfp_active = dev->sme.mfp_active;
	if (mfp_active && dev->sme.igtk.installed &&
	    (dev->sme.igtk.suite == 0 ||
	     dev->sme.igtk.suite == RF_2A4M1_PMF_BIP_CMAC128) &&
	    (dev->sme.igtk.key_len == 0 || dev->sme.igtk.key_len == 16)) {
		pmf.mfp_active = 1u;
		memcpy(igtk_buf, dev->sme.igtk.rf_2a4m1_key, sizeof(igtk_buf));
		pmf.igtk = igtk_buf;
		pmf.igtk_keyid = dev->sme.igtk.key_id;
		pmf.igtk_ipn = dev->sme.igtk.ipn_rx;
		if (dev->sme.bigtk.installed &&
		    (dev->sme.bigtk.suite == 0 ||
		     dev->sme.bigtk.suite == RF_2A4M1_PMF_BIP_CMAC128) &&
		    (dev->sme.bigtk.key_len == 0 ||
		     dev->sme.bigtk.key_len == 16)) {
			pmf.beacon_prot = 1u;
			memcpy(bigtk_buf, dev->sme.bigtk.rf_2a4m1_key,
			       sizeof(bigtk_buf));
			pmf.bigtk = bigtk_buf;
			pmf.bigtk_keyid = dev->sme.bigtk.key_id;
			pmf.bigtk_ipn = dev->sme.bigtk.ipn_rx;
		}
		have_pmf = true;
	}
	mutex_unlock(&dev->sme_lock);

	spin_lock_bh(&dev->wow_lock);
	rf_2a4m1_fw_wow_pat_init(&dev->wow,
				 dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a);
	if (wow->disconnect)
		trigs |= RF_2A4M1_FW_WOW_TRIG_DISCONNECT;
	if (wow->magic_pkt)
		trigs |= RF_2A4M1_FW_WOW_TRIG_MAGIC_PKT;
	if (wow->eap_identity_req)
		trigs |= RF_2A4M1_FW_WOW_TRIG_EAP_IDENT_REQ;
	if (wow->four_way_handshake)
		trigs |= RF_2A4M1_FW_WOW_TRIG_4WAY_HANDSHAKE;
	if (wow->gtk_rekey_failure)
		trigs |= RF_2A4M1_FW_WOW_TRIG_GTK_REKEY_FAIL;
	if (dev->wow_rekey_valid) {
		u8 akm = mfp_active ? 1u /* FW_WOW_AKM_CMAC */ : 0u;

		dev->wow_cfg_len = 0;
		if (rf_2a4m1_fw_ctrl_wow_config_build(
			    dev->wow_kck, dev->wow_kek, akm, 0u /* CCMP128 */,
			    dev->wow_replay_ctr, have_pmf ? &pmf : NULL,
			    dev->wow_cfg_buf, sizeof(dev->wow_cfg_buf),
			    &dev->wow_cfg_len) != 0) {
			memzero_explicit(dev->wow_cfg_buf,
					 sizeof(dev->wow_cfg_buf));
			dev->wow_cfg_len = 0;
		}
	}
	if (wow->n_patterns > 0 && wow->patterns) {
		trigs |= RF_2A4M1_FW_WOW_TRIG_PATTERNS;
		for (i = 0; i < wow->n_patterns &&
		     i < (int)RF_2A4M1_FW_WOW_MAX_PATTERNS; i++) {
			rf_2a4m1_fw_wow_pat_add(&dev->wow,
						wow->patterns[i].pattern,
						wow->patterns[i].mask,
						wow->patterns[i].pattern_len,
						(u16)wow->patterns[i].pkt_offset);
		}
	}
	rf_2a4m1_fw_wow_pat_arm(&dev->wow, trigs);
	{
		u8 cfg_copy[96];
		u32 cfg_len = dev->wow_cfg_len;

		if (cfg_len == 48u || cfg_len == 96u)
			memcpy(cfg_copy, dev->wow_cfg_buf, cfg_len);
		else
			cfg_len = 0;
		spin_unlock_bh(&dev->wow_lock);
		if (cfg_len) {
			int wrc = rf_2a4m1_usb_send_wow_config(dev, cfg_copy, cfg_len);

			if (wrc)
				dev_dbg(dev->dev,
					"wow: FW_CMD_WOW_CONFIG (%u B) rc=%d\n",
					cfg_len, wrc);
			memzero_explicit(cfg_copy, sizeof(cfg_copy));
		}
	}
	memzero_explicit(igtk_buf, sizeof(igtk_buf));
	memzero_explicit(bigtk_buf, sizeof(bigtk_buf));
	memzero_explicit(&pmf, sizeof(pmf));
	if (dev->udev && trigs)
		device_set_wakeup_enable(&dev->udev->dev, true);
	return 0;
}

static int rf_2a4m1_cfg_resume(struct wiphy *wiphy)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	if (!dev)
		return -EINVAL;
	spin_lock_bh(&dev->wow_lock);
	rf_2a4m1_fw_wow_pat_disarm(&dev->wow);
	memzero_explicit(dev->wow_cfg_buf, sizeof(dev->wow_cfg_buf));
	dev->wow_cfg_len = 0;
	spin_unlock_bh(&dev->wow_lock);
	return 0;
}

static void rf_2a4m1_cfg_set_wakeup(struct wiphy *wiphy, bool enabled)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	if (dev && dev->udev)
		device_set_wakeup_enable(&dev->udev->dev, enabled);
}
#endif

static void rf_2a4m1_ibss_stop(struct rf_2a4m1_dev *dev)
{
	if (!dev)
		return;
	cancel_delayed_work_sync(&dev->ibss_bcn_work);
	mutex_lock(&dev->ibss_lock);
	if (dev->ibss.state == RF_2A4M1_IBSS_STATE_JOINED) {
		rf_2a4m1_ibss_leave(&dev->ibss);
		if (dev->ndev)
			netif_carrier_off(dev->ndev);
	}
	mutex_unlock(&dev->ibss_lock);
}

void rf_2a4m1_ibss_bcn_work(struct work_struct *w)
{
	struct rf_2a4m1_dev *dev =
		container_of(to_delayed_work(w), struct rf_2a4m1_dev, ibss_bcn_work);
	u8 bcn[128];
	size_t o = 0;
	int ie_n;
	u16 bi = 100;

	if (!dev || dev->state == RF_2A4M1_STATE_REMOVING ||
	    READ_ONCE(dev->suspended))
		return;
	mutex_lock(&dev->ibss_lock);
	if (dev->ibss.state != RF_2A4M1_IBSS_STATE_JOINED) {
		mutex_unlock(&dev->ibss_lock);
		return;
	}
	bi = dev->ibss.beacon_int_tu ? dev->ibss.beacon_int_tu : 100;
	dev->ibss.tsf_us += (u64)bi * 1024u;
	rf_2a4m1_ibss_prune_peers(&dev->ibss, jiffies_to_msecs(jiffies), 30000u);

	memset(bcn, 0, sizeof(bcn));
	bcn[0] = IEEE80211_FTYPE_MGMT | IEEE80211_STYPE_BEACON;
	eth_broadcast_addr(bcn + 4);
	ether_addr_copy(bcn + 10, dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a);
	ether_addr_copy(bcn + 16, dev->ibss.bssid.a);
	put_unaligned_le64(dev->ibss.tsf_us, bcn + 24);
	put_unaligned_le16(bi, bcn + 32);
	put_unaligned_le16(WLAN_CAPABILITY_IBSS, bcn + 34);
	o = 36;
	/* SSID IE */
	bcn[o++] = WLAN_EID_SSID;
	bcn[o++] = dev->ibss.ssid_len;
	memcpy(bcn + o, dev->ibss.ssid, dev->ibss.ssid_len);
	o += dev->ibss.ssid_len;
	/* Supported Rates (1, 2, 5.5, 11, 6, 12, 24, 54 Mbps) */
	bcn[o++] = WLAN_EID_SUPP_RATES;
	bcn[o++] = 8;
	bcn[o++] = 0x82; bcn[o++] = 0x84; bcn[o++] = 0x8b; bcn[o++] = 0x96;
	bcn[o++] = 0x0c; bcn[o++] = 0x18; bcn[o++] = 0x30; bcn[o++] = 0x6c;
	/* DS Parameter Set */
	bcn[o++] = WLAN_EID_DS_PARAMS;
	bcn[o++] = 1;
	bcn[o++] = dev->ibss.channel;
	/* IBSS Parameter Set IE (EID 6) via core ibss.c */
	ie_n = rf_2a4m1_ibss_ie_build(bcn + o, sizeof(bcn) - o, dev->ibss.atim_window);
	if (ie_n > 0)
		o += (size_t)ie_n;
	mutex_unlock(&dev->ibss_lock);

	(void)rf_2a4m1_ap_mgmt_submit(dev, bcn, o, true);
	if (READ_ONCE(dev->ibss.state) == RF_2A4M1_IBSS_STATE_JOINED &&
	    dev->state != RF_2A4M1_STATE_REMOVING && !READ_ONCE(dev->suspended))
		schedule_delayed_work(&dev->ibss_bcn_work,
				      msecs_to_jiffies(max_t(u16, bi, 50)));
}

static int rf_2a4m1_cfg_join_ibss(struct wiphy *wiphy, struct net_device *ndev,
				  struct cfg80211_ibss_params *params)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	struct ieee80211_channel *chan;
	rf_2a4m1_mac_addr bssid;
	int ch, ret;

	if (!dev || !ndev || !params || !params->ssid || !params->ssid_len ||
	    params->ssid_len > RF_2A4M1_IBSS_MAX_SSID_LEN)
		return -EINVAL;
	if (!ndev->ieee80211_ptr ||
	    ndev->ieee80211_ptr->iftype != NL80211_IFTYPE_ADHOC)
		return -EOPNOTSUPP;
	/* Fail closed: IBSS data TX is currently open-only; never silently
	 * transmit plaintext when userspace requests a protected IBSS. */
	if (params->privacy)
		return -EOPNOTSUPP;
	chan = params->chandef.chan;
	if (!chan || chan->band != NL80211_BAND_2GHZ)
		return -EINVAL;
	ch = ieee80211_frequency_to_channel(chan->center_freq);
	if (ch < 1 || ch > 14)
		return -EINVAL;

	rf_2a4m1_scan_stop(dev);
	rf_2a4m1_roc_cancel_all(dev);
	rf_2a4m1_ibss_stop(dev);

	ret = rf_2a4m1_usb_rx_ensure(dev);
	if (ret)
		return ret;
	ret = rf_2a4m1_do_set_channel_bw(dev, ch,
					 params->chandef.width == NL80211_CHAN_WIDTH_40 ? 40 : 20,
					 params->chandef.center_freq1 < params->chandef.chan->center_freq);
	if (ret)
		return ret;

	if (params->bssid)
		memcpy(bssid.a, params->bssid, ETH_ALEN);
	else
		rf_2a4m1_ibss_generate_bssid(ndev->dev_addr, &bssid);

	mutex_lock(&dev->ibss_lock);
	if (rf_2a4m1_ibss_join(&dev->ibss, params->ssid, (u8)params->ssid_len,
			       &bssid, (u8)ch,
			       params->beacon_interval ? (u16)params->beacon_interval : 100u,
			       0) != RF_2A4M1_S8021X_OK) {
		mutex_unlock(&dev->ibss_lock);
		return -EINVAL;
	}
	rf_2a4m1_usb_set_bssid(dev, dev->ibss.bssid.a);
	mutex_unlock(&dev->ibss_lock);

	netif_carrier_on(ndev);
	netif_wake_queue(ndev);
	{
		u8 ies[36];
		size_t ilen = 0;
		struct cfg80211_bss *bss;

		ies[ilen++] = WLAN_EID_SSID;
		ies[ilen++] = (u8)min_t(size_t, params->ssid_len, 32);
		if (ies[1] > 0) {
			memcpy(ies + ilen, params->ssid, ies[1]);
			ilen += ies[1];
		}
		bss = cfg80211_inform_bss(dev->wiphy, chan, CFG80211_BSS_FTYPE_BEACON,
					  bssid.a, 0, WLAN_CAPABILITY_IBSS,
					  params->beacon_interval ? (u16)params->beacon_interval : 100u,
					  ies, ilen, -5000, GFP_KERNEL);
		if (bss)
			cfg80211_put_bss(dev->wiphy, bss);
	}
	cfg80211_ibss_joined(ndev, bssid.a, chan, GFP_KERNEL);
	schedule_delayed_work(&dev->ibss_bcn_work, msecs_to_jiffies(20));
	return 0;
}

static int rf_2a4m1_cfg_leave_ibss(struct wiphy *wiphy, struct net_device *ndev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	(void)ndev;
	if (!dev)
		return -EINVAL;
	rf_2a4m1_ibss_stop(dev);
	return 0;
}

static void rf_2a4m1_mesh_tx_action_body(struct rf_2a4m1_dev *dev,
					 const u8 *da, const u8 *body,
					 size_t body_len)
{
	u8 frame[192];

	if (!dev || !da || !body || !body_len || 24 + body_len > sizeof(frame))
		return;
	memset(frame, 0, 24);
	frame[0] = IEEE80211_FTYPE_MGMT | IEEE80211_STYPE_ACTION;
	ether_addr_copy(frame + 4, da);
	ether_addr_copy(frame + 10, dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a);
	ether_addr_copy(frame + 16, dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a);
	memcpy(frame + 24, body, body_len);
	(void)rf_2a4m1_ap_mgmt_submit(dev, frame, 24 + body_len, false);
}

static void rf_2a4m1_mesh_stop(struct rf_2a4m1_dev *dev)
{
	int i;

	if (!dev)
		return;
	cancel_delayed_work_sync(&dev->mesh_bcn_work);
	cancel_work_sync(&dev->mesh_preq_work);
	mutex_lock(&dev->mesh_lock);
	if (dev->mesh_joined) {
		for (i = 0; i < RF_2A4M1_MESH_MAX_PEERS; i++) {
			if (dev->mesh_peer_used[i]) {
				u8 body[96];
				size_t blen = rf_2a4m1_mesh_mpm_close(
					&dev->mesh_peers[i],
					55u /* MESH_CLOSE_CLOSE_RCVD */,
					body, sizeof(body));
				if (blen > 0)
					rf_2a4m1_mesh_tx_action_body(
						dev, dev->mesh_peers[i].peer.a,
						body, blen);
				dev->mesh_peer_used[i] = false;
			}
		}
		WRITE_ONCE(dev->mesh_joined, false);
		spin_lock_bh(&dev->mesh_path_lock);
		rf_2a4m1_mesh_path_table_init(&dev->mesh_hwmp.table);
		dev->mesh_path_gen++;
		spin_unlock_bh(&dev->mesh_path_lock);
		if (dev->ndev)
			netif_carrier_off(dev->ndev);
	}
	mutex_unlock(&dev->mesh_lock);
}

void rf_2a4m1_mesh_bcn_work(struct work_struct *w)
{
	struct rf_2a4m1_dev *dev =
		container_of(to_delayed_work(w), struct rf_2a4m1_dev, mesh_bcn_work);
	u8 bcn[160];
	size_t o = 0, n;
	u16 bi = 100;

	if (!dev || dev->state == RF_2A4M1_STATE_REMOVING ||
	    READ_ONCE(dev->suspended))
		return;
	mutex_lock(&dev->mesh_lock);
	if (!dev->mesh_joined) {
		mutex_unlock(&dev->mesh_lock);
		return;
	}
	bi = dev->mesh_beacon_int ? dev->mesh_beacon_int : 100;
	dev->mesh_tsf_us += (u64)bi * 1024u;
	{
		u8 estab = 0;
		int pi;

		for (pi = 0; pi < RF_2A4M1_MESH_MAX_PEERS; pi++)
			if (dev->mesh_peer_used[pi] &&
			    dev->mesh_peers[pi].state == RF_2A4M1_MESH_MPM_ESTAB)
				estab++;
		dev->mesh_cfg.formation_info = (u8)((estab & 0x3fu) << 1);
	}

	memset(bcn, 0, sizeof(bcn));
	bcn[0] = IEEE80211_FTYPE_MGMT | IEEE80211_STYPE_BEACON;
	eth_broadcast_addr(bcn + 4);
	ether_addr_copy(bcn + 10, dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a);
	ether_addr_copy(bcn + 16, dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a);
	put_unaligned_le64(dev->mesh_tsf_us, bcn + 24);
	put_unaligned_le16(bi, bcn + 32);
	put_unaligned_le16(0, bcn + 34);
	o = 36;
	/* Wildcard SSID (len 0) per IEEE 802.11s §14.2.2 */
	bcn[o++] = WLAN_EID_SSID;
	bcn[o++] = 0;
	bcn[o++] = WLAN_EID_SUPP_RATES;
	bcn[o++] = 8;
	bcn[o++] = 0x82; bcn[o++] = 0x84; bcn[o++] = 0x8b; bcn[o++] = 0x96;
	bcn[o++] = 0x0c; bcn[o++] = 0x18; bcn[o++] = 0x30; bcn[o++] = 0x6c;
	bcn[o++] = WLAN_EID_DS_PARAMS;
	bcn[o++] = 1;
	bcn[o++] = dev->mesh_channel;
	n = rf_2a4m1_mesh_id_build(bcn + o, sizeof(bcn) - o, &dev->mesh_id);
	o += n;
	n = rf_2a4m1_mesh_config_build(bcn + o, sizeof(bcn) - o, &dev->mesh_cfg);
	o += n;
	mutex_unlock(&dev->mesh_lock);

	(void)rf_2a4m1_ap_mgmt_submit(dev, bcn, o, true);
	if (READ_ONCE(dev->mesh_joined) && dev->state != RF_2A4M1_STATE_REMOVING &&
	    !READ_ONCE(dev->suspended))
		schedule_delayed_work(&dev->mesh_bcn_work,
				      msecs_to_jiffies(max_t(u16, bi, 50)));
}

static int rf_2a4m1_mesh_peer_slot_locked(struct rf_2a4m1_dev *dev,
					  const u8 *peer_mac, bool create)
{
	int i, free_i = -1;
	rf_2a4m1_mac_addr self_m, peer_m;

	for (i = 0; i < RF_2A4M1_MESH_MAX_PEERS; i++) {
		if (dev->mesh_peer_used[i]) {
			if (ether_addr_equal(dev->mesh_peers[i].peer.a, peer_mac))
				return i;
		} else if (free_i < 0) {
			free_i = i;
		}
	}
	if (!create || free_i < 0)
		return -1;
	memcpy(self_m.a, dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a, ETH_ALEN);
	memcpy(peer_m.a, peer_mac, ETH_ALEN);
	if (++dev->mesh_link_id_next == 0)
		dev->mesh_link_id_next = 1;
	rf_2a4m1_mesh_peer_init(&dev->mesh_peers[free_i], &self_m, &peer_m,
				&dev->mesh_id, &dev->mesh_cfg,
				dev->mesh_link_id_next);
	dev->mesh_peer_used[free_i] = true;
	return free_i;
}

static void rf_2a4m1_mesh_rx_beacon(struct rf_2a4m1_dev *dev, const u8 *frame,
				    size_t len)
{
	const u8 *sa = frame + 10;
	const u8 *self = dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a;
	struct rf_2a4m1_mesh_id mid;
	bool found_id = false;
	size_t pos = 36;
	u8 open_body[128];
	size_t open_len = 0;

	if (ether_addr_equal(sa, self))
		return;
	while (pos + 2 <= len) {
		u8 eid = frame[pos], elen = frame[pos + 1];

		if (pos + 2 + elen > len)
			break;
		if (eid == RF_2A4M1_MESH_EID_ID &&
		    rf_2a4m1_mesh_id_parse(frame + pos, 2 + elen, &mid)) {
			found_id = true;
			break;
		}
		pos += 2 + elen;
	}
	if (!found_id)
		return;

	mutex_lock(&dev->mesh_lock);
	if (dev->mesh_joined && mid.len == dev->mesh_id.len &&
	    memcmp(mid.id, dev->mesh_id.id, mid.len) == 0) {
		int idx = rf_2a4m1_mesh_peer_slot_locked(dev, sa, true);

		if (idx >= 0 && dev->mesh_peers[idx].state == RF_2A4M1_MESH_MPM_IDLE)
			open_len = rf_2a4m1_mesh_mpm_open(&dev->mesh_peers[idx],
							  open_body,
							  sizeof(open_body));
	}
	mutex_unlock(&dev->mesh_lock);

	if (open_len > 0)
		rf_2a4m1_mesh_tx_action_body(dev, sa, open_body, open_len);
}

static void rf_2a4m1_mesh_rx_hwmp(struct rf_2a4m1_dev *dev, const u8 *sa,
				  const u8 *ies, size_t ies_len)
{
	rf_2a4m1_mac_addr tx_mac;
	size_t pos = 0;
	u8 prep_ie[64];
	size_t prep_len = 0;
	bool send_prep = false;

	memcpy(tx_mac.a, sa, ETH_ALEN);
	spin_lock_bh(&dev->mesh_path_lock);
	while (pos + 2 <= ies_len) {
		u8 eid = ies[pos], elen = ies[pos + 1];

		if (pos + 2 + elen > ies_len)
			break;
		if (eid == 130u /* MESH_EID_PREQ */) {
			size_t out_len = 0;

			if (rf_2a4m1_mesh_hwmp_rx_preq(&dev->mesh_hwmp,
						       ies + pos, 2 + elen,
						       &tx_mac, 100u,
						       prep_ie, sizeof(prep_ie),
						       &out_len) == 0) {
				dev->mesh_path_gen++;
				if (out_len > 0 && !send_prep) {
					prep_len = out_len;
					send_prep = true;
				}
			}
		} else if (eid == 131u /* MESH_EID_PREP */) {
			if (rf_2a4m1_mesh_hwmp_rx_prep(&dev->mesh_hwmp,
						       ies + pos, 2 + elen,
						       &tx_mac, 100u) == 0)
				dev->mesh_path_gen++;
		} else if (eid == 132u /* MESH_EID_PERR */) {
			if (rf_2a4m1_mesh_hwmp_rx_perr(&dev->mesh_hwmp,
						       ies + pos, 2 + elen,
						       &tx_mac) > 0)
				dev->mesh_path_gen++;
		}
		pos += 2 + elen;
	}
	spin_unlock_bh(&dev->mesh_path_lock);

	if (send_prep && prep_len > 0 && 2 + prep_len <= 128) {
		u8 body[128];

		body[0] = 13u; /* IEEE 802.11s Mesh Action */
		body[1] = 1u;  /* HWMP Mesh Path Selection */
		memcpy(body + 2, prep_ie, prep_len);
		rf_2a4m1_mesh_tx_action_body(dev, sa, body, 2 + prep_len);
	}
}

/* Routes and data are taken only from a neighbour the peering is complete with. */
bool rf_2a4m1_mesh_is_peer(struct rf_2a4m1_dev *dev, const u8 *mac)
{
	bool yes = false;
	int i;

	mutex_lock(&dev->mesh_lock);
	for (i = 0; i < RF_2A4M1_MESH_MAX_PEERS; i++)
		if (dev->mesh_peer_used[i] &&
		    dev->mesh_peers[i].state == RF_2A4M1_MESH_MPM_ESTAB &&
		    ether_addr_equal(dev->mesh_peers[i].peer.a, mac))
			yes = true;
	mutex_unlock(&dev->mesh_lock);
	return yes;
}

void rf_2a4m1_mesh_preq_work(struct work_struct *work)
{
	struct rf_2a4m1_dev *dev = container_of(work, struct rf_2a4m1_dev,
						mesh_preq_work);
	static const u8 bcast[ETH_ALEN] = {
		0xff, 0xff, 0xff, 0xff, 0xff, 0xff
	};
	rf_2a4m1_mac_addr target;
	u8 preq_ie[64], body[80];
	size_t preq_len = 0;
	bool pending;

	if (dev->state == RF_2A4M1_STATE_REMOVING ||
	    READ_ONCE(dev->suspended))
		return;

	spin_lock_bh(&dev->mesh_path_lock);
	pending = dev->mesh_preq_pending;
	if (pending) {
		memcpy(target.a, dev->mesh_preq_dst, ETH_ALEN);
		dev->mesh_preq_pending = false;
		if (READ_ONCE(dev->mesh_joined))
			preq_len = rf_2a4m1_mesh_hwmp_start_preq(
				&dev->mesh_hwmp, &target, ++dev->mesh_disc_id,
				31u, 5000u, preq_ie, sizeof(preq_ie));
	}
	spin_unlock_bh(&dev->mesh_path_lock);

	if (pending && preq_len > 0 && 2 + preq_len <= sizeof(body)) {
		body[0] = 13u; /* IEEE 802.11s Mesh Action */
		body[1] = 1u;  /* HWMP Mesh Path Selection */
		memcpy(body + 2, preq_ie, preq_len);
		rf_2a4m1_mesh_tx_action_body(dev, bcast, body, 2 + preq_len);
	}
}

void rf_2a4m1_mesh_rx_action(struct rf_2a4m1_dev *dev, const u8 *frame,
			     size_t len)
{
	const u8 *da, *sa, *self;
	rf_2a4m1_mac_addr src;
	u8 reply[128];
	size_t reply_len = 0;
	bool became_estab = false, left_estab = false;

	if (!dev || !frame || len < 26)
		return;
	da = frame + 4;
	sa = frame + 10;
	self = dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a;
	if (ether_addr_equal(sa, self))
		return;

	/* Category 13: IEEE 802.11s Mesh Action (action 1 = HWMP Path Selection). */
	if (frame[24] == 13u && frame[25] == 1u) {
		if (!ether_addr_equal(da, self) && !is_multicast_ether_addr(da))
			return;
		if (READ_ONCE(dev->mesh_joined) && len > 26 && rf_2a4m1_mesh_is_peer(dev, sa))
			rf_2a4m1_mesh_rx_hwmp(dev, sa, frame + 26, len - 26);
		return;
	}

	if (frame[24] != RF_2A4M1_MESH_CAT_SELF_PROTECTED)
		return;
	if (!ether_addr_equal(da, self))
		return;
	memcpy(src.a, sa, ETH_ALEN);

	mutex_lock(&dev->mesh_lock);
	if (dev->mesh_joined) {
		int idx = rf_2a4m1_mesh_peer_slot_locked(dev, sa, true);

		if (idx >= 0) {
			u8 prev = dev->mesh_peers[idx].state;

			(void)rf_2a4m1_mesh_mpm_rx(&dev->mesh_peers[idx], &src,
						   frame + 24, len - 24,
						   reply, sizeof(reply),
						   &reply_len);
			if (prev != RF_2A4M1_MESH_MPM_ESTAB &&
			    dev->mesh_peers[idx].state == RF_2A4M1_MESH_MPM_ESTAB)
				became_estab = true;
			else if (prev == RF_2A4M1_MESH_MPM_ESTAB &&
				 dev->mesh_peers[idx].state != RF_2A4M1_MESH_MPM_ESTAB)
				left_estab = true;
		}
	}
	mutex_unlock(&dev->mesh_lock);

	if (became_estab) {
		spin_lock_bh(&dev->mesh_path_lock);
		if (rf_2a4m1_mesh_path_update(&dev->mesh_hwmp.table, &src, &src,
					      1u, 100u, 1u, 5000u))
			dev->mesh_path_gen++;
		spin_unlock_bh(&dev->mesh_path_lock);
	} else if (left_estab) {
		int pi;

		spin_lock_bh(&dev->mesh_path_lock);
		for (pi = 0; pi < RF_2A4M1_MESH_MAX_PATHS; pi++) {
			struct rf_2a4m1_mesh_path *mp = &dev->mesh_hwmp.table.paths[pi];

			if (mp->valid &&
			    (ether_addr_equal(mp->dest.a, sa) ||
			     ether_addr_equal(mp->next_hop.a, sa))) {
				if (rf_2a4m1_mesh_path_invalidate(
					    &dev->mesh_hwmp.table, &mp->dest))
					dev->mesh_path_gen++;
			}
		}
		spin_unlock_bh(&dev->mesh_path_lock);
	}

	if (reply_len > 0)
		rf_2a4m1_mesh_tx_action_body(dev, sa, reply, reply_len);
}

static int rf_2a4m1_cfg_add_mpath(struct wiphy *wiphy, struct net_device *ndev,
				  const u8 *dst, const u8 *next_hop)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	rf_2a4m1_mac_addr d, nh;
	bool ok;

	(void)ndev;
	if (!dev || !dst || !next_hop || !READ_ONCE(dev->mesh_joined))
		return -EINVAL;
	memcpy(d.a, dst, ETH_ALEN);
	memcpy(nh.a, next_hop, ETH_ALEN);
	spin_lock_bh(&dev->mesh_path_lock);
	ok = rf_2a4m1_mesh_path_update(&dev->mesh_hwmp.table, &d, &nh,
				       1u, 100u, 1u, 5000u);
	if (ok)
		dev->mesh_path_gen++;
	spin_unlock_bh(&dev->mesh_path_lock);
	return 0;
}

static int rf_2a4m1_cfg_del_mpath(struct wiphy *wiphy, struct net_device *ndev,
				  const u8 *dst)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	int i;

	(void)ndev;
	if (!dev || !READ_ONCE(dev->mesh_joined))
		return -ENOENT;
	spin_lock_bh(&dev->mesh_path_lock);
	if (!dst) {
		rf_2a4m1_mesh_path_table_init(&dev->mesh_hwmp.table);
		dev->mesh_path_gen++;
		spin_unlock_bh(&dev->mesh_path_lock);
		return 0;
	}
	for (i = 0; i < RF_2A4M1_MESH_MAX_PATHS; i++) {
		if (dev->mesh_hwmp.table.paths[i].valid &&
		    ether_addr_equal(dev->mesh_hwmp.table.paths[i].dest.a, dst)) {
			rf_2a4m1_mesh_path_invalidate(
				&dev->mesh_hwmp.table,
				&dev->mesh_hwmp.table.paths[i].dest);
			dev->mesh_path_gen++;
			spin_unlock_bh(&dev->mesh_path_lock);
			return 0;
		}
	}
	spin_unlock_bh(&dev->mesh_path_lock);
	return -ENOENT;
}

static int rf_2a4m1_cfg_change_mpath(struct wiphy *wiphy,
				     struct net_device *ndev,
				     const u8 *dst, const u8 *next_hop)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	rf_2a4m1_mac_addr d, nh;
	struct rf_2a4m1_mesh_path *mp;

	(void)ndev;
	if (!dev || !dst || !next_hop || !READ_ONCE(dev->mesh_joined))
		return -ENOENT;
	memcpy(d.a, dst, ETH_ALEN);
	memcpy(nh.a, next_hop, ETH_ALEN);
	spin_lock_bh(&dev->mesh_path_lock);
	mp = rf_2a4m1_mesh_path_lookup(&dev->mesh_hwmp.table, &d);
	if (!mp) {
		spin_unlock_bh(&dev->mesh_path_lock);
		return -ENOENT;
	}
	mp->next_hop = nh;
	dev->mesh_path_gen++;
	spin_unlock_bh(&dev->mesh_path_lock);
	return 0;
}

static int rf_2a4m1_cfg_update_ft_ies(struct wiphy *wiphy,
				      struct net_device *ndev,
				      struct cfg80211_update_ft_ies_params *ftie)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	(void)ndev;
	if (!dev || !ftie)
		return -EINVAL;
	if (ftie->ie_len > sizeof(dev->ft_ies) || (ftie->ie_len > 0 && !ftie->ie))
		return -EINVAL;
	mutex_lock(&dev->sme_lock);
	dev->ft_mdid = ftie->md;
	dev->ft_ies_len = ftie->ie_len;
	if (ftie->ie_len > 0)
		memcpy(dev->ft_ies, ftie->ie, ftie->ie_len);
	else
		memzero_explicit(dev->ft_ies, sizeof(dev->ft_ies));
	dev->ft_ies_valid = ftie->ie_len > 0;
	if (!dev->sme.ft)
		rf_2a4m1_sme_ft_attach(&dev->sme, &dev->sme_ft);
	rf_2a4m1_sme_set_ft(&dev->sme, ftie->md,
			    dev->connect_ssid, dev->connect_ssid_len,
			    dev->connect_bssid, ETH_ALEN);
	if (ftie->ie_len > 0)
		rf_2a4m1_sme_set_assoc_ies(&dev->sme, dev->ft_ies,
					   min_t(size_t, dev->ft_ies_len,
						 sizeof(dev->sme.assoc_ies)));
	mutex_unlock(&dev->sme_lock);
	return 0;
}

static void rf_2a4m1_mesh_fill_mpath(const struct rf_2a4m1_mesh_path *mp,
				     int gen, u8 *next_hop,
				     struct mpath_info *pinfo)
{
	ether_addr_copy(next_hop, mp->next_hop.a);
	memset(pinfo, 0, sizeof(*pinfo));
	pinfo->filled = MPATH_INFO_SN | MPATH_INFO_METRIC |
			MPATH_INFO_EXPTIME | MPATH_INFO_FLAGS |
			MPATH_INFO_HOP_COUNT;
	pinfo->sn = mp->sn;
	pinfo->metric = mp->metric;
	pinfo->exptime = mp->lifetime;
	pinfo->flags = 0x01u | 0x04u; /* MESH_PATH_ACTIVE | MESH_PATH_RESOLVED */
	pinfo->hop_count = mp->hop_count;
	pinfo->generation = gen;
}

static int rf_2a4m1_cfg_get_mpath(struct wiphy *wiphy, struct net_device *ndev,
				  u8 *dst, u8 *next_hop,
				  struct mpath_info *pinfo)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	rf_2a4m1_mac_addr key;
	struct rf_2a4m1_mesh_path *mp;
	int ret = -ENOENT;

	(void)ndev;
	if (!dev || !dst || !next_hop || !pinfo || !READ_ONCE(dev->mesh_joined))
		return -ENOENT;
	memcpy(key.a, dst, ETH_ALEN);
	spin_lock_bh(&dev->mesh_path_lock);
	mp = rf_2a4m1_mesh_path_lookup(&dev->mesh_hwmp.table, &key);
	if (mp) {
		rf_2a4m1_mesh_fill_mpath(mp, dev->mesh_path_gen, next_hop, pinfo);
		ret = 0;
	}
	spin_unlock_bh(&dev->mesh_path_lock);
	return ret;
}

static int rf_2a4m1_cfg_dump_mpath(struct wiphy *wiphy, struct net_device *ndev,
				   int idx, u8 *dst, u8 *next_hop,
				   struct mpath_info *pinfo)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	int i, n = 0, ret = -ENOENT;

	(void)ndev;
	if (!dev || !dst || !next_hop || !pinfo || !READ_ONCE(dev->mesh_joined))
		return -ENOENT;
	spin_lock_bh(&dev->mesh_path_lock);
	for (i = 0; i < RF_2A4M1_MESH_MAX_PATHS; i++) {
		const struct rf_2a4m1_mesh_path *mp = &dev->mesh_hwmp.table.paths[i];

		if (!mp->valid)
			continue;
		if (n == idx) {
			ether_addr_copy(dst, mp->dest.a);
			rf_2a4m1_mesh_fill_mpath(mp, dev->mesh_path_gen,
						 next_hop, pinfo);
			ret = 0;
			break;
		}
		n++;
	}
	spin_unlock_bh(&dev->mesh_path_lock);
	return ret;
}

static int rf_2a4m1_cfg_tdls_oper(struct wiphy *wiphy, struct net_device *ndev,
				  const u8 *peer,
				  enum nl80211_tdls_operation oper)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	int ti, slot = -1;

	if (!dev || !ndev || !peer || !is_valid_ether_addr(peer))
		return -EINVAL;
	if (!rf_2a4m1_link_up(dev))
		return -ENOLINK;

	switch (oper) {
	case NL80211_TDLS_ENABLE_LINK:
		spin_lock_bh(&dev->tdls_lock);
		for (ti = 0; ti < RF_2A4M1_TDLS_MAX_PEERS; ti++) {
			if (dev->tdls_peers[ti].used &&
			    ether_addr_equal(dev->tdls_peers[ti].mac, peer)) {
				slot = ti;
				break;
			}
			if (!dev->tdls_peers[ti].used && slot < 0)
				slot = ti;
		}
		if (slot >= 0) {
			dev->tdls_peers[slot].used = true;
			ether_addr_copy(dev->tdls_peers[slot].mac, peer);
			dev->tdls_peers[slot].enabled = true;
		}
		spin_unlock_bh(&dev->tdls_lock);
		return slot >= 0 ? 0 : -ENOSPC;
	case NL80211_TDLS_DISABLE_LINK:
	case NL80211_TDLS_TEARDOWN:
		spin_lock_bh(&dev->tdls_lock);
		for (ti = 0; ti < RF_2A4M1_TDLS_MAX_PEERS; ti++) {
			if (dev->tdls_peers[ti].used &&
			    ether_addr_equal(dev->tdls_peers[ti].mac, peer)) {
				memzero_explicit(&dev->tdls_peers[ti],
						 sizeof(dev->tdls_peers[ti]));
				break;
			}
		}
		spin_unlock_bh(&dev->tdls_lock);
		return 0;
	case NL80211_TDLS_SETUP:
	case NL80211_TDLS_DISCOVERY_REQ:
		return 0;
	default:
		return -EOPNOTSUPP;
	}
}

static int rf_2a4m1_cfg_get_mesh_config(struct wiphy *wiphy,
					struct net_device *ndev,
					struct mesh_config *conf)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	(void)ndev;
	if (!dev || !conf)
		return -EINVAL;
	mutex_lock(&dev->mesh_lock);
	*conf = dev->mesh_kcfg;
	mutex_unlock(&dev->mesh_lock);
	return 0;
}

static int rf_2a4m1_cfg_update_mesh_config(struct wiphy *wiphy,
					   struct net_device *ndev, u32 mask,
					   const struct mesh_config *nconf)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	(void)ndev;
	if (!dev || !nconf)
		return -EINVAL;
	mutex_lock(&dev->mesh_lock);
	if (mask & BIT(NL80211_MESHCONF_TTL - 1))
		dev->mesh_kcfg.dot11MeshTTL = nconf->dot11MeshTTL ? nconf->dot11MeshTTL : 31u;
	if (mask & BIT(NL80211_MESHCONF_ELEMENT_TTL - 1))
		dev->mesh_kcfg.element_ttl = nconf->element_ttl ? nconf->element_ttl : 31u;
	if (mask & BIT(NL80211_MESHCONF_AUTO_OPEN_PLINKS - 1))
		dev->mesh_kcfg.auto_open_plinks = nconf->auto_open_plinks;
	if (mask & BIT(NL80211_MESHCONF_MAX_PEER_LINKS - 1))
		dev->mesh_kcfg.dot11MeshMaxPeerLinks =
			min_t(u16, nconf->dot11MeshMaxPeerLinks, RF_2A4M1_MESH_MAX_PEERS);
	if (mask & BIT(NL80211_MESHCONF_FORWARDING - 1)) {
		dev->mesh_kcfg.dot11MeshForwarding = nconf->dot11MeshForwarding;
		if (nconf->dot11MeshForwarding)
			dev->mesh_cfg.capability |= 0x08u;
		else
			dev->mesh_cfg.capability &= (u8)~0x08u;
	}
	if (mask & BIT(NL80211_MESHCONF_HWMP_ACTIVE_PATH_TIMEOUT - 1))
		dev->mesh_kcfg.dot11MeshHWMPactivePathTimeout =
			nconf->dot11MeshHWMPactivePathTimeout;
	mutex_unlock(&dev->mesh_lock);
	return 0;
}

static int rf_2a4m1_cfg_join_mesh(struct wiphy *wiphy, struct net_device *ndev,
				  const struct mesh_config *conf,
				  const struct mesh_setup *setup)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	struct ieee80211_channel *chan;
	int ch, ret;

	(void)conf;
	if (!dev || !ndev || !setup || !setup->mesh_id || !setup->mesh_id_len ||
	    setup->mesh_id_len > RF_2A4M1_MESH_MAX_ID_LEN)
		return -EINVAL;
	if (!ndev->ieee80211_ptr ||
	    ndev->ieee80211_ptr->iftype != NL80211_IFTYPE_MESH_POINT)
		return -EOPNOTSUPP;
	/* Fail closed: mesh data TX is currently open-only; never silently
	 * transmit plaintext when userspace requests a secured 802.11s mesh. */
	if (setup->is_secure)
		return -EOPNOTSUPP;
	chan = setup->chandef.chan;
	if (!chan || chan->band != NL80211_BAND_2GHZ)
		return -EINVAL;
	ch = ieee80211_frequency_to_channel(chan->center_freq);
	if (ch < 1 || ch > 14)
		return -EINVAL;

	rf_2a4m1_scan_stop(dev);
	rf_2a4m1_roc_cancel_all(dev);
	rf_2a4m1_mesh_stop(dev);

	ret = rf_2a4m1_usb_rx_ensure(dev);
	if (ret)
		return ret;
	ret = rf_2a4m1_do_set_channel_bw(dev, ch,
					 setup->chandef.width == NL80211_CHAN_WIDTH_40 ? 40 : 20,
					 setup->chandef.center_freq1 < setup->chandef.chan->center_freq);
	if (ret)
		return ret;

	mutex_lock(&dev->mesh_lock);
	memset(&dev->mesh_id, 0, sizeof(dev->mesh_id));
	dev->mesh_id.len = setup->mesh_id_len;
	memcpy(dev->mesh_id.id, setup->mesh_id, setup->mesh_id_len);
	memset(&dev->mesh_cfg, 0, sizeof(dev->mesh_cfg));
	dev->mesh_cfg.path_sel_proto = 1u;  /* IEEE 802.11s HWMP */
	dev->mesh_cfg.path_sel_metric = 1u; /* Airtime Link Metric */
	dev->mesh_cfg.sync_method = 1u;     /* Neighbor Offset */
	dev->mesh_cfg.capability = 0x01u | 0x08u; /* Accept Peerings | Forwarding */
	memset(&dev->mesh_kcfg, 0, sizeof(dev->mesh_kcfg));
	if (conf)
		dev->mesh_kcfg = *conf;
	if (!dev->mesh_kcfg.dot11MeshTTL)
		dev->mesh_kcfg.dot11MeshTTL = 31u;
	if (!dev->mesh_kcfg.element_ttl)
		dev->mesh_kcfg.element_ttl = 31u;
	if (!dev->mesh_kcfg.dot11MeshMaxPeerLinks ||
	    dev->mesh_kcfg.dot11MeshMaxPeerLinks > RF_2A4M1_MESH_MAX_PEERS)
		dev->mesh_kcfg.dot11MeshMaxPeerLinks = RF_2A4M1_MESH_MAX_PEERS;
	if (!dev->mesh_kcfg.dot11MeshHWMPactivePathTimeout)
		dev->mesh_kcfg.dot11MeshHWMPactivePathTimeout = 5000u;
	if (!conf) {
		dev->mesh_kcfg.dot11MeshForwarding = true;
		dev->mesh_kcfg.auto_open_plinks = true;
	}
	if (!dev->mesh_kcfg.dot11MeshForwarding)
		dev->mesh_cfg.capability &= (u8)~0x08u;
	dev->mesh_channel = (u8)ch;
	dev->mesh_beacon_int = setup->beacon_interval ? setup->beacon_interval : 100u;
	dev->mesh_tsf_us = 0;
	memset(dev->mesh_peer_used, 0, sizeof(dev->mesh_peer_used));
	{
		rf_2a4m1_mac_addr self_mac;

		memcpy(self_mac.a, ndev->dev_addr, ETH_ALEN);
		spin_lock_bh(&dev->mesh_path_lock);
		rf_2a4m1_mesh_hwmp_init(&dev->mesh_hwmp, &self_mac);
		dev->mesh_path_gen++;
		spin_unlock_bh(&dev->mesh_path_lock);
	}
	rf_2a4m1_usb_set_bssid(dev, ndev->dev_addr);
	WRITE_ONCE(dev->mesh_joined, true);
	mutex_unlock(&dev->mesh_lock);

	netif_carrier_on(ndev);
	netif_wake_queue(ndev);
	schedule_delayed_work(&dev->mesh_bcn_work, msecs_to_jiffies(20));
	return 0;
}

static int rf_2a4m1_cfg_leave_mesh(struct wiphy *wiphy, struct net_device *ndev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	(void)ndev;
	if (!dev)
		return -EINVAL;
	rf_2a4m1_mesh_stop(dev);
	return 0;
}

static void rf_2a4m1_cfg_abort_scan(struct wiphy *wiphy,
				    struct wireless_dev *wdev)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	(void)wdev;
	if (dev)
		rf_2a4m1_scan_stop(dev);
}

static int rf_2a4m1_cfg_set_txq_params(struct wiphy *wiphy,
				       struct net_device *ndev,
				       struct ieee80211_txq_params *params)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	u8 core_ac;

	(void)ndev;
	if (!dev || !params)
		return -EINVAL;
	if (params->aifs < 1 || params->aifs > 15 ||
	    params->cwmin > params->cwmax)
		return -EINVAL;
	switch (params->ac) {
	case NL80211_AC_VO: core_ac = 3; break;
	case NL80211_AC_VI: core_ac = 2; break;
	case NL80211_AC_BE: core_ac = 1; break;
	case NL80211_AC_BK: core_ac = 0; break;
	default: return -EINVAL;
	}
	dev->ap_lmac.ac[core_ac].aifsn  = params->aifs;
	dev->ap_lmac.ac[core_ac].cw_min = params->cwmin;
	dev->ap_lmac.ac[core_ac].cw_max = params->cwmax;
	dev->ap_lmac.ac[core_ac].txop   = params->txop;
	if (dev->hw_inited && dev->hal.ops && dev->hal.ops->set_lower_mac)
		return dev->hal.ops->set_lower_mac(&dev->hal, &dev->ap_lmac);
	return 0;
}

static int rf_2a4m1_cfg_set_qos_map(struct wiphy *wiphy,
				    struct net_device *ndev,
				    struct cfg80211_qos_map *qos_map)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);
	u8 lut[64];
	int i, d;

	(void)ndev;
	if (!dev)
		return -EINVAL;
	if (qos_map) {
		/* Unmapped DSCPs default to UP 0 per IEEE 802.11-2020 / cfg80211_classify8021d. */
		memset(lut, 0, sizeof(lut));
		for (i = 7; i >= 0; i--) {
			u8 lo = qos_map->up[i].low;
			u8 hi = qos_map->up[i].high;

			if (lo == 255 || lo > hi)
				continue;
			for (d = lo; d <= hi && d < 64; d++)
				lut[d] = (u8)i;
		}
		for (i = min_t(int, qos_map->num_des, 21) - 1; i >= 0; i--) {
			u8 dscp = qos_map->dscp_exception[i].dscp;

			if (dscp < 64)
				lut[dscp] = qos_map->dscp_exception[i].up & 7u;
		}
	}
	spin_lock_bh(&dev->qos_map_lock);
	if (qos_map) {
		for (d = 0; d < 64; d++)
			WRITE_ONCE(dev->qos_map_lut[d], lut[d]);
		smp_wmb();
		WRITE_ONCE(dev->qos_map_valid, true);
	} else {
		WRITE_ONCE(dev->qos_map_valid, false);
	}
	spin_unlock_bh(&dev->qos_map_lock);
	return 0;
}

static const struct cfg80211_ops rf_2a4m1_cfg80211_ops = {
#ifdef CONFIG_PM
	.suspend		= rf_2a4m1_cfg_suspend,
	.resume			= rf_2a4m1_cfg_resume,
	.set_wakeup		= rf_2a4m1_cfg_set_wakeup,
	.set_rekey_data		= rf_2a4m1_cfg_set_rekey_data,
#endif
	.scan			= rf_2a4m1_cfg_scan,
	.abort_scan		= rf_2a4m1_cfg_abort_scan,
	.set_txq_params		= rf_2a4m1_cfg_set_txq_params,
	.set_qos_map		= rf_2a4m1_cfg_set_qos_map,
	.connect		= rf_2a4m1_cfg_connect,
	.disconnect		= rf_2a4m1_cfg_disconnect,
	.add_key		= rf_2a4m1_cfg_add_key,
	.get_key		= rf_2a4m1_cfg_get_key,
	.del_key		= rf_2a4m1_cfg_del_key,
	.set_default_key	= rf_2a4m1_cfg_set_default_key,
	.set_default_mgmt_key	= rf_2a4m1_cfg_set_default_mgmt_key,
	.add_virtual_intf	= rf_2a4m1_cfg_add_iface,
	.del_virtual_intf	= rf_2a4m1_cfg_del_iface,
	.change_virtual_intf	= rf_2a4m1_cfg_change_iface,
	.start_ap		= rf_2a4m1_cfg_start_ap,
	.change_beacon		= rf_2a4m1_cfg_change_beacon,
	.channel_switch		= rf_2a4m1_cfg_channel_switch,
	.stop_ap		= rf_2a4m1_cfg_stop_ap,
	.add_station		= rf_2a4m1_cfg_add_station,
	.del_station		= rf_2a4m1_cfg_del_station,
	.change_station		= rf_2a4m1_cfg_change_station,
	.change_bss		= rf_2a4m1_cfg_change_bss,
	.mgmt_tx		= rf_2a4m1_cfg_mgmt_tx,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(7, 3, 0)
	.probe_peer		= rf_2a4m1_cfg_probe_peer,
#else
	.probe_client		= rf_2a4m1_cfg_probe_client,
#endif
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 8, 0)
	.update_mgmt_frame_registrations = rf_2a4m1_cfg_update_mgmt_regs,
#else
	.mgmt_frame_register	= rf_2a4m1_cfg_mgmt_frame_register,
#endif
	.set_monitor_channel	= rf_2a4m1_cfg_set_monitor_channel,
	.get_station		= rf_2a4m1_cfg_get_station,
	.dump_station		= rf_2a4m1_cfg_dump_station,
	.set_power_mgmt		= rf_2a4m1_cfg_set_power_mgmt,
	.set_wiphy_params	= rf_2a4m1_cfg_set_wiphy_params,
	.remain_on_channel	= rf_2a4m1_cfg_remain_on_channel,
	.cancel_remain_on_channel = rf_2a4m1_cfg_cancel_roc,
	.set_tx_power		= rf_2a4m1_cfg_set_tx_power,
	.get_tx_power		= rf_2a4m1_cfg_get_tx_power,
	.get_channel		= rf_2a4m1_cfg_get_channel,
	.dump_survey		= rf_2a4m1_cfg_dump_survey,
	.set_pmksa		= rf_2a4m1_cfg_set_pmksa,
	.del_pmksa		= rf_2a4m1_cfg_del_pmksa,
	.flush_pmksa		= rf_2a4m1_cfg_flush_pmksa,
	.set_bitrate_mask	= rf_2a4m1_cfg_set_bitrate_mask,
	.set_antenna		= rf_2a4m1_cfg_set_antenna,
	.get_antenna		= rf_2a4m1_cfg_get_antenna,
	.set_cqm_rssi_config	= rf_2a4m1_cfg_set_cqm_rssi_config,
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 11, 0)
	.set_sar_specs		= rf_2a4m1_cfg_set_sar_specs,
#endif
	.sched_scan_start	= rf_2a4m1_cfg_sched_scan_start,
	.sched_scan_stop	= rf_2a4m1_cfg_sched_scan_stop,
	.tdls_mgmt		= rf_2a4m1_cfg_tdls_mgmt,
	.tdls_oper		= rf_2a4m1_cfg_tdls_oper,
	.join_ibss		= rf_2a4m1_cfg_join_ibss,
	.leave_ibss		= rf_2a4m1_cfg_leave_ibss,
	.get_mesh_config	= rf_2a4m1_cfg_get_mesh_config,
	.update_mesh_config	= rf_2a4m1_cfg_update_mesh_config,
	.join_mesh		= rf_2a4m1_cfg_join_mesh,
	.leave_mesh		= rf_2a4m1_cfg_leave_mesh,
	.add_mpath		= rf_2a4m1_cfg_add_mpath,
	.del_mpath		= rf_2a4m1_cfg_del_mpath,
	.change_mpath		= rf_2a4m1_cfg_change_mpath,
	.get_mpath		= rf_2a4m1_cfg_get_mpath,
	.dump_mpath		= rf_2a4m1_cfg_dump_mpath,
	.update_ft_ies		= rf_2a4m1_cfg_update_ft_ies,
};

/* ================================================================== */
/* PB1: Regulatory domain (world-safe default "00" + reg_notifier).   */
/* ================================================================== */
static const struct ieee80211_regdomain rf_2a4m1_regdom_world = {
	.n_reg_rules = 2,
	.alpha2 = "00",
	.reg_rules = {
		REG_RULE(2412 - 10, 2462 + 10, 40, 0, 20, 0),
		REG_RULE(2467 - 10, 2472 + 10, 20, 0, 20, NL80211_RRF_NO_IR),
	},
};

static bool rf_2a4m1_alpha2_valid(const char *cc)
{
	return cc && cc[0] >= 'A' && cc[0] <= 'Z' &&
	       cc[1] >= 'A' && cc[1] <= 'Z' && cc[2] == '\0';
}

static void rf_2a4m1_reg_sync_limits(struct rf_2a4m1_dev *dev)
{
	struct ieee80211_supported_band *sband;
	unsigned int i;

	if (!dev || !dev->wiphy)
		return;
	sband = dev->wiphy->bands[NL80211_BAND_2GHZ];
	if (!sband)
		return;
	mutex_lock(&dev->txpwr_lock);
	for (i = 0; i < sband->n_channels; i++) {
		int ch = sband->channels[i].hw_value;
		int pwr = sband->channels[i].max_reg_power;

		if (ch < 1 || ch > 14)
			continue;
		if (pwr <= 0)
			pwr = 20;
		else if (pwr > 30)
			pwr = 30;
		dev->reg_pwr_dbm[ch - 1] = (u8)pwr;
		rf_2a4m1_txpwr_set_reg_chan(&dev->txpwr, (u8)ch, pwr * 4);
	}
	rf_2a4m1_usb_apply_tx_power_locked(dev);
	mutex_unlock(&dev->txpwr_lock);
}

static void rf_2a4m1_reg_notifier(struct wiphy *wiphy,
				  struct regulatory_request *request)
{
	struct rf_2a4m1_dev *dev = rf_2a4m1_from_wiphy(wiphy);

	if (!dev || !request)
		return;
	dev->reg_alpha2[0] = request->alpha2[0];
	dev->reg_alpha2[1] = request->alpha2[1];
	dev->reg_alpha2[2] = '\0';
	dev->reg_updates++;
	rf_2a4m1_reg_sync_limits(dev);
	if (dev->dev)
		dev_info(dev->dev,
			 "regdomain -> %c%c (updates=%u, max_reg_power ch1=%u ch11=%u ch13=%u dBm)\n",
			 dev->reg_alpha2[0], dev->reg_alpha2[1],
			 dev->reg_updates, dev->reg_pwr_dbm[0],
			 dev->reg_pwr_dbm[10], dev->reg_pwr_dbm[12]);
}

static const struct ieee80211_iface_limit rf_2a4m1_iface_limits[] = {
	{
		.max = 1,
		.types = BIT(NL80211_IFTYPE_STATION) |
			 BIT(NL80211_IFTYPE_AP) |
			 BIT(NL80211_IFTYPE_ADHOC) |
			 BIT(NL80211_IFTYPE_MESH_POINT) |
			 BIT(NL80211_IFTYPE_P2P_CLIENT) |
			 BIT(NL80211_IFTYPE_P2P_GO),
	},
	{
		.max = 1,
		.types = BIT(NL80211_IFTYPE_MONITOR),
	},
};

static const struct ieee80211_iface_combination rf_2a4m1_iface_comb[] = {
	{
		.limits = rf_2a4m1_iface_limits,
		.n_limits = ARRAY_SIZE(rf_2a4m1_iface_limits),
		.max_interfaces = 2,
		.num_different_channels = 1,
	},
};

/* ================================================================== */
/* Registration.                                                      */
/* ================================================================== */
struct wiphy *rf_2a4m1_wiphy_alloc(struct device *parent)
{
	struct wiphy *wiphy;

	wiphy = wiphy_new_nm(&rf_2a4m1_cfg80211_ops,
			     sizeof(struct rf_2a4m1_dev *), "rf-2a4m1");
	if (!wiphy)
		return NULL;

	set_wiphy_dev(wiphy, parent);
	wiphy->interface_modes = BIT(NL80211_IFTYPE_STATION) |
				 BIT(NL80211_IFTYPE_AP) |
				 BIT(NL80211_IFTYPE_MONITOR) |
				 BIT(NL80211_IFTYPE_ADHOC) |
				 BIT(NL80211_IFTYPE_MESH_POINT) |
				 BIT(NL80211_IFTYPE_P2P_CLIENT) |
				 BIT(NL80211_IFTYPE_P2P_GO);
	wiphy->iface_combinations = rf_2a4m1_iface_comb;
	wiphy->n_iface_combinations = ARRAY_SIZE(rf_2a4m1_iface_comb);
	wiphy->bands[NL80211_BAND_2GHZ] = &rf_2a4m1_band_2ghz;
	wiphy->cipher_suites = rf_2a4m1_cipher_suites;
	wiphy->n_cipher_suites = ARRAY_SIZE(rf_2a4m1_cipher_suites);
	wiphy->max_scan_ssids = 4;
	/* Bounded by the probe-request TX buffer (RF_2A4M1_SCAN_PROBE_MAX): the
	 * scan request's extra IEs are appended after the mandatory elements and
	 * the whole MPDU must fit RF_2A4M1_TX_BUF_SZ once wrapped. */
	wiphy->max_scan_ie_len = RF_2A4M1_SCAN_IE_MAX;
	wiphy->signal_type = CFG80211_SIGNAL_TYPE_MBM;
	/*
	 * Leave WIPHY_FLAG_HAVE_AP_SME clear. hostapd treats that flag as
	 * "device SME" and then subscribes only to action and authentication.
	 * Association requests are passed up with cfg80211_rx_mgmt, so hostapd
	 * has to register them (nl80211_mgmt_subscribe_ap).
	 */
	wiphy->mgmt_stypes = rf_2a4m1_mgmt_stypes;
	wiphy->max_ap_assoc_sta = RF_2A4M1_AP_STA_MAX;
	wiphy->max_num_pmkids = PMKSA_CACHE_MAX;
	wiphy->max_num_csa_counters = 2;
	wiphy->max_remain_on_channel_duration = 5000;
	wiphy->available_antennas_tx = 1;
	wiphy->available_antennas_rx = 1;
	wiphy->max_sched_scan_reqs = 1;
	wiphy->max_sched_scan_ssids = RF_2A4M1_PNO_MAX_MATCHSETS;
	wiphy->max_sched_scan_ie_len = RF_2A4M1_SCAN_IE_MAX;
	wiphy->max_match_sets = RF_2A4M1_PNO_MAX_MATCHSETS;
	wiphy->max_sched_scan_plans = RF_2A4M1_PNO_MAX_PLANS;
	wiphy->max_sched_scan_plan_interval = 3600;
	wiphy->max_sched_scan_plan_iterations = 100;
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 11, 0)
	wiphy->sar_capa = &rf_2a4m1_sar_capa;
#endif
#ifdef CONFIG_PM
	wiphy->wowlan = &rf_2a4m1_wowlan_support;
#endif
	wiphy->flags |= WIPHY_FLAG_HAS_CHANNEL_SWITCH |
			WIPHY_FLAG_HAS_REMAIN_ON_CHANNEL |
			WIPHY_FLAG_SUPPORTS_TDLS |
			WIPHY_FLAG_4ADDR_STATION;
	/*
	 * hostapd 2.10, with no device AP SME, sets use_monitor unless the
	 * wiphy advertises both NL80211_CMD_PROBE_CLIENT (.probe_client) and
	 * NL80211_FEATURE_SK_TX_STATUS. use_monitor skips the userspace
	 * management subscribe, so only probe requests get registered.
	 * Socket TX status is completed from the MAC TX-status FIFO.
	 */
	wiphy->features |= NL80211_FEATURE_SK_TX_STATUS;
	/*
	 * WPA3-SAE as a station.  Two independent gates read this one bit:
	 *   - nl80211_valid_auth_type() refuses NL80211_CMD_CONNECT with
	 *     NL80211_AUTHTYPE_SAE outright unless the wiphy has
	 *     NL80211_FEATURE_SAE (or the SAE-offload ext feature), so without
	 *     it the connect never reaches us at all; and
	 *   - wpa_supplicant sets WPA_DRIVER_FLAGS_SAE only from this bit
	 *     (driver_nl80211_capa.c: "if (flags & NL80211_FEATURE_SAE)
	 *     capa->flags |= WPA_DRIVER_FLAGS_SAE"), and without that flag its
	 *     association decision masks SAE out of the key_mgmt selection --
	 *     measured on this driver as
	 *       WPA: AP key_mgmt 0x400 network profile key_mgmt 0x400; available key_mgmt 0x0
	 *       WPA: Failed to select authenticated key management type
	 *     (wpa_supplicant.c:1539-1542 "if (!(drv_flags & WPA_DRIVER_FLAGS_SAE))
	 *     sel &= ~(WPA_KEY_MGMT_SAE | WPA_KEY_MGMT_FT_SAE)").
	 * The Dragonfly exchange itself runs in the emitted SME (see
	 * rf_2a4m1_connect_sae_setup()), so this is a capability advertisement,
	 * not an offload request to user space.
	 */
	wiphy->features |= NL80211_FEATURE_SAE;
	/*
	 * Same hostapd path: with use_monitor clear it sends
	 * NL80211_CMD_REGISTER_BEACONS, which the kernel rejects with
	 * -EOPNOTSUPP unless this flag is set. Foreign beacons are reported
	 * from the AP receive path.
	 */
	wiphy->flags |= WIPHY_FLAG_REPORTS_OBSS;

	/*
	 * The in-driver SME runs the WPA2/WPA3 4-way itself (it consumes the
	 * EAPOL frames on the core path, not up to user space), so advertise
	 * 4-way-handshake offload.  wpa_supplicant then hands us the PMK in the
	 * connect request (crypto.psk) and does NOT run its own userspace 4-way --
	 * which would deadlock, waiting for EAPOL it never receives.  This is what
	 * makes the radio drivable by SSID from wpa_supplicant / NetworkManager.
	 */
	wiphy_ext_feature_set(wiphy, NL80211_EXT_FEATURE_4WAY_HANDSHAKE_STA_PSK);
	/*
	 * Accept NL80211_ATTR_SAE_PASSWORD on connect: nl80211_parse_sae...()
	 * rejects the attribute with -EINVAL unless SAE_OFFLOAD (STA) or
	 * SAE_OFFLOAD_AP is set, and the raw passphrase in it is the ONLY thing
	 * the driver can run Dragonfly with -- cfg80211 has no field for a
	 * WPA3-derived key, the PMK comes out of the exchange itself.
	 */
	wiphy_ext_feature_set(wiphy, NL80211_EXT_FEATURE_SAE_OFFLOAD);
	wiphy_ext_feature_set(wiphy, NL80211_EXT_FEATURE_AIRTIME_FAIRNESS);
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0)
	wiphy_ext_feature_set(wiphy, NL80211_EXT_FEATURE_BEACON_PROTECTION_CLIENT);
#endif
	/* PB1: world-safe custom regdomain + reg_notifier before wiphy_register. */
	wiphy->regulatory_flags = REGULATORY_CUSTOM_REG;
	wiphy->reg_notifier = rf_2a4m1_reg_notifier;
	wiphy_apply_custom_regulatory(wiphy, &rf_2a4m1_regdom_world);

	return wiphy;
}

int rf_2a4m1_cfg80211_register(struct rf_2a4m1_dev *dev)
{
	struct net_device *ndev;
	int ret;

	rf_2a4m1_set_wiphy_dev(dev->wiphy, dev);
	dev->reg_alpha2[0] = '0';
	dev->reg_alpha2[1] = '0';
	dev->reg_alpha2[2] = '\0';
	rf_2a4m1_reg_sync_limits(dev);

	INIT_DELAYED_WORK(&dev->connect_work, rf_2a4m1_connect_worker);
	INIT_DELAYED_WORK(&dev->scan_work, rf_2a4m1_scan_worker);
	/* These two, and only these two, are initialised here rather than at probe: they sit
	 * above wiphy_register() below, and every path that queues them is a cfg80211 op, which
	 * cannot run against an unregistered wiphy. rf_2a4m1_usb_stat_init() used to be called
	 * here too, and that was the bug -- probe reaches chip_init (-> usb_rx_ensure ->
	 * usb_stat_start -> schedule_delayed_work(&dev->stat_work)) long before it gets here,
	 * so the work was queued uninitialised and the kernel warned at every insmod
	 * (WARNING kernel/workqueue.c:2530, trace rf_2a4m1_usb_rx_ensure -> chip_init -> probe).
	 * It is initialised in rf_2a4m1_usb_probe_setup() now. */

	ret = wiphy_register(dev->wiphy);
	if (ret) {
		dev_err(dev->dev, "wiphy_register failed: %d\n", ret);
		return ret;
	}
	rf_2a4m1_reg_sync_limits(dev);
	if (rf_2a4m1_alpha2_valid(rf_2a4m1_country))
		regulatory_hint(dev->wiphy, rf_2a4m1_country);

	ndev = alloc_netdev(sizeof(struct rf_2a4m1_dev *), "wlan%d",
			    NET_NAME_ENUM, ether_setup);
	if (!ndev) {
		ret = -ENOMEM;
		goto err_wiphy;
	}
	rf_2a4m1_set_ndev_dev(ndev, dev);
	dev->ndev = ndev;

	dev->wdev.wiphy = dev->wiphy;
	dev->wdev.netdev = ndev;
	dev->wdev.iftype = NL80211_IFTYPE_STATION;
	ndev->ieee80211_ptr = &dev->wdev;
	ndev->netdev_ops = &rf_2a4m1_netdev_ops;
	ndev->ethtool_ops = &rf_2a4m1_ethtool_ops;
	SET_NETDEV_DEV(ndev, wiphy_dev(dev->wiphy));
	eth_hw_addr_set(ndev, dev->macaddr.a);

	rf_2a4m1_napi_start(dev);
	ret = register_netdev(ndev);
	if (ret) {
		dev_err(dev->dev, "register_netdev failed: %d\n", ret);
		goto err_free;
	}
	spin_lock_bh(&dev->aux_mon_lock);
	dev->mvif_primary_id = rf_2a4m1_multivif_add(
		&dev->mvif, RF_2A4M1_VIF_TYPE_STA, &dev->macaddr,
		dev->cur_channel ? dev->cur_channel : 1,
		dev->cur_bw ? dev->cur_bw : 20, 0);
	spin_unlock_bh(&dev->aux_mon_lock);
	return 0;

err_free:
	rf_2a4m1_usb_quiesce(dev);	/* RX has been live since chip_init and uses ndev */
	rf_2a4m1_napi_stop(dev);
	free_netdev(ndev);
	dev->ndev = NULL;
err_wiphy:
	wiphy_unregister(dev->wiphy);
	return ret;
}

void rf_2a4m1_cfg80211_suspend_quiesce(struct rf_2a4m1_dev *dev)
{
	rf_2a4m1_scan_stop(dev);
	cancel_delayed_work_sync(&dev->connect_work);
	cancel_delayed_work_sync(&dev->roc_work);
	cancel_delayed_work_sync(&dev->pno_work);
	cancel_delayed_work_sync(&dev->ibss_bcn_work);
	cancel_delayed_work_sync(&dev->mesh_bcn_work);
	cancel_work_sync(&dev->mesh_preq_work);
}

void rf_2a4m1_cfg80211_resume_works(struct rf_2a4m1_dev *dev)
{
	if (!dev || dev->state == RF_2A4M1_STATE_REMOVING ||
	    READ_ONCE(dev->suspended))
		return;
	if (READ_ONCE(dev->ibss.state) == RF_2A4M1_IBSS_STATE_JOINED) {
		u16 bi = dev->ibss.beacon_int_tu ? dev->ibss.beacon_int_tu : 100;

		schedule_delayed_work(&dev->ibss_bcn_work,
				      msecs_to_jiffies(max_t(u16, bi, 50)));
	}
	if (READ_ONCE(dev->mesh_joined)) {
		u16 bi = dev->mesh_beacon_int ? dev->mesh_beacon_int : 100;

		schedule_delayed_work(&dev->mesh_bcn_work,
				      msecs_to_jiffies(max_t(u16, bi, 50)));
	}
	if (READ_ONCE(dev->pno.active))
		schedule_delayed_work(&dev->pno_work, msecs_to_jiffies(1000));
}

void rf_2a4m1_cfg80211_unregister(struct rf_2a4m1_dev *dev)
{
	dev->connect_pending = false;
	cancel_delayed_work_sync(&dev->connect_work);
	/* Complete any in-flight scan before wiphy_unregister (cfg80211 warns on
	 * a scan still pending at unregister time). */
	rf_2a4m1_scan_stop(dev);
	rf_2a4m1_roc_cancel_all(dev);
	rf_2a4m1_pno_cancel_all(dev);
	rf_2a4m1_ibss_stop(dev);
	rf_2a4m1_mesh_stop(dev);
	rf_2a4m1_tdls_clear_all(dev);
	rf_2a4m1_tx_amsdu_flush(dev, true);
	spin_lock_bh(&dev->qos_map_lock);
	WRITE_ONCE(dev->qos_map_valid, false);
	spin_unlock_bh(&dev->qos_map_lock);
	mutex_lock(&dev->sme_lock);
	dev->hw_key_installed = false;
	memzero_explicit(dev->hw_tk, sizeof(dev->hw_tk));
	memzero_explicit(dev->hw_gtk, sizeof(dev->hw_gtk));
	dev->ft_ies_valid = false;
	dev->ft_ies_len = 0;
	dev->ft_mdid = 0;
	memzero_explicit(dev->ft_ies, sizeof(dev->ft_ies));
	memzero_explicit(&dev->sme_ft, sizeof(dev->sme_ft));
	mutex_unlock(&dev->sme_lock);
	spin_lock_bh(&dev->wow_lock);
	rf_2a4m1_fw_wow_pat_disarm(&dev->wow);
	memzero_explicit(dev->wow_kek, sizeof(dev->wow_kek));
	memzero_explicit(dev->wow_kck, sizeof(dev->wow_kck));
	memzero_explicit(dev->wow_cfg_buf, sizeof(dev->wow_cfg_buf));
	dev->wow_replay_ctr = 0;
	dev->wow_cfg_len = 0;
	dev->wow_rekey_valid = false;
	spin_unlock_bh(&dev->wow_lock);
	rf_2a4m1_usb_stat_stop(dev);
	{
		struct net_device *aux;

		spin_lock_bh(&dev->aux_mon_lock);
		WRITE_ONCE(dev->aux_mon_up, false);
		aux = dev->aux_mon_ndev;
		dev->aux_mon_ndev = NULL;
		if (dev->mvif_mon_id >= 0) {
			rf_2a4m1_multivif_del(&dev->mvif, (u8)dev->mvif_mon_id);
			dev->mvif_mon_id = -1;
		}
		if (dev->mvif_primary_id >= 0) {
			rf_2a4m1_multivif_del(&dev->mvif, (u8)dev->mvif_primary_id);
			dev->mvif_primary_id = -1;
		}
		spin_unlock_bh(&dev->aux_mon_lock);
		if (aux)
			unregister_netdev(aux);
	}
	if (dev->ndev)
		unregister_netdev(dev->ndev);
	if (dev->wiphy)
		wiphy_unregister(dev->wiphy);
	/* No op and no xmit can start from here on, so what they left running can be stopped for
	 * good. Only then may ndev go: RX delivery and TX completion both use it. */
	rf_2a4m1_usb_quiesce(dev);
	if (dev->ndev) {
		rf_2a4m1_napi_stop(dev);
		free_netdev(dev->ndev);
		dev->ndev = NULL;
	}
}
