// SPDX-License-Identifier: GPL-2.0
//
// rf-2a4m1 -- GPL Wi-Fi driver for MediaTek MT7601U USB silicon.
// USB HAL seam (TXWI/RXWI descriptors + USB framing + TX-status)
//
// Copyright (c) GenBasic.
// Licensed under the GNU General Public License, version 2.
//
// This file is machine-generated. Do not hand-edit.


#include "rf_2a4m1_core.h"

/* file-local forward declarations */
static inline uint32_t rf_2a4m1_round_up4(uint32_t x);
static uint16_t rf_2a4m1_mt7601u_hdr_len(const uint8_t *d);
static uint16_t rf_2a4m1_mt7601u_phy_type(uint8_t phy_mode);
static uint16_t rf_2a4m1_mt7601u_rate_word(const struct rf_2a4m1_tx_params *tp);
static void rf_2a4m1_mt7601u_slide2(uint8_t *d, uint16_t hl);

static uint16_t rf_2a4m1_mt7601u_phy_type(uint8_t phy_mode)
{
	switch (phy_mode) {
	case RF_2A4M1_HAL_PHY_CCK:  return MT_PHY_TYPE_CCK;
	case RF_2A4M1_HAL_PHY_OFDM: return MT_PHY_TYPE_OFDM;
	default:           return MT_PHY_TYPE_HT;   /* HT + any higher gen this PHY can't do */
	}
}

static uint16_t rf_2a4m1_mt7601u_rate_word(const struct rf_2a4m1_tx_params *tp)
{
	uint16_t r = (uint16_t)(tp->mcs & MT_RATE_MCS_MASK);
	r |= (uint16_t)(rf_2a4m1_mt7601u_phy_type(tp->phy_mode) << MT_RATE_PHY_SHIFT);
	if (tp->bw_mhz >= 40)
		r |= MT_RATE_BW_40;
	if (tp->short_gi)
		r |= MT_RATE_SGI;
	if (tp->stbc)
		r |= (uint16_t)(1u << MT_RATE_STBC_SHIFT);
	return r;
}

int rf_2a4m1_mt7601u_build_txwi(uint8_t out[MT7601U_TXWI_SIZE],
                       const struct rf_2a4m1_tx_params *tp, const struct rf_2a4m1_mpdu *m)
{
	if (!out || !tp || !m)
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (m->len > MT_TXWI_LEN_BYTE_MASK)   /* 12-bit MPDU byte count */
		return RF_2A4M1_S8021X_ERR_INVAL;

	memset(out, 0, MT7601U_TXWI_SIZE);

	/* flags @0: AMPDU bit iff the core marks this MPDU an A-MPDU subframe (else 0). When set,
	 * mirror the driver's mt7601u_push_txwi() A-MPDU path (tx.c): also carry the MPDU_DENSITY
	 * (mac.h MT_TXWI_FLAGS_MPDU_DENSITY = GENMASK(7,5)) so the chip's hardware aggregation logic
	 * honours the min MPDU start-spacing the peer's HT cap negotiated. */
	uint16_t flags = 0;
	if (tp->ampdu) {
		flags = MT_TXWI_FLAGS_AMPDU;
		flags |= (uint16_t)((tp->ampdu_density & 0x7) << 5);   /* MT_TXWI_FLAGS_MPDU_DENSITY */
	}
	rf_2a4m1_put_le16(out + MT_TXWI_OFF_FLAGS, flags);

	/* rate_ctl @2: PHY mode / MCS / BW / SGI / STBC. */
	rf_2a4m1_put_le16(out + MT_TXWI_OFF_RATE, rf_2a4m1_mt7601u_rate_word(tp));

	/* ack_ctl @4: request ACK unless No-Ack / broadcast; NSEQ asks the HW to assign the
	 * 802.11 sequence number (seqno offload). For an A-MPDU subframe, also program the Block-Ack
	 * window (mac.h MT_TXWI_ACK_CTL_BA_WINDOW = GENMASK(7,2)) — the chip's agg engine packs up to
	 * ba_size consecutive same-WCID/same-TID MPDUs into one PPDU (tx.c mt7601u_push_txwi). */
	out[MT_TXWI_OFF_ACK_CTL] = (uint8_t)((tp->no_ack ? 0 : MT_TXWI_ACK_CTL_REQ) |
	                                     (tp->hw_seqno ? MT_TXWI_ACK_CTL_NSEQ : 0) |
	                                     (tp->ampdu ? ((tp->ba_size & 0x3f) << 2) : 0));

	/* wcid @5: the peer/WCID slot (0xff = no peer / mgmt broadcast wcid). */
	out[MT_TXWI_OFF_WCID] = tp->wcid;

	/* len_ctl @6: the MPDU byte count (12-bit) + the PKTID nibble (15:12) — the TX-status
	 * correlation cookie the MAC echoes back in the MT_TX_STAT_FIFO PID field (0 => the chip
	 * disables status reporting for this frame, mirroring mt7601u_tx_pktid_enc). */
	rf_2a4m1_put_le16(out + MT_TXWI_OFF_LEN,
	         (uint16_t)((m->len & MT_TXWI_LEN_BYTE_MASK) |
	                    ((uint16_t)(tp->pktid << MT_TXWI_LEN_PKTID_SHIFT) & MT_TXWI_LEN_PKTID_MASK)));

	/* iv @8 / eiv @12: staged cipher IV/EIV when the core supplies them for HW crypto
	 * (iv_valid). Otherwise left zero — the IV then rides in the frame body (the WIV path).
	 * aid @16 / txstream @17 / ctl @18: left zero (power_dbm/aid/ampdu-density are not part
	 * of this HAL's normal-frame path — the driver's data path leaves them zero too). */
	if (tp->iv_valid) {
		rf_2a4m1_put_le32(out + MT_TXWI_OFF_IV,  tp->iv);
		rf_2a4m1_put_le32(out + MT_TXWI_OFF_EIV, tp->eiv);
	}
	return RF_2A4M1_S8021X_OK;
}

int rf_2a4m1_mt7601u_parse_rxwi(const uint8_t *rxwi, uint16_t rxwi_len,
                       const uint8_t *frame, uint16_t frame_len, struct rf_2a4m1_rxinfo *out)
{
	if (!rxwi || !out || rxwi_len < MT7601U_RXWI_SIZE)
		return RF_2A4M1_S8021X_ERR_INVAL;

	uint32_t rf_2a4m1_rxinfo = rf_2a4m1_get_le32(rxwi + MT_RXWI_OFF_RXINFO);
	uint32_t ctl    = rf_2a4m1_get_le32(rxwi + MT_RXWI_OFF_CTL);
	uint16_t rate   = rf_2a4m1_get_le16(rxwi + MT_RXWI_OFF_RATE);

	uint16_t mpdu_len = (uint16_t)((ctl & MT_RXWI_CTL_MPDU_LEN_MASK) >> MT_RXWI_CTL_MPDU_LEN_SHIFT);
	if (mpdu_len < 10)                    /* the driver drops sub-header frames */
		return RF_2A4M1_S8021X_ERR_INVAL;

	memset(out, 0, sizeof *out);
	out->data = frame;
	/* Prefer the caller's actual buffer length; fall back to the descriptor's MPDU_LEN. */
	out->len  = frame ? frame_len : mpdu_len;

	/* rate word -> PHY modulation + MCS + BW + SGI + STBC. */
	uint8_t phy = (uint8_t)((rate & MT_RATE_PHY_MASK) >> MT_RATE_PHY_SHIFT);
	out->mcs      = (uint16_t)(rate & MT_RATE_MCS_MASK);
	out->bw_mhz   = (rate & MT_RATE_BW_40) ? 40 : 20;
	out->short_gi = (rate & MT_RATE_SGI) != 0;
	out->stbc     = (rate & MT_RATE_STBC_MASK) != 0;
	/* N3 gap 1 (CLOSED): the real PHY type now maps onto the per-frame phy_mode discriminator,
	 * and gen is HT only for an HT/HT-GF frame — a legacy CCK/OFDM frame reports HAL_GEN_LEGACY
	 * (no longer forced to HT), with phy_mode telling CCK vs OFDM. */
	switch (phy) {
	case MT_PHY_TYPE_CCK:   out->phy_mode = RF_2A4M1_HAL_PHY_CCK;  out->gen = RF_2A4M1_HAL_GEN_LEGACY; break;
	case MT_PHY_TYPE_OFDM:  out->phy_mode = RF_2A4M1_HAL_PHY_OFDM; out->gen = RF_2A4M1_HAL_GEN_LEGACY; break;
	case MT_PHY_TYPE_HT:
	case MT_PHY_TYPE_HT_GF:
	default:                out->phy_mode = RF_2A4M1_HAL_PHY_HT;   out->gen = RF_2A4M1_HAL_GEN_HT;     break;
	}
	out->n_ss  = 1;                       /* 1T1R silicon */
	out->link_id = 0;                     /* single link */

	/* N3 gap 4 (CLOSED): source/peer identity + queue from the RXWI ctl word. */
	out->wcid    = (uint8_t)(ctl & MT_RXWI_CTL_WCID_MASK);
	out->key_idx = (uint8_t)((ctl & MT_RXWI_CTL_KEY_IDX_MASK) >> MT_RXWI_CTL_KEY_IDX_SHIFT);
	out->bss_idx = (uint8_t)((ctl & MT_RXWI_CTL_BSS_IDX_MASK) >> MT_RXWI_CTL_BSS_IDX_SHIFT);
	out->tid     = (uint8_t)((ctl & MT_RXWI_CTL_TID_MASK) >> MT_RXWI_CTL_TID_SHIFT);

	/* N3 gap 2 (CLOSED): per-frame FCS/CRC status — the KEY monitor-mode gap. The MT7601U
	 * RXWI flags a CRC error (bad FCS) in rxinfo; it has no separate PHY-decode-error bit at
	 * the descriptor layer, so phy_err stays false (documented, not forced). */
	out->crc_err = (rf_2a4m1_rxinfo & MT_RXINFO_CRCERR) != 0;
	out->fcs_ok  = !out->crc_err;
	out->phy_err = false;

	/* decrypt / integrity status: HW decrypt OK iff DECRYPT set and no ICV/MIC error. */
	out->crypto_ok = (rf_2a4m1_rxinfo & MT_RXINFO_DECRYPT) &&
	                 !(rf_2a4m1_rxinfo & (MT_RXINFO_ICVERR | MT_RXINFO_MICERR));
	out->ampdu = (rf_2a4m1_rxinfo & MT_RXINFO_AMPDU) != 0;

	/* N3 gap 3 (CLOSED, best-effort): RSSI as a signed dBm value + a per-chain array. The gain
	 * byte carries a raw 6-bit code + a 2-bit LNA path id. A byte-exact absolute dBm needs the
	 * per-chip RSSI-offset calibration (EEPROM/RF driver, outside the descriptor layer), so the
	 * dBm here is the negated code — a signed, dBm-DOMAIN best effort, not a calibrated value.
	 * 1T1R silicon populates chain 0 only. SNR/freq_off are the raw snr/freq_off bytes. */
	uint8_t gain = rxwi[MT_RXWI_OFF_GAIN];
	/* ⚠️ KNOWN WRONG, and known why. This is a gain-RELATIVE residual, not dBm.
	 * Mainline (mt7601u/phy.c, mt7601u_phy_get_rssi) computes:
	 *
	 *   val  = 8;
	 *   val -= lna[aux_lna][bw][lna_id];    // {-2, 15, 33} for bw20
	 *   val -= FIELD_GET(MT_RXWI_GAIN_RSSI_VAL, gain);
	 *   val -= ee->lna_gain;                // EEPROM
	 *   val -= ee->rssi_offset[0];          // EEPROM
	 *
	 * We omit the +8, both EEPROM corrections, and -- decisively -- the LNA
	 * GAIN TERM, even though lna_id is extracted just below into out->antenna
	 * and then never used. Because the chip picks a LOW-gain LNA for a STRONG
	 * signal, two frames received through different LNA settings are not on the
	 * same scale: up to ~35 dB apart. That makes this number unusable for
	 * comparing a near transmitter against a far one, which is exactly the
	 * comparison §9 IT-241 tried to make (-14 vs -36 "dBm"); that reading is
	 * retired, not merely doubted.
	 *
	 * NOT causal for the RX stall: in the kernel driver this value reaches only
	 * cfg80211_inform_bss_frame, two dev_info lines and a diagnostic census --
	 * nothing in the RX, AGC or rate path consumes it. Left unfixed on purpose
	 * while a functional defect is open; fixing it also needs ee->lna_gain and
	 * ee->rssi_offset, whose parsing is unverified.
	 */
	out->rssi    = (int8_t)-(int)(gain & MT_RXWI_GAIN_RSSI_VAL_MASK);
	out->rssi_chain[0] = out->rssi;       /* 1T1R: chain 0 carries the whole estimate */
	out->snr     = (int8_t)rxwi[MT_RXWI_OFF_SNR];
	out->freq_off = (int8_t)rxwi[MT_RXWI_OFF_FREQ_OFF];   /* N3 gap 5: frequency offset */
	out->antenna = (uint8_t)((gain >> MT_RXWI_GAIN_LNA_ID_SHIFT) & 0x3);

	return RF_2A4M1_S8021X_OK;
}

static uint16_t rf_2a4m1_mt7601u_hdr_len(const uint8_t *d)
{
	uint16_t fc = (uint16_t)(d[0] | ((uint16_t)d[1] << 8));
	uint16_t type = (uint16_t)((fc >> 2) & 0x3);
	uint16_t sub  = (uint16_t)((fc >> 4) & 0xf);
	uint16_t hl;

	/* Must EQUAL ieee80211_hdrlen(), net/wireless/util.c:430-473, for every type. */
	if (type == 3)
		return 4;                                   /* ieee80211_is_ext(): the TYPE, not a subtype */
	if (type == 0)
		return (fc & 0x8000) ? 28 : 24;             /* management, + IEEE80211_HT_CTL_LEN */
	if (type == 1)
		return ((sub & 0xe) == 0xc) ? 10 : 16;      /* CTS and ACK are 10, all others 16 */
	hl = ((fc & 0x0300) == 0x0300) ? 30 : 24;           /* ieee80211_has_a4() */
	if (sub & 0x8) {                                    /* ieee80211_is_data_qos() */
		hl = (uint16_t)(hl + 2);                    /*   + IEEE80211_QOS_CTL_LEN */
		if (fc & 0x8000)                            /*   + IEEE80211_HT_CTL_LEN  */
			hl = (uint16_t)(hl + 4);
	}
	return hl;
}

static void rf_2a4m1_mt7601u_slide2(uint8_t *d, uint16_t hl)
{
	uint16_t i = hl;

	while (i-- > 0)
		d[i + 2] = d[i];
}

int rf_2a4m1_mt7601u_remove_hdr_pad(uint32_t rf_2a4m1_rxinfo, uint8_t *data, uint16_t len,
                           int rule, uint8_t **out_data, uint16_t *out_len)
{
	uint16_t hl;
	uint8_t p0, p1;

	if (!data || !out_data || !out_len)
		return MT7601U_PAD_ERR;
	*out_data = data;
	*out_len  = len;

	/* The flag is the ONLY thing that can start this: an unpadded frame never needs a
	 * strip, and nothing in the descriptor says "padded" besides L2PAD. */
	if (!(rf_2a4m1_rxinfo & MT_RXINFO_L2PAD))
		return MT7601U_PAD_NONE;

	hl = rf_2a4m1_mt7601u_hdr_len(data);
	if (!hl || len < (uint16_t)(hl + 2u + 8u))
		return MT7601U_PAD_REFUSE_SHORT;   /* no valid header, or no room for a pad and an
		                                      * LLC/SNAP: upstream drops these too */

	/* THE AUTHORITY FOR THIS RULE, read this session -- and it is NOT what an earlier draft of
	 * this comment claimed. Upstream's own driver for this chip,
	 * drivers/net/wireless/mediatek/mt7601u/dma.c:43-49, strips on the flag ALONE, for ANY
	 * header width:
	 *     hdr_len = ieee80211_get_hdrlen_from_buf(data, true_len);
	 *     if (!hdr_len) goto bad_frame;
	 *     if (rxwi->rxinfo & cpu_to_le32(MT_RXINFO_L2PAD)) {
	 *             skb_put_data(skb, data, hdr_len); data += hdr_len + 2; ...
	 * The descriptor, not the header, is what says whether the MAC padded. A first cut of this
	 * function refused unless hdrlen == 26, attributing that gate to "mainline mt76"; that
	 * attribution was wrong -- mt76x02's helper takes pad_len from its caller
	 * (mt76x02_mac.c:831 -> mt76x02_util.c:595-606, `if (!len) return;`), and mt7601u never
	 * consults a width at all. Refusing where the chip says it padded leaves 2 pad octets in
	 * front of the payload and drops the frame: a NEW defect wearing a guard's clothes, and the
	 * boot's census put 52 frames in exactly that bucket.
	 *
	 * So the strip follows the flag, as upstream does. What the header width and the pad octets
	 * buy us is CLASSIFICATION, not veto: an already-4-aligned header carrying the flag, and a
	 * header whose pad octets are not the documented zeros, are stripped AND reported -- counted
	 * per case and dumped -- because "the descriptor and the buffer disagree" is a fact about the
	 * firmware, not ours to overrule. */
	if (rule == MT7601U_PAD_RULE_TRUST) {
		/* The pre-IT-249 rule: strip on the flag with no classification at all. Kept as the
		 * negative control that makes the host gate two-sided; the kernel never selects it. */
		rf_2a4m1_mt7601u_slide2(data, hl);
		*out_data = data + 2;
		return MT7601U_PAD_REMOVED;
	}

	/* Read the pad octets BEFORE the slide: after it, data[hl] holds the top of the slid header,
	 * not the pad — measured, not inferred: with the inspection after the slide every flagged
	 * QoS frame classified as a clean REMOVED, because the QoS Control field it had just copied
	 * into that slot is zero, and odd_nozero could never fire. */
	p0 = data[hl];
	p1 = data[hl + 1];

	/* The slide lives here, in the unit that owns the geometry, and nowhere else: the defect this
	 * function replaced was two places having to agree about where the body starts. */
	rf_2a4m1_mt7601u_slide2(data, hl);
	*out_data = data + 2;   /* length unchanged: the pad is in the BUFFER, not in MPDU_LEN */
	if ((hl & 3u) == 0u)
		return MT7601U_PAD_REMOVED_ALIGN;   /* 4-aligned already, yet the chip flagged a pad */
	if (!(p0 == 0x00 && p1 == 0x00))
		return MT7601U_PAD_REMOVED_NOZERO;  /* pad octets are not the documented zeros */
	return MT7601U_PAD_REMOVED;
}

int rf_2a4m1_mt7601u_rx_strip_hdr_pad(uint32_t rf_2a4m1_rxinfo, uint8_t *data, uint16_t len,
                             uint8_t **out_data, uint16_t *out_len)
{
	return rf_2a4m1_mt7601u_remove_hdr_pad(rf_2a4m1_rxinfo, data, len, MT7601U_PAD_RULE_VERIFY,
	                              out_data, out_len);
}

bool rf_2a4m1_mt7601u_pad_stripped(int verdict)      { return verdict == MT7601U_PAD_REMOVED ||
                                                verdict == MT7601U_PAD_REMOVED_ALIGN ||
                                                verdict == MT7601U_PAD_REMOVED_NOZERO; }

bool rf_2a4m1_mt7601u_pad_odd_align(int verdict)     { return verdict == MT7601U_PAD_REMOVED_ALIGN; }

bool rf_2a4m1_mt7601u_pad_odd_nozero(int verdict)    { return verdict == MT7601U_PAD_REMOVED_NOZERO; }

bool rf_2a4m1_mt7601u_pad_refuse_short(int verdict)  { return verdict == MT7601U_PAD_REFUSE_SHORT; }

static inline uint32_t rf_2a4m1_round_up4(uint32_t x) { return (x + 3u) & ~3u; }

int rf_2a4m1_mt7601u_usb_tx_wrap(uint8_t *out, uint16_t out_cap,
                        const uint8_t *txwi, uint16_t txwi_len,
                        const uint8_t *payload, uint16_t payload_len,
                        uint8_t qsel, bool wiv, uint16_t *out_len)
{
	if (!out || !txwi || (!payload && payload_len))
		return RF_2A4M1_S8021X_ERR_INVAL;

	uint32_t body   = (uint32_t)txwi_len + payload_len;   /* skb->len at info-compute */
	uint32_t padded = rf_2a4m1_round_up4(body);                    /* == TXINFO.LEN field       */
	uint32_t total  = MT_DMA_HDR_LEN + padded + MT_DMA_FCE_LEN;
	if (padded > MT_TXD_INFO_LEN_MASK)                    /* 16-bit LEN field           */
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (total > out_cap)
		return RF_2A4M1_S8021X_ERR_INVAL;

	uint32_t rf_2a4m1_info = MT_TXD_PKT_INFO_80211
	              | (padded & MT_TXD_INFO_LEN_MASK)
	              | ((uint32_t)(qsel & 0x3u) << MT_TXD_PKT_INFO_QSEL_SHIFT)
	              | ((uint32_t)MT_MSG_PORT_WLAN    << MT_TXD_INFO_DPORT_SHIFT)
	              | ((uint32_t)MT_INFO_TYPE_PACKET << MT_TXD_INFO_TYPE_SHIFT);
	if (wiv)
		rf_2a4m1_info |= MT_TXD_PKT_INFO_WIV;

	memset(out, 0, total);                                /* align pad + trailing zero  */
	rf_2a4m1_put_le32(out, rf_2a4m1_info);
	memcpy(out + MT_DMA_HDR_LEN, txwi, txwi_len);
	if (payload_len)
		memcpy(out + MT_DMA_HDR_LEN + txwi_len, payload, payload_len);
	if (out_len)
		*out_len = (uint16_t)total;
	return RF_2A4M1_S8021X_OK;
}

int rf_2a4m1_mt7601u_usb_rx_wrap(uint8_t *out, uint16_t out_cap,
                        const uint8_t *rxwi, uint16_t rxwi_len,
                        const uint8_t *payload, uint16_t payload_len,
                        uint16_t *out_len)
{
	if (!out || !rxwi || (!payload && payload_len))
		return RF_2A4M1_S8021X_ERR_INVAL;

	uint32_t dma_len = rf_2a4m1_round_up4((uint32_t)rxwi_len + payload_len);  /* RX DMA 4-pad */
	uint32_t total   = MT_DMA_HDRS + dma_len;                        /* front(4)+dma+fce(4) */
	if (dma_len > MT_RXD_INFO_LEN_MASK)                             /* 14-bit LEN field */
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (total > out_cap)
		return RF_2A4M1_S8021X_ERR_INVAL;

	uint32_t rxd = MT_RXD_PKT_INFO_80211 | (dma_len & MT_RXD_INFO_LEN_MASK);
	memset(out, 0, total);                                          /* payload pad + FCE */
	rf_2a4m1_put_le32(out, rxd);
	memcpy(out + MT_DMA_HDR_LEN, rxwi, rxwi_len);
	if (payload_len)
		memcpy(out + MT_DMA_HDR_LEN + rxwi_len, payload, payload_len);
	if (out_len)
		*out_len = (uint16_t)total;
	return RF_2A4M1_S8021X_OK;
}

int rf_2a4m1_mt7601u_usb_rx_unwrap(const uint8_t *in, uint16_t in_len,
                          const uint8_t **rxwi, uint16_t *rxwi_len,
                          const uint8_t **payload, uint16_t *payload_len)
{
	if (!in)
		return RF_2A4M1_S8021X_ERR_INVAL;

	/* min_seg_len = MT_DMA_HDR_LEN + MT_RX_INFO_LEN + sizeof(rxwi) + MT_FCE_INFO_LEN
	 * = 4 + 4 + 28 + 4 = 40 (dma.c). Both data_len and dma_len must be >= it. */
	uint32_t min_seg = MT_DMA_HDRS + MT7601U_RXWI_SIZE + MT_DMA_FCE_LEN;   /* 8+28+4=40 */
	if (in_len < min_seg)
		return RF_2A4M1_S8021X_ERR_INVAL;

	uint16_t dma_len = rf_2a4m1_get_le16(in);
	if (dma_len == 0 ||
	    (uint32_t)dma_len + MT_DMA_HDRS > in_len ||   /* dma_len + 8 > data_len */
	    (dma_len & 0x3u) ||                           /* not 4-aligned          */
	    dma_len < min_seg)                            /* below the guard floor  */
		return RF_2A4M1_S8021X_ERR_INVAL;

	if (rxwi)        *rxwi        = in + MT_DMA_HDR_LEN;
	if (rxwi_len)    *rxwi_len    = MT7601U_RXWI_SIZE;
	if (payload)     *payload     = in + MT_DMA_HDR_LEN + MT7601U_RXWI_SIZE;
	if (payload_len) *payload_len = (uint16_t)(dma_len - MT7601U_RXWI_SIZE);
	return RF_2A4M1_S8021X_OK;
}

int rf_2a4m1_mt7601u_hal_rx_submit(struct mt7601u_hal *mh, const uint8_t *rxwi, uint16_t rxwi_len,
                          const uint8_t *frame, uint16_t frame_len)
{
	struct rf_2a4m1_rxinfo rx;
	int rc;
	if (!mh)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rc = rf_2a4m1_mt7601u_parse_rxwi(rxwi, rxwi_len, frame, frame_len, &rx);
	if (rc != RF_2A4M1_S8021X_OK)
		return rc;
	rf_2a4m1_hal_deliver_rx(&mh->rf_2a4m1_hal, &rx);
	return RF_2A4M1_S8021X_OK;
}

int rf_2a4m1_mt7601u_parse_tx_status(uint32_t fifo, struct rf_2a4m1_hal_tx_status *out)
{
	if (!out)
		return RF_2A4M1_S8021X_ERR_INVAL;

	memset(out, 0, sizeof *out);
	out->valid  = (fifo & MT_TXS_FIFO_VALID) != 0;
	out->cookie = (uint8_t)((fifo & MT_TXS_FIFO_PID_MASK) >> MT_TXS_FIFO_PID_SHIFT);
	out->wcid   = (uint8_t)((fifo & MT_TXS_FIFO_WCID_MASK) >> MT_TXS_FIFO_WCID_SHIFT);
	out->ampdu  = (fifo & MT_TXS_FIFO_AGGR) != 0;

	/* ack/no-ack/fail: mt76_mac_fill_tx_status() sets NO_ACK when !ack_req, else STAT_ACK on
	 * success. So acked = ack was required AND received; failed = required but not received. */
	bool ack_req = (fifo & MT_TXS_FIFO_ACKREQ) != 0;
	bool success = (fifo & MT_TXS_FIFO_SUCCESS) != 0;
	out->no_ack  = !ack_req;
	out->acked   = ack_req && success;
	out->failed  = ack_req && !success;

	/* The upper 16 bits are a rate word laid out exactly like the TXWI/RXWI rate_ctl
	 * (regs.h note + mt76_mac_process_tx_rate) — decode with the shared MT_RATE_* masks. */
	uint16_t rate = (uint16_t)((fifo & MT_TXS_FIFO_RATE_MASK) >> MT_TXS_FIFO_RATE_SHIFT);
	uint8_t phy   = (uint8_t)((rate & MT_RATE_PHY_MASK) >> MT_RATE_PHY_SHIFT);
	out->mcs      = (uint16_t)(rate & MT_RATE_MCS_MASK);
	out->bw_mhz   = (rate & MT_RATE_BW_40) ? 40 : 20;
	out->short_gi = (rate & MT_RATE_SGI) != 0;
	out->stbc     = (rate & MT_RATE_STBC_MASK) != 0;
	switch (phy) {
	case MT_PHY_TYPE_CCK:   out->phy_mode = RF_2A4M1_HAL_PHY_CCK;  out->gen = RF_2A4M1_HAL_GEN_LEGACY; break;
	case MT_PHY_TYPE_OFDM:  out->phy_mode = RF_2A4M1_HAL_PHY_OFDM; out->gen = RF_2A4M1_HAL_GEN_LEGACY; break;
	case MT_PHY_TYPE_HT:
	case MT_PHY_TYPE_HT_GF:
	default:                out->phy_mode = RF_2A4M1_HAL_PHY_HT;   out->gen = RF_2A4M1_HAL_GEN_HT;     break;
	}
	out->n_ss = 1;                        /* 1T1R silicon */

	/* Retry derivation (mt7601u_tx_pktid_dec): the MT7601U has no hardware retry field it
	 * uses (the EXT retry register is left unread) — instead the pktid encodes the REQUESTED
	 * rate (rate+1, +8 for a probe; MCS0/MCS7-probe share pktid 9), so retries = requested -
	 * effective. This is the chip's ONLY rate-fallback signal at the descriptor layer; a
	 * per-rate-stage ladder (hal_tx_status.stage[]) is not reported here, so n_stages stays 0
	 * and the rate controller reconstructs the intermediate stages from its submitted rates. */
	if (out->cookie) {                    /* pktid 0 disables status reporting */
		int req = (int)out->cookie - 1;
		uint8_t eff = (uint8_t)(out->mcs & 0x7);
		if (req > 7) {
			out->is_probe = true;
			req -= 8;
			if (req == 0 && eff)          /* MCS0 vs MCS7 share pktid 9 */
				req = 7;
		}
		int retry = req - (int)eff;
		out->retries = retry > 0 ? (uint8_t)retry : 0;
	}
	return RF_2A4M1_S8021X_OK;
}

int rf_2a4m1_mt7601u_hal_tx_status(struct mt7601u_hal *mh, uint32_t fifo)
{
	struct rf_2a4m1_hal_tx_status ts;
	int rc;
	if (!mh)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rc = rf_2a4m1_mt7601u_parse_tx_status(fifo, &ts);
	if (rc != RF_2A4M1_S8021X_OK)
		return rc;
	rf_2a4m1_hal_deliver_tx_status(&mh->rf_2a4m1_hal, &ts);
	return RF_2A4M1_S8021X_OK;
}

int rf_2a4m1_mt7601u_hal_rx_bulk_in(struct mt7601u_hal *mh, const uint8_t *buf, uint16_t len)
{
	const uint8_t *rxwi, *payload;
	uint16_t rxwi_len, payload_len;
	int rc;
	if (!mh)
		return RF_2A4M1_S8021X_ERR_INVAL;

	rc = rf_2a4m1_mt7601u_usb_rx_unwrap(buf, len, &rxwi, &rxwi_len, &payload, &payload_len);
	if (rc != RF_2A4M1_S8021X_OK)
		return rc;

	/* dma_len is 4-aligned (RX DMA pad), so `payload_len` is the padded span. The true
	 * 802.11 length lives in the RXWI MPDU_LEN field (mt76_mac_process_rx derives true_len
	 * from the descriptor, not the DMA length); clamp the span to it. */
	uint32_t ctl = rf_2a4m1_get_le32(rxwi + MT_RXWI_OFF_CTL);
	uint16_t mpdu_len = (uint16_t)((ctl & MT_RXWI_CTL_MPDU_LEN_MASK) >> MT_RXWI_CTL_MPDU_LEN_SHIFT);
	uint16_t frame_len = mpdu_len < payload_len ? mpdu_len : payload_len;
	return rf_2a4m1_mt7601u_hal_rx_submit(mh, rxwi, rxwi_len, payload, frame_len);
}

