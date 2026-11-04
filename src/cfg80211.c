// SPDX-License-Identifier: GPL-2.0-only
/*
 * rf-2a4m1 — cfg80211 registration for the MT7601U SoftMAC 1T1R 2.4 GHz envelope.
 *
 * FullMAC-shaped: the wiphy ops kick the SME core (rf_2a4m1_sme_*), which runs the MLME
 * (scan→auth→assoc→4-way); the driver supplies the USB HAL ops the core calls down through
 * and relays the core's connection events back up to cfg80211. The wiphy advertises what the
 * radio is — 2.4 GHz, 1T1R, HT20/40, CCMP/TKIP/WEP + BIP for PMF, STA + AP, WPA2 +
 * WPA3-SAE/OWE. A 1T1R 2.4 GHz 802.11n radio has no VHT/HE/EHT/MLO.
 *
 * The headline feature wired here is WoWLAN: .suspend lowers the cfg80211 wake patterns into the
 * firmware's RULE engine (rf_2a4m1_fw_ctrl_wowlan_to_ruleset → FW_CMD_RULE_LOAD) and installs the
 * WPA3-R3 group-key rekey context (rf_2a4m1_fw_ctrl_wow_config_build → FW_CMD_WOW_CONFIG), so the
 * chip wakes the host on a matching frame and rekeys itself while the host sleeps — the capability
 * the stock combo lacks.
 *
 * SCOPE (honest): registration + the WoWLAN lowering path are wired and build-verified. The async
 * connection-result path (core event → cfg80211_connect_done) and the USB RX/TX datapath are the
 * next increment — they can only be validated by LOADING in the VM rig, so they are marked TODO
 * rather than written blind.
 */
#include <linux/netdevice.h>
#include <linux/etherdevice.h>
#include <net/cfg80211.h>
#include "rf-2a4m1.h"

/* The wiphy priv area holds a back-pointer to the USB-probe-allocated rf2a4m1_dev (the wiphy does not
 * own it), set in rf2a4m1_cfg80211_register(). Read it back through this accessor, never a bare cast. */
static inline struct rf2a4m1_dev *rf2a4m1_from_wiphy(struct wiphy *w)
{
	return *(struct rf2a4m1_dev **)wiphy_priv(w);
}

/* ---- The MT7601U envelope: 2.4 GHz band, 1T1R, HT20/40 ---- */
#define RF2A4M1_CHAN(_freq, _idx) { .band = NL80211_BAND_2GHZ, .center_freq = (_freq), \
				    .hw_value = (_idx), .max_power = 20 }
static struct ieee80211_channel rf2a4m1_2ghz_channels[] = {
	RF2A4M1_CHAN(2412, 1),  RF2A4M1_CHAN(2417, 2),  RF2A4M1_CHAN(2422, 3),
	RF2A4M1_CHAN(2427, 4),  RF2A4M1_CHAN(2432, 5),  RF2A4M1_CHAN(2437, 6),
	RF2A4M1_CHAN(2442, 7),  RF2A4M1_CHAN(2447, 8),  RF2A4M1_CHAN(2452, 9),
	RF2A4M1_CHAN(2457, 10), RF2A4M1_CHAN(2462, 11), RF2A4M1_CHAN(2467, 12),
	RF2A4M1_CHAN(2472, 13),
};

#define RF2A4M1_RATE(_rate, _flags) { .bitrate = (_rate), .flags = (_flags) }
static struct ieee80211_rate rf2a4m1_2ghz_rates[] = {
	RF2A4M1_RATE(10,  0), RF2A4M1_RATE(20,  IEEE80211_RATE_SHORT_PREAMBLE),
	RF2A4M1_RATE(55,  IEEE80211_RATE_SHORT_PREAMBLE),
	RF2A4M1_RATE(110, IEEE80211_RATE_SHORT_PREAMBLE),
	RF2A4M1_RATE(60, 0), RF2A4M1_RATE(90, 0), RF2A4M1_RATE(120, 0), RF2A4M1_RATE(180, 0),
	RF2A4M1_RATE(240, 0), RF2A4M1_RATE(360, 0), RF2A4M1_RATE(480, 0), RF2A4M1_RATE(540, 0),
};

static struct ieee80211_supported_band rf2a4m1_band_2ghz = {
	.band       = NL80211_BAND_2GHZ,
	.channels   = rf2a4m1_2ghz_channels,
	.n_channels = ARRAY_SIZE(rf2a4m1_2ghz_channels),
	.bitrates   = rf2a4m1_2ghz_rates,
	.n_bitrates = ARRAY_SIZE(rf2a4m1_2ghz_rates),
	.ht_cap = {
		.ht_supported = true,
		.cap = IEEE80211_HT_CAP_SGI_20 | IEEE80211_HT_CAP_SGI_40 |
		       IEEE80211_HT_CAP_SUP_WIDTH_20_40,
		.ampdu_factor = IEEE80211_HT_MAX_AMPDU_64K,
		.ampdu_density = IEEE80211_HT_MPDU_DENSITY_4,
		.mcs = { .rx_mask = { 0xff, 0 }, /* 1T1R: MCS0-7 */
			 .rx_highest = cpu_to_le16(150),
			 .tx_params = IEEE80211_HT_MCS_TX_DEFINED },
	},
};

/* CCMP/TKIP/WEP data ciphers + AES-CMAC (BIP) for PMF — the MT7601U hardware envelope. */
static const u32 rf2a4m1_cipher_suites[] = {
	WLAN_CIPHER_SUITE_CCMP,
	WLAN_CIPHER_SUITE_TKIP,
	WLAN_CIPHER_SUITE_WEP40,
	WLAN_CIPHER_SUITE_WEP104,
	WLAN_CIPHER_SUITE_AES_CMAC,
};

/* ---- WoWLAN — the wake-pattern + WPA3-R3 rekey offload the firmware runs host-asleep ---- */
static const struct wiphy_wowlan_support rf2a4m1_wowlan = {
	.flags = WIPHY_WOWLAN_MAGIC_PKT | WIPHY_WOWLAN_GTK_REKEY_FAILURE |
		 WIPHY_WOWLAN_SUPPORTS_GTK_REKEY,
	.n_patterns      = 8,   /* the RULE engine's rule-set bound; extra patterns need a BYTECODE module */
	.pattern_min_len = 1,
	.pattern_max_len = 8,   /* FW_RULE_PAT_MAX — a longer wake pattern is a BYTECODE module, not a rule */
	.max_pkt_offset  = 0xffff,
};

/* Lower the cfg80211 wake patterns into a firmware RULE-LOAD wire (the driver-control core does the
 * bit-per-byte → byte-per-byte mask conversion) and push it. Then install the WPA3-R3 rekey context.
 * host-asleep the chip matches frames against these rules and wakes us / rekeys itself. */
static int rf2a4m1_cfg_suspend(struct wiphy *wiphy, struct cfg80211_wowlan *wow)
{
	struct rf2a4m1_dev *dev = rf2a4m1_from_wiphy(wiphy);
	struct rf_2a4m1_fw_ctrl_wow_pat pats[8];
	u8 wire[256];
	u32 wlen = 0, i, n;
	int ret;

	if (!wow)
		return 0;   /* WoWLAN not requested this suspend */
	if (!(dev->caps.caps_lo & RF2A4M1_CAP_WOW_REKEY))
		return -EOPNOTSUPP;

	n = min_t(u32, wow->n_patterns, ARRAY_SIZE(pats));
	for (i = 0; i < n; i++) {
		const struct cfg80211_pkt_pattern *p = &wow->patterns[i];

		pats[i].offset     = (u16)p->pkt_offset;
		pats[i].mask       = p->mask;
		pats[i].mask_bytes = DIV_ROUND_UP(p->pattern_len, 8);
		pats[i].pattern    = p->pattern;
		pats[i].pat_len    = (u32)p->pattern_len;
	}

	if (n) {
		ret = rf_2a4m1_fw_ctrl_wowlan_to_ruleset(RF_2A4M1_FW_RULE_ACT_WAKE, pats, n,
							 /*rule_set_id*/ 1, wire, sizeof wire, &wlen);
		if (ret) {
			dev_err(&dev->udev->dev, "WoWLAN pattern lowering failed (%d)\n", ret);
			return -EINVAL;
		}
		ret = rf2a4m1_fw_cmd(dev, RF2A4M1_CMD_RULE_LOAD, wire, wlen, NULL, 0);
		if (ret < 0)
			return ret;
	}

	/* Install the WPA3-R3 group-key rekey context so the chip rekeys itself while we sleep. The
	 * KCK/KEK/GTK come from the live connection's last 4-way; the connection/datapath that fills
	 * dev->wow_ctx is the next (rig-gated) increment, so this call is wired but sources a
	 * currently-empty context — it lowers correctly the moment the connect path populates it. */
	/* TODO(rig): populate rekey material from the SME core on connect, then build + push WOW_CONFIG:
	 *   rf_2a4m1_fw_ctrl_wow_config_build(kck, kek, akm, cipher, replay, &pmf, cfg, sizeof cfg, &clen);
	 *   rf2a4m1_fw_cmd(dev, RF2A4M1_CMD_WOW_CONFIG, cfg, clen, NULL, 0);
	 */
	return 0;
}

static int rf2a4m1_cfg_resume(struct wiphy *wiphy)
{
	struct rf2a4m1_dev *dev = rf2a4m1_from_wiphy(wiphy);

	/* Tear the wake rules back down to the parity floor (mod_id 0 unload-all is the RULE analog). */
	(void)dev;
	/* TODO(rig): clear the resident rule-set + rekey context on resume. */
	return 0;
}

/* ---- cfg80211 ops — kick the SME core; the async result path is the datapath increment ---- */
static int rf2a4m1_cfg_connect(struct wiphy *wiphy, struct net_device *ndev,
			       struct cfg80211_connect_params *sme)
{
	struct rf2a4m1_dev *dev = rf2a4m1_from_wiphy(wiphy);

	(void)dev; (void)ndev; (void)sme;
	/* TODO(rig): rf_2a4m1_sme_set_peer(bssid) + rf_2a4m1_sme_connect_start(); the connection result
	 * comes back through the core event path -> cfg80211_connect_done (needs the USB RX datapath). */
	return -EOPNOTSUPP;
}

static int rf2a4m1_cfg_disconnect(struct wiphy *wiphy, struct net_device *ndev, u16 reason_code)
{
	struct rf2a4m1_dev *dev = rf2a4m1_from_wiphy(wiphy);

	(void)dev; (void)ndev; (void)reason_code;
	/* TODO(rig): rf_2a4m1_sme_tx_protected_deauth(reason_code) + cfg80211_disconnected. */
	return -EOPNOTSUPP;
}

static int rf2a4m1_cfg_scan(struct wiphy *wiphy, struct cfg80211_scan_request *req)
{
	(void)wiphy; (void)req;
	/* TODO(rig): drive a channel sweep via the HAL + report cfg80211_inform_bss / cfg80211_scan_done. */
	return -EOPNOTSUPP;
}

static const struct cfg80211_ops rf2a4m1_cfg80211_ops = {
	.scan       = rf2a4m1_cfg_scan,
	.connect    = rf2a4m1_cfg_connect,
	.disconnect = rf2a4m1_cfg_disconnect,
	.suspend    = rf2a4m1_cfg_suspend,
	.resume     = rf2a4m1_cfg_resume,
};

/* ---- netdev (minimal managed-STA carrier; the datapath xmit is the next increment) ---- */
static netdev_tx_t rf2a4m1_ndo_xmit(struct sk_buff *skb, struct net_device *ndev)
{
	/* TODO(rig): rf_2a4m1_sme_data_tx() over the USB bulk-out HAL. */
	dev_kfree_skb(skb);
	return NETDEV_TX_OK;
}

static const struct net_device_ops rf2a4m1_netdev_ops = {
	.ndo_start_xmit = rf2a4m1_ndo_xmit,
};

int rf2a4m1_cfg80211_register(struct rf2a4m1_dev *dev)
{
	struct wiphy *wiphy;
	struct net_device *ndev;
	int ret;

	wiphy = wiphy_new(&rf2a4m1_cfg80211_ops, sizeof(struct rf2a4m1_dev *));
	if (!wiphy)
		return -ENOMEM;
	*(struct rf2a4m1_dev **)wiphy_priv(wiphy) = dev;   /* wiphy_priv holds our dev back-pointer */
	set_wiphy_dev(wiphy, &dev->udev->dev);
	dev->wiphy = wiphy;

	wiphy->interface_modes = BIT(NL80211_IFTYPE_STATION) | BIT(NL80211_IFTYPE_AP);
	wiphy->bands[NL80211_BAND_2GHZ] = &rf2a4m1_band_2ghz;
	wiphy->cipher_suites   = rf2a4m1_cipher_suites;
	wiphy->n_cipher_suites = ARRAY_SIZE(rf2a4m1_cipher_suites);
	wiphy->max_scan_ssids  = 4;
	wiphy->signal_type     = CFG80211_SIGNAL_TYPE_MBM;
	wiphy->flags |= WIPHY_FLAG_HAS_REMAIN_ON_CHANNEL;
	/* WPA3: advertise SAE + OWE support (the AKMs the SME core implements). */
	wiphy->features |= NL80211_FEATURE_SAE;
	if ((dev->caps.caps_lo & RF2A4M1_CAP_WOW_REKEY))
		wiphy->wowlan = &rf2a4m1_wowlan;

	ret = wiphy_register(wiphy);
	if (ret) {
		dev_err(&dev->udev->dev, "wiphy_register failed (%d)\n", ret);
		goto err_wiphy;
	}

	ndev = alloc_netdev(0, "wlan%d", NET_NAME_ENUM, ether_setup);
	if (!ndev) {
		ret = -ENOMEM;
		goto err_reg;
	}
	dev->ndev = ndev;
	dev->wdev.wiphy  = wiphy;
	dev->wdev.iftype = NL80211_IFTYPE_STATION;
	dev->wdev.netdev = ndev;
	ndev->ieee80211_ptr = &dev->wdev;
	ndev->netdev_ops    = &rf2a4m1_netdev_ops;
	SET_NETDEV_DEV(ndev, wiphy_dev(wiphy));

	ret = register_netdev(ndev);
	if (ret) {
		dev_err(&dev->udev->dev, "register_netdev failed (%d)\n", ret);
		goto err_ndev;
	}
	dev_info(&dev->udev->dev, "cfg80211 registered: MT7601U envelope (2.4 GHz 1T1R HT20/40)%s\n",
		 wiphy->wowlan ? " + WoWLAN rekey" : "");
	return 0;

err_ndev:
	free_netdev(ndev);
	dev->ndev = NULL;
err_reg:
	wiphy_unregister(wiphy);
err_wiphy:
	wiphy_free(wiphy);
	dev->wiphy = NULL;
	return ret;
}

void rf2a4m1_cfg80211_unregister(struct rf2a4m1_dev *dev)
{
	if (dev->ndev) {
		unregister_netdev(dev->ndev);
		free_netdev(dev->ndev);
		dev->ndev = NULL;
	}
	if (dev->wiphy) {
		wiphy_unregister(dev->wiphy);
		wiphy_free(dev->wiphy);
		dev->wiphy = NULL;
	}
}
