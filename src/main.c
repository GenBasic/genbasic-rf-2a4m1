// SPDX-License-Identifier: GPL-2.0-only
/*
 * RF-2A4M1 - GPL Wi-Fi driver for MediaTek MT7601U USB silicon.
 *
 * Module init/exit, USB device table, per-device lifecycle, the firmware-load
 * trigger, and the platform seam the core needs (memcpy/memset
 * are the kernel's; entropy/time/critical-section hooks are mapped here).
 *
 * Copyright (C) GenBasic.
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/usb.h>
#include <linux/slab.h>
#include <linux/firmware.h>
#include <linux/random.h>
#include <linux/etherdevice.h>
#include <linux/ktime.h>
#include <linux/math64.h>
#include <linux/skbuff.h>
#include <linux/netdevice.h>
#include <linux/spinlock.h>

#include "rf-2a4m1.h"

bool rf_2a4m1_rx_gro = true;
module_param_named(rx_gro, rf_2a4m1_rx_gro, bool, 0444);
MODULE_PARM_DESC(rx_gro, "merge received TCP segments via NAPI GRO (default Y)");

bool rf_2a4m1_rx_ba_reorder = true;
module_param_named(rx_ba_reorder, rf_2a4m1_rx_ba_reorder, bool, 0444);
MODULE_PARM_DESC(rx_ba_reorder, "reorder received A-MPDU unicast QoS data frames under Block Ack (default Y)");

bool rf_2a4m1_tx_rate_adapt = true;
module_param_named(tx_rate_adapt, rf_2a4m1_tx_rate_adapt, bool, 0444);
MODULE_PARM_DESC(tx_rate_adapt, "adapt unicast data TX rate across HT MCS0-7 from TX status (default Y)");

/* ================================================================== */
/* Platform seam consumed by the core (declared in the core   */
/* header).  memcpy/memset resolve to the kernel's own; these three     */
/* hooks map onto kernel facilities.                                    */
/* ================================================================== */
size_t rf_2a4m1_plat_random(uint8_t *buf, size_t len)
{
	get_random_bytes(buf, len);
	return len;
}

uint64_t rf_2a4m1_plat_time_ms(void)
{
	return div_u64(ktime_get_ns(), NSEC_PER_MSEC);
}

/*
 * The core is run-to-completion and the glue serializes every core entry under
 * this critical section.  It is a module-global spinlock: correct (safe) for
 * any number of bound dongles, but broader than necessary - it serializes
 * across devices rather than per device.
 *
 * TODO: a true per-rf_2a4m1_dev lock is blocked at the core API - the
 * platform seam is rf_2a4m1_plat_crit_enter()/rf_2a4m1_plat_crit_exit() with NO device handle,
 * so the glue cannot select a per-device lock from inside them.  Making it
 * per-device needs the core to thread a device/context token through the
 * critical-section seam (a core-side change), not a glue change.
 */
static DEFINE_SPINLOCK(rf_2a4m1_crit_lock);
static unsigned long rf_2a4m1_crit_flags;

void rf_2a4m1_plat_crit_enter(void)
	__acquires(&rf_2a4m1_crit_lock)
{
	spin_lock_irqsave(&rf_2a4m1_crit_lock, rf_2a4m1_crit_flags);
}

void rf_2a4m1_plat_crit_exit(void)
	__releases(&rf_2a4m1_crit_lock)
{
	spin_unlock_irqrestore(&rf_2a4m1_crit_lock, rf_2a4m1_crit_flags);
}

/* ================================================================== */
/* USB device table.                                                   */
/* ================================================================== */
static const struct usb_device_id rf_2a4m1_id_table[] = {
	{ USB_DEVICE(0x0e8d, 0x7601) },	/* MediaTek MT7601U */
	{ USB_DEVICE(0x148f, 0x7601) },	/* Ralink/MediaTek MT7601U */
	{ USB_DEVICE(0x148f, 0x760b) },	/* MT7601U (OEM) */
	{ }
};
MODULE_DEVICE_TABLE(usb, rf_2a4m1_id_table);

/* ================================================================== */
/* Probe / disconnect.                                                 */
/* ================================================================== */
/* PB10: deterministic per-unit locally-administered fallback MAC derived from
 * USB serial (or device topology + VID/PID) when EEPROM/efuse MAC is absent. */
static void rf_2a4m1_stable_fallback_mac(struct usb_device *udev, u8 mac[ETH_ALEN])
{
	const char *id = (udev && udev->serial && udev->serial[0])
		? udev->serial : (udev ? dev_name(&udev->dev) : "rf-2a4m1");
	u64 h = 0xcbf29ce484222325ULL;
	u16 vid = udev ? le16_to_cpu(udev->descriptor.idVendor) : 0;
	u16 pid = udev ? le16_to_cpu(udev->descriptor.idProduct) : 0;
	int i;

	h ^= (u64)vid;
	h *= 0x100000001b3ULL;
	h ^= (u64)pid;
	h *= 0x100000001b3ULL;
	while (*id) {
		h ^= (u8)*id++;
		h *= 0x100000001b3ULL;
	}
	for (i = 0; i < ETH_ALEN; i++)
		mac[i] = (u8)(h >> (8 * i));
	mac[0] = (mac[0] & 0xfe) | 0x02;	/* unicast + locally-administered */
	if (!is_valid_ether_addr(mac))
		mac[5] = 0x01;
}

static int rf_2a4m1_probe(struct usb_interface *intf,
			  const struct usb_device_id *id)
{
	struct rf_2a4m1_dev *dev;
	const struct firmware *fw;
	int ret;

	dev = kzalloc(sizeof(*dev), GFP_KERNEL);
	if (!dev)
		return -ENOMEM;

	dev->udev = usb_get_dev(interface_to_usbdev(intf));
	dev->intf = intf;
	dev->dev  = &intf->dev;

	/* Mirror mainline mt7601u_probe(): reset the USB device before any
	 * register access. On sysfs unbind/rebind (no bus reset between probes)
	 * pulsing WLAN_RESET in rf_2a4m1_wlan_onoff_reset() with our firmware
	 * still resident wedges EP0 at vendor req 02 off 0082 (-110). */
	ret = usb_reset_device(dev->udev);
	if (ret)
		dev_warn(dev->dev, "usb_reset_device failed (%d); continuing\n", ret);

	dev->state = RF_2A4M1_STATE_INIT;
	mutex_init(&dev->lock);
	mutex_init(&dev->mcu_lock);
	mutex_init(&dev->bbp_rf_lock);
	mutex_init(&dev->ap_beacon_lock);
	spin_lock_init(&dev->ap_mgmt_lock);
	spin_lock_init(&dev->ap_rxact_lock);
	/* All of these before chip_init, which starts RX: the RX worker takes them. */
	mutex_init(&dev->sme_lock);
	spin_lock_init(&dev->ap_txrec_lock);
	spin_lock_init(&dev->bss_frame_lock);
	spin_lock_init(&dev->scan_lock);
	spin_lock_init(&dev->link_lock);
	mutex_init(&dev->pmksa_lock);
	rf_2a4m1_pmksa_init(&dev->pmksa);
	skb_queue_head_init(&dev->wifi_ack_q);
	usb_set_intfdata(intf, dev);

	/* Provisional MAC: overwritten by the real chip-EEPROM MAC once the chip
	 * bring-up runs below; a stable per-unit locally-administered MAC bridges
	 * the gap if the EEPROM MAC is missing or invalid (PB10). */
	rf_2a4m1_stable_fallback_mac(dev->udev, dev->macaddr.a);

	ret = rf_2a4m1_usb_probe_setup(dev);
	if (ret)
		goto err;

	rf_2a4m1_usb_hal_init(dev);

	/* Firmware-load trigger, then the MAC/BBP/RF chip bring-up (which reads
	 * the real MAC from the chip EEPROM into dev->macaddr).  Both must happen
	 * before cfg80211_register so the net_device gets the real hardware MAC. */
	/*
	 * THE PAIR IDENTITY IS A BIND PRECONDITION, NOT A WARNING.
	 *
	 * Every arm below used to dev_warn and fall through to cfg80211_register, so the driver
	 * BOUND and exposed wlan0 no matter what the MCU was running. Measured on silicon with the
	 * vendor blob staged: the identity check fired exactly as designed --
	 *
	 *   refusing: firmware is not ours (COM_REG3=0x00000a02, magic=0x00, expected 0x47)
	 *   chip init failed (-19); continuing (RX/TX inactive)
	 *   rf-2a4m1 bound (148f:7601)                       <- and wlan0 appeared
	 *
	 * -- and the refusal was purely advisory. That is the 2026-07-18 regression itself, reached
	 * through a door nobody had opened: the CHECK was unit-tested and the rig's VERDICT RULE was
	 * fixture-tested, but nothing tested that a refusal actually stops the bind.
	 *
	 * THREE ARMS, and all three must refuse, because "we never checked" is not "we checked and
	 * it was ours". The two unverified arms are the same hole through different doors: a dongle
	 * that is warm from a previous session still has the STOCK image running, so binding without
	 * a successful load + identity read is binding on the vendor blob by default.
	 *
	 * Other chip_init failures keep the old permissive behaviour on purpose: an EP0 or MCU
	 * fault during bring-up is exactly when a bound-but-inactive device is worth having, and
	 * that is the configuration section 9 IT-117 was read from. -EKEYREJECTED is the one code
	 * that means REFUSED (see rf_2a4m1_chip_init(); -ENODEV could not carry it, being what a
	 * vanished device already returns).
	 */
	/* IT-266's arm proof, part 1. This is the last point upstream of the MCU's own FCE bring-up:
	 * the next lines hand the image to the MCU, and the reset image programs the FCE block (including
	 * the region-A writes under test) as its first act. Reading here and again after chip_init is the
	 * only host-side pair that brackets those writes -- a read at the top of rf_2a4m1_chip_init()
	 * sits AFTER them, which is what IT-266's first cap leg proved on the console
	 * (pmf9sb142: 0x09e8 already read the value fw_fce.c:594 writes, before its pre-init row). */
	rf_2a4m1_fce4_pre_fwload(dev);
	rf_2a4m1_fce5_pre_fwload(dev);	/* IT-267: same rule -- region B union C must be sampled upstream of the MCU's bring-up, or the arm cannot be seen (IT-266, Findings 1) */

	ret = request_firmware(&fw, RF_2A4M1_FIRMWARE, dev->dev);
	if (ret == 0) {
		ret = rf_2a4m1_usb_load_firmware(dev, fw->data, fw->size);
		release_firmware(fw);
		if (ret) {
			dev_err(dev->dev,
				"firmware load failed (%d); refusing to bind -- the MCU may still be running firmware that is not ours\n",
				ret);
			ret = -ENODEV;
			goto err;
		}
		ret = rf_2a4m1_chip_init(dev, 1 /* default channel */);
		if (ret == -EKEYREJECTED) {
			ret = -ENODEV;	/* the bus sees "not my device"; the reason is logged above */
			goto err;
		}
		if (ret)
			dev_warn(dev->dev, "chip init failed (%d); continuing (RX/TX inactive)\n",
				 ret);
	} else {
		dev_err(dev->dev,
			"firmware '%s' not found (%d); refusing to bind -- pair identity cannot be established\n",
			RF_2A4M1_FIRMWARE, ret);
		ret = -ENODEV;
		goto err;
	}

	dev->wiphy = rf_2a4m1_wiphy_alloc(dev->dev);
	if (!dev->wiphy) {
		ret = -ENOMEM;
		goto err;
	}

	ret = rf_2a4m1_cfg80211_register(dev);
	if (ret)
		goto err_wiphy;

	dev->state = RF_2A4M1_STATE_RUNNING;
	dev_info(dev->dev, "rf-2a4m1 bound (%04x:%04x)\n",
		 id->idVendor, id->idProduct);
	/* IT-294: UNCONDITIONAL readback of MT_PWR_PIN_CFG at bind -- the value the silicon holds
	 * after the init sequence, not the value the table asked for. Unconditional on purpose: on
	 * a boot whose EP0 is dead this row is the one that says so (rf_2a4m1_reg_read() returns
	 * ~0 on failure and the row still prints), and a row that prints only when the arm is
	 * enabled cannot distinguish 0-because-default from 0-because-the-write-did-not-land.
	 * The harvest carries it through the `pwr_pin_cfg` class added with this round. */
	dev_info(dev->dev, "pwr_pin_cfg: 0x1204=0x%08x\n",
		 rf_2a4m1_reg_read(dev, MT_PWR_PIN_CFG));
	rf_2a4m1_debugfs_add(dev);
	return 0;

err_wiphy:
	rf_2a4m1_usb_quiesce(dev);
	wiphy_free(dev->wiphy);
	dev->wiphy = NULL;
	goto err_free;
err:
	/* chip_init leaves the RX URBs and the status poll running */
	rf_2a4m1_usb_quiesce(dev);
err_free:
	usb_set_intfdata(intf, NULL);
	usb_put_dev(dev->udev);
	kfree(dev);
	return ret;
}

static void rf_2a4m1_disconnect(struct usb_interface *intf)
{
	struct rf_2a4m1_dev *dev = usb_get_intfdata(intf);

	if (!dev)
		return;

	dev->state = RF_2A4M1_STATE_REMOVING;
	rf_2a4m1_wifi_ack_flush(dev);
	rf_2a4m1_tx_amsdu_flush(dev, true);
	rf_2a4m1_ap_probe_done(dev, false);
	rf_2a4m1_debugfs_remove(dev);
	rf_2a4m1_usb_stop_hardware(dev);
	rf_2a4m1_usb_rx_stop(dev);
	rf_2a4m1_cfg80211_unregister(dev);
	if (dev->wiphy)
		wiphy_free(dev->wiphy);
	usb_set_intfdata(intf, NULL);
	usb_put_dev(dev->udev);
	rf_2a4m1_ap_ps_unbind();
	rf_2a4m1_stabip_unbind();
	mutex_lock(&dev->pmksa_lock);
	rf_2a4m1_pmksa_flush(&dev->pmksa);
	mutex_unlock(&dev->pmksa_lock);
	/* Session keys and the PMK live in it. Not kfree_sensitive(): that is 5.9+, the floor is 5.4. */
	memzero_explicit(dev, sizeof(*dev));
	kfree(dev);
	dev_info(&intf->dev, "rf-2a4m1 unbound\n");
}

static int rf_2a4m1_suspend(struct usb_interface *intf, pm_message_t message)
{
	struct rf_2a4m1_dev *dev = usb_get_intfdata(intf);

	if (!dev || dev->state == RF_2A4M1_STATE_REMOVING)
		return 0;

	WRITE_ONCE(dev->suspended, true);
	if (dev->ndev)
		netif_device_detach(dev->ndev);
	spin_lock_bh(&dev->aux_mon_lock);
	if (dev->aux_mon_ndev)
		netif_device_detach(dev->aux_mon_ndev);
	spin_unlock_bh(&dev->aux_mon_lock);
	rf_2a4m1_cfg80211_suspend_quiesce(dev);
	rf_2a4m1_wifi_ack_flush(dev);
	rf_2a4m1_tx_amsdu_flush(dev, true);
	rf_2a4m1_ap_probe_done(dev, false);
	rf_2a4m1_usb_suspend_quiesce(dev);
	dev_info(dev->dev, "rf-2a4m1 suspended (event=0x%x)\n", message.event);
	return 0;
}

static int rf_2a4m1_resume(struct usb_interface *intf)
{
	struct rf_2a4m1_dev *dev = usb_get_intfdata(intf);
	int ret;

	if (!dev || dev->state == RF_2A4M1_STATE_REMOVING)
		return 0;

	WRITE_ONCE(dev->suspended, false);
	ret = rf_2a4m1_usb_rx_ensure(dev);
	if (ret) {
		WRITE_ONCE(dev->suspended, true);
		dev_err(dev->dev, "rf-2a4m1 resume: rx re-arm failed (%d)\n", ret);
		return ret;
	}
	if (dev->ndev)
		netif_device_attach(dev->ndev);
	spin_lock_bh(&dev->aux_mon_lock);
	if (dev->aux_mon_ndev)
		netif_device_attach(dev->aux_mon_ndev);
	spin_unlock_bh(&dev->aux_mon_lock);
	rf_2a4m1_cfg80211_resume_works(dev);
	dev_info(dev->dev, "rf-2a4m1 resumed\n");
	return 0;
}

static int rf_2a4m1_reset_resume(struct usb_interface *intf)
{
	struct rf_2a4m1_dev *dev = usb_get_intfdata(intf);
	const struct firmware *fw = NULL;
	bool was_sta = false;
	int ch, ret;

	if (!dev || dev->state == RF_2A4M1_STATE_REMOVING)
		return 0;

	ret = request_firmware(&fw, RF_2A4M1_FIRMWARE, dev->dev);
	if (ret) {
		dev_err(dev->dev,
			"rf-2a4m1 reset_resume: firmware '%s' unavailable (%d)\n",
			RF_2A4M1_FIRMWARE, ret);
		return -ENODEV;
	}
	ret = rf_2a4m1_usb_load_firmware(dev, fw->data, fw->size);
	release_firmware(fw);
	if (ret) {
		dev_err(dev->dev,
			"rf-2a4m1 reset_resume: firmware load failed (%d)\n", ret);
		return -ENODEV;
	}

	ch = (dev->cur_channel >= 1 && dev->cur_channel <= 14) ? dev->cur_channel : 1;
	ret = rf_2a4m1_chip_init(dev, ch);
	if (ret == -EKEYREJECTED)
		return -ENODEV;
	if (ret) {
		dev_err(dev->dev,
			"rf-2a4m1 reset_resume: chip_init(ch=%d) failed (%d)\n", ch, ret);
		return ret;
	}

	/* Restore host-configured MAC, RX filter, TX power ceiling, RTS
	 * threshold, AP EDCA params, and re-arm bulk-in RX URBs quiesced
	 * during suspend. */
	if (dev->ndev)
		rf_2a4m1_usb_set_hw_mac(dev, dev->ndev->dev_addr);
	rf_2a4m1_apply_rx_filter(dev, (dev->ndev && dev->ndev->ieee80211_ptr &&
				       dev->ndev->ieee80211_ptr->iftype ==
				       NL80211_IFTYPE_MONITOR) ||
				      READ_ONCE(dev->aux_mon_up));
	mutex_lock(&dev->txpwr_lock);
	rf_2a4m1_usb_apply_tx_power_locked(dev);
	mutex_unlock(&dev->txpwr_lock);
	if (dev->rts_threshold && dev->rts_threshold != (u32)-1)
		rf_2a4m1_usb_apply_rts_threshold(dev, dev->rts_threshold);
	if (dev->ap_up && dev->hal.ops && dev->hal.ops->set_lower_mac)
		dev->hal.ops->set_lower_mac(&dev->hal, &dev->ap_lmac);

	/* USB power loss wiped chip WCID key/PN SRAM; never reuse old PNs.
	 * Drop stale STA key state so userspace re-establishes fresh keys. */
	mutex_lock(&dev->sme_lock);
	if (dev->hw_key_installed || dev->sta_linked) {
		was_sta = true;
		dev->sta_linked = false;
		dev->hw_key_installed = false;
		dev->sme.ptk_installed = false;
		dev->sme.data_key_valid = false;
		memzero_explicit(dev->hw_tk, sizeof(dev->hw_tk));
		memzero_explicit(dev->hw_gtk, sizeof(dev->hw_gtk));
		spin_lock_bh(&dev->tdls_lock);
		memzero_explicit(dev->tdls_peers, sizeof(dev->tdls_peers));
		spin_unlock_bh(&dev->tdls_lock);
	}
	mutex_unlock(&dev->sme_lock);

	WRITE_ONCE(dev->suspended, false);
	ret = rf_2a4m1_usb_rx_ensure(dev);
	if (ret) {
		WRITE_ONCE(dev->suspended, true);
		dev_err(dev->dev,
			"rf-2a4m1 reset_resume: rx re-arm failed (%d)\n", ret);
		return ret;
	}
	if (dev->ndev) {
		netif_device_attach(dev->ndev);
		if (was_sta)
			cfg80211_disconnected(dev->ndev,
					      WLAN_REASON_DISASSOC_DUE_TO_INACTIVITY,
					      NULL, 0, true, GFP_KERNEL);
	}
	spin_lock_bh(&dev->aux_mon_lock);
	if (dev->aux_mon_ndev)
		netif_device_attach(dev->aux_mon_ndev);
	spin_unlock_bh(&dev->aux_mon_lock);
	rf_2a4m1_cfg80211_resume_works(dev);
	dev_info(dev->dev, "rf-2a4m1 reset_resume complete (ch=%d)\n", ch);
	return 0;
}

static struct usb_driver rf_2a4m1_driver = {
	.name		= "rf-2a4m1",
	.id_table	= rf_2a4m1_id_table,
	.probe		= rf_2a4m1_probe,
	.disconnect	= rf_2a4m1_disconnect,
	.suspend	= rf_2a4m1_suspend,
	.resume		= rf_2a4m1_resume,
	.reset_resume	= rf_2a4m1_reset_resume,
	.soft_unbind	= 1,
};

static int __init rf_2a4m1_module_init(void)
{
	return usb_register(&rf_2a4m1_driver);
}

static void __exit rf_2a4m1_module_exit(void)
{
	usb_deregister(&rf_2a4m1_driver);
	rf_2a4m1_usb_proc_exit();
}

module_init(rf_2a4m1_module_init);
module_exit(rf_2a4m1_module_exit);

/* PB1: optional ISO-3166 alpha2 country hint (default "00" = world-safe regdom). */
char *rf_2a4m1_country = "00";
module_param_named(country, rf_2a4m1_country, charp, 0444);
MODULE_PARM_DESC(country, "Default regulatory country code (ISO-3166 alpha2, default 00)");

MODULE_DESCRIPTION("GenBasic RF-2A4M1 2.4 GHz USB Wi-Fi (MediaTek MT7601U)");
MODULE_AUTHOR("GenBasic");
MODULE_LICENSE("GPL");
MODULE_VERSION(RF_2A4M1_VERSION);
MODULE_FIRMWARE(RF_2A4M1_FIRMWARE);
