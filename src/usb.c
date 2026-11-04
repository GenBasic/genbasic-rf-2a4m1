// SPDX-License-Identifier: GPL-2.0-only
/*
 * rf-2a4m1 — USB probe + the OUR-FIRMWARE identity handshake.
 *
 * The device is accepted ONLY after the GenBasic firmware is loaded AND confirms itself via
 * RF2A4M1_CMD_IDENTITY. Foreign or absent firmware is refused
 * — never operated, never "validated against". The low-level transport (the firmware-container
 * upload + the FCE command ring) is provided by the USB HAL (rf2a4m1_hal_*); this file owns the
 * LIFECYCLE and the GATE.
 */
#include <linux/module.h>
#include <linux/usb.h>
#include <linux/slab.h>
#include <linux/firmware.h>
#include "rf-2a4m1.h"

/* The adapter enumerates in a shared USB device-ID range, so binding the id is not by itself proof
 * that this is an RF-2A4M1 — the identity handshake is. The in-kernel mt7601u driver must be
 * blacklisted so it does not race for the same id; the packaging installs
 * conf/modprobe.d/rf-2a4m1.conf for that. */
static const struct usb_device_id rf2a4m1_id_table[] = {
	{ USB_DEVICE(0x148f, 0x7601) },
	{ }
};
MODULE_DEVICE_TABLE(usb, rf2a4m1_id_table);

/* ---- The USB HAL seam (src/core/rf_2a4m1_usb_hal.c) ----
 * These are the transport primitives the core exposes; declared weak here so this file links + loads
 * even without the core present (a floor build refuses every device at the handshake). Once the core
 * is present, its strong definitions win. */
int __weak rf2a4m1_hal_fw_upload(struct rf2a4m1_dev *dev, const u8 *img, size_t len)
{ (void)dev; (void)img; (void)len; return -ENODEV; }
int __weak rf2a4m1_hal_cmd(struct rf2a4m1_dev *dev, u32 txinfo, const void *payload, u32 len,
			   u32 *resp, u32 resp_max)
{ (void)dev; (void)txinfo; (void)payload; (void)len; (void)resp; (void)resp_max; return -ENODEV; }

/* Build the mt76 TXINFO command word: cmd in bits [26:20], seq in [19:16]. seq != 0 requests a
 * CMD_DONE response; we use seq 1 for commands whose reply we read. */
static inline u32 rf2a4m1_txinfo(u8 cmd, u8 seq)
{
	return ((u32)(cmd & 0x7f) << 20) | ((u32)(seq & 0xf) << 16);
}

int rf2a4m1_fw_cmd(struct rf2a4m1_dev *dev, u8 cmd, const void *payload, u32 len,
		   u32 *resp, u32 resp_max)
{
	u8 seq = (resp && resp_max) ? 1 : 0;

	return rf2a4m1_hal_cmd(dev, rf2a4m1_txinfo(cmd, seq), payload, len, resp, resp_max);
}
EXPORT_SYMBOL_GPL(rf2a4m1_fw_cmd);

int rf2a4m1_fw_load_and_identify(struct rf2a4m1_dev *dev)
{
	const struct firmware *fw;
	u32 resp[RF_2A4M1_FW_IDENTITY_NWORDS];
	/* CMD_IDENTITY carries a 4-word (16 B) request buffer, NOT a null payload: the firmware
	 * dispatcher writes the identity reply back INTO the command's own payload buffer (arg0 =
	 * [desc+8], the mt76 RANDOM_READ in-place-response idiom) and the FCE send tail DMAs that
	 * buffer as the reply. A null payload leaves arg0 with no writable response buffer, so the
	 * reply is never formed (observed as a -110 bulk-IN timeout on silicon, 2026-08-01). */
	u32 req[RF_2A4M1_FW_IDENTITY_NWORDS] = { 0 };
	int nwords, ret;

	/* 1. Load the GenBasic firmware image and DMA it into on-chip ILM. */
	ret = request_firmware(&fw, RF2A4M1_FW_NAME, &dev->udev->dev);
	if (ret) {
		dev_err(&dev->udev->dev, "firmware %s not found (%d)\n", RF2A4M1_FW_NAME, ret);
		return ret;
	}
	ret = rf2a4m1_hal_fw_upload(dev, fw->data, fw->size);
	release_firmware(fw);
	if (ret) {
		dev_err(&dev->udev->dev, "firmware upload failed (%d)\n", ret);
		return ret;
	}

	/* ARM the MCU command channel before any response-bearing command. The mt76 MCU services
	 * CMD_RESP only after FUN_SET(Q_SELECT) — fire-and-forget (mt7601u_mcu_cmd_init:
	 * mt7601u_mcu_function_select(Q_SELECT, 1), wait_resp=false). Without it the firmware
	 * receives commands but never DMAs a reply (observed as a -110 CMD_RESP timeout on silicon,
	 * 2026-08-01). CMD_FUN_SET_OP = 1, Q_SELECT = 1; payload = {__le32 id, __le32 value}. */
	{
		__le32 qsel[2] = { cpu_to_le32(1) /* Q_SELECT */, cpu_to_le32(1) };

		ret = rf2a4m1_fw_cmd(dev, 1 /* CMD_FUN_SET_OP */, qsel, sizeof(qsel), NULL, 0);
		if (ret < 0) {
			dev_err(&dev->udev->dev, "command-channel arm (Q_SELECT) failed (%d)\n", ret);
			return ret;
		}
	}

	/* 2. The identity handshake — the discriminator stock CANNOT answer. The gate itself lives in
	 *    the generated core (rf_2a4m1_fw_ctrl_identity_ok): it requires nwords >= NWORDS AND
	 *    w0 == magic|abi, and fills dev->caps. A bare CMD_DONE (stock's reply to an unknown id)
	 *    carries zero payload words and is REJECTED. The driver does not re-derive this check. */
	nwords = rf2a4m1_fw_cmd(dev, RF2A4M1_CMD_IDENTITY, req, sizeof(req), resp,
				RF_2A4M1_FW_IDENTITY_NWORDS);
	if (nwords < 0 ||
	    !rf_2a4m1_fw_ctrl_identity_ok(resp, (u32)nwords, &dev->caps)) {
		dev_err(&dev->udev->dev,
			"identity handshake failed (nwords=%d w0=0x%08x) — refusing non-GenBasic firmware\n",
			nwords, nwords > 0 ? resp[0] : 0u);
		return -EPROTO;
	}

	dev->fw_ours = true;
	dev_info(&dev->udev->dev,
		 "GenBasic firmware confirmed: version 0x%08x caps 0x%08x%08x\n",
		 dev->caps.fw_version, dev->caps.caps_hi, dev->caps.caps_lo);
	return 0;
}
EXPORT_SYMBOL_GPL(rf2a4m1_fw_load_and_identify);

static int rf2a4m1_usb_probe(struct usb_interface *intf, const struct usb_device_id *id)
{
	struct rf2a4m1_dev *dev;
	int ret;

	(void)id;
	dev = kzalloc(sizeof(*dev), GFP_KERNEL);
	if (!dev)
		return -ENOMEM;
	dev->udev = usb_get_dev(interface_to_usbdev(intf));
	dev->intf = intf;
	usb_set_intfdata(intf, dev);

	/* Refuse the device unless OUR firmware loads and confirms itself. */
	ret = rf2a4m1_fw_load_and_identify(dev);
	if (ret)
		goto err_free;

	ret = rf2a4m1_cfg80211_register(dev);
	if (ret)
		goto err_free;

	return 0;

err_free:
	usb_set_intfdata(intf, NULL);
	usb_put_dev(dev->udev);
	kfree(dev);
	return ret;
}

static void rf2a4m1_usb_disconnect(struct usb_interface *intf)
{
	struct rf2a4m1_dev *dev = usb_get_intfdata(intf);

	if (!dev)
		return;
	rf2a4m1_cfg80211_unregister(dev);
	usb_set_intfdata(intf, NULL);
	usb_put_dev(dev->udev);
	kfree(dev);
}

struct usb_driver rf2a4m1_usb_driver = {
	.name       = "rf-2a4m1",
	.id_table   = rf2a4m1_id_table,
	.probe      = rf2a4m1_usb_probe,
	.disconnect = rf2a4m1_usb_disconnect,
};
