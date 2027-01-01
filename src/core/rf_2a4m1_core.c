// SPDX-License-Identifier: GPL-2.0
//
// rf-2a4m1 -- GPL Wi-Fi driver for MediaTek MT7601U USB silicon.
// rf-2a4m1 core
//
// Copyright (c) GenBasic.
// Licensed under the GNU General Public License, version 2.
//
// This file is machine-generated. Do not hand-edit.


#include "rf_2a4m1_core.h"

/* file-scope constants + helper types */
#define RF_2A4M1_MH_FC     0
#define RF_2A4M1_MH_DUR    2
#define RF_2A4M1_MH_ADDR1  4
#define RF_2A4M1_MH_ADDR2  10
#define RF_2A4M1_MH_ADDR3  16
#define RF_2A4M1_MH_SEQ    22
#define RF_2A4M1_MESH_PREQ_FIXED  26
#define RF_2A4M1_MESH_PREQ_PER_TARGET 11
#define RF_2A4M1_MESH_PREP_BODY 31
#define RF_2A4M1_MESH_PERR_FIXED 2
#define RF_2A4M1_MESH_PERR_PER_DEST 13
#define RF_2A4M1_MESH_RANN_BODY 21

/* file-local forward declarations */
static bool rf_2a4m1_fw_wow_is_magic_pkt(const uint8_t *eth, size_t eth_len,
                                const uint8_t mac[6]);
static bool rf_2a4m1_fw_wow_match_pattern(const struct rf_2a4m1_fw_wow_pattern *p,
                                 const uint8_t *eth, size_t eth_len);
static bool rf_2a4m1_mesh_hwmp_disc_seen(const struct rf_2a4m1_mesh_hwmp *h, const rf_2a4m1_mac_addr *orig, uint32_t disc_id);
static bool rf_2a4m1_mesh_parse_ies(const uint8_t *ies, size_t len, enum rf_2a4m1_mesh_mpm_kind kind,
                           struct rf_2a4m1_mesh_id *mid, struct rf_2a4m1_mesh_config *cfg,
                           struct rf_2a4m1_mesh_peering_ie *mpm);
static bool rf_2a4m1_mesh_scope_ok(const struct rf_2a4m1_mesh_peer *p, const struct rf_2a4m1_mesh_id *mid,
                          const struct rf_2a4m1_mesh_config *cfg);
static const uint8_t *rf_2a4m1_mesh_find_ie(const uint8_t *ies, size_t len, uint8_t eid, size_t *elen);
static rf_2a4m1_s8021x_status rf_2a4m1_mesh_rx_close(struct rf_2a4m1_mesh_peer *p, const uint8_t *in, size_t len);
static rf_2a4m1_s8021x_status rf_2a4m1_mesh_rx_confirm(struct rf_2a4m1_mesh_peer *p, const uint8_t *in, size_t len);
static rf_2a4m1_s8021x_status rf_2a4m1_mesh_rx_open(struct rf_2a4m1_mesh_peer *p, const uint8_t *in, size_t len,
                                  uint8_t *out, size_t cap, size_t *out_len);
static size_t rf_2a4m1_mesh_sp_check(const uint8_t *in, size_t len, uint8_t action);
static size_t rf_2a4m1_mesh_sp_hdr(uint8_t *out, size_t cap, uint8_t action);
static size_t rf_2a4m1_put_bss_body(uint8_t *b, size_t cap, uint64_t timestamp, uint16_t beacon_int,
                           uint16_t cap_info, const uint8_t *ssid, uint8_t ssid_len,
                           uint8_t channel, const uint8_t *rates, uint8_t n_rates,
                           const uint8_t *rsn, uint8_t rsn_len);
static struct rf_2a4m1_mesh_path *rf_2a4m1_mesh_path_slot(struct rf_2a4m1_mesh_path_table *t, const rf_2a4m1_mac_addr *dest);
static uint32_t rf_2a4m1_mesh_metric_add(uint32_t acc, uint32_t hop);
static void rf_2a4m1_emit_one_rule(uint8_t *r, uint8_t action, uint16_t offset,
			  const uint8_t *mask_bits, uint32_t mask_bytes,
			  const uint8_t *pattern, uint32_t pat_len);
static void rf_2a4m1_fw_wow_record(struct rf_2a4m1_fw_wow_pat_ctx *ctx, uint32_t trig,
                          int16_t pat_idx, struct rf_2a4m1_fw_wow_wakeup *out);
static void rf_2a4m1_fwc_wr_le16(uint8_t *p, uint16_t v);
static void rf_2a4m1_fwc_wr_le32(uint8_t *p, uint32_t v);
static void rf_2a4m1_mesh_fill_confirm(const struct rf_2a4m1_mesh_peer *p, struct rf_2a4m1_mesh_confirm_frame *c);
static void rf_2a4m1_mesh_fill_open(const struct rf_2a4m1_mesh_peer *p, struct rf_2a4m1_mesh_open_frame *o);
static void rf_2a4m1_mesh_hwmp_disc_remember(struct rf_2a4m1_mesh_hwmp *h, const rf_2a4m1_mac_addr *orig, uint32_t disc_id);
static void rf_2a4m1_slot_remove_at(struct rf_2a4m1_core_timer_table *t, uint32_t idx);
static void rf_2a4m1_wr_hdr(struct rf_2a4m1_wr *w, uint8_t stype, const rf_2a4m1_mac_addr *da,
                   const rf_2a4m1_mac_addr *sa, const rf_2a4m1_mac_addr *bssid, uint16_t seq_ctrl);
static void rf_2a4m1_wr_le(uint8_t *p, uint64_t v, unsigned n);

bool rf_2a4m1_ie_read_next(struct rf_2a4m1_ie_reader *r, uint8_t *id, const uint8_t **data, uint8_t *dlen)
{
	/* Underflow-safe form (n > len - pos), the house rule stated in cursor.h and enforced by
	 * test_cursor.c. The additive `pos + N > len` shape it replaces is not exploitable here --
	 * pos is bounded by len and elen is a uint8_t -- but this file is traversed by EVERY
	 * received frame, and the discipline should not have an exception at the outermost layer. */
	if (r->pos > r->len || r->len - r->pos < 2)   /* need at least Element ID + Length */
		return false;
	uint8_t eid  = r->buf[r->pos];
	uint8_t elen = r->buf[r->pos + 1];
	if ((size_t)elen > r->len - r->pos - 2)
		return false;                  /* declared length overruns -> stop, no over-read */
	*id   = eid;
	*dlen = elen;
	*data = &r->buf[r->pos + 2];
	r->pos += 2 + (size_t)elen;
	return true;
}

bool rf_2a4m1_ie_write(struct rf_2a4m1_ie_writer *w, uint8_t id, const uint8_t *data, uint8_t dlen)
{
	if (w->pos > w->cap || w->cap - w->pos < 2 || (size_t)dlen > w->cap - w->pos - 2)
		return false;                  /* would overflow -> write nothing */
	w->buf[w->pos++] = id;
	w->buf[w->pos++] = dlen;
	for (uint8_t i = 0; i < dlen; i++)
		w->buf[w->pos++] = data[i];
	return true;
}

bool rf_2a4m1_mgmt_parse_hdr(const uint8_t *f, uint16_t len, struct rf_2a4m1_mgmt_hdr *out)
{
	if (!f || !out || len < RF_2A4M1_MGMT_HDR_LEN)
		return false;
	uint16_t fc = rf_2a4m1_get_le16(f + RF_2A4M1_MH_FC);
	uint8_t  version = (uint8_t)(fc & 0x3);
	uint8_t  type    = (uint8_t)((fc >> 2) & 0x3);
	uint8_t  subtype = (uint8_t)((fc >> 4) & 0xf);
	if (version != 0)               /* §9.2.4.1.2: only version 0 is defined; 1-3 are reserved */
		return false;
	if (type != RF_2A4M1_WLAN_FC_TYPE_MGMT)
		return false;
	/* Management frames use the 3-address form with ToDS=FromDS=0. */
	if (fc & (RF_2A4M1_WLAN_FC_TODS | RF_2A4M1_WLAN_FC_FROMDS))
		return false;
	
	bool has_htc = (fc & RF_2A4M1_WLAN_FC_ORDER) != 0;
	uint16_t hdr_len = RF_2A4M1_MGMT_HDR_LEN;
	if (has_htc) {
		hdr_len = (uint16_t)(RF_2A4M1_MGMT_HDR_LEN + RF_2A4M1_MGMT_HTC_LEN);
		if (len < hdr_len)
			return false;
	}
	out->fc      = fc;
	out->type    = type;
	out->subtype = subtype;
	memcpy(out->addr1.a, f + RF_2A4M1_MH_ADDR1, RF_2A4M1_ETH_ALEN);
	memcpy(out->addr2.a, f + RF_2A4M1_MH_ADDR2, RF_2A4M1_ETH_ALEN);
	memcpy(out->addr3.a, f + RF_2A4M1_MH_ADDR3, RF_2A4M1_ETH_ALEN);
	out->seq_ctrl = rf_2a4m1_get_le16(f + RF_2A4M1_MH_SEQ);
	out->has_htc  = has_htc;
	out->body     = f + hdr_len;
	out->body_len = (uint16_t)(len - hdr_len);
	return true;
}

static void rf_2a4m1_wr_hdr(struct rf_2a4m1_wr *w, uint8_t stype, const rf_2a4m1_mac_addr *da,
                   const rf_2a4m1_mac_addr *sa, const rf_2a4m1_mac_addr *bssid, uint16_t seq_ctrl)
{
	uint16_t fc = (uint16_t)((RF_2A4M1_WLAN_FC_TYPE_MGMT << 2) | ((uint16_t)stype << 4));
	rf_2a4m1_wr_le16(w, fc);                  /* MH_FC   (0) */
	rf_2a4m1_wr_le16(w, 0);                   /* MH_DUR  (2) */
	rf_2a4m1_wr_bytes(w, da->a, RF_2A4M1_ETH_ALEN);    /* MH_ADDR1 (4)  = DA    */
	rf_2a4m1_wr_bytes(w, sa->a, RF_2A4M1_ETH_ALEN);    /* MH_ADDR2 (10) = SA    */
	rf_2a4m1_wr_bytes(w, bssid->a, RF_2A4M1_ETH_ALEN); /* MH_ADDR3 (16) = BSSID */
	rf_2a4m1_wr_le16(w, seq_ctrl);            /* MH_SEQ  (22) */
}

size_t rf_2a4m1_mgmt_build_probe_req(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *da,
                            const rf_2a4m1_mac_addr *sa, const rf_2a4m1_mac_addr *bssid, uint16_t seq_ctrl,
                            const uint8_t *ssid, uint8_t ssid_len,
                            const uint8_t *rates, uint8_t n_rates)
{
	if (!out || !da || !sa || !bssid || ssid_len > RF_2A4M1_MGMT_SSID_MAX)
		return 0;
	if (cap < RF_2A4M1_MGMT_HDR_LEN)
		return 0;
	struct rf_2a4m1_wr W;
	rf_2a4m1_wr_init(&W, out, cap);
	rf_2a4m1_wr_hdr(&W, RF_2A4M1_WLAN_FC_STYPE_PROBE_REQ, da, sa, bssid, seq_ctrl);

	/* A Probe Request body is pure elements — no fixed fields. The SSID element is mandatory
	 * (a 0-length SSID is the wildcard that every AP answers); Supported Rates follows. */
	struct rf_2a4m1_ie_writer w;
	rf_2a4m1_ie_writer_init(&w, rf_2a4m1_wr_tail(&W), rf_2a4m1_wr_avail(&W));
	if (!rf_2a4m1_ie_write(&w, RF_2A4M1_WLAN_EID_SSID, ssid, ssid_len))
		return 0;
	if (n_rates && !rf_2a4m1_ie_write(&w, RF_2A4M1_WLAN_EID_SUPP_RATES, rates, n_rates))
		return 0;
	rf_2a4m1_wr_advance(&W, rf_2a4m1_ie_writer_len(&w));
	return rf_2a4m1_wr_done(&W);
}

size_t rf_2a4m1_mgmt_build_auth_open(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                            const rf_2a4m1_mac_addr *sa, uint16_t seq_ctrl)
{
	if (!out || !bssid || !sa || cap < RF_2A4M1_MGMT_HDR_LEN + 6)
		return 0;
	struct rf_2a4m1_wr W;
	rf_2a4m1_wr_init(&W, out, cap);
	rf_2a4m1_wr_hdr(&W, RF_2A4M1_WLAN_FC_STYPE_AUTH, bssid, sa, bssid, seq_ctrl);
	rf_2a4m1_wr_le16(&W, RF_2A4M1_WLAN_AUTH_OPEN);   /* Authentication Algorithm Number = 0 (Open System) */
	rf_2a4m1_wr_le16(&W, 1);                /* Authentication Transaction Sequence Number = 1     */
	rf_2a4m1_wr_le16(&W, 0);                /* Status Code = 0 (reserved in a request)            */
	return rf_2a4m1_wr_done(&W);
}

size_t rf_2a4m1_mgmt_build_auth_sae_commit(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                                  const rf_2a4m1_mac_addr *sa, uint16_t seq_ctrl, uint16_t status,
                                  uint16_t group,
                                  const uint8_t *scalar, uint8_t scalar_len,
                                  const uint8_t *element, uint8_t element_len)
{
	size_t need = (size_t)RF_2A4M1_MGMT_HDR_LEN + 6 + 2 + scalar_len + element_len;
	if (!out || !bssid || !sa || !scalar || !element || cap < need)
		return 0;
	struct rf_2a4m1_wr W;
	rf_2a4m1_wr_init(&W, out, cap);
	rf_2a4m1_wr_hdr(&W, RF_2A4M1_WLAN_FC_STYPE_AUTH, bssid, sa, bssid, seq_ctrl);
	rf_2a4m1_wr_le16(&W, RF_2A4M1_WLAN_AUTH_SAE);   /* Authentication Algorithm Number = 3 (SAE) */
	rf_2a4m1_wr_le16(&W, 1);               /* Authentication Transaction Sequence Number = 1 */
	rf_2a4m1_wr_le16(&W, status);          /* 0 (H&P) or 126 (H2E) */
	rf_2a4m1_wr_le16(&W, group);           /* Finite Cyclic Group */
	rf_2a4m1_wr_bytes(&W, scalar, scalar_len);
	rf_2a4m1_wr_bytes(&W, element, element_len);
	return rf_2a4m1_wr_done(&W);
}

size_t rf_2a4m1_mgmt_build_auth_sae_commit_ac(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                                     const rf_2a4m1_mac_addr *sa, uint16_t seq_ctrl,
                                     uint16_t status, uint16_t group,
                                     const uint8_t *scalar, uint8_t scalar_len,
                                     const uint8_t *element, uint8_t element_len,
                                     const uint8_t *token, uint8_t token_len, bool h2e)
{
	/* A token that is not 32 octets is not a shorter token — it is a different frame, and
	 * the AP's sae_parse_commit_token() would read our scalar as its token. */
	if (!token || token_len != RF_2A4M1_SAE_AC_TOKEN_LEN)
		return 0;
	/* THE STATUS OF THE ANSWER IS OUR METHOD'S STATUS, NOT 76.
	 *
	 * 76 is what the AP's REQUEST carries. The Commit we owe back is the same Commit it
	 * already has — §12.4.6.3 says "a new Commit Message shall be constructed with the
	 * Anti-Clogging Token ... and the commit-scalar and COMMIT-ELEMENT previously sent", and
	 * "previously sent" includes the Status Code: 0 for hunt-and-peck, 126 for
	 * Hash-to-Element. Both reference implementations agree, and the first C19 on-air arm
	 * proved which one the AP enforces:
	 *   · wpa_supplicant 2.10, the STA side (wpa_supplicant/sme.c:211-231): txn=1, then
	 *     status = SAE_PK / HASH_TO_ELEMENT / SUCCESS, then sae_write_commit(..., token, ...).
	 *     Never 76.
	 *   · hostapd 2.10, the AP side (src/ap/ieee802_11.c:1417): after logging
	 *     "start SAE authentication (RX commit, status=%u)", any received Commit failing
	 *     sae_status_success() (ieee802_11.c:1210-1235: SUCCESS, or HASH_TO_ELEMENT/PK
	 *     according to sae_pwe) goes to `goto remove_sta` — the STA entry is torn down and
	 *     the frame is dropped WITHOUT a log line. Measured on arm pwe0 (boot c19b) with a
	 *     status-76 answer: hostapd's -dd log ends at that "start SAE authentication
	 *     (RX commit, status=76)" line, our counters read ac token_rx=4 resend=1 dup=3,
	 *     sae commit=2/0 — we answered and the AP said nothing, forever.
	 * The one hostapd branch that does accept a Commit at status 76 is mesh SAE
	 * (ieee802_11.c:1360 `if ((hapd->conf->mesh & MESH_ENABLED) && status_code ==
	 * WLAN_STATUS_ANTI_CLOGGING_TOKEN_REQ ...)`) — an infrastructure AP is not that.
	 *
	 * So 76 here is not a wrong-but-harmless field: it is the measured way to be silently
	 * ignored. Refuse it rather than emit it. */
	if (status != RF_2A4M1_WLAN_STATUS_SUCCESS && status != RF_2A4M1_WLAN_STATUS_SAE_HASH_TO_ELEMENT)
		return 0;
	size_t extra = h2e ? (size_t)3 + RF_2A4M1_SAE_AC_TOKEN_LEN : (size_t)RF_2A4M1_SAE_AC_TOKEN_LEN;
	size_t need = (size_t)RF_2A4M1_MGMT_HDR_LEN + 6 + 2 + extra + scalar_len + element_len;
	if (!out || !bssid || !sa || !scalar || !element || cap < need)
		return 0;
	struct rf_2a4m1_wr W;
	rf_2a4m1_wr_init(&W, out, cap);
	rf_2a4m1_wr_hdr(&W, RF_2A4M1_WLAN_FC_STYPE_AUTH, bssid, sa, bssid, seq_ctrl);
	rf_2a4m1_wr_le16(&W, RF_2A4M1_WLAN_AUTH_SAE);   /* Authentication Algorithm Number = 3 (SAE) */
	rf_2a4m1_wr_le16(&W, 1);               /* Transaction Sequence Number = 1 (Commit) */
	rf_2a4m1_wr_le16(&W, status);          /* 0 (H&P) or 126 (H2E) — the status our Commit already had */
	rf_2a4m1_wr_le16(&W, group);           /* Finite Cyclic Group */
	if (!h2e)                      /* the token goes BEFORE the scalar, as the AP sent it */
		rf_2a4m1_wr_bytes(&W, token, RF_2A4M1_SAE_AC_TOKEN_LEN);
	rf_2a4m1_wr_bytes(&W, scalar, scalar_len);
	rf_2a4m1_wr_bytes(&W, element, element_len);
	if (h2e) {                     /* ... and here, in a Token Container element, if H2E */
		rf_2a4m1_wr_u8(&W, RF_2A4M1_WLAN_EID_EXTENSION);
		rf_2a4m1_wr_u8(&W, (uint8_t)(1 + RF_2A4M1_SAE_AC_TOKEN_LEN));
		rf_2a4m1_wr_u8(&W, RF_2A4M1_WLAN_EID_EXT_ANTI_CLOGGING_TOKEN);
		rf_2a4m1_wr_bytes(&W, token, RF_2A4M1_SAE_AC_TOKEN_LEN);
	}
	return rf_2a4m1_wr_done(&W);
}

size_t rf_2a4m1_mgmt_build_auth_sae_confirm(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                                   const rf_2a4m1_mac_addr *sa, uint16_t seq_ctrl,
                                   uint16_t send_confirm,
                                   const uint8_t *confirm, uint8_t confirm_len)
{
	size_t need = (size_t)RF_2A4M1_MGMT_HDR_LEN + 6 + 2 + confirm_len;
	if (!out || !bssid || !sa || !confirm || cap < need)
		return 0;
	struct rf_2a4m1_wr W;
	rf_2a4m1_wr_init(&W, out, cap);
	rf_2a4m1_wr_hdr(&W, RF_2A4M1_WLAN_FC_STYPE_AUTH, bssid, sa, bssid, seq_ctrl);
	rf_2a4m1_wr_le16(&W, RF_2A4M1_WLAN_AUTH_SAE);   /* algo = 3 (SAE) */
	rf_2a4m1_wr_le16(&W, 2);               /* txn seq = 2 (Confirm) */
	rf_2a4m1_wr_le16(&W, 0);               /* Status Code = 0 */
	rf_2a4m1_wr_le16(&W, send_confirm);    /* Send-Confirm counter (LE) */
	rf_2a4m1_wr_bytes(&W, confirm, confirm_len);
	return rf_2a4m1_wr_done(&W);
}

size_t rf_2a4m1_mgmt_build_assoc_req(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                            const rf_2a4m1_mac_addr *sa, uint16_t seq_ctrl,
                            uint16_t cap_info, uint16_t listen_interval,
                            const uint8_t *ssid, uint8_t ssid_len,
                            const uint8_t *rates, uint8_t n_rates,
                            const uint8_t *rsn, uint8_t rsn_len,
                            const uint8_t *extra_ies, uint8_t extra_ies_len)
{
	if (!out || !bssid || !sa || ssid_len > RF_2A4M1_MGMT_SSID_MAX)
		return 0;
	if (cap < RF_2A4M1_MGMT_HDR_LEN + 4)
		return 0;
	struct rf_2a4m1_wr W;
	rf_2a4m1_wr_init(&W, out, cap);
	rf_2a4m1_wr_hdr(&W, RF_2A4M1_WLAN_FC_STYPE_ASSOC_REQ, bssid, sa, bssid, seq_ctrl);
	rf_2a4m1_wr_le16(&W, cap_info);
	rf_2a4m1_wr_le16(&W, listen_interval);

	struct rf_2a4m1_ie_writer w;
	rf_2a4m1_ie_writer_init(&w, rf_2a4m1_wr_tail(&W), rf_2a4m1_wr_avail(&W));
	if (!rf_2a4m1_ie_write(&w, RF_2A4M1_WLAN_EID_SSID, ssid, ssid_len))
		return 0;
	if (n_rates && !rf_2a4m1_ie_write(&w, RF_2A4M1_WLAN_EID_SUPP_RATES, rates, n_rates))
		return 0;
	if (rsn && rsn_len && !rf_2a4m1_ie_write(&w, RF_2A4M1_WLAN_EID_RSN, rsn, rsn_len))
		return 0;
	rf_2a4m1_wr_advance(&W, rf_2a4m1_ie_writer_len(&w));
	if (extra_ies && extra_ies_len)     /* verbatim FULL elements (e.g. the RSNXE) */
		rf_2a4m1_wr_bytes(&W, extra_ies, extra_ies_len);
	return rf_2a4m1_wr_done(&W);
}

bool rf_2a4m1_mgmt_parse_auth(const uint8_t *body, uint16_t blen,
                     uint16_t *algo, uint16_t *txn, uint16_t *status)
{
	if (!body || blen < 6)
		return false;
	if (algo)   *algo   = rf_2a4m1_get_le16(body + 0);
	if (txn)    *txn    = rf_2a4m1_get_le16(body + 2);
	if (status) *status = rf_2a4m1_get_le16(body + 4);
	return true;
}

bool rf_2a4m1_mgmt_parse_auth_sae_commit(const uint8_t *body, uint16_t blen, uint16_t *group,
                                const uint8_t **scalar, const uint8_t **element)
{
	/* algo(2) txn(2) status(2) group(2) scalar(32) element(64) — group 19 sizes. */
	if (!body || blen < 6 + 2 + 32 + 64)
		return false;
	if (group)   *group   = rf_2a4m1_get_le16(body + 6);
	if (scalar)  *scalar  = body + 8;
	if (element) *element = body + 8 + 32;
	return true;
}

bool rf_2a4m1_mgmt_parse_sae_token_req(const uint8_t *body, uint16_t blen, uint16_t *group,
                              const uint8_t **token, uint8_t *token_len, bool h2e)
{
	/* algo(2) txn(2) status(2) group(2) then the token, in one of the two carryings. The
	 * caller has already read the status with mgmt_parse_auth(); this function deliberately
	 * does not re-check it, because the branch it selects is `h2e` — OUR method, which the
	 * AP keyed its choice of carrying on, and which a forged status cannot move. */
	if (token) *token = NULL;
	if (token_len) *token_len = 0;
	/* Wiped BEFORE the first return: a caller that reads its outputs after a failed parse must
	 * see "no token", never whatever the last successful parse left there. A stale pointer into
	 * a buffer that has since been reused is how an AP's scalar gets credited as proof of work. */
	if (!body || blen < 6 + 2)
		return false;
	if (group) *group = rf_2a4m1_get_le16(body + 6);

	if (h2e) {
		/* Anti-Clogging Token Container: 255, 1+32, ext-id 93, then the token. The length is
		 * an EXACT test, not a minimum: a status-76 request carries group + token and nothing
		 * else (hostapd auth_build_token_req, src/ap/ieee802_11.c:807-817), so the frame's
		 * length IS the carrying form. Without that, the two forms are ambiguous — the
		 * non-H2E read of an H2E request would "succeed" by reading the AP's scalar as the
		 * token and we would echo it back as proof of work. */
		if (blen != 6 + 2 + 3 + RF_2A4M1_SAE_AC_TOKEN_LEN)
			return false;
		if (body[8] != RF_2A4M1_WLAN_EID_EXTENSION ||
		    body[9] != (uint8_t)(1 + RF_2A4M1_SAE_AC_TOKEN_LEN) ||
		    body[10] != RF_2A4M1_WLAN_EID_EXT_ANTI_CLOGGING_TOKEN)
			return false;
		if (token) *token = body + 11;
		if (token_len) *token_len = RF_2A4M1_SAE_AC_TOKEN_LEN;
		return true;
	}

	/* Not Hash-to-Element: the token sits between the Group and the Commit-Scalar, exactly
	 * where sae_write_commit() puts it and where sae_parse_commit_token() reads it. Exact
	 * length for the same reason as above — and it is what keeps the caller's fallback honest. */
	if (blen != 6 + 2 + RF_2A4M1_SAE_AC_TOKEN_LEN)
		return false;
	if (token) *token = body + 8;
	if (token_len) *token_len = RF_2A4M1_SAE_AC_TOKEN_LEN;
	return true;
}

bool rf_2a4m1_mgmt_parse_auth_sae_confirm(const uint8_t *body, uint16_t blen, uint16_t *send_confirm,
                                 const uint8_t **confirm)
{
	/* algo(2) txn(2) status(2) send-confirm(2) confirm(32). */
	if (!body || blen < 6 + 2 + 32)
		return false;
	if (send_confirm) *send_confirm = rf_2a4m1_get_le16(body + 6);
	if (confirm)      *confirm      = body + 8;
	return true;
}

bool rf_2a4m1_mgmt_parse_assoc_resp(const uint8_t *body, uint16_t blen,
                           uint16_t *cap, uint16_t *status, uint16_t *aid)
{
	if (!body || blen < 6)
		return false;
	if (cap)    *cap    = rf_2a4m1_get_le16(body + 0);
	if (status) *status = rf_2a4m1_get_le16(body + 2);
	if (aid)    *aid    = (uint16_t)(rf_2a4m1_get_le16(body + 4) & 0x3fff);  /* mask the 2 reserved MSBs */
	return true;
}

static size_t rf_2a4m1_put_bss_body(uint8_t *b, size_t cap, uint64_t timestamp, uint16_t beacon_int,
                           uint16_t cap_info, const uint8_t *ssid, uint8_t ssid_len,
                           uint8_t channel, const uint8_t *rates, uint8_t n_rates,
                           const uint8_t *rsn, uint8_t rsn_len)
{
	if (ssid_len > RF_2A4M1_MGMT_SSID_MAX || cap < 12)
		return 0;
	rf_2a4m1_put_le64(b + 0, timestamp);
	rf_2a4m1_put_le16(b + 8, beacon_int);
	rf_2a4m1_put_le16(b + 10, cap_info);

	struct rf_2a4m1_ie_writer w;
	rf_2a4m1_ie_writer_init(&w, b + 12, cap - 12);
	if (!rf_2a4m1_ie_write(&w, RF_2A4M1_WLAN_EID_SSID, ssid, ssid_len))
		return 0;
	if (n_rates && !rf_2a4m1_ie_write(&w, RF_2A4M1_WLAN_EID_SUPP_RATES, rates, n_rates))
		return 0;
	uint8_t ds = channel;
	if (!rf_2a4m1_ie_write(&w, RF_2A4M1_WLAN_EID_DS_PARAMS, &ds, 1))
		return 0;
	/* TIM: DTIM count 0, DTIM period 1, bitmap-control 0, 1-octet partial virtual bitmap 0. */
	static const uint8_t rf_2a4m1_tim[4] = { 0x00, 0x01, 0x00, 0x00 };
	if (!rf_2a4m1_ie_write(&w, 5 /* WLAN_EID_TIM */, rf_2a4m1_tim, sizeof rf_2a4m1_tim))
		return 0;
	if (rsn && rsn_len && !rf_2a4m1_ie_write(&w, RF_2A4M1_WLAN_EID_RSN, rsn, rsn_len))
		return 0;
	return 12 + rf_2a4m1_ie_writer_len(&w);
}

size_t rf_2a4m1_mgmt_build_beacon(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                         uint16_t seq_ctrl, uint64_t timestamp, uint16_t beacon_int,
                         uint16_t cap_info, const uint8_t *ssid, uint8_t ssid_len,
                         uint8_t channel, const uint8_t *rates, uint8_t n_rates,
                         const uint8_t *rsn, uint8_t rsn_len)
{
	static const rf_2a4m1_mac_addr rf_2a4m1_bcast = { { 0xff,0xff,0xff,0xff,0xff,0xff } };
	if (!out || !bssid || cap < RF_2A4M1_MGMT_HDR_LEN + 12)
		return 0;
	struct rf_2a4m1_wr W;
	rf_2a4m1_wr_init(&W, out, cap);
	rf_2a4m1_wr_hdr(&W, RF_2A4M1_WLAN_FC_STYPE_BEACON, &rf_2a4m1_bcast, bssid /*SA*/, bssid /*BSSID*/, seq_ctrl);
	size_t bl = rf_2a4m1_put_bss_body(rf_2a4m1_wr_tail(&W), rf_2a4m1_wr_avail(&W), timestamp, beacon_int,
	                         cap_info, ssid, ssid_len, channel, rates, n_rates, rsn, rsn_len);
	if (!bl)
		return 0;
	rf_2a4m1_wr_advance(&W, bl);
	return rf_2a4m1_wr_done(&W);
}

size_t rf_2a4m1_mgmt_build_probe_resp(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *da,
                             const rf_2a4m1_mac_addr *bssid, uint16_t seq_ctrl, uint64_t timestamp,
                             uint16_t beacon_int, uint16_t cap_info,
                             const uint8_t *ssid, uint8_t ssid_len, uint8_t channel,
                             const uint8_t *rates, uint8_t n_rates,
                             const uint8_t *rsn, uint8_t rsn_len)
{
	if (!out || !da || !bssid || cap < RF_2A4M1_MGMT_HDR_LEN + 12)
		return 0;
	struct rf_2a4m1_wr W;
	rf_2a4m1_wr_init(&W, out, cap);
	rf_2a4m1_wr_hdr(&W, RF_2A4M1_WLAN_FC_STYPE_PROBE_RESP, da, bssid /*SA*/, bssid /*BSSID*/, seq_ctrl);
	size_t bl = rf_2a4m1_put_bss_body(rf_2a4m1_wr_tail(&W), rf_2a4m1_wr_avail(&W), timestamp, beacon_int,
	                         cap_info, ssid, ssid_len, channel, rates, n_rates, rsn, rsn_len);
	if (!bl)
		return 0;
	rf_2a4m1_wr_advance(&W, bl);
	return rf_2a4m1_wr_done(&W);
}

size_t rf_2a4m1_mgmt_build_auth_resp(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *da,
                            const rf_2a4m1_mac_addr *bssid, uint16_t seq_ctrl,
                            uint16_t algo, uint16_t status)
{
	if (!out || !da || !bssid || cap < RF_2A4M1_MGMT_HDR_LEN + 6)
		return 0;
	struct rf_2a4m1_wr W;
	rf_2a4m1_wr_init(&W, out, cap);
	rf_2a4m1_wr_hdr(&W, RF_2A4M1_WLAN_FC_STYPE_AUTH, da, bssid /*SA*/, bssid /*BSSID*/, seq_ctrl);
	rf_2a4m1_wr_le16(&W, algo);    /* Authentication Algorithm Number (echo; 0 = Open System) */
	rf_2a4m1_wr_le16(&W, 2);       /* Authentication Transaction Sequence Number = 2 (response) */
	rf_2a4m1_wr_le16(&W, status);  /* Status Code (0 = success) */
	return rf_2a4m1_wr_done(&W);
}

size_t rf_2a4m1_mgmt_build_assoc_resp(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *da,
                             const rf_2a4m1_mac_addr *bssid, uint16_t seq_ctrl, uint16_t cap_info,
                             uint16_t status, uint16_t aid,
                             const uint8_t *rates, uint8_t n_rates,
                             const uint8_t *extra_ies, uint8_t extra_ies_len)
{
	if (!out || !da || !bssid || cap < RF_2A4M1_MGMT_HDR_LEN + 6)
		return 0;
	struct rf_2a4m1_wr W;
	rf_2a4m1_wr_init(&W, out, cap);
	rf_2a4m1_wr_hdr(&W, RF_2A4M1_WLAN_FC_STYPE_ASSOC_RESP, da, bssid /*SA*/, bssid /*BSSID*/, seq_ctrl);
	rf_2a4m1_wr_le16(&W, cap_info);
	rf_2a4m1_wr_le16(&W, status);
	rf_2a4m1_wr_le16(&W, (uint16_t)(0xc000 | (aid & 0x3fff)));  /* two reserved MSBs set on the wire */

	struct rf_2a4m1_ie_writer w;
	rf_2a4m1_ie_writer_init(&w, rf_2a4m1_wr_tail(&W), rf_2a4m1_wr_avail(&W));
	if (n_rates && !rf_2a4m1_ie_write(&w, RF_2A4M1_WLAN_EID_SUPP_RATES, rates, n_rates))
		return 0;
	rf_2a4m1_wr_advance(&W, rf_2a4m1_ie_writer_len(&w));
	if (extra_ies && extra_ies_len)     /* verbatim FULL elements (WMM Param / RSNE / gen Oper) */
		rf_2a4m1_wr_bytes(&W, extra_ies, extra_ies_len);
	return rf_2a4m1_wr_done(&W);
}

bool rf_2a4m1_mgmt_parse_beacon(const uint8_t *body, uint16_t blen, struct rf_2a4m1_beacon_info *bi)
{
	if (!body || !bi || blen < 12)     /* Timestamp(8) + Beacon Interval(2) + Capability(2) */
		return false;
	memset(bi, 0, sizeof *bi);
	bi->cap = rf_2a4m1_get_le16(body + 10);

	struct rf_2a4m1_ie_reader r;
	rf_2a4m1_ie_reader_init(&r, body + 12, (size_t)blen - 12);
	uint8_t id, dlen;
	const uint8_t *data;
	while (rf_2a4m1_ie_read_next(&r, &id, &data, &dlen)) {
		switch (id) {
		case RF_2A4M1_WLAN_EID_SSID:
			if (dlen <= RF_2A4M1_MGMT_SSID_MAX) {
				bi->ssid_len = dlen;
				if (dlen)
					memcpy(bi->ssid, data, dlen);
			}
			break;
		case RF_2A4M1_WLAN_EID_DS_PARAMS:
			if (dlen >= 1)
				bi->channel = data[0];
			break;
		case RF_2A4M1_WLAN_EID_RSN:
			bi->has_rsn = true;
			break;
		default:
			break;
		}
	}
	return true;
}

static const uint8_t RF_2A4M1_LLC_SNAP_HDR[6] = { 0xaa, 0xaa, 0x03, 0x00, 0x00, 0x00 };

int rf_2a4m1_wds_hdr_build(uint8_t *out, size_t cap, const struct rf_2a4m1_wds_hdr *h)
{
	size_t hlen;
	uint16_t fc;

	if (!out || !h)
		return -1;
	hlen = h->has_qos ? RF_2A4M1_WDS_QOS_HDR_LEN : RF_2A4M1_WDS_HDR_LEN;
	if (cap < hlen)
		return -1;

	fc = (uint16_t)(h->fc | RF_2A4M1_WDS_FC_TYPE_DATA | RF_2A4M1_WDS_FC_TODS | RF_2A4M1_WDS_FC_FROMDS);
	if (h->has_qos)
		fc |= RF_2A4M1_WDS_FC_SUBTYPE_QOS;

	rf_2a4m1_put_le16(out + 0, fc);
	rf_2a4m1_put_le16(out + 2, h->duration);
	rf_2a4m1_copy_mem(out + 4,  h->ra.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_copy_mem(out + 10, h->ta.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_copy_mem(out + 16, h->da.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_put_le16(out + 22, h->seq_ctl);
	rf_2a4m1_copy_mem(out + 24, h->sa.a, RF_2A4M1_ETH_ALEN);
	if (h->has_qos)
		rf_2a4m1_put_le16(out + 30, h->qos_ctl);
	return (int)hlen;
}

int rf_2a4m1_wds_encap_eth(const uint8_t *eth, size_t eth_len,
		  const rf_2a4m1_mac_addr *ra, const rf_2a4m1_mac_addr *ta,
		  uint16_t seq_ctl, bool use_qos, uint16_t qos_ctl,
		  uint8_t *out, size_t cap)
{
	struct rf_2a4m1_wds_hdr h;
	size_t payload_len;
	size_t total;
	int hlen;

	if (!eth || !ra || !ta || !out || eth_len < RF_2A4M1_WDS_ETH_HDR_LEN)
		return -1;
	payload_len = eth_len - RF_2A4M1_WDS_ETH_HDR_LEN;
	{
		size_t overhead = (use_qos ? RF_2A4M1_WDS_QOS_HDR_LEN : RF_2A4M1_WDS_HDR_LEN) + RF_2A4M1_WDS_LLC_SNAP_LEN;

		if (payload_len > cap || cap - payload_len < overhead)
			return -1;
		total = overhead + payload_len;
	}

	rf_2a4m1_zero_mem(&h, sizeof(h));
	h.fc = RF_2A4M1_WDS_FC_TYPE_DATA | RF_2A4M1_WDS_FC_TODS | RF_2A4M1_WDS_FC_FROMDS;
	h.ra = *ra;
	h.ta = *ta;
	rf_2a4m1_copy_mem(h.da.a, eth + 0, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_copy_mem(h.sa.a, eth + 6, RF_2A4M1_ETH_ALEN);
	h.seq_ctl = seq_ctl;
	h.has_qos = use_qos ? 1u : 0u;
	h.qos_ctl = qos_ctl;

	hlen = rf_2a4m1_wds_hdr_build(out, cap, &h);
	if (hlen < 0)
		return -1;
	rf_2a4m1_copy_mem(out + hlen, RF_2A4M1_LLC_SNAP_HDR, sizeof(RF_2A4M1_LLC_SNAP_HDR));
	out[hlen + 6] = eth[12];
	out[hlen + 7] = eth[13];
	if (payload_len > 0u)
		rf_2a4m1_copy_mem(out + hlen + RF_2A4M1_WDS_LLC_SNAP_LEN, eth + RF_2A4M1_WDS_ETH_HDR_LEN, payload_len);
	return (int)total;
}

static uint32_t rf_2a4m1_mesh_metric_add(uint32_t acc, uint32_t hop)
{
	uint32_t sum = acc + hop;
	if (sum < acc)                        /* uint32 wrap → saturate */
		return RF_2A4M1_MESH_HWMP_MAX_METRIC;
	return sum;
}

size_t rf_2a4m1_mesh_preq_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_preq *q)
{
	if (!out || !q || q->target_count == 0 || q->target_count > RF_2A4M1_MESH_HWMP_MAX_TARGETS)
		return 0;
	if (q->flags & RF_2A4M1_MESH_PREQ_FLAG_ADDR_EXT)          /* external-address PREQ out of scope */
		return 0;
	size_t body = RF_2A4M1_MESH_PREQ_FIXED + (size_t)q->target_count * RF_2A4M1_MESH_PREQ_PER_TARGET;
	if (body > 255)                                  /* IE length octet caps the body at 255 */
		return 0;
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_MESH_EID_PREQ);
	rf_2a4m1_wr_u8(&w, (uint8_t)body);
	rf_2a4m1_wr_u8(&w, q->flags);
	rf_2a4m1_wr_u8(&w, q->hop_count);
	rf_2a4m1_wr_u8(&w, q->ttl);
	rf_2a4m1_wr_le32(&w, q->path_disc_id);
	rf_2a4m1_wr_bytes(&w, q->originator.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_wr_le32(&w, q->originator_sn);
	rf_2a4m1_wr_le32(&w, q->lifetime);
	rf_2a4m1_wr_le32(&w, q->metric);
	rf_2a4m1_wr_u8(&w, q->target_count);
	for (uint8_t i = 0; i < q->target_count; i++) {
		rf_2a4m1_wr_u8(&w, q->targets[i].flags);
		rf_2a4m1_wr_bytes(&w, q->targets[i].addr.a, RF_2A4M1_ETH_ALEN);
		rf_2a4m1_wr_le32(&w, q->targets[i].hwmp_sn);
	}
	return rf_2a4m1_wr_done(&w);
}

bool rf_2a4m1_mesh_preq_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_mesh_preq *q)
{
	if (!ie || !q || len < 2)
		return false;
	if (ie[0] != RF_2A4M1_MESH_EID_PREQ)
		return false;
	size_t body = ie[1];
	if ((size_t)(2 + body) > len || body < RF_2A4M1_MESH_PREQ_FIXED)
		return false;
	memset(q, 0, sizeof *q);
	size_t o = 2;
	q->flags = ie[o++];
	if (q->flags & RF_2A4M1_MESH_PREQ_FLAG_ADDR_EXT)          /* external-address PREQ out of scope */
		return false;
	q->hop_count = ie[o++];
	q->ttl = ie[o++];
	q->path_disc_id = rf_2a4m1_get_le32(&ie[o]); o += 4;
	memcpy(q->originator.a, &ie[o], RF_2A4M1_ETH_ALEN); o += RF_2A4M1_ETH_ALEN;
	q->originator_sn = rf_2a4m1_get_le32(&ie[o]); o += 4;
	q->lifetime = rf_2a4m1_get_le32(&ie[o]); o += 4;
	q->metric = rf_2a4m1_get_le32(&ie[o]); o += 4;
	q->target_count = ie[o++];
	if (q->target_count == 0 || q->target_count > RF_2A4M1_MESH_HWMP_MAX_TARGETS)
		return false;
	if (body != RF_2A4M1_MESH_PREQ_FIXED + (size_t)q->target_count * RF_2A4M1_MESH_PREQ_PER_TARGET)
		return false;
	for (uint8_t i = 0; i < q->target_count; i++) {
		q->targets[i].flags = ie[o++];
		memcpy(q->targets[i].addr.a, &ie[o], RF_2A4M1_ETH_ALEN); o += RF_2A4M1_ETH_ALEN;
		q->targets[i].hwmp_sn = rf_2a4m1_get_le32(&ie[o]); o += 4;
	}
	return true;
}

size_t rf_2a4m1_mesh_prep_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_prep *r)
{
	if (!out || !r)
		return 0;
	if (r->flags & RF_2A4M1_MESH_PREQ_FLAG_ADDR_EXT)
		return 0;
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_MESH_EID_PREP);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_MESH_PREP_BODY);
	rf_2a4m1_wr_u8(&w, r->flags);
	rf_2a4m1_wr_u8(&w, r->hop_count);
	rf_2a4m1_wr_u8(&w, r->ttl);
	rf_2a4m1_wr_bytes(&w, r->target.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_wr_le32(&w, r->target_sn);
	rf_2a4m1_wr_le32(&w, r->lifetime);
	rf_2a4m1_wr_le32(&w, r->metric);
	rf_2a4m1_wr_bytes(&w, r->originator.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_wr_le32(&w, r->originator_sn);
	return rf_2a4m1_wr_done(&w);
}

bool rf_2a4m1_mesh_prep_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_mesh_prep *r)
{
	if (!ie || !r || len < 2)
		return false;
	if (ie[0] != RF_2A4M1_MESH_EID_PREP || ie[1] != RF_2A4M1_MESH_PREP_BODY || (size_t)(2 + RF_2A4M1_MESH_PREP_BODY) > len)
		return false;
	memset(r, 0, sizeof *r);
	size_t o = 2;
	r->flags = ie[o++];
	if (r->flags & RF_2A4M1_MESH_PREQ_FLAG_ADDR_EXT)
		return false;
	r->hop_count = ie[o++];
	r->ttl = ie[o++];
	memcpy(r->target.a, &ie[o], RF_2A4M1_ETH_ALEN); o += RF_2A4M1_ETH_ALEN;
	r->target_sn = rf_2a4m1_get_le32(&ie[o]); o += 4;
	r->lifetime = rf_2a4m1_get_le32(&ie[o]); o += 4;
	r->metric = rf_2a4m1_get_le32(&ie[o]); o += 4;
	memcpy(r->originator.a, &ie[o], RF_2A4M1_ETH_ALEN); o += RF_2A4M1_ETH_ALEN;
	r->originator_sn = rf_2a4m1_get_le32(&ie[o]); o += 4;
	return true;
}

bool rf_2a4m1_mesh_perr_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_mesh_perr *e)
{
	if (!ie || !e || len < 2)
		return false;
	if (ie[0] != RF_2A4M1_MESH_EID_PERR)
		return false;
	size_t body = ie[1];
	if ((size_t)(2 + body) > len || body < RF_2A4M1_MESH_PERR_FIXED)
		return false;
	memset(e, 0, sizeof *e);
	size_t o = 2;
	e->ttl = ie[o++];
	e->dest_count = ie[o++];
	if (e->dest_count == 0 || e->dest_count > RF_2A4M1_MESH_HWMP_MAX_DESTS)
		return false;
	if (body != RF_2A4M1_MESH_PERR_FIXED + (size_t)e->dest_count * RF_2A4M1_MESH_PERR_PER_DEST)
		return false;
	for (uint8_t i = 0; i < e->dest_count; i++) {
		e->dests[i].flags = ie[o++];
		memcpy(e->dests[i].addr.a, &ie[o], RF_2A4M1_ETH_ALEN); o += RF_2A4M1_ETH_ALEN;
		e->dests[i].hwmp_sn = rf_2a4m1_get_le32(&ie[o]); o += 4;
		e->dests[i].reason = rf_2a4m1_get_le16(&ie[o]); o += 2;
	}
	return true;
}

void rf_2a4m1_mesh_path_table_init(struct rf_2a4m1_mesh_path_table *t)
{
	if (t)
		memset(t, 0, sizeof *t);
}

struct rf_2a4m1_mesh_path *rf_2a4m1_mesh_path_lookup(struct rf_2a4m1_mesh_path_table *t, const rf_2a4m1_mac_addr *dest)
{
	if (!t || !dest)
		return NULL;
	for (size_t i = 0; i < RF_2A4M1_MESH_MAX_PATHS; i++)
		if (t->paths[i].valid && rf_2a4m1_mac_eq(&t->paths[i].dest, dest))
			return &t->paths[i];
	return NULL;
}

static struct rf_2a4m1_mesh_path *rf_2a4m1_mesh_path_slot(struct rf_2a4m1_mesh_path_table *t, const rf_2a4m1_mac_addr *dest)
{
	struct rf_2a4m1_mesh_path *free_slot = NULL;
	struct rf_2a4m1_mesh_path *evict_inval = NULL;   /* LRU among invalidated (reclaim-first) slots */
	struct rf_2a4m1_mesh_path *evict_any = NULL;     /* LRU among all slots (last resort) */
	for (size_t i = 0; i < RF_2A4M1_MESH_MAX_PATHS; i++) {
		struct rf_2a4m1_mesh_path *p = &t->paths[i];
		if (rf_2a4m1_mac_eq(&p->dest, dest) && (p->valid || p->sn != 0 || p->metric != 0))
			return p;                   /* a known (possibly-invalidated) entry for dest */
		if (!free_slot && !p->valid && p->sn == 0 && p->metric == 0)
			free_slot = p;
		if (!p->valid && (p->sn != 0 || p->metric != 0) &&
		    (!evict_inval || p->used_seq < evict_inval->used_seq))
			evict_inval = p;
		if (!evict_any || p->used_seq < evict_any->used_seq)
			evict_any = p;
	}
	if (free_slot)
		return free_slot;
	struct rf_2a4m1_mesh_path *victim = evict_inval ? evict_inval : evict_any;
	if (victim)
		memset(victim, 0, sizeof *victim);   /* drop stale remembered state before reuse */
	return victim;
}

bool rf_2a4m1_mesh_path_update(struct rf_2a4m1_mesh_path_table *t, const rf_2a4m1_mac_addr *dest, const rf_2a4m1_mac_addr *next_hop,
                      uint32_t sn, uint32_t metric, uint8_t hop_count, uint32_t lifetime)
{
	if (!t || !dest || !next_hop)
		return false;
	struct rf_2a4m1_mesh_path *slot = rf_2a4m1_mesh_path_slot(t, dest);
	if (!slot)
		return false;
	/* If this slot already holds known state for `dest` (valid OR invalidated-but-remembered),
	 * apply the HWMP freshness rule (§14.10.8.4): accept iff sn newer, OR sn equal and metric
	 * strictly smaller (a better path at the same sequence number). A never-used slot has no
	 * remembered state, so a first install always wins. */
	bool known = rf_2a4m1_mac_eq(&slot->dest, dest) && (slot->valid || slot->sn != 0 || slot->metric != 0);
	if (known && !slot->valid) {
		/* There is no live path to protect, so the leap bound below does not apply: a node that
		 * kept discovering while we had no path to it may be far ahead. A number far BEHIND
		 * ours means the node restarted. Only a slightly older or equal one is stale. */
		if (!rf_2a4m1_mesh_hwmp_sn_gt(sn, slot->sn) &&
		    (int32_t)(slot->sn - sn) <= (int32_t)RF_2A4M1_MESH_HWMP_MAX_SN_DELTA)
			return false;
	} else if (known) {
		if (rf_2a4m1_mesh_hwmp_sn_gt(sn, slot->sn)) {
			/* bound how far an offered SN may leap. (int32_t)(sn - stored) is the
			 * wraparound-safe "how much newer" distance (matches mesh_hwmp_sn_gt). A leap
			 * larger than MESH_HWMP_MAX_SN_DELTA lets an attacker install stored+2^30 and
			 * lock the genuine node out for ~2^30 discoveries. */
			if ((int32_t)(sn - slot->sn) > (int32_t)RF_2A4M1_MESH_HWMP_MAX_SN_DELTA)
				return false;
		} else if (sn == slot->sn && metric < slot->metric) {
			/* equal-SN zero-metric floor. metric=0 always wins the "strictly
			 * smaller" tiebreak against any positive metric; refuse it so a spoofed
			 * zero-metric PREP/PREQ cannot hijack a live path at the same SN. */
			if (metric == 0 && slot->metric > 0)
				return false;
		} else {
			return false;   /* not newer, and not a better equal-SN metric */
		}
	}
	slot->valid = true;
	slot->dest = *dest;
	slot->next_hop = *next_hop;
	slot->metric = metric;
	slot->sn = sn;
	slot->hop_count = hop_count;
	slot->lifetime = lifetime;
	slot->used_seq = ++t->clock;   /* freshest — stamps this slot for the LRU eviction order */
	return true;
}

bool rf_2a4m1_mesh_path_invalidate(struct rf_2a4m1_mesh_path_table *t, const rf_2a4m1_mac_addr *dest)
{
	struct rf_2a4m1_mesh_path *cur = rf_2a4m1_mesh_path_lookup(t, dest);
	if (!cur)
		return false;
	cur->valid = false;      /* keep dest/sn so a stale re-add is still freshness-checked */
	return true;
}

void rf_2a4m1_mesh_hwmp_init(struct rf_2a4m1_mesh_hwmp *h, const rf_2a4m1_mac_addr *self)
{
	if (!h || !self)
		return;
	memset(h, 0, sizeof *h);
	h->self = *self;
	rf_2a4m1_mesh_path_table_init(&h->table);
}

size_t rf_2a4m1_mesh_hwmp_start_preq(struct rf_2a4m1_mesh_hwmp *h, const rf_2a4m1_mac_addr *target, uint32_t path_disc_id,
                            uint8_t ttl, uint32_t lifetime, uint8_t *out, size_t cap)
{
	if (!h || !target || !out)
		return 0;
	h->hwmp_sn++;                                /* freshen our own sequence number */
	struct rf_2a4m1_mesh_preq q;
	memset(&q, 0, sizeof q);
	q.flags = 0;
	q.hop_count = 0;
	q.ttl = ttl;
	q.path_disc_id = path_disc_id;
	q.originator = h->self;
	q.originator_sn = h->hwmp_sn;
	q.lifetime = lifetime;
	q.metric = 0;                                /* accumulates hop-by-hop */
	q.target_count = 1;
	q.targets[0].flags = RF_2A4M1_MESH_PREQ_TARGET_TO | RF_2A4M1_MESH_PREQ_TARGET_USN;
	q.targets[0].addr = *target;
	q.targets[0].hwmp_sn = 0;                    /* unknown target SN */
	return rf_2a4m1_mesh_preq_build(out, cap, &q);
}

static bool rf_2a4m1_mesh_hwmp_disc_seen(const struct rf_2a4m1_mesh_hwmp *h, const rf_2a4m1_mac_addr *orig, uint32_t disc_id)
{
	for (size_t i = 0; i < RF_2A4M1_MESH_HWMP_DISC_CACHE; i++) {
		const struct rf_2a4m1_mesh_hwmp_disc *d = &h->disc[i];
		if (d->valid && d->path_disc_id == disc_id && rf_2a4m1_mac_eq(&d->originator, orig))
			return true;
	}
	return false;
}

static void rf_2a4m1_mesh_hwmp_disc_remember(struct rf_2a4m1_mesh_hwmp *h, const rf_2a4m1_mac_addr *orig, uint32_t disc_id)
{
	struct rf_2a4m1_mesh_hwmp_disc *free_slot = NULL;
	struct rf_2a4m1_mesh_hwmp_disc *lru = NULL;
	for (size_t i = 0; i < RF_2A4M1_MESH_HWMP_DISC_CACHE; i++) {
		struct rf_2a4m1_mesh_hwmp_disc *d = &h->disc[i];
		if (d->valid && d->path_disc_id == disc_id && rf_2a4m1_mac_eq(&d->originator, orig)) {
			d->used_seq = ++h->disc_clock;   /* refresh — still live */
			return;
		}
		if (!d->valid && !free_slot)
			free_slot = d;
		if (d->valid && (!lru || d->used_seq < lru->used_seq))
			lru = d;
	}
	struct rf_2a4m1_mesh_hwmp_disc *slot = free_slot ? free_slot : lru;
	if (!slot)
		return;
	slot->valid = true;
	slot->originator = *orig;
	slot->path_disc_id = disc_id;
	slot->used_seq = ++h->disc_clock;
}

rf_2a4m1_s8021x_status rf_2a4m1_mesh_hwmp_rx_preq(struct rf_2a4m1_mesh_hwmp *h, const uint8_t *ie, size_t len,
                                const rf_2a4m1_mac_addr *transmitter, uint32_t link_metric,
                                uint8_t *out, size_t cap, size_t *out_len)
{
	if (!h || !ie || !transmitter)
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (out_len)
		*out_len = 0;
	struct rf_2a4m1_mesh_preq q;
	if (!rf_2a4m1_mesh_preq_parse(ie, len, &q))
		return RF_2A4M1_S8021X_ERR_INVAL;

	/* A PREQ claiming to ORIGINATE from our own address is spoofed by definition — we never
	 * sent it. Accepting it installs a path whose destination is our own MAC via the
	 * attacker: a forwarding loop, and an interception primitive for anything that resolves
	 * our address through the path table. §14.10 requires this check and mac80211 makes it
	 * explicitly. */
	if (rf_2a4m1_mac_eq(&q.originator, &h->self))
		return RF_2A4M1_S8021X_ERR_INVAL;

	/* TTL gate. A PREQ that has exhausted its TTL is dead; accepting it would still
	 * write the reverse path and answer with a PREP that re-seeds a dead discovery. */
	if (q.ttl == 0)
		return RF_2A4M1_S8021X_ERR_INVAL;

	bool seen = rf_2a4m1_mesh_hwmp_disc_seen(h, &q.originator, q.path_disc_id);
	rf_2a4m1_mesh_hwmp_disc_remember(h, &q.originator, q.path_disc_id);

	/* Install/refresh the REVERSE path to the PREQ originator via the transmitter. */
	uint32_t acc_metric = rf_2a4m1_mesh_metric_add(q.metric, link_metric);   /* saturating — no overflow wrap */
	uint8_t  hops = (uint8_t)(q.hop_count + 1);
	bool better = rf_2a4m1_mesh_path_update(&h->table, &q.originator, transmitter, q.originator_sn,
	                               acc_metric, hops, q.lifetime);

	/* a discovery floods, so the same (originator, path_disc_id) arrives once per
	 * neighbour, and the first copy to arrive is not always the one with the best metric. The
	 * freshness rule above takes a better copy. A copy that changed nothing, which includes
	 * every replay, gets no second PREP. */
	if (seen && !better)
		return RF_2A4M1_S8021X_OK;

	/* If we are a listed target, answer with a PREP back toward the originator. */
	for (uint8_t i = 0; i < q.target_count; i++) {
		if (!rf_2a4m1_mac_eq(&q.targets[i].addr, &h->self))
			continue;
		if (!out)
			return RF_2A4M1_S8021X_OK;
		/* Freshen our own SN so the PREP carries an up-to-date target SN.
		 * do not let a wire-offered target SN drive ours by an unbounded leap
		 * (attacker could force our SN to stored+2^30). Cap the absorb at MAX_SN_DELTA. */
		if (rf_2a4m1_mesh_hwmp_sn_gt(q.targets[i].hwmp_sn, h->hwmp_sn) &&
		    (int32_t)(q.targets[i].hwmp_sn - h->hwmp_sn) <= (int32_t)RF_2A4M1_MESH_HWMP_MAX_SN_DELTA)
			h->hwmp_sn = q.targets[i].hwmp_sn;
		h->hwmp_sn++;
		struct rf_2a4m1_mesh_prep r;
		memset(&r, 0, sizeof r);
		r.flags = 0;
		r.hop_count = 0;
		/* emit PREP with ttl decremented (exhausted PREQ already rejected above). */
		r.ttl = (uint8_t)(q.ttl - 1);
		r.target = h->self;
		r.target_sn = h->hwmp_sn;
		r.lifetime = q.lifetime;
		r.metric = 0;                        /* accumulates on the way back */
		r.originator = q.originator;
		r.originator_sn = q.originator_sn;
		size_t n = rf_2a4m1_mesh_prep_build(out, cap, &r);
		if (!n)
			return RF_2A4M1_S8021X_ERR_NOSPACE;
		if (out_len)
			*out_len = n;
		return RF_2A4M1_S8021X_OK;
	}
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_mesh_hwmp_rx_prep(struct rf_2a4m1_mesh_hwmp *h, const uint8_t *ie, size_t len,
                                const rf_2a4m1_mac_addr *transmitter, uint32_t link_metric)
{
	if (!h || !ie || !transmitter)
		return RF_2A4M1_S8021X_ERR_INVAL;
	struct rf_2a4m1_mesh_prep r;
	if (!rf_2a4m1_mesh_prep_parse(ie, len, &r))
		return RF_2A4M1_S8021X_ERR_INVAL;
	/* Same reasoning as the PREQ path: a PREP whose TARGET is our own address would install
	 * a route to ourselves via the sender. */
	if (rf_2a4m1_mac_eq(&r.target, &h->self))
		return RF_2A4M1_S8021X_ERR_INVAL;

	/* TTL gate (dead PREP must not install a forward path). */
	if (r.ttl == 0)
		return RF_2A4M1_S8021X_ERR_INVAL;

	/* unsolicited PREP. A PREP is only meaningful if we originated the matching PREQ
	 * (originator == self) or we previously installed a reverse path to the PREQ originator
	 * (we are on the return path). Without this, any radio-range station installs an arbitrary
	 * forward path by forging a PREP with a high target_sn. */
	if (!rf_2a4m1_mac_eq(&r.originator, &h->self) &&
	    rf_2a4m1_mesh_path_lookup(&h->table, &r.originator) == NULL)
		return RF_2A4M1_S8021X_ERR_REJECTED;

	/* Install/refresh the FORWARD path to the PREP target via the transmitter. */
	uint32_t acc_metric = rf_2a4m1_mesh_metric_add(r.metric, link_metric);   /* saturating — no overflow wrap */
	uint8_t  hops = (uint8_t)(r.hop_count + 1);
	rf_2a4m1_mesh_path_update(&h->table, &r.target, transmitter, r.target_sn, acc_metric,
	                 hops, r.lifetime);
	return RF_2A4M1_S8021X_OK;
}

int rf_2a4m1_mesh_hwmp_rx_perr(struct rf_2a4m1_mesh_hwmp *h, const uint8_t *ie, size_t len,
                      const rf_2a4m1_mac_addr *transmitter)
{
	if (!h || !ie || !transmitter)
		return -1;
	struct rf_2a4m1_mesh_perr e;
	if (!rf_2a4m1_mesh_perr_parse(ie, len, &e))
		return -1;
	/* TTL gate. */
	if (e.ttl == 0)
		return -1;
	int n = 0;
	for (uint8_t i = 0; i < e.dest_count; i++) {
		const struct rf_2a4m1_mesh_perr_dest *d = &e.dests[i];
		struct rf_2a4m1_mesh_path *cur = rf_2a4m1_mesh_path_lookup(&h->table, &d->addr);
		if (!cur)
			continue;
		/* only the current next_hop may tear this path down. Without a transmitter
		 * parameter the check was unexpressible; any TA could PERR any dest. */
		if (!rf_2a4m1_mac_eq(transmitter, &cur->next_hop))
			continue;
		/* enforce the per-dest hwmp_sn that was previously parsed and ignored.
		 * A PERR whose SN is strictly older than the path's remembered SN is a stale or
		 * replayed error and must not tear the fresher route down. The element has no
		 * "SN present" flag (its only flag is Address Extension): SN 0 means unknown, and
		 * then the invalidate is unconditional (still needs next_hop match above). */
		if (d->hwmp_sn != 0 && rf_2a4m1_mesh_hwmp_sn_gt(cur->sn, d->hwmp_sn))
			continue;   /* stale PERR — path is fresher */
		if (rf_2a4m1_mesh_path_invalidate(&h->table, &d->addr))
			n++;
	}
	return n;
}

size_t rf_2a4m1_mesh_id_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_id *m)
{
	if (!out || !m || m->len > RF_2A4M1_MESH_MAX_ID_LEN || cap < (size_t)(2 + m->len))
		return 0;
	out[0] = RF_2A4M1_MESH_EID_ID;
	out[1] = m->len;
	if (m->len)
		memcpy(&out[2], m->id, m->len);
	return (size_t)(2 + m->len);
}

bool rf_2a4m1_mesh_id_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_mesh_id *m)
{
	if (!ie || !m || len < 2)
		return false;
	if (ie[0] != RF_2A4M1_MESH_EID_ID)
		return false;
	uint8_t l = ie[1];
	if (l > RF_2A4M1_MESH_MAX_ID_LEN || (size_t)(2 + l) > len)
		return false;
	m->len = l;
	memset(m->id, 0, sizeof m->id);
	if (l)
		memcpy(m->id, &ie[2], l);
	return true;
}

size_t rf_2a4m1_mesh_config_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_config *c)
{
	if (!out || !c || cap < 2 + RF_2A4M1_MESH_CONFIG_BODY)
		return 0;
	out[0] = RF_2A4M1_MESH_EID_CONFIG;
	out[1] = RF_2A4M1_MESH_CONFIG_BODY;
	out[2] = c->path_sel_proto;
	out[3] = c->path_sel_metric;
	out[4] = c->congestion_ctrl;
	out[5] = c->sync_method;
	out[6] = c->auth_proto;
	out[7] = c->formation_info;
	out[8] = c->capability;
	return 2 + RF_2A4M1_MESH_CONFIG_BODY;
}

bool rf_2a4m1_mesh_config_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_mesh_config *c)
{
	if (!ie || !c || len < 2 + RF_2A4M1_MESH_CONFIG_BODY)
		return false;
	if (ie[0] != RF_2A4M1_MESH_EID_CONFIG || ie[1] != RF_2A4M1_MESH_CONFIG_BODY)
		return false;
	c->path_sel_proto  = ie[2];
	c->path_sel_metric = ie[3];
	c->congestion_ctrl = ie[4];
	c->sync_method     = ie[5];
	c->auth_proto      = ie[6];
	c->formation_info  = ie[7];
	c->capability      = ie[8];
	return true;
}

size_t rf_2a4m1_mesh_peering_ie_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_peering_ie *p)
{
	if (!out || !p)
		return 0;
	/* body = proto(2) + local(2) [+ peer(2)] [+ reason(2)] [+ pmk(16)] */
	size_t body = 4;
	if (p->has_peer_link_id) body += 2;
	if (p->has_reason)       body += 2;
	if (p->has_pmk)          body += RF_2A4M1_MESH_PMK_LEN;
	if (body > 255 || cap < 2 + body)
		return 0;
	size_t o = 0;
	out[o++] = RF_2A4M1_MESH_EID_PEERING_MGMT;
	out[o++] = (uint8_t)body;
	rf_2a4m1_put_le16(&out[o], p->protocol_id);   o += 2;
	rf_2a4m1_put_le16(&out[o], p->local_link_id); o += 2;
	if (p->has_peer_link_id) { rf_2a4m1_put_le16(&out[o], p->peer_link_id); o += 2; }
	if (p->has_reason)       { rf_2a4m1_put_le16(&out[o], p->reason);       o += 2; }
	if (p->has_pmk)          { memcpy(&out[o], p->pmk, RF_2A4M1_MESH_PMK_LEN);   o += RF_2A4M1_MESH_PMK_LEN; }
	return o;
}

bool rf_2a4m1_mesh_peering_ie_parse(const uint8_t *ie, size_t len, enum rf_2a4m1_mesh_mpm_kind kind,
                           struct rf_2a4m1_mesh_peering_ie *p)
{
	if (!ie || !p || len < 2)
		return false;
	if (ie[0] != RF_2A4M1_MESH_EID_PEERING_MGMT)
		return false;
	size_t body = ie[1];
	if ((size_t)(2 + body) > len || body < 4)
		return false;

	memset(p, 0, sizeof *p);
	/* Determine field presence from the frame kind + the body length. */
	bool peer = false, reason = false, pmk = false;
	switch (kind) {
	case RF_2A4M1_MESH_MPM_OPEN:
		/* proto(2)+local(2) [+pmk(16)] → body 4 or 20 */
		if (body == 4)       { }
		else if (body == 20) { pmk = true; }
		else return false;
		break;
	case RF_2A4M1_MESH_MPM_CONFIRM:
		/* proto(2)+local(2)+peer(2) [+pmk(16)] → body 6 or 22 */
		if (body == 6)       { peer = true; }
		else if (body == 22) { peer = true; pmk = true; }
		else return false;
		break;
	case RF_2A4M1_MESH_MPM_CLOSE:
		/* proto(2)+local(2)[+peer(2)]+reason(2)[+pmk(16)] → 6 / 8 / 22 / 24 */
		if      (body == 6)  { reason = true; }
		else if (body == 8)  { peer = true; reason = true; }
		else if (body == 22) { reason = true; pmk = true; }
		else if (body == 24) { peer = true; reason = true; pmk = true; }
		else return false;
		break;
	default:
		return false;
	}

	size_t o = 2;
	p->protocol_id   = rf_2a4m1_get_le16(&ie[o]); o += 2;
	p->local_link_id = rf_2a4m1_get_le16(&ie[o]); o += 2;
	if (peer)   { p->has_peer_link_id = true; p->peer_link_id = rf_2a4m1_get_le16(&ie[o]); o += 2; }
	if (reason) { p->has_reason = true;       p->reason = rf_2a4m1_get_le16(&ie[o]);       o += 2; }
	if (pmk)    { p->has_pmk = true;          memcpy(p->pmk, &ie[o], RF_2A4M1_MESH_PMK_LEN);    o += RF_2A4M1_MESH_PMK_LEN; }
	return true;
}

static size_t rf_2a4m1_mesh_sp_hdr(uint8_t *out, size_t cap, uint8_t action)
{
	if (cap < 2)
		return 0;
	out[0] = RF_2A4M1_MESH_CAT_SELF_PROTECTED;
	out[1] = action;
	return 2;
}

static size_t rf_2a4m1_mesh_sp_check(const uint8_t *in, size_t len, uint8_t action)
{
	if (len < 2 || in[0] != RF_2A4M1_MESH_CAT_SELF_PROTECTED || in[1] != action)
		return 0;
	return 2;
}

size_t rf_2a4m1_mesh_open_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_open_frame *f)
{
	if (!out || !f)
		return 0;
	/* Self-Protected header then Capability(2,LE) + MeshID / MeshConfig / MPM element builders
	 * folded into the live tail. The sp-hdr + the old cap<p+2 prologue fold into the sticky-error
	 * cursor; a sub-build 0 (overflow / NULL) stays a hard reject (old `if (!n) return 0`). */
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	size_t h = rf_2a4m1_mesh_sp_hdr(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), RF_2A4M1_MESH_SP_ACT_OPEN);
	if (!h)
		return 0;
	rf_2a4m1_wr_advance(&w, h);
	rf_2a4m1_wr_le16(&w, f->capability);
	size_t n;
	n = rf_2a4m1_mesh_id_build(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), &f->mid);         if (!n) return 0; rf_2a4m1_wr_advance(&w, n);
	n = rf_2a4m1_mesh_config_build(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), &f->cfg);     if (!n) return 0; rf_2a4m1_wr_advance(&w, n);
	n = rf_2a4m1_mesh_peering_ie_build(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), &f->mpm); if (!n) return 0; rf_2a4m1_wr_advance(&w, n);
	return rf_2a4m1_wr_done(&w);
}

static const uint8_t *rf_2a4m1_mesh_find_ie(const uint8_t *ies, size_t len, uint8_t eid, size_t *elen)
{
	while (len >= 2 && (size_t)2 + ies[1] <= len) {
		if (ies[0] == eid) {
			*elen = (size_t)2 + ies[1];
			return ies;
		}
		len -= (size_t)2 + ies[1];
		ies += (size_t)2 + ies[1];
	}
	return NULL;
}

static bool rf_2a4m1_mesh_parse_ies(const uint8_t *ies, size_t len, enum rf_2a4m1_mesh_mpm_kind kind,
                           struct rf_2a4m1_mesh_id *mid, struct rf_2a4m1_mesh_config *cfg,
                           struct rf_2a4m1_mesh_peering_ie *mpm)
{
	size_t n = 0;
	const uint8_t *e = rf_2a4m1_mesh_find_ie(ies, len, RF_2A4M1_MESH_EID_ID, &n);
	if (!e || !rf_2a4m1_mesh_id_parse(e, n, mid))
		return false;
	if (cfg) {
		e = rf_2a4m1_mesh_find_ie(ies, len, RF_2A4M1_MESH_EID_CONFIG, &n);
		if (!e || !rf_2a4m1_mesh_config_parse(e, n, cfg))
			return false;
	}
	e = rf_2a4m1_mesh_find_ie(ies, len, RF_2A4M1_MESH_EID_PEERING_MGMT, &n);
	return e && rf_2a4m1_mesh_peering_ie_parse(e, n, kind, mpm);
}

bool rf_2a4m1_mesh_open_parse(const uint8_t *in, size_t len, struct rf_2a4m1_mesh_open_frame *f)
{
	if (!in || !f)
		return false;
	size_t p = rf_2a4m1_mesh_sp_check(in, len, RF_2A4M1_MESH_SP_ACT_OPEN);
	if (!p || len < p + 2)
		return false;
	f->capability = rf_2a4m1_get_le16(&in[p]); p += 2;
	return rf_2a4m1_mesh_parse_ies(&in[p], len - p, RF_2A4M1_MESH_MPM_OPEN, &f->mid, &f->cfg, &f->mpm);
}

size_t rf_2a4m1_mesh_confirm_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_confirm_frame *f)
{
	if (!out || !f)
		return 0;
	/* Self-Protected header then Capability(2,LE) + AID(2,LE) + MeshID / MeshConfig / MPM element
	 * builders folded into the live tail. sp-hdr + old cap<p+4 prologue fold into the cursor. */
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	size_t h = rf_2a4m1_mesh_sp_hdr(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), RF_2A4M1_MESH_SP_ACT_CONFIRM);
	if (!h)
		return 0;
	rf_2a4m1_wr_advance(&w, h);
	rf_2a4m1_wr_le16(&w, f->capability);
	rf_2a4m1_wr_le16(&w, f->aid);
	size_t n;
	n = rf_2a4m1_mesh_id_build(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), &f->mid);         if (!n) return 0; rf_2a4m1_wr_advance(&w, n);
	n = rf_2a4m1_mesh_config_build(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), &f->cfg);     if (!n) return 0; rf_2a4m1_wr_advance(&w, n);
	n = rf_2a4m1_mesh_peering_ie_build(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), &f->mpm); if (!n) return 0; rf_2a4m1_wr_advance(&w, n);
	return rf_2a4m1_wr_done(&w);
}

bool rf_2a4m1_mesh_confirm_parse(const uint8_t *in, size_t len, struct rf_2a4m1_mesh_confirm_frame *f)
{
	if (!in || !f)
		return false;
	size_t p = rf_2a4m1_mesh_sp_check(in, len, RF_2A4M1_MESH_SP_ACT_CONFIRM);
	if (!p || len < p + 4)
		return false;
	f->capability = rf_2a4m1_get_le16(&in[p]); p += 2;
	f->aid        = rf_2a4m1_get_le16(&in[p]); p += 2;
	return rf_2a4m1_mesh_parse_ies(&in[p], len - p, RF_2A4M1_MESH_MPM_CONFIRM, &f->mid, &f->cfg, &f->mpm);
}

size_t rf_2a4m1_mesh_close_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_close_frame *f)
{
	if (!out || !f)
		return 0;
	/* Self-Protected header then MeshID + MPM element builders folded into the live tail. sp-hdr
	 * folds into the cursor; a sub-build 0 stays a hard reject (old `if (!n) return 0`). */
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	size_t h = rf_2a4m1_mesh_sp_hdr(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), RF_2A4M1_MESH_SP_ACT_CLOSE);
	if (!h)
		return 0;
	rf_2a4m1_wr_advance(&w, h);
	size_t n;
	n = rf_2a4m1_mesh_id_build(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), &f->mid);         if (!n) return 0; rf_2a4m1_wr_advance(&w, n);
	n = rf_2a4m1_mesh_peering_ie_build(rf_2a4m1_wr_tail(&w), rf_2a4m1_wr_avail(&w), &f->mpm); if (!n) return 0; rf_2a4m1_wr_advance(&w, n);
	return rf_2a4m1_wr_done(&w);
}

bool rf_2a4m1_mesh_close_parse(const uint8_t *in, size_t len, struct rf_2a4m1_mesh_close_frame *f)
{
	if (!in || !f)
		return false;
	size_t p = rf_2a4m1_mesh_sp_check(in, len, RF_2A4M1_MESH_SP_ACT_CLOSE);
	if (!p)
		return false;
	return rf_2a4m1_mesh_parse_ies(&in[p], len - p, RF_2A4M1_MESH_MPM_CLOSE, &f->mid, NULL, &f->mpm);
}

void rf_2a4m1_mesh_peer_init(struct rf_2a4m1_mesh_peer *p, const rf_2a4m1_mac_addr *self, const rf_2a4m1_mac_addr *peer,
                    const struct rf_2a4m1_mesh_id *mid, const struct rf_2a4m1_mesh_config *cfg,
                    uint16_t local_link_id)
{
	if (!p || !self || !peer || !mid || !cfg)
		return;
	memset(p, 0, sizeof *p);
	p->state = RF_2A4M1_MESH_MPM_IDLE;
	p->self = *self;
	p->peer = *peer;
	p->mid = *mid;
	p->cfg = *cfg;
	p->local_link_id = local_link_id;
	p->max_retries = RF_2A4M1_MESH_MPM_DEFAULT_MAX_RETRIES;
}

static void rf_2a4m1_mesh_fill_open(const struct rf_2a4m1_mesh_peer *p, struct rf_2a4m1_mesh_open_frame *o)
{
	memset(o, 0, sizeof *o);
	o->capability = p->capability;
	o->mid = p->mid;
	o->cfg = p->cfg;
	o->mpm.protocol_id = RF_2A4M1_MESH_MPM_PROTO_MPM;
	o->mpm.local_link_id = p->local_link_id;
}

static void rf_2a4m1_mesh_fill_confirm(const struct rf_2a4m1_mesh_peer *p, struct rf_2a4m1_mesh_confirm_frame *c)
{
	memset(c, 0, sizeof *c);
	c->capability = p->capability;
	c->aid = p->aid;
	c->mid = p->mid;
	c->cfg = p->cfg;
	c->mpm.protocol_id = RF_2A4M1_MESH_MPM_PROTO_MPM;
	c->mpm.local_link_id = p->local_link_id;
	c->mpm.has_peer_link_id = true;
	c->mpm.peer_link_id = p->peer_link_id;
}

size_t rf_2a4m1_mesh_mpm_open(struct rf_2a4m1_mesh_peer *p, uint8_t *out, size_t cap)
{
	if (!p || !out || p->state != RF_2A4M1_MESH_MPM_IDLE)
		return 0;
	struct rf_2a4m1_mesh_open_frame o;
	rf_2a4m1_mesh_fill_open(p, &o);
	size_t n = rf_2a4m1_mesh_open_build(out, cap, &o);
	if (!n)
		return 0;
	p->state = RF_2A4M1_MESH_MPM_OPN_SNT;
	p->retries = 0;
	return n;
}

static bool rf_2a4m1_mesh_scope_ok(const struct rf_2a4m1_mesh_peer *p, const struct rf_2a4m1_mesh_id *mid,
                          const struct rf_2a4m1_mesh_config *cfg)
{
	if (!rf_2a4m1_mesh_id_eq(mid, &p->mid))
		return false;
	/* The path-selection protocol + metric + auth protocol must match for a peering to
	 * form (a configuration-policy check, §14.3). */
	if (cfg->path_sel_proto != p->cfg.path_sel_proto ||
	    cfg->path_sel_metric != p->cfg.path_sel_metric ||
	    cfg->auth_proto != p->cfg.auth_proto)
		return false;
	return true;
}

static rf_2a4m1_s8021x_status rf_2a4m1_mesh_rx_open(struct rf_2a4m1_mesh_peer *p, const uint8_t *in, size_t len,
                                  uint8_t *out, size_t cap, size_t *out_len)
{
	struct rf_2a4m1_mesh_open_frame o;
	if (!rf_2a4m1_mesh_open_parse(in, len, &o))
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (!rf_2a4m1_mesh_scope_ok(p, &o.mid, &o.cfg))
		return RF_2A4M1_S8021X_ERR_REJECTED;
	if (o.mpm.protocol_id != RF_2A4M1_MESH_MPM_PROTO_MPM)
		return RF_2A4M1_S8021X_ERR_REJECTED;

	/* An Open is only meaningful once we have actively opened (symmetric formation). */
	if (p->state == RF_2A4M1_MESH_MPM_IDLE || p->state == RF_2A4M1_MESH_MPM_HOLDING)
		return RF_2A4M1_S8021X_ERR_STATE;

	/* Record / confirm the peer's link id. */
	if (p->have_peer_link_id && p->peer_link_id != o.mpm.local_link_id)
		return RF_2A4M1_S8021X_ERR_REJECTED;   /* a second, contradictory Open */
	p->peer_link_id = o.mpm.local_link_id;
	p->have_peer_link_id = true;

	/* Emit a Confirm echoing the peer's link id. */
	struct rf_2a4m1_mesh_confirm_frame c;
	rf_2a4m1_mesh_fill_confirm(p, &c);
	size_t n = rf_2a4m1_mesh_confirm_build(out, cap, &c);
	if (!n)
		return RF_2A4M1_S8021X_ERR_NOSPACE;
	if (out_len)
		*out_len = n;

	/* Transition per §14.3: an OPN_ACPT event. */
	switch (p->state) {
	case RF_2A4M1_MESH_MPM_OPN_SNT:  p->state = RF_2A4M1_MESH_MPM_OPN_RCVD; break;
	case RF_2A4M1_MESH_MPM_CNF_RCVD: p->state = RF_2A4M1_MESH_MPM_ESTAB;    break;
	case RF_2A4M1_MESH_MPM_OPN_RCVD: /* retransmit our Confirm, stay */ break;
	case RF_2A4M1_MESH_MPM_ESTAB:    /* retransmit our Confirm, stay */ break;
	default: break;
	}
	return RF_2A4M1_S8021X_OK;
}

static rf_2a4m1_s8021x_status rf_2a4m1_mesh_rx_confirm(struct rf_2a4m1_mesh_peer *p, const uint8_t *in, size_t len)
{
	struct rf_2a4m1_mesh_confirm_frame c;
	if (!rf_2a4m1_mesh_confirm_parse(in, len, &c))
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (!rf_2a4m1_mesh_scope_ok(p, &c.mid, &c.cfg))
		return RF_2A4M1_S8021X_ERR_REJECTED;
	if (c.mpm.protocol_id != RF_2A4M1_MESH_MPM_PROTO_MPM || !c.mpm.has_peer_link_id)
		return RF_2A4M1_S8021X_ERR_REJECTED;

	/* A Confirm is only meaningful once we have actively opened (symmetric formation),
	 * mirroring mesh_rx_open. Reject a Confirm in IDLE/HOLDING BEFORE recording any peer
	 * link id — otherwise a spoofed Confirm (echoing our local link id) poisons
	 * peer_link_id/have_peer_link_id on a frame we reject, breaking the "state UNCHANGED on
	 * reject" contract and blocking the later genuine peering. */
	if (p->state == RF_2A4M1_MESH_MPM_IDLE || p->state == RF_2A4M1_MESH_MPM_HOLDING)
		return RF_2A4M1_S8021X_ERR_STATE;

	/* The Confirm must echo OUR local link id in its Peer Link ID field. */
	if (c.mpm.peer_link_id != p->local_link_id)
		return RF_2A4M1_S8021X_ERR_REJECTED;
	/* And its Local Link ID must match the peer id we recorded from its Open (if any). */
	if (p->have_peer_link_id && c.mpm.local_link_id != p->peer_link_id)
		return RF_2A4M1_S8021X_ERR_REJECTED;
	if (!p->have_peer_link_id) {
		p->peer_link_id = c.mpm.local_link_id;
		p->have_peer_link_id = true;
	}

	switch (p->state) {
	case RF_2A4M1_MESH_MPM_OPN_SNT:  p->state = RF_2A4M1_MESH_MPM_CNF_RCVD; break;   /* CNF before the peer's Open */
	case RF_2A4M1_MESH_MPM_OPN_RCVD: p->state = RF_2A4M1_MESH_MPM_ESTAB;    break;   /* the peering completes */
	case RF_2A4M1_MESH_MPM_CNF_RCVD: /* duplicate Confirm, stay */ break;
	case RF_2A4M1_MESH_MPM_ESTAB:    /* duplicate Confirm, stay */ break;
	default:
		return RF_2A4M1_S8021X_ERR_STATE;
	}
	return RF_2A4M1_S8021X_OK;
}

static rf_2a4m1_s8021x_status rf_2a4m1_mesh_rx_close(struct rf_2a4m1_mesh_peer *p, const uint8_t *in, size_t len)
{
	struct rf_2a4m1_mesh_close_frame c;
	if (!rf_2a4m1_mesh_close_parse(in, len, &c))
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (!rf_2a4m1_mesh_id_eq(&c.mid, &p->mid))
		return RF_2A4M1_S8021X_ERR_REJECTED;
	if (!c.mpm.has_reason)
		return RF_2A4M1_S8021X_ERR_REJECTED;
	/* If a Peer Link ID is present it must reference our link; the sender's Local Link ID
	 * must match the peer id we recorded (when we have one). */
	if (c.mpm.has_peer_link_id && c.mpm.peer_link_id != p->local_link_id)
		return RF_2A4M1_S8021X_ERR_REJECTED;
	if (p->have_peer_link_id && c.mpm.local_link_id != p->peer_link_id)
		return RF_2A4M1_S8021X_ERR_REJECTED;

	p->close_reason = c.mpm.reason;
	p->state = RF_2A4M1_MESH_MPM_HOLDING;
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_mesh_mpm_rx(struct rf_2a4m1_mesh_peer *p, const rf_2a4m1_mac_addr *src,
                          const uint8_t *in, size_t len,
                          uint8_t *out, size_t cap, size_t *out_len)
{
	if (!p || !in || !src)
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (out_len)
		*out_len = 0;
	/* Source verification : p->peer is the only station allowed to drive this FSM.
	 * Without this check the stored peer address was write-only decoration — any TA could
	 * inject Open/Confirm/Close. The data path on the live HAL already binds TA; the
	 * management path must do the same. */
	if (!rf_2a4m1_mac_eq(src, &p->peer))
		return RF_2A4M1_S8021X_ERR_REJECTED;
	if (len < 2 || in[0] != RF_2A4M1_MESH_CAT_SELF_PROTECTED)
		return RF_2A4M1_S8021X_ERR_INVAL;
	switch (in[1]) {
	case RF_2A4M1_MESH_SP_ACT_OPEN:
		if (!out)
			return RF_2A4M1_S8021X_ERR_INVAL;
		return rf_2a4m1_mesh_rx_open(p, in, len, out, cap, out_len);
	case RF_2A4M1_MESH_SP_ACT_CONFIRM:
		return rf_2a4m1_mesh_rx_confirm(p, in, len);
	case RF_2A4M1_MESH_SP_ACT_CLOSE:
		return rf_2a4m1_mesh_rx_close(p, in, len);
	default:
		return RF_2A4M1_S8021X_ERR_INVAL;
	}
}

size_t rf_2a4m1_mesh_mpm_close(struct rf_2a4m1_mesh_peer *p, uint16_t reason, uint8_t *out, size_t cap)
{
	if (!p || !out)
		return 0;
	struct rf_2a4m1_mesh_close_frame c;
	memset(&c, 0, sizeof c);
	c.mid = p->mid;
	c.mpm.protocol_id = RF_2A4M1_MESH_MPM_PROTO_MPM;
	c.mpm.local_link_id = p->local_link_id;
	if (p->have_peer_link_id) {
		c.mpm.has_peer_link_id = true;
		c.mpm.peer_link_id = p->peer_link_id;
	}
	c.mpm.has_reason = true;
	c.mpm.reason = reason;
	size_t n = rf_2a4m1_mesh_close_build(out, cap, &c);
	if (!n)
		return 0;
	p->close_reason = reason;
	p->state = RF_2A4M1_MESH_MPM_HOLDING;
	return n;
}

void rf_2a4m1_core_timer_table_init(struct rf_2a4m1_core_timer_table *t)
{
	if (!t)
		return;
	t->count = 0u;
}

static void rf_2a4m1_slot_remove_at(struct rf_2a4m1_core_timer_table *t, uint32_t idx)
{
	uint32_t i;

	for (i = idx; i + 1u < t->count; i++)
		t->slots[i] = t->slots[i + 1u];
	t->count--;
}

int rf_2a4m1_core_timer_cancel(struct rf_2a4m1_core_timer_table *t, uint32_t id)
{
	uint32_t i;

	if (!t)
		return 0;
	for (i = 0u; i < t->count; i++) {
		if (t->slots[i].id == id) {
			rf_2a4m1_slot_remove_at(t, i);
			return 1;
		}
	}
	return 0;
}

int rf_2a4m1_core_timer_arm(struct rf_2a4m1_core_timer_table *t, uint32_t id,
		   uint64_t deadline_ms, core_timer_cb_t cb, void *ctx)
{
	uint32_t pos, i;

	if (!t || !cb)
		return -1;

	/* Re-arming an existing id replaces it in place without requiring a free slot. */
	(void)rf_2a4m1_core_timer_cancel(t, id);

	if (t->count >= CORE_TIMER_MAX_SLOTS)
		return -1;

	/* Maintain ascending order by (deadline_ms, id) for deterministic firing. */
	pos = t->count;
	for (i = 0u; i < t->count; i++) {
		if (deadline_ms < t->slots[i].deadline_ms ||
		    (deadline_ms == t->slots[i].deadline_ms && id < t->slots[i].id)) {
			pos = i;
			break;
		}
	}
	for (i = t->count; i > pos; i--)
		t->slots[i] = t->slots[i - 1u];

	t->slots[pos].deadline_ms = deadline_ms;
	t->slots[pos].cb          = cb;
	t->slots[pos].ctx         = ctx;
	t->slots[pos].id          = id;
	t->count++;
	return 0;
}

int rf_2a4m1_core_timer_arm_in(struct rf_2a4m1_core_timer_table *t, uint32_t id,
		      uint64_t now_ms, uint32_t delay_ms,
		      core_timer_cb_t cb, void *ctx)
{
	uint64_t d = (uint64_t)delay_ms;
	uint64_t max_ms = ~(uint64_t)0u;
	uint64_t deadline = (max_ms - now_ms < d) ? max_ms : (now_ms + d);

	return rf_2a4m1_core_timer_arm(t, id, deadline, cb, ctx);
}

int rf_2a4m1_core_timer_pending(const struct rf_2a4m1_core_timer_table *t, uint32_t id)
{
	uint32_t i;

	if (!t)
		return 0;
	for (i = 0u; i < t->count; i++) {
		if (t->slots[i].id == id)
			return 1;
	}
	return 0;
}

int rf_2a4m1_core_timers_next_ms(const struct rf_2a4m1_core_timer_table *t,
			uint64_t *out_deadline_ms)
{
	if (!t || t->count == 0u)
		return 0;
	if (out_deadline_ms)
		*out_deadline_ms = t->slots[0].deadline_ms;
	return 1;
}

uint32_t rf_2a4m1_core_timers_run(struct rf_2a4m1_core_timer_table *t, uint64_t now_ms)
{
	uint32_t fired = 0u;

	if (!t)
		return 0u;
	while (t->count > 0u &&
	       t->slots[0].deadline_ms <= now_ms &&
	       fired < CORE_TIMER_MAX_FIRES_PER_RUN) {
		struct rf_2a4m1_core_timer_slot s = t->slots[0];

		/* Pop before callback so self-rearm / self-cancel / other-cancel are safe. */
		rf_2a4m1_slot_remove_at(t, 0u);
		fired++;
		s.cb(s.ctx, s.id, now_ms);
	}
	return fired;
}

void rf_2a4m1_wnm_sleep_sta_wipe(struct rf_2a4m1_wnm_sleep_sta *s)
{
	if (!s)
		return;
	/* CONTRACT C2 (). This struct holds the GTK and the IGTK a
	 * WNM-Sleep EXIT delivered — the live group keys of the association, not a transient copy —
	 * so it is erased when the association ends, through crypto_wipe() rather than memset()
	 * (at a teardown site nothing reads the struct again, which is precisely when a plain clear
	 * is a dead store the optimizer may drop). The IGTK half goes through pmf_igtk_wipe(), the
	 * same REUSE the install side already makes of pmf_igtk_install() — one erase convention,
	 * not a second one spelled locally.
	 *
	 * The state returns to ACTIVE: a context with no keys must not be left claiming SLEEPING,
	 * because wnm_sleep_sta_exit() would then build an Exit request for a session that is gone. */
	rf_2a4m1_crypto_wipe(s->gtk.rf_2a4m1_key, sizeof s->gtk.rf_2a4m1_key);
	s->gtk.installed = false;
	s->gtk.key_id = 0;
	s->gtk.len = 0;
	rf_2a4m1_crypto_wipe(s->gtk.rsc, WNM_GTK_RSC_LEN);
	rf_2a4m1_pmf_igtk_wipe(&s->igtk);
	rf_2a4m1_pmf_igtk_wipe(&s->bigtk);
	s->bip_suite = 0;
	s->keys_refreshed = false;
	s->igtk_refreshed = false;
	s->bigtk_refreshed = false;
	s->state = RF_2A4M1_WNM_SLEEP_ACTIVE;
	s->dialog_token = 0;
	s->interval = 0;
	s->last_status = WNM_SLEEP_STATUS_ACCEPT;
}

void rf_2a4m1_wnm_sleep_ap_wipe(struct rf_2a4m1_wnm_sleep_ap *a)
{
	if (!a)
		return;
	/* CONTRACT C2. The AP responder holds the CURRENT group keys it hands out on exit — the
	 * GTK plus a raw IGTK (this side keeps the bare 16 octets, not a struct pmf_igtk, because
	 * it never verifies anything with them). Both are erased when the BSS this responder served
	 * goes away. */
	rf_2a4m1_crypto_wipe(a->gtk.rf_2a4m1_key, sizeof a->gtk.rf_2a4m1_key);
	a->gtk.installed = false;
	a->gtk.key_id = 0;
	a->gtk.len = 0;
	rf_2a4m1_crypto_wipe(a->gtk.rsc, WNM_GTK_RSC_LEN);
	rf_2a4m1_crypto_wipe(a->igtk, sizeof a->igtk);
	a->igtk_len = 0;
	a->igtk_key_id = 0;
	a->igtk_ipn = 0;
	rf_2a4m1_crypto_wipe(a->bigtk, sizeof a->bigtk);
	a->bigtk_len = 0;
	a->bigtk_key_id = 0;
	a->bigtk_ipn = 0;
	a->sta_sleeping = false;
}

static void rf_2a4m1_fwc_wr_le16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
}

static void rf_2a4m1_fwc_wr_le32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void rf_2a4m1_wr_le(uint8_t *p, uint64_t v, unsigned n)
{
	for (unsigned i = 0; i < n; i++)
		p[i] = (uint8_t)(v >> (8u * i));
}

static void rf_2a4m1_emit_one_rule(uint8_t *r, uint8_t action, uint16_t offset,
			  const uint8_t *mask_bits, uint32_t mask_bytes,
			  const uint8_t *pattern, uint32_t pat_len)
{
	r[0] = action;
	r[1] = (uint8_t)RF_2A4M1_FW_RULE_OP_MATCH;
	rf_2a4m1_fwc_wr_le16(&r[2], offset);
	r[4] = (uint8_t)pat_len;
	r[5] = 0;
	memset(&r[6], 0, RF_2A4M1_FW_RULE_PAT_MAX);
	memset(&r[6 + RF_2A4M1_FW_RULE_PAT_MAX], 0, RF_2A4M1_FW_RULE_PAT_MAX);
	for (uint32_t i = 0; i < pat_len; i++) {
		uint32_t byte_i = i >> 3, bit_i = i & 7u;
		int set = (byte_i < mask_bytes) && (mask_bits[byte_i] & (1u << bit_i));
		if (set) {
			r[6 + i]                   = 0xff;
			r[6 + RF_2A4M1_FW_RULE_PAT_MAX + i] = pattern[i];
		}
	}
}

int rf_2a4m1_fw_ctrl_identity_ok(const uint32_t *resp, uint32_t nwords, struct rf_2a4m1_fw_ctrl_caps *caps)
{
	if (!resp || nwords < RF_2A4M1_FW_IDENTITY_NWORDS)
		return 0;
	if (resp[0] != (RF_2A4M1_FW_IDENTITY_MAGIC | RF_2A4M1_FW_IDENTITY_ABI))
		return 0;
	if (caps) {
		caps->fw_version = resp[1];
		caps->caps_lo    = resp[2];
		caps->caps_hi    = resp[3];
	}
	return 1;
}

int rf_2a4m1_fw_ctrl_wowlan_to_rule(uint8_t action, uint16_t offset,
			   const uint8_t *mask_bits, uint32_t mask_bytes,
			   const uint8_t *pattern, uint32_t pat_len,
			   uint16_t rule_set_id,
			   uint8_t *out, uint32_t out_max, uint32_t *out_len)
{
	struct rf_2a4m1_fw_ctrl_wow_pat p = { offset, mask_bits, mask_bytes, pattern, pat_len };

	return rf_2a4m1_fw_ctrl_wowlan_to_ruleset(action, &p, 1u, rule_set_id, out, out_max, out_len);
}

int rf_2a4m1_fw_ctrl_wowlan_to_ruleset(uint8_t action, const struct rf_2a4m1_fw_ctrl_wow_pat *pats, uint32_t n,
			      uint16_t rule_set_id, uint8_t *out, uint32_t out_max, uint32_t *out_len)
{
	uint32_t need, i;

	if (action >= RF_2A4M1_FW_RULE_ACT__MAX)
		return RF_2A4M1_FW_CTRL_E_ACTION;
	if (n > RF_2A4M1_FW_RULE_MAX)
		return RF_2A4M1_FW_CTRL_E_NRULES;
	for (i = 0; i < n; i++)
		if (pats[i].pat_len > RF_2A4M1_FW_RULE_PAT_MAX)
			return RF_2A4M1_FW_CTRL_E_PATLEN;
	need = (uint32_t)RF_2A4M1_FW_RULE_HDR_SZ + n * RF_2A4M1_FW_RULE_WIRE_SZ;
	if (out_max < need)
		return RF_2A4M1_FW_CTRL_E_SPACE;

	rf_2a4m1_fwc_wr_le16(&out[0], (uint16_t)RF_2A4M1_FW_RULE_SCHEMA_VER);
	rf_2a4m1_fwc_wr_le16(&out[2], rule_set_id);
	rf_2a4m1_fwc_wr_le16(&out[4], (uint16_t)n);
	for (i = 0; i < n; i++)
		rf_2a4m1_emit_one_rule(&out[RF_2A4M1_FW_RULE_HDR_SZ + i * RF_2A4M1_FW_RULE_WIRE_SZ], action, pats[i].offset,
			      pats[i].mask, pats[i].mask_bytes, pats[i].pattern, pats[i].pat_len);
	*out_len = need;
	return 0;
}

int rf_2a4m1_fw_ctrl_ack_ok(const uint32_t *resp, uint32_t nwords)
{
	return (resp && nwords >= 2u && resp[0] == (RF_2A4M1_FW_IDENTITY_MAGIC | RF_2A4M1_FW_IDENTITY_ABI)) ? 1 : 0;
}

int rf_2a4m1_fw_ctrl_mod_load_desc(uint16_t mod_id, uint8_t hook, uint8_t blob_kind,
			  const uint8_t *blob, uint16_t blob_len,
			  uint8_t *out, uint32_t out_max, uint32_t *out_len)
{
	uint32_t need = (uint32_t)RF_2A4M1_FW_MOD_HDR_SZ + blob_len;

	if (out_max < need)
		return RF_2A4M1_FW_CTRL_E_SPACE;
	rf_2a4m1_fwc_wr_le16(&out[0], (uint16_t)RF_2A4M1_FW_MOD_SCHEMA_VER);
	rf_2a4m1_fwc_wr_le16(&out[2], mod_id);
	rf_2a4m1_fwc_wr_le16(&out[4], (uint16_t)RF_2A4M1_FW_MOD_ABI_VER);
	out[6] = hook;
	out[7] = blob_kind;
	rf_2a4m1_fwc_wr_le16(&out[8], blob_len);
	out[10] = 0;
	out[11] = 0;
	rf_2a4m1_fwc_wr_le32(&out[12], rf_2a4m1_fw_mod_crc32(blob, blob_len));
	memcpy(&out[RF_2A4M1_FW_MOD_HDR_SZ], blob, blob_len);
	*out_len = need;
	return 0;
}

int rf_2a4m1_fw_ctrl_wow_config_build(const uint8_t *kck, const uint8_t *kek, uint8_t akm, uint8_t cipher,
			     uint64_t replay_ctr, const struct rf_2a4m1_fw_ctrl_wow_pmf *pmf,
			     uint8_t *out, uint32_t out_max, uint32_t *out_len)
{
	uint32_t need = pmf ? (uint32_t)RF_2A4M1_FW_WOW_CONFIG_WIRE_WPA3R3_LEN
			    : (uint32_t)RF_2A4M1_FW_WOW_CONFIG_WIRE_LEN;

	if (akm > RF_2A4M1_FW_WOW_AKM_CMAC || cipher > RF_2A4M1_FW_WOW_CIPHER_CCMP128)
		return RF_2A4M1_FW_CTRL_E_ARG;
	if (out_max < need)
		return RF_2A4M1_FW_CTRL_E_SPACE;

	/* Base config (48 octets) */
	memset(out, 0, need);
	memcpy(&out[RF_2A4M1_FW_WOW_CFG_KCK_OFF], kck, RF_2A4M1_FW_WOW_CFG_KEY_LEN);
	memcpy(&out[RF_2A4M1_FW_WOW_CFG_KEK_OFF], kek, RF_2A4M1_FW_WOW_CFG_KEY_LEN);
	out[RF_2A4M1_FW_WOW_CFG_AKM_OFF]    = akm;
	out[RF_2A4M1_FW_WOW_CFG_CIPHER_OFF] = cipher;
	rf_2a4m1_wr_le(&out[RF_2A4M1_FW_WOW_CFG_REPLAY_OFF], replay_ctr, 8);

	/* Extended (WPA3-R3) IGTK/BIGTK block (octets 48..96) */
	if (pmf) {
		out[RF_2A4M1_FW_WOW_CFG_MFP_OFF]         = pmf->mfp_active;
		out[RF_2A4M1_FW_WOW_CFG_BEACONPROT_OFF]  = pmf->beacon_prot;
		out[RF_2A4M1_FW_WOW_CFG_IGTK_KEYID_OFF]  = pmf->igtk_keyid;
		out[RF_2A4M1_FW_WOW_CFG_BIGTK_KEYID_OFF] = pmf->bigtk_keyid;
		rf_2a4m1_wr_le(&out[RF_2A4M1_FW_WOW_CFG_IGTK_IPN_OFF],  pmf->igtk_ipn,  6);
		rf_2a4m1_wr_le(&out[RF_2A4M1_FW_WOW_CFG_BIGTK_IPN_OFF], pmf->bigtk_ipn, 6);
		if (pmf->igtk)
			memcpy(&out[RF_2A4M1_FW_WOW_CFG_IGTK_OFF],  pmf->igtk,  RF_2A4M1_FW_WOW_CFG_KEY_LEN);
		if (pmf->bigtk)
			memcpy(&out[RF_2A4M1_FW_WOW_CFG_BIGTK_OFF], pmf->bigtk, RF_2A4M1_FW_WOW_CFG_KEY_LEN);
	}
	*out_len = need;
	return 0;
}

uint32_t rf_2a4m1_fw_mod_crc32(const uint8_t *p, uint32_t n)
{
	uint32_t c = 0xffffffffu;
	for (uint32_t i = 0; i < n; i++) {
		c ^= p[i];
		for (int k = 0; k < 8; k++)
			c = (c >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(c & 1u)));
	}
	return c ^ 0xffffffffu;
}

void rf_2a4m1_fw_wow_pat_init(struct rf_2a4m1_fw_wow_pat_ctx *ctx, const uint8_t our_mac[6])
{
	if (!ctx)
		return;
	memset(ctx, 0, sizeof(*ctx));
	if (our_mac)
		memcpy(ctx->our_mac, our_mac, 6u);
	ctx->last_wakeup.pattern_idx = -1;
}

void rf_2a4m1_fw_wow_pat_arm(struct rf_2a4m1_fw_wow_pat_ctx *ctx, uint32_t triggers)
{
	if (!ctx)
		return;
	ctx->triggers = triggers;
	ctx->armed = true;
	ctx->last_wakeup.trigger = 0u;
	ctx->last_wakeup.pattern_idx = -1;
}

void rf_2a4m1_fw_wow_pat_disarm(struct rf_2a4m1_fw_wow_pat_ctx *ctx)
{
	if (!ctx)
		return;
	ctx->armed = false;
}

int rf_2a4m1_fw_wow_pat_add(struct rf_2a4m1_fw_wow_pat_ctx *ctx,
                   const uint8_t *pattern, const uint8_t *mask,
                   size_t len, uint16_t pkt_offset)
{
	struct rf_2a4m1_fw_wow_pattern *p;
	size_t mask_len;
	int idx;

	if (!ctx || !pattern || !mask || len == 0u || len > RF_2A4M1_FW_WOW_MAX_PAT_LEN)
		return -1;
	if (ctx->n_patterns >= RF_2A4M1_FW_WOW_MAX_PATTERNS)
		return -1;

	idx = (int)ctx->n_patterns++;
	p = &ctx->patterns[idx];
	memset(p, 0, sizeof(*p));
	memcpy(p->pattern, pattern, len);
	mask_len = (len + 7u) / 8u;
	memcpy(p->mask, mask, mask_len);
	p->len = (uint16_t)len;
	p->pkt_offset = pkt_offset;
	p->valid = true;
	return idx;
}

static bool rf_2a4m1_fw_wow_is_magic_pkt(const uint8_t *eth, size_t eth_len,
                                const uint8_t mac[6])
{
	/* Magic Packet = 6x 0xFF followed by 16x our_mac (102 bytes total). */
	size_t i, r, b;

	if (eth_len < 14u + 102u)
		return false;

	for (i = 14u; i + 102u <= eth_len; i++) {
		bool sync_ok = true;

		for (b = 0; b < 6u; b++) {
			if (eth[i + b] != 0xffu) {
				sync_ok = false;
				break;
			}
		}
		if (!sync_ok)
			continue;

		bool mac_ok = true;
		for (r = 0; r < 16u && mac_ok; r++) {
			const uint8_t *p = eth + i + 6u + r * 6u;
			for (b = 0; b < 6u; b++) {
				if (p[b] != mac[b]) {
					mac_ok = false;
					break;
				}
			}
		}
		if (mac_ok)
			return true;
	}
	return false;
}

static bool rf_2a4m1_fw_wow_match_pattern(const struct rf_2a4m1_fw_wow_pattern *p,
                                 const uint8_t *eth, size_t eth_len)
{
	size_t i;

	if (!p->valid || p->len == 0u)
		return false;
	if ((size_t)p->pkt_offset + (size_t)p->len > eth_len)
		return false;

	for (i = 0; i < (size_t)p->len; i++) {
		if ((p->mask[i >> 3] & (uint8_t)(1u << (i & 7u))) != 0u) {
			if (eth[(size_t)p->pkt_offset + i] != p->pattern[i])
				return false;
		}
	}
	return true;
}

static void rf_2a4m1_fw_wow_record(struct rf_2a4m1_fw_wow_pat_ctx *ctx, uint32_t trig,
                          int16_t pat_idx, struct rf_2a4m1_fw_wow_wakeup *out)
{
	ctx->last_wakeup.trigger = trig;
	ctx->last_wakeup.pattern_idx = pat_idx;
	ctx->wakeups_fired++;
	if (out)
		*out = ctx->last_wakeup;
}

bool rf_2a4m1_fw_wow_pat_eval_eth(struct rf_2a4m1_fw_wow_pat_ctx *ctx,
                         const uint8_t *eth, size_t eth_len,
                         struct rf_2a4m1_fw_wow_wakeup *out)
{
	uint16_t ethertype;
	uint8_t i;

	if (!ctx || !ctx->armed || !eth || eth_len < 14u)
		return false;

	ethertype = (uint16_t)(((uint16_t)eth[12] << 8) | eth[13]);

	/* 1. EAPOL checks (0x888e): EAP-Identity-Request and 4-Way Handshake. */
	if (ethertype == 0x888eu && eth_len >= 18u) {
		uint8_t eapol_type = eth[15];

		/* EAPOL-Packet (0) + EAP Code=Request (1) + Type=Identity (1). */
		if ((ctx->triggers & RF_2A4M1_FW_WOW_TRIG_EAP_IDENT_REQ) != 0u &&
		    eapol_type == 0u && eth_len >= 23u &&
		    eth[18] == 1u && eth[22] == 1u) {
			rf_2a4m1_fw_wow_record(ctx, RF_2A4M1_FW_WOW_TRIG_EAP_IDENT_REQ, -1, out);
			return true;
		}
		/* EAPOL-Key (3). */
		if ((ctx->triggers & RF_2A4M1_FW_WOW_TRIG_4WAY_HANDSHAKE) != 0u &&
		    eapol_type == 3u) {
			rf_2a4m1_fw_wow_record(ctx, RF_2A4M1_FW_WOW_TRIG_4WAY_HANDSHAKE, -1, out);
			return true;
		}
	}

	/* 2. Magic Packet check. */
	if ((ctx->triggers & RF_2A4M1_FW_WOW_TRIG_MAGIC_PKT) != 0u &&
	    rf_2a4m1_fw_wow_is_magic_pkt(eth, eth_len, ctx->our_mac)) {
		rf_2a4m1_fw_wow_record(ctx, RF_2A4M1_FW_WOW_TRIG_MAGIC_PKT, -1, out);
		return true;
	}

	/* 3. Masked byte patterns (first match wins, matching nl80211). */
	if ((ctx->triggers & RF_2A4M1_FW_WOW_TRIG_PATTERNS) != 0u) {
		for (i = 0; i < ctx->n_patterns; i++) {
			if (rf_2a4m1_fw_wow_match_pattern(&ctx->patterns[i], eth, eth_len)) {
				rf_2a4m1_fw_wow_record(ctx, RF_2A4M1_FW_WOW_TRIG_PATTERNS, (int16_t)i, out);
				return true;
			}
		}
	}

	ctx->pkts_suppressed++;
	return false;
}

bool rf_2a4m1_fw_wow_pat_eval_event(struct rf_2a4m1_fw_wow_pat_ctx *ctx, uint32_t event_trig,
                           struct rf_2a4m1_fw_wow_wakeup *out)
{
	const uint32_t valid_events = RF_2A4M1_FW_WOW_TRIG_DISCONNECT |
	                              RF_2A4M1_FW_WOW_TRIG_GTK_REKEY_FAIL |
	                              RF_2A4M1_FW_WOW_TRIG_NET_DETECT |
	                              RF_2A4M1_FW_WOW_TRIG_ARP_FAIL;

	if (!ctx || !ctx->armed || (event_trig & valid_events) == 0u)
		return false;
	if ((ctx->triggers & event_trig) == 0u)
		return false;
	rf_2a4m1_fw_wow_record(ctx, event_trig, -1, out);
	return true;
}

