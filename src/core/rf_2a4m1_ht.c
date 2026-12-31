// SPDX-License-Identifier: GPL-2.0
//
// rf-2a4m1 -- GPL Wi-Fi driver for MediaTek MT7601U USB silicon.
// Wi-Fi 4 / 802.11n HT (capability IEs + Block-Ack)
//
// Copyright (c) GenBasic.
// Licensed under the GNU General Public License, version 2.
//
// This file is machine-generated. Do not hand-edit.


#include "rf_2a4m1_core.h"

/* file-scope constants + helper types */
#define RF_2A4M1_HTC_CAP_INFO   0
#define RF_2A4M1_HTC_AMPDU      2
#define RF_2A4M1_HTC_MCS_SET    3
#define RF_2A4M1_HTC_EXT_CAP    19
#define RF_2A4M1_HTC_TXBF       21
#define RF_2A4M1_HTC_ASEL       25
#define RF_2A4M1_HTO_PRIMARY    0
#define RF_2A4M1_HTO_INFO       1
#define RF_2A4M1_HTO_BASIC_MCS  6

/* file-local forward declarations */
static void rf_2a4m1_reorder_advance_one(struct rf_2a4m1_reorder_buf *rb);
static void rf_2a4m1_reorder_release_front(struct rf_2a4m1_reorder_buf *rb);

void rf_2a4m1_amsdu_build_init(struct rf_2a4m1_amsdu_builder *b, uint8_t *buf, size_t cap, size_t max_len)
{
	b->buf     = buf;
	b->cap     = cap;
	b->pos     = 0;
	b->max_len = max_len;
	b->count   = 0;
}

bool rf_2a4m1_amsdu_build_add(struct rf_2a4m1_amsdu_builder *b, const rf_2a4m1_mac_addr *da, const rf_2a4m1_mac_addr *sa,
                     const uint8_t *msdu, uint16_t msdu_len)
{
	if (!b || !b->buf || !da || !sa || (!msdu && msdu_len))
		return false;

	/* Pad the PREVIOUS subframe up to a 4-octet boundary before starting a new one. */
	size_t pad = 0;
	if (b->count > 0 && (b->pos & 0x3))
		pad = 4 - (b->pos & 0x3);

	size_t need = pad + RF_2A4M1_AMSDU_SUBFRAME_HDR_LEN + msdu_len;
	if (b->pos + need > b->cap || b->pos + need > b->max_len)
		return false;                       /* would overflow -> write nothing */

	for (size_t i = 0; i < pad; i++)
		b->buf[b->pos++] = 0x00;

	uint8_t *h = b->buf + b->pos;
	memcpy(h + 0, da->a, RF_2A4M1_ETH_ALEN);
	memcpy(h + 6, sa->a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_put_be16(h + 12, msdu_len);
	b->pos += RF_2A4M1_AMSDU_SUBFRAME_HDR_LEN;
	if (msdu_len) {
		memcpy(b->buf + b->pos, msdu, msdu_len);
		b->pos += msdu_len;
	}
	b->count++;
	return true;
}

bool rf_2a4m1_amsdu_read_next(struct rf_2a4m1_amsdu_reader *r, rf_2a4m1_mac_addr *da, rf_2a4m1_mac_addr *sa,
                     const uint8_t **msdu, uint16_t *msdu_len)
{
	if (!r)
		return false;
	/* A subframe needs at least the 14-octet header. */
	if (r->pos + RF_2A4M1_AMSDU_SUBFRAME_HDR_LEN > r->len)
		return false;

	const uint8_t *h = r->buf + r->pos;
	/* CVE-2020-24588 (FragAttacks): reject subframe whose DA matches RFC1042
	 * (AA AA 03 00 00 00) or bridge-tunnel (AA AA 03 00 00 F8) LLC/SNAP. */
	if (h[0] == 0xaa && h[1] == 0xaa && h[2] == 0x03 &&
	    h[3] == 0x00 && h[4] == 0x00 && (h[5] == 0x00 || h[5] == 0xf8))
		return false;

	uint16_t len = rf_2a4m1_get_be16(h + 12);
	if (r->pos + RF_2A4M1_AMSDU_SUBFRAME_HDR_LEN + (size_t)len > r->len)
		return false;                       /* declared length overruns -> stop, no over-read */

	if (da)       memcpy(da->a, h + 0, RF_2A4M1_ETH_ALEN);
	if (sa)       memcpy(sa->a, h + 6, RF_2A4M1_ETH_ALEN);
	if (msdu)     *msdu     = h + RF_2A4M1_AMSDU_SUBFRAME_HDR_LEN;
	if (msdu_len) *msdu_len = len;

	r->pos += RF_2A4M1_AMSDU_SUBFRAME_HDR_LEN + len;

	/* Skip inter-subframe padding to the next 4-octet boundary — but only if more bytes
	 * remain (the last subframe carries none). A pad run that itself overruns is treated
	 * as clean end-of-buffer. */
	if (r->pos < r->len && (r->pos & 0x3)) {
		size_t pad = 4 - (r->pos & 0x3);
		r->pos = (r->pos + pad <= r->len) ? r->pos + pad : r->len;
	}
	return true;
}

size_t rf_2a4m1_ba_build_addba_req(uint8_t *out, size_t cap, uint8_t dialog_token, uint8_t tid,
                          bool amsdu, bool immediate, uint16_t buf_size,
                          uint16_t timeout, uint16_t ssn)
{
	if (!out || cap < 9)
		return 0;
	uint16_t param = 0;
	if (amsdu)     param |= BA_PARAM_AMSDU;
	if (immediate) param |= BA_PARAM_POLICY_IMMEDIATE;
	param |= (uint16_t)((tid << BA_PARAM_TID_SHIFT) & BA_PARAM_TID_MASK);
	param |= (uint16_t)((buf_size << BA_PARAM_BUFSIZE_SHIFT) & BA_PARAM_BUFSIZE_MASK);
	out[0] = WLAN_ACTION_BLOCK_ACK;
	out[1] = WLAN_BA_ACTION_ADDBA_REQ;
	out[2] = dialog_token;
	rf_2a4m1_put_le16(out + 3, param);
	rf_2a4m1_put_le16(out + 5, timeout);
	/* Block Ack Starting Sequence Control: Fragment(4b)=0 || SSN(12b) << 4. */
	rf_2a4m1_put_le16(out + 7, (uint16_t)((ssn & 0x0fff) << 4));
	return 9;
}

bool rf_2a4m1_ba_parse_addba_req(const uint8_t *body, size_t len, uint8_t *dialog_token,
                        uint8_t *tid, bool *amsdu, bool *immediate, uint16_t *buf_size,
                        uint16_t *timeout, uint16_t *ssn)
{
	if (!body || len < 9 ||
	    body[0] != WLAN_ACTION_BLOCK_ACK || body[1] != WLAN_BA_ACTION_ADDBA_REQ)
		return false;
	uint16_t param = rf_2a4m1_get_le16(body + 3);
	if (dialog_token) *dialog_token = body[2];
	if (amsdu)        *amsdu     = (param & BA_PARAM_AMSDU) != 0;
	if (immediate)    *immediate = (param & BA_PARAM_POLICY_IMMEDIATE) != 0;
	if (tid)          *tid       = (uint8_t)((param & BA_PARAM_TID_MASK) >> BA_PARAM_TID_SHIFT);
	if (buf_size)     *buf_size  = (uint16_t)((param & BA_PARAM_BUFSIZE_MASK) >> BA_PARAM_BUFSIZE_SHIFT);
	if (timeout)      *timeout   = rf_2a4m1_get_le16(body + 5);
	if (ssn)          *ssn       = (uint16_t)((rf_2a4m1_get_le16(body + 7) >> 4) & 0x0fff);
	return true;
}

size_t rf_2a4m1_ba_build_addba_rsp(uint8_t *out, size_t cap, uint8_t dialog_token, uint16_t status,
                          uint8_t tid, bool amsdu, bool immediate, uint16_t buf_size,
                          uint16_t timeout)
{
	if (!out || cap < 9)
		return 0;
	uint16_t param = 0;
	if (amsdu)     param |= BA_PARAM_AMSDU;
	if (immediate) param |= BA_PARAM_POLICY_IMMEDIATE;
	param |= (uint16_t)((tid << BA_PARAM_TID_SHIFT) & BA_PARAM_TID_MASK);
	param |= (uint16_t)((buf_size << BA_PARAM_BUFSIZE_SHIFT) & BA_PARAM_BUFSIZE_MASK);
	out[0] = WLAN_ACTION_BLOCK_ACK;
	out[1] = WLAN_BA_ACTION_ADDBA_RSP;
	out[2] = dialog_token;
	rf_2a4m1_put_le16(out + 3, status);
	rf_2a4m1_put_le16(out + 5, param);
	rf_2a4m1_put_le16(out + 7, timeout);
	return 9;
}

bool rf_2a4m1_ba_parse_addba_rsp(const uint8_t *body, size_t len, uint8_t *dialog_token,
                        uint16_t *status, uint8_t *tid, bool *amsdu, bool *immediate,
                        uint16_t *buf_size, uint16_t *timeout)
{
	if (!body || len < 9 ||
	    body[0] != WLAN_ACTION_BLOCK_ACK || body[1] != WLAN_BA_ACTION_ADDBA_RSP)
		return false;
	uint16_t param = rf_2a4m1_get_le16(body + 5);
	if (dialog_token) *dialog_token = body[2];
	if (status)       *status    = rf_2a4m1_get_le16(body + 3);
	if (amsdu)        *amsdu     = (param & BA_PARAM_AMSDU) != 0;
	if (immediate)    *immediate = (param & BA_PARAM_POLICY_IMMEDIATE) != 0;
	if (tid)          *tid       = (uint8_t)((param & BA_PARAM_TID_MASK) >> BA_PARAM_TID_SHIFT);
	if (buf_size)     *buf_size  = (uint16_t)((param & BA_PARAM_BUFSIZE_MASK) >> BA_PARAM_BUFSIZE_SHIFT);
	if (timeout)      *timeout   = rf_2a4m1_get_le16(body + 7);
	return true;
}

bool rf_2a4m1_ba_parse_delba(const uint8_t *body, size_t len, uint8_t *tid, bool *initiator,
                    uint16_t *reason)
{
	if (!body || len < 6 ||
	    body[0] != WLAN_ACTION_BLOCK_ACK || body[1] != WLAN_BA_ACTION_DELBA)
		return false;
	uint16_t param = rf_2a4m1_get_le16(body + 2);
	if (tid)       *tid       = (uint8_t)((param & DELBA_PARAM_TID_MASK) >> DELBA_PARAM_TID_SHIFT);
	if (initiator) *initiator = (param & DELBA_PARAM_INITIATOR) != 0;
	if (reason)    *reason    = rf_2a4m1_get_le16(body + 4);
	return true;
}

size_t rf_2a4m1_ba_originator_addba(struct rf_2a4m1_ba_agreement *a, uint8_t *out, size_t cap,
                           uint8_t dialog_token, uint8_t tid, bool amsdu, bool immediate,
                           uint16_t buf_size, uint16_t timeout, uint16_t ssn)
{
	if (!a)
		return 0;
	size_t n = rf_2a4m1_ba_build_addba_req(out, cap, dialog_token, tid, amsdu, immediate,
	                              buf_size, timeout, ssn);
	if (!n)
		return 0;
	a->state        = RF_2A4M1_BA_PENDING;
	a->tid          = tid;
	a->dialog_token = dialog_token;
	a->amsdu        = amsdu;
	a->immediate    = immediate;
	a->buf_size     = buf_size;
	a->timeout      = timeout;
	a->ssn          = (uint16_t)(ssn & 0x0fff);
	return n;
}

rf_2a4m1_s8021x_status rf_2a4m1_ba_originator_on_addba_rsp(struct rf_2a4m1_ba_agreement *a, const uint8_t *body,
                                         size_t len)
{
	if (!a)
		return RF_2A4M1_S8021X_ERR_INVAL;
	uint8_t  dtok, tid;
	uint16_t status, buf_size, timeout;
	bool     amsdu, immediate;
	if (!rf_2a4m1_ba_parse_addba_rsp(body, len, &dtok, &status, &tid, &amsdu, &immediate,
	                        &buf_size, &timeout))
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (a->state != RF_2A4M1_BA_PENDING || dtok != a->dialog_token || tid != a->tid)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (status != 0) {                      /* peer declined the agreement */
		a->state = RF_2A4M1_BA_IDLE;
		return RF_2A4M1_S8021X_ERR_REJECTED;
	}
	/* Adopt the responder's negotiated-down parameters. */
	a->amsdu     = amsdu;
	a->immediate = immediate;
	if (buf_size) {                         /* responder may shrink the window */
		/* buf_size is a 10-bit WIRE field (0..1023) and BA_MAX_WIN is 64, or 512 under
		 * CONFIG_EHT — so a peer can answer with a window larger than the reorder buffer can
		 * ever hold. ba_reorder_init clamps its own argument, which is why this is latent
		 * rather than live; but the clamp belongs at BOTH points where a wire window enters
		 * state, not only at the one that happens to index an array today. This is the exact
		 * wire-bufsz-vs-array shape, one call away from being reachable. */
		if (buf_size > BA_MAX_WIN)
			buf_size = BA_MAX_WIN;
		a->buf_size = buf_size;
	}
	a->timeout   = timeout;
	a->state     = RF_2A4M1_BA_ESTABLISHED;
	return RF_2A4M1_S8021X_OK;
}

void rf_2a4m1_ba_reorder_init(struct rf_2a4m1_reorder_buf *rb, uint16_t ssn, uint16_t win_size,
                     void (*deliver)(void *ctx, uint16_t sn), void *ctx)
{
	if (!rb)
		return;
	if (win_size == 0)          win_size = 1;
	if (win_size > BA_MAX_WIN)  win_size = BA_MAX_WIN;
	rb->win_start = (uint16_t)(ssn & 0x0fff);
	rb->win_size  = win_size;
	rb->hole_since_ms      = 0u;
	rb->reorder_timeout_ms = BA_REORDER_TIMEOUT_MS;
	rb->hole_armed         = false;
	rb->deliver   = deliver;
	rb->ctx       = ctx;
	for (uint16_t i = 0; i < BA_MAX_WIN; i++) {
		rb->present[i] = false;
		rb->sn[i]      = 0;
	}
}

static void rf_2a4m1_reorder_advance_one(struct rf_2a4m1_reorder_buf *rb)
{
	for (uint16_t i = 0; i + 1 < rb->win_size; i++) {
		rb->present[i] = rb->present[i + 1];
		rb->sn[i]      = rb->sn[i + 1];
	}
	rb->present[rb->win_size - 1] = false;
	rb->sn[rb->win_size - 1]      = 0;
	rb->win_start = (uint16_t)((rb->win_start + 1) & 0x0fff);
}

static void rf_2a4m1_reorder_release_front(struct rf_2a4m1_reorder_buf *rb)
{
	while (rb->present[0]) {
		if (rb->deliver)
			rb->deliver(rb->ctx, rb->win_start);
		rf_2a4m1_reorder_advance_one(rb);
	}
}

uint16_t rf_2a4m1_ba_seq_sub(uint16_t a, uint16_t b) { return (uint16_t)((a - b) & 0xfff); }

bool rf_2a4m1_ba_seq_before(uint16_t a, uint16_t b)
{
	uint16_t d = rf_2a4m1_ba_seq_sub(b, a);

	return d != 0 && d < (SEQ_MOD / 2);
}

rf_2a4m1_s8021x_status rf_2a4m1_ba_reorder_rx(struct rf_2a4m1_reorder_buf *rb, uint16_t sn)
{
	if (!rb)
		return RF_2A4M1_S8021X_ERR_INVAL;
	sn = (uint16_t)(sn & 0x0fff);

	/* Below the window (already delivered or too old): discard. */
	if (rf_2a4m1_ba_seq_before(sn, rb->win_start))
		return RF_2A4M1_S8021X_ERR_REJECTED;

	uint16_t off = rf_2a4m1_ba_seq_sub(sn, rb->win_start);  /* 0-based distance ahead of WinStartB */

	if (off < rb->win_size) {
		/* Inside the window: buffer it (or drop a duplicate). */
		if (rb->present[off])
			return RF_2A4M1_S8021X_ERR_REJECTED;         /* duplicate */
		rb->present[off] = true;
		rb->sn[off]      = sn;
		rf_2a4m1_reorder_release_front(rb);
		return RF_2A4M1_S8021X_OK;
	}

	/* Ahead of the window: advance so that `sn` becomes the new WinEndB, forcing out
	 * (delivering in order, skipping gaps) every MPDU that falls below the new WinStartB. */
	uint16_t advance = (uint16_t)(off - rb->win_size + 1);
	if (advance >= rb->win_size) {
		/* The advance passes the ENTIRE window, so every slot is delivered-or-dropped and the
		 * buffer ends empty. The incremental walk below would then spend (advance - win_size)
		 * further iterations shuffling an already-empty buffer — and `off` can be up to 2048,
		 * so one forged sequence number costs ~2048 * win_size slot moves. Do it directly in
		 * O(win_size). This is a pure cost fix: the delivered SNs, their order, and the
		 * resulting win_start are identical, because win_start + advance == sn - win_size + 1. */
		for (uint16_t i = 0; i < rb->win_size; i++) {
			if (rb->present[i] && rb->deliver)
				rb->deliver(rb->ctx, (uint16_t)((rb->win_start + i) & 0x0fff));
			rb->present[i] = false;
			rb->sn[i]      = 0;
		}
		rb->win_start = (uint16_t)((sn - rb->win_size + 1) & 0x0fff);
	} else {
		for (uint16_t i = 0; i < advance; i++) {
			if (rb->present[0] && rb->deliver)
				rb->deliver(rb->ctx, rb->win_start);
			rf_2a4m1_reorder_advance_one(rb);
		}
	}
	/* `sn` now sits at the top slot (win_size - 1). */
	rb->present[rb->win_size - 1] = true;
	rb->sn[rb->win_size - 1]      = sn;
	rf_2a4m1_reorder_release_front(rb);
	return RF_2A4M1_S8021X_OK;
}

void rf_2a4m1_ba_reorder_release_hole(struct rf_2a4m1_reorder_buf *rb)
{
	if (!rb)
		return;
	/* The MPDU at WinStartB is declared lost: step PAST it (one SN) and release
	 * whatever is now consecutive. This is mac80211's reorder-timeout release
	 * (ieee80211_release_reorder_timeout), and it is NOT ba_reorder_flush: flush
	 * moves WinStartB forward by a WHOLE window, which — used as a hole timeout —
	 * throws WinStartB ahead of the peer's live sequence numbers, after which every
	 * real MPDU is "below the window" and is rejected as a duplicate. Measured on
	 * rejected against 611 delivered, and an 86.6 % ICMP-flood loss. */
	rf_2a4m1_reorder_advance_one(rb);
	rf_2a4m1_reorder_release_front(rb);
}

void rf_2a4m1_ba_reorder_flush(struct rf_2a4m1_reorder_buf *rb)
{
	if (!rb)
		return;
	for (uint16_t i = 0; i < rb->win_size; i++) {
		if (rb->present[i] && rb->deliver)
			rb->deliver(rb->ctx, (uint16_t)((rb->win_start + i) & 0x0fff));
	}
	for (uint16_t i = 0; i < BA_MAX_WIN; i++) {
		rb->present[i] = false;
		rb->sn[i]      = 0;
	}
	/* WinStartB moves past everything flushed. */
	rb->win_start  = (uint16_t)((rb->win_start + rb->win_size) & 0x0fff);
	rb->hole_armed = false;
	rb->hole_since_ms = 0u;
}

uint16_t rf_2a4m1_ba_reorder_pending(const struct rf_2a4m1_reorder_buf *rb)
{
	uint16_t n = 0;
	if (!rb)
		return 0;
	for (uint16_t i = 0; i < rb->win_size; i++)
		if (rb->present[i])
			n++;
	return n;
}

uint32_t rf_2a4m1_ba_reorder_poll(struct rf_2a4m1_reorder_buf *rb, uint64_t now_ms)
{
	uint32_t timeout_ms;
	if (!rb || !rb->hole_armed)
		return 0u;
	if (rf_2a4m1_ba_reorder_pending(rb) == 0u) {
		rb->hole_armed = false;
		rb->hole_since_ms = 0u;
		return 0u;
	}
	timeout_ms = rb->reorder_timeout_ms ? rb->reorder_timeout_ms : BA_REORDER_TIMEOUT_MS;
	if (now_ms < rb->hole_since_ms || (now_ms - rb->hole_since_ms) < (uint64_t)timeout_ms)
		return 0u;
	rf_2a4m1_ba_reorder_release_hole(rb);
	if (rf_2a4m1_ba_reorder_pending(rb) > 0u) {
		/* Re-anchor for the next hole behind this one rather than flushing all. */
		rb->hole_since_ms = now_ms;
		rb->hole_armed = true;
	} else {
		rb->hole_armed = false;
		rb->hole_since_ms = 0u;
	}
	return 1u;
}

int rf_2a4m1_ba_reorder_next_deadline_ms(const struct rf_2a4m1_reorder_buf *rb, uint64_t *out_ms)
{
	uint32_t timeout_ms;
	if (!rb || !rb->hole_armed || rf_2a4m1_ba_reorder_pending(rb) == 0u)
		return 0;
	timeout_ms = rb->reorder_timeout_ms ? rb->reorder_timeout_ms : BA_REORDER_TIMEOUT_MS;
	if (out_ms)
		*out_ms = rb->hole_since_ms + (uint64_t)timeout_ms;
	return 1;
}

size_t rf_2a4m1_ht_cap_build(uint8_t *out, size_t cap, const struct rf_2a4m1_ht_cap *c)
{
	if (!out || !c || cap < 2 + HT_CAP_BODY_LEN)
		return 0;
	out[0] = WLAN_EID_HT_CAP;
	out[1] = HT_CAP_BODY_LEN;
	uint8_t *b = out + 2;
	rf_2a4m1_put_le16(b + RF_2A4M1_HTC_CAP_INFO, c->cap_info);
	b[RF_2A4M1_HTC_AMPDU] = c->ampdu_params;
	memcpy(b + RF_2A4M1_HTC_MCS_SET, c->mcs_set, HT_MCS_SET_LEN);
	rf_2a4m1_put_le16(b + RF_2A4M1_HTC_EXT_CAP, c->ext_cap);
	rf_2a4m1_put_le32(b + RF_2A4M1_HTC_TXBF, c->txbf_cap);
	b[RF_2A4M1_HTC_ASEL] = c->asel_cap;
	return 2 + HT_CAP_BODY_LEN;
}

bool rf_2a4m1_ht_cap_parse(const uint8_t *body, uint8_t dlen, struct rf_2a4m1_ht_cap *out)
{
	if (!body || !out || dlen != HT_CAP_BODY_LEN)
		return false;                        /* wrong length -> reject, no over-read */
	out->cap_info     = rf_2a4m1_get_le16(body + RF_2A4M1_HTC_CAP_INFO);
	out->ampdu_params = body[RF_2A4M1_HTC_AMPDU];
	memcpy(out->mcs_set, body + RF_2A4M1_HTC_MCS_SET, HT_MCS_SET_LEN);
	out->ext_cap      = rf_2a4m1_get_le16(body + RF_2A4M1_HTC_EXT_CAP);
	out->txbf_cap     = rf_2a4m1_get_le32(body + RF_2A4M1_HTC_TXBF);
	out->asel_cap     = body[RF_2A4M1_HTC_ASEL];
	return true;
}

size_t rf_2a4m1_ht_oper_build(uint8_t *out, size_t cap, const struct rf_2a4m1_ht_oper *o)
{
	if (!out || !o || cap < 2 + HT_OPER_BODY_LEN)
		return 0;
	out[0] = WLAN_EID_HT_OPERATION;
	out[1] = HT_OPER_BODY_LEN;
	uint8_t *b = out + 2;
	b[RF_2A4M1_HTO_PRIMARY] = o->primary_chan;
	memcpy(b + RF_2A4M1_HTO_INFO, o->rf_2a4m1_info, 5);
	memcpy(b + RF_2A4M1_HTO_BASIC_MCS, o->basic_mcs_set, HT_MCS_SET_LEN);
	return 2 + HT_OPER_BODY_LEN;
}

bool rf_2a4m1_ht_oper_parse(const uint8_t *body, uint8_t dlen, struct rf_2a4m1_ht_oper *out)
{
	if (!body || !out || dlen != HT_OPER_BODY_LEN)
		return false;
	out->primary_chan = body[RF_2A4M1_HTO_PRIMARY];
	memcpy(out->rf_2a4m1_info, body + RF_2A4M1_HTO_INFO, 5);
	memcpy(out->basic_mcs_set, body + RF_2A4M1_HTO_BASIC_MCS, HT_MCS_SET_LEN);
	return true;
}

void rf_2a4m1_ht_rc_init(struct rf_2a4m1_ht_rc *rc, uint8_t max_mcs)
{
	rc->max_mcs         = max_mcs;
	rc->cur_mcs         = 0;             /* start at the most robust rate */
	rc->consec_ok       = 0;
	rc->probe_threshold = 5;
}

uint8_t rf_2a4m1_ht_rc_update(struct rf_2a4m1_ht_rc *rc, bool acked)
{
	if (acked) {
		if (rc->consec_ok < 0xff)
			rc->consec_ok++;
		if (rc->consec_ok >= rc->probe_threshold && rc->cur_mcs < rc->max_mcs) {
			rc->cur_mcs++;              /* probe one rate up */
			rc->consec_ok = 0;
		}
	} else {
		rc->consec_ok = 0;
		if (rc->cur_mcs > 0)
			rc->cur_mcs--;             /* back off one rate */
	}
	return rc->cur_mcs;
}

