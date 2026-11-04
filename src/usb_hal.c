// SPDX-License-Identifier: GPL-2.0-only
/*
 * rf-2a4m1 — USB transport HAL: the mt76 FCE-DMA firmware-upload sequence in kernel USB.
 *
 * This is the real rf2a4m1_hal_fw_upload (overriding the __weak -ENODEV stub in usb.c). It uploads
 * our firmware container into the MT7601U's on-chip ILM over the FCE (Frame Control Engine) via
 * USB bulk, then releases the on-chip core by writing the IVB through the DEV_MODE vendor request,
 * and confirms the boot by polling COM_REG0 == 1. The upload sequence follows the one mainline's
 * mt7601u/mcu.c performs. Register offsets are raw (the chip's vendor-request handler adds the
 * WLAN base); a 32-bit write is two 16-bit control transfers.
 *
 * rf2a4m1_hal_cmd (the TXINFO/DMA_COMMAND transport for the identity handshake) stays the __weak stub
 * for now — the next increment; getting the firmware to UPLOAD + boot (COM_REG0=1) is this one.
 */
#include <linux/usb.h>
#include <linux/delay.h>
#include <linux/slab.h>
#include "rf-2a4m1.h"

/* ---- mt76 vendor requests + register offsets (mt7601u_libusb.h) ---- */
#define MT_VEND_DEV_MODE        1
#define MT_VEND_WRITE           2
#define MT_VEND_MULTI_READ      7
#define MT_VEND_WRITE_FCE       0x42
#define MT_VEND_DEV_MODE_RESET  1
#define MT_VEND_REQ_MAX_RETRY   10
#define MT_VEND_REQ_TOUT_MS     300

#define MT_FCE_DMA_ADDR         0x0230
#define MT_FCE_DMA_LEN          0x0234
#define MT_USB_DMA_CFG          0x0238
#define MT_USB_DMA_CFG_RX_BULK_AGG_TOUT (0xffu << 0)   /* GENMASK(7,0) */
#define MT_USB_DMA_CFG_RX_BULK_AGG_LMT  (0xffu << 8)   /* GENMASK(15,8) */
#define MT_USB_DMA_CFG_TX_CLR   (1u << 19)
#define MT_USB_DMA_CFG_RX_BULK_AGG_EN (1u << 21)
#define MT_USB_DMA_CFG_RX_BULK_EN (1u << 22)
#define MT_USB_DMA_CFG_TX_BULK_EN (1u << 23)
#define MT_USB_DMA_CFG_UDMA_RX_WL_DROP (1u << 25)
#define MT_USB_AGGR_TIMEOUT     0x80
#define MT_USB_AGGR_SIZE_LIMIT  28
#define MT_MAC_SYS_CTRL         0x1004
#define MT_MAC_SYS_CTRL_RESET_CSR (1u << 0)
#define MT_MAC_SYS_CTRL_RESET_BBP (1u << 1)
#define MT_PBF_CFG              0x0404
#define MT_PBF_CFG_TXQ_EN       0xfu           /* TX0Q|TX1Q|TX2Q|TX3Q_EN */
#define MT_MCU_COM_REG0         0x0730
#define MT_MCU_COM_REG1         0x0734
#define MT_ASIC_VERSION         0x0000   /* pure-HW chip-ID (mt76): read serviced by the register
					  * bridge, not the WCPU — the post-IVB read-path discriminator */
#define MT_FCE_PSE_CTRL         0x0800
#define MT_TX_CPU_FROM_FCE_BASE_PTR     0x09a0
#define MT_TX_CPU_FROM_FCE_MAX_COUNT    0x09a4
#define MT_TX_CPU_FROM_FCE_CPU_DESC_IDX 0x09a8
#define MT_FCE_PDMA_GLOBAL_CONF 0x09c4
#define MT_FCE_SKIP_FS          0x0a6c

/* Chip power-on (mainline mt7601u_chip_onoff/set_wlan_state, init.c): the WLAN core must be enabled
 * + clocked before MCU-region registers (COM_REG0/1) answer reads — without it MULTI_READ of 0x0730
 * times out on the real chip (the RE reference tool omits this, which is why it never booted silicon). */
#define MT_WLAN_FUN_CTRL        0x0080
#define MT_WLAN_FUN_CTRL_WLAN_EN      BIT(0)
#define MT_WLAN_FUN_CTRL_WLAN_CLK_EN  BIT(1)
#define MT_WLAN_FUN_CTRL_WLAN_RESET_RF BIT(2)
#define MT_WLAN_FUN_CTRL_WLAN_RESET   BIT(3)
#define MT_WLAN_FUN_CTRL_FRC_WL_ANT_SEL BIT(5)
#define MT_WLAN_FUN_CTRL_GPIO_OUT_EN  GENMASK(31, 24)
#define MT_CMB_CTRL             0x0020
#define MT_CMB_CTRL_XTAL_RDY    BIT(22)
#define MT_CMB_CTRL_PLL_LD      BIT(23)

#define MT_MCU_IVB_SIZE         0x40
#define MT_MCU_DLM_OFFSET       0x80000
#define MCU_FW_URB_MAX_PAYLOAD  0x3800
#define MT_TXD_INFO_D_PORT_CPU_TX (2u << 27)   /* TYPE=DMA_PACKET(0), D_PORT=CPU_TX_PORT(2) */

static inline u32 roundup4(u32 x) { return (x + 3u) & ~3u; }

/* ---- endpoint discovery: record interface-0 bulk OUT/IN in descriptor order (mt76 assigns the
 * same way — ep_out[0]=inband-cmd/fw-DMA, ep_in[1]=cmd-resp). ---- */
static int hal_discover_eps(struct rf2a4m1_dev *dev)
{
	struct usb_host_interface *alt = dev->intf->cur_altsetting;
	int i;

	dev->n_ep_out = dev->n_ep_in = 0;
	for (i = 0; i < alt->desc.bNumEndpoints; i++) {
		struct usb_endpoint_descriptor *ep = &alt->endpoint[i].desc;

		if (!usb_endpoint_is_bulk_in(ep) && !usb_endpoint_is_bulk_out(ep))
			continue;
		if (usb_endpoint_dir_out(ep) && dev->n_ep_out < ARRAY_SIZE(dev->ep_out))
			dev->ep_out[dev->n_ep_out++] = usb_endpoint_num(ep);
		else if (usb_endpoint_dir_in(ep) && dev->n_ep_in < ARRAY_SIZE(dev->ep_in))
			dev->ep_in[dev->n_ep_in++] = usb_endpoint_num(ep);
	}
	if (!dev->n_ep_out || dev->n_ep_in < 2) {
		dev_err(&dev->udev->dev, "endpoint discovery: %u bulk-out, %u bulk-in (need >=1 out, >=2 in)\n",
			dev->n_ep_out, dev->n_ep_in);
		return -ENODEV;
	}
	return 0;
}

/* ---- vendor request (retry). Uses usb_control_msg_{recv,send}: they bounce the data through a
 * kmalloc'd buffer internally, so a stack buffer here is safe (raw usb_control_msg would WARN +
 * fail on a non-DMA-able buffer at usb_hcd_map_urb_for_dma). Both return 0 on success (full
 * transfer) or a negative errno. ---- */
static int mt_vendor_req(struct rf2a4m1_dev *dev, u8 req, bool dir_in, u16 val, u16 idx,
			 void *buf, u16 len)
{
	u8 rtype = (dir_in ? USB_DIR_IN : USB_DIR_OUT) | USB_TYPE_VENDOR | USB_RECIP_DEVICE;
	int i, ret = -EPROTO;

	for (i = 0; i < MT_VEND_REQ_MAX_RETRY; i++) {
		if (dir_in)
			ret = usb_control_msg_recv(dev->udev, 0, req, rtype, val, idx, buf, len,
						   MT_VEND_REQ_TOUT_MS, GFP_KERNEL);
		else
			ret = usb_control_msg_send(dev->udev, 0, req, rtype, val, idx, buf, len,
						   MT_VEND_REQ_TOUT_MS, GFP_KERNEL);
		if (ret == 0 || ret == -ENODEV)
			return ret;
		usleep_range(5000, 6000);
	}
	dev_err(&dev->udev->dev, "vendor req 0x%02x idx 0x%04x failed (%d)\n", req, idx, ret);
	return ret;
}

static u32 mt_rr(struct rf2a4m1_dev *dev, u16 off)
{
	__le32 v = 0;
	int ret = mt_vendor_req(dev, MT_VEND_MULTI_READ, true, 0, off, &v, 4);

	return ret == 0 ? le32_to_cpu(v) : ~0u;
}

/* 32-bit write = low 16 at off, high 16 at off+2. */
static int mt_single_wr(struct rf2a4m1_dev *dev, u8 req, u16 off, u32 val)
{
	int ret = mt_vendor_req(dev, req, false, val & 0xffff, off, NULL, 0);

	if (ret >= 0)
		ret = mt_vendor_req(dev, req, false, val >> 16, off + 2, NULL, 0);
	return ret;
}
static int mt_wr(struct rf2a4m1_dev *dev, u16 off, u32 val)
{ return mt_single_wr(dev, MT_VEND_WRITE, off, val); }
static int mt_wr_fce(struct rf2a4m1_dev *dev, u16 off, u32 val)
{ return mt_single_wr(dev, MT_VEND_WRITE_FCE, off, val); }
static void mt_vendor_reset(struct rf2a4m1_dev *dev)
{ mt_vendor_req(dev, MT_VEND_DEV_MODE, false, MT_VEND_DEV_MODE_RESET, 0, NULL, 0); }
static void mt_rmw(struct rf2a4m1_dev *dev, u16 off, u32 mask, u32 val)
{ mt_wr(dev, off, (mt_rr(dev, off) & ~mask) | val); }
static bool fw_running(struct rf2a4m1_dev *dev) { return mt_rr(dev, MT_MCU_COM_REG0) == 1; }

static bool poll_reg(struct rf2a4m1_dev *dev, u16 off, u32 mask, u32 val, int ms)
{
	int i;

	for (i = 0; i < ms; i++) {
		if ((mt_rr(dev, off) & mask) == val)
			return true;
		usleep_range(1000, 1200);
	}
	return false;
}

/* Power on + reset the WLAN core (mainline chip_onoff(enable, reset)=(1,1) then set_wlan_state(1)),
 * so MCU-region register reads work. Reads WLAN_FUN_CTRL (a system reg accessible pre-power-on),
 * asserts WLAN_EN + pulses WLAN_RESET|RESET_RF, then enables the clock and waits for XTAL_RDY+PLL_LD. */
static void mt_chip_onoff(struct rf2a4m1_dev *dev)
{
	u32 val = mt_rr(dev, MT_WLAN_FUN_CTRL);
	int i;

	val |= MT_WLAN_FUN_CTRL_GPIO_OUT_EN;
	val &= ~MT_WLAN_FUN_CTRL_FRC_WL_ANT_SEL;
	val |= MT_WLAN_FUN_CTRL_WLAN_EN;
	val |= MT_WLAN_FUN_CTRL_WLAN_RESET | MT_WLAN_FUN_CTRL_WLAN_RESET_RF;
	mt_wr(dev, MT_WLAN_FUN_CTRL, val);
	udelay(20);
	val &= ~(MT_WLAN_FUN_CTRL_WLAN_RESET | MT_WLAN_FUN_CTRL_WLAN_RESET_RF);
	mt_wr(dev, MT_WLAN_FUN_CTRL, val);
	udelay(20);

	val |= MT_WLAN_FUN_CTRL_WLAN_EN | MT_WLAN_FUN_CTRL_WLAN_CLK_EN;   /* set_wlan_state(enable) */
	mt_wr(dev, MT_WLAN_FUN_CTRL, val);
	udelay(20);
	for (i = 200; i; i--) {
		val = mt_rr(dev, MT_CMB_CTRL);
		if ((val & MT_CMB_CTRL_XTAL_RDY) && (val & MT_CMB_CTRL_PLL_LD))
			break;
		udelay(20);
	}
	if (!i)
		dev_warn(&dev->udev->dev, "chip_onoff: XTAL_RDY/PLL_LD not set (CMB_CTRL=0x%x)\n",
			 mt_rr(dev, MT_CMB_CTRL));
}

/* ---- FCE-DMA one chunk: [TXINFO | data | 8 zero] on the inband-cmd bulk-out ---- */
static int dma_fw_chunk(struct rf2a4m1_dev *dev, u8 *dbuf, const u8 *data, u32 len, u32 dst)
{
	u32 rlen = roundup4(len);
	int total = 4 + (int)rlen + 4, sent = 0, ret;

	put_unaligned_le32(MT_TXD_INFO_D_PORT_CPU_TX | (len & 0xffffu), dbuf);
	memcpy(dbuf + 4, data, len);
	memset(dbuf + 4 + len, 0, total - 4 - len);

	ret = mt_wr_fce(dev, MT_FCE_DMA_ADDR, dst);
	if (ret < 0)
		return ret;
	ret = mt_wr_fce(dev, MT_FCE_DMA_LEN, rlen << 16);
	if (ret < 0)
		return ret;

	ret = usb_bulk_msg(dev->udev, usb_sndbulkpipe(dev->udev, dev->ep_out[0]),
			   dbuf, total, &sent, 1000);
	if (ret < 0)
		return ret;
	mt_wr(dev, MT_TX_CPU_FROM_FCE_CPU_DESC_IDX,
	      mt_rr(dev, MT_TX_CPU_FROM_FCE_CPU_DESC_IDX) + 1);
	return 0;
}

static int dma_fw(struct rf2a4m1_dev *dev, u8 *dbuf, const u8 *data, int len, u32 dst)
{
	while (len > 0) {
		int n = min(len, MCU_FW_URB_MAX_PAYLOAD), ret;

		ret = dma_fw_chunk(dev, dbuf, data, n, dst);
		if (ret < 0)
			return ret;
		if (!poll_reg(dev, MT_MCU_COM_REG1, BIT(31), BIT(31), 500)) {
			dev_err(&dev->udev->dev, "fw DMA: COM_REG1 bit31 timeout at dst 0x%x\n", dst);
			return -ETIMEDOUT;
		}
		data += n; len -= n; dst += n;
	}
	return 0;
}

/* ---- the strong override: upload our firmware + start the MCU ---- */
int rf2a4m1_hal_fw_upload(struct rf2a4m1_dev *dev, const u8 *fw, size_t fw_len)
{
	u32 ilm_len_hdr, dlm_len, ilm_len;
	const u8 *ivb, *ilm;
	u8 *dbuf;
	int ret, i;

	ret = hal_discover_eps(dev);
	if (ret)
		return ret;

	if (fw_len < 32)
		return -EINVAL;
	ilm_len_hdr = get_unaligned_le32(fw + 0);
	dlm_len     = get_unaligned_le32(fw + 4);
	if (ilm_len_hdr <= MT_MCU_IVB_SIZE || fw_len != 32u + ilm_len_hdr + dlm_len) {
		dev_err(&dev->udev->dev, "bad fw header: ilm=%u dlm=%u size=%zu\n",
			ilm_len_hdr, dlm_len, fw_len);
		return -EINVAL;
	}
	ivb = fw + 32;
	ilm = fw + 32 + MT_MCU_IVB_SIZE;
	ilm_len = ilm_len_hdr - MT_MCU_IVB_SIZE;

	/* Power on the WLAN core FIRST — MCU-region reads (COM_REG0/1, polled below) don't answer until
	 * WLAN_EN + the clock are up. This is the step the RE reference omitted. */
	mt_chip_onoff(dev);

	/* register setup (mt7601u_load_firmware) */
	mt_wr(dev, MT_USB_DMA_CFG, MT_USB_DMA_CFG_RX_BULK_EN | MT_USB_DMA_CFG_TX_BULK_EN);
	if (fw_running(dev)) {
		dev_info(&dev->udev->dev, "MCU already running (warm) — force reset + re-upload\n");
		mt_vendor_reset(dev);
		msleep(5);
		mt_wr(dev, MT_MCU_COM_REG0, 0);
	}
	mt_wr(dev, 0x94c, 0);
	mt_wr(dev, MT_FCE_PSE_CTRL, 0);
	mt_vendor_reset(dev);
	msleep(5);
	mt_wr(dev, 0xa44, 0);
	mt_wr(dev, 0x230, 0x84210);
	mt_wr(dev, 0x400, 0x80c00);
	mt_wr(dev, 0x800, 1);
	mt_rmw(dev, MT_PBF_CFG, 0, MT_PBF_CFG_TXQ_EN);
	mt_wr(dev, MT_FCE_PSE_CTRL, 1);
	mt_wr(dev, MT_USB_DMA_CFG, MT_USB_DMA_CFG_RX_BULK_EN | MT_USB_DMA_CFG_TX_BULK_EN);
	mt_rmw(dev, MT_USB_DMA_CFG, MT_USB_DMA_CFG_TX_CLR, MT_USB_DMA_CFG_TX_CLR);
	mt_rmw(dev, MT_USB_DMA_CFG, MT_USB_DMA_CFG_TX_CLR, 0);
	mt_wr(dev, MT_TX_CPU_FROM_FCE_BASE_PTR, 0x400230);
	mt_wr(dev, MT_TX_CPU_FROM_FCE_MAX_COUNT, 1);
	mt_wr(dev, MT_FCE_PDMA_GLOBAL_CONF, 0x44);
	mt_wr(dev, MT_FCE_SKIP_FS, 3);

	dbuf = kmalloc(MCU_FW_URB_MAX_PAYLOAD + 12, GFP_KERNEL);
	if (!dbuf)
		return -ENOMEM;

	dev_info(&dev->udev->dev, "uploading ILM %u B -> MCU 0x%x (chunks 0x%x)\n",
		 ilm_len, MT_MCU_IVB_SIZE, MCU_FW_URB_MAX_PAYLOAD);
	ret = dma_fw(dev, dbuf, ilm, ilm_len, MT_MCU_IVB_SIZE);
	if (ret < 0)
		goto out;
	if (dlm_len) {
		ret = dma_fw(dev, dbuf, ilm + ilm_len, dlm_len, MT_MCU_DLM_OFFSET);
		if (ret < 0)
			goto out;
	}

	/* IVB last, via DEV_MODE val 0x12 — this installs the vector base + starts the MCU. */
	memcpy(dbuf, ivb, MT_MCU_IVB_SIZE);
	ret = mt_vendor_req(dev, MT_VEND_DEV_MODE, false, 0x12, 0, dbuf, MT_MCU_IVB_SIZE);
	if (ret < 0) {
		dev_err(&dev->udev->dev, "IVB DEV_MODE failed (%d)\n", ret);
		goto out;
	}

	/* POST-IVB READ-PATH DIAGNOSTIC (2026-07-31, targeted test): the from-scratch reset runtime
	 * uploads but the COM_REG0 boot-poll times out (-110). -110 is a USB *timeout*, not a read of 0,
	 * so either the whole USB register-read path died when the core was released, or our firmware is
	 * running but not servicing reads. Read a PURE-HW register (MT_ASIC_VERSION, chip-ID, bridge-
	 * serviced) and MT_CMB_CTRL (which chip_onoff read fine PRE-IVB) right after the IVB. mt_rr
	 * returns ~0u on read-failure, else the value:
	 *   both ~0u  -> the whole read path is dead post-IVB (firmware broke USB / reads went with the
	 *                BOOTROM) — a from-scratch-boot problem, not COM_REG-specific.
	 *   readable  -> the bridge still answers; the firmware is alive and it is COM_REG-specific. */
	{
		u32 av = mt_rr(dev, MT_ASIC_VERSION);
		u32 cmb = mt_rr(dev, MT_CMB_CTRL);
		u32 c0 = mt_rr(dev, MT_MCU_COM_REG0);

		dev_info(&dev->udev->dev,
			 "POST-IVB read-path probe: ASIC_VER(0x00)=0x%08x %s  CMB_CTRL(0x20)=0x%08x %s  COM_REG0(0x730)=0x%08x %s\n",
			 av,  av  == ~0u ? "[DEAD]" : "[alive]",
			 cmb, cmb == ~0u ? "[DEAD]" : "[alive]",
			 c0,  c0  == ~0u ? "[DEAD]" : "[alive]");
	}

	/* TRANSPORT CHARACTERIZATION (2026-08-02): the reads above die immediately at the 0x12
	 * handoff. Distinguish (a) only the vendor EP0-IN data-stage is dead — the firmware must
	 * fill MULTI_READ's response and ours does not — from (b) the whole USB is down (firmware
	 * crashed the controller). A vendor WRITE is an EP0-OUT with no firmware-filled data stage
	 * (the SIE ACKs it); a STANDARD GET_STATUS is pure-SIE. Their survival vs the dead reads
	 * localizes the failure to the read data-stage servicing. */
	{
		int wr = mt_vendor_req(dev, MT_VEND_WRITE, false, 0xdead, 0x73c, NULL, 0);
		u16 sts = 0;
		int std = usb_control_msg_recv(dev->udev, 0, USB_REQ_GET_STATUS,
					       USB_DIR_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
					       0, 0, &sts, sizeof(sts), MT_VEND_REQ_TOUT_MS, GFP_KERNEL);
		dev_info(&dev->udev->dev,
			 "POST-IVB xport probe: VEND_WRITE(0x02)=%d %s  STD_GET_STATUS=%d %s  usb_state=%d\n",
			 wr,  wr  == 0 ? "[OUT-alive]" : "[OUT-dead]",
			 std, std == 0 ? "[SIE-alive]" : "[SIE-dead]", dev->udev->state);
	}

	/* BULK/FCE probe (2026-08-03, boot-plan step): does USB BULK survive post-0x12
	 * while EP0 dies? Bulk DMA worked BEFORE 0x12 (the ILM upload). If bulk also
	 * times out, the whole chip/USB bus is wedged (not EP0-specific) -> the from-
	 * scratch image faults the MCU. If bulk ACKs, EP0 is specifically dead. */
	{
		u8 *bb = kzalloc(16, GFP_KERNEL);
		int blen = 0, brc = -ENOMEM;

		if (bb) {
			brc = usb_bulk_msg(dev->udev,
					   usb_sndbulkpipe(dev->udev, dev->ep_out[0]),
					   bb, 4, &blen, MT_VEND_REQ_TOUT_MS);
			kfree(bb);
		}
		dev_info(&dev->udev->dev,
			 "POST-IVB bulk probe: BULK_OUT(ep%d)=%d %s\n",
			 dev->ep_out[0], brc,
			 brc == 0 ? "[BULK-alive => EP0-specific]" : "[BULK-dead => whole-chip wedged]");
	}

	/* boot confirm: COM_REG0 == 1. Bounded to 30 tries — each failed read is a ~3 s USB timeout, so
	 * 100 tries hung the rig for 300 s; 30 keeps the total well under the rig's window. */
	ret = -ETIMEDOUT;
	for (i = 30; i; i--) {
		if (mt_rr(dev, MT_MCU_COM_REG0) == 1) { ret = 0; break; }
		msleep(10);
	}
	if (ret == 0) {
		u32 aggr;

		dev_info(&dev->udev->dev, "MCU RUNNING — COM_REG0 == 1 (our firmware booted)\n");
		/* Post-boot bring-up before the first command (mt7601u init.c reset_csr_bbp +
		 * init_usb_dma). The FCE config above was for the ILM UPLOAD; the RX/CMD_RESP DMA
		 * path is not configured for normal operation until here, so command replies never
		 * arrive without it (silicon 2026-08-01: cmd sent OK, no reply on any bulk-IN). */
		mt_wr(dev, MT_MAC_SYS_CTRL, MT_MAC_SYS_CTRL_RESET_CSR | MT_MAC_SYS_CTRL_RESET_BBP);
		mt_wr(dev, MT_USB_DMA_CFG, 0);
		msleep(1);
		mt_wr(dev, MT_MAC_SYS_CTRL, 0);

		aggr = (u32)MT_USB_AGGR_TIMEOUT | ((u32)MT_USB_AGGR_SIZE_LIMIT << 8) |
		       MT_USB_DMA_CFG_RX_BULK_EN | MT_USB_DMA_CFG_TX_BULK_EN;
		if (usb_maxpacket(dev->udev, usb_rcvbulkpipe(dev->udev, dev->ep_in[1])) == 512)
			aggr |= MT_USB_DMA_CFG_RX_BULK_AGG_EN;
		mt_wr(dev, MT_USB_DMA_CFG, aggr);
		mt_wr(dev, MT_USB_DMA_CFG, aggr | MT_USB_DMA_CFG_UDMA_RX_WL_DROP);
		mt_wr(dev, MT_USB_DMA_CFG, aggr);
	} else {
		dev_err(&dev->udev->dev, "MCU boot timeout: COM_REG0 = 0x%x\n",
			mt_rr(dev, MT_MCU_COM_REG0));
	}
out:
	kfree(dbuf);
	return ret;
}

/* ---- the strong override: the FCE command transport (identity handshake + P0 commands),
 * overriding the __weak -ENODEV stub in usb.c. Sends one DMA_COMMAND frame on INBAND_CMD
 * (ep_out[0]) and, for a request carrying a seq (wait_resp), reads the reply on CMD_RESP
 * (ep_in[1]), validates the FCE header (seq + CMD_DONE), and returns the payload words.
 *
 * Wire format is faithful to the mt76 reference (mt7601u mcu.c mt7601u_mcu_msg_send /
 * _wait_resp; §14.2 host-firmware-interface): TXINFO = LEN | D_PORT(CPU_TX=2) | TYPE(DMA_COMMAND=1)
 * | seq | cmd, frame = [TXINFO][payload pad4][trailing zero]; the response is [FCE-hdr][payload],
 * FCE-hdr carrying CMD_SEQ[19:16] + EVT_TYPE[23:20]==CMD_DONE(0). The caller's `txinfo` already
 * holds cmd<<20 | seq<<16 (rf2a4m1_txinfo); we add LEN + D_PORT + TYPE. Returns the payload word
 * count (>=0) so the identity gate sees resp[0]==magic|abi at nwords>=NWORDS.
 *
 * Reply reception ARMS the CMD_RESP bulk-IN URB *before* the command bulk-OUT (the mt76
 * standing-URB model: mt7601u_mcu_cmd_init/_wait_resp). A synchronous bulk-IN posted *after* the
 * send missed the reply on silicon (2026-08-01: -110 on both bulk-INs, command + Q_SELECT-arm sent
 * correctly) — the chip pushes the reply and does not hold it for a later poll. ---- */
#define MT_CMD_RESP_BUF_SZ    1024   /* MCU_RESP_URB_SIZE */
#define MT_CMD_RESP_TOUT_MS   1500   /* total wait for the armed reply URB */
#define MT_CMD_FRAME_MAX      0x800  /* generous INBAND_CMD frame cap (payload << this) */

static void rf2a4m1_cmd_urb_complete(struct urb *urb)
{
	complete((struct completion *)urb->context);
}

int rf2a4m1_hal_cmd(struct rf2a4m1_dev *dev, u32 txinfo, const void *payload, u32 len,
		    u32 *resp, u32 resp_max)
{
	u8 seq = (txinfo >> 16) & 0xf;
	u32 plen = roundup4(len);
	int total = 4 + (int)plen + 4;   /* TXINFO + payload(pad4) + trailing zero */
	u8 *tbuf, *rbuf = NULL;
	struct urb *urb = NULL;
	struct completion done;
	int ret, sent = 0;

	if (!dev->n_ep_out || dev->n_ep_in < 2) {
		ret = hal_discover_eps(dev);
		if (ret)
			return ret;
	}
	if (4 + plen > MT_CMD_FRAME_MAX)
		return -EINVAL;

	tbuf = kzalloc(total, GFP_KERNEL);
	if (!tbuf)
		return -ENOMEM;

	put_unaligned_le32(txinfo | (plen & 0xffffu) | (2u << 27) | (1u << 30), tbuf);
	if (payload && len)
		memcpy(tbuf + 4, payload, len);

	/* ARM the reply URB before the send (see the header note). */
	if (seq) {
		rbuf = kmalloc(MT_CMD_RESP_BUF_SZ, GFP_KERNEL);
		urb = usb_alloc_urb(0, GFP_KERNEL);
		if (!rbuf || !urb) {
			ret = -ENOMEM;
			goto out;
		}
		init_completion(&done);
		usb_fill_bulk_urb(urb, dev->udev,
				  usb_rcvbulkpipe(dev->udev, dev->ep_in[1]),
				  rbuf, MT_CMD_RESP_BUF_SZ, rf2a4m1_cmd_urb_complete, &done);
		ret = usb_submit_urb(urb, GFP_KERNEL);
		if (ret)
			goto out;
	}

	ret = usb_bulk_msg(dev->udev, usb_sndbulkpipe(dev->udev, dev->ep_out[0]),
			   tbuf, total, &sent, 500);
	if (ret < 0) {
		if (urb)
			usb_kill_urb(urb);
		goto out;
	}
	if (!seq) {          /* fire-and-forget: no reply expected */
		ret = 0;
		goto out;
	}

	if (!wait_for_completion_timeout(&done, msecs_to_jiffies(MT_CMD_RESP_TOUT_MS))) {
		usb_kill_urb(urb);
		ret = -ETIMEDOUT;
		goto out;
	}
	if (urb->status || urb->actual_length < 4) {
		ret = urb->status ? urb->status : -EPROTO;
		goto out;
	}
	{
		u32 rxfce = get_unaligned_le32(rbuf);
		int have = ((int)urb->actual_length - 4) / 4;
		u32 w, n;

		if (((rxfce >> 16) & 0xf) != seq || ((rxfce >> 20) & 0xf) != 0 /* CMD_DONE */) {
			ret = -EPROTO;
			goto out;
		}
		n = min_t(u32, resp_max, (u32)(have < 0 ? 0 : have));
		for (w = 0; w < n; w++)
			resp[w] = get_unaligned_le32(rbuf + 4 + w * 4);
		ret = (int)n;   /* nwords */
	}
out:
	if (urb)
		usb_free_urb(urb);
	kfree(rbuf);
	kfree(tbuf);
	return ret;
}
