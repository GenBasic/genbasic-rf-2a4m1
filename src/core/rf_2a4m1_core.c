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

/* file-local forward declarations */
static bool rf_2a4m1_fw_wow_is_magic_pkt(const uint8_t *eth, size_t eth_len,
                                const uint8_t mac[6]);
static bool rf_2a4m1_fw_wow_match_pattern(const struct rf_2a4m1_fw_wow_pattern *p,
                                 const uint8_t *eth, size_t eth_len);
static size_t rf_2a4m1_put_bss_body(uint8_t *b, size_t cap, uint64_t timestamp, uint16_t beacon_int,
                           uint16_t cap_info, const uint8_t *ssid, uint8_t ssid_len,
                           uint8_t channel, const uint8_t *rates, uint8_t n_rates,
                           const uint8_t *rsn, uint8_t rsn_len);
static void rf_2a4m1_emit_one_rule(uint8_t *r, uint8_t action, uint16_t offset,
			  const uint8_t *mask_bits, uint32_t mask_bytes,
			  const uint8_t *pattern, uint32_t pat_len);
static void rf_2a4m1_fw_wow_record(struct rf_2a4m1_fw_wow_pat_ctx *ctx, uint32_t trig,
                          int16_t pat_idx, struct rf_2a4m1_fw_wow_wakeup *out);
static void rf_2a4m1_fwc_wr_le16(uint8_t *p, uint16_t v);
static void rf_2a4m1_fwc_wr_le32(uint8_t *p, uint32_t v);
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
	total = (use_qos ? RF_2A4M1_WDS_QOS_HDR_LEN : RF_2A4M1_WDS_HDR_LEN) + RF_2A4M1_WDS_LLC_SNAP_LEN + payload_len;
	if (cap < total)
		return -1;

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

