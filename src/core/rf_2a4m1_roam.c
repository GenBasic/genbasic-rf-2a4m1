// SPDX-License-Identifier: GPL-2.0
//
// rf-2a4m1 -- GPL Wi-Fi driver for MediaTek MT7601U USB silicon.
// roaming MLME (802.11r FT key hierarchy + 802.11k RRM)
//
// Copyright (c) GenBasic.
// Licensed under the GNU General Public License, version 2.
//
// This file is machine-generated. Do not hand-edit.


#include "rf_2a4m1_core.h"

/* file-scope constants + helper types */
#define RF_2A4M1_FTE_FIXED_LEN 82
#define RF_2A4M1_FTE_SUBELEM_R1KH 1
#define RF_2A4M1_FTE_SUBELEM_R0KH 3
#define RF_2A4M1_FT_FTE_MIC_EXTRA_MAX 160
#define RF_2A4M1_NR_SUBELEM_CANDIDATE_PREF 3
#define RF_2A4M1_RRM_BEACON_REQ_BODY 16
#define RF_2A4M1_RRM_BEACON_REP_BODY 29
#define RF_2A4M1_RRM_SUB_SSID       0
#define RF_2A4M1_RRM_REQUEST_ENABLE             0x02
#define RF_2A4M1_RRM_REQUEST_DURATION_MANDATORY 0x10
#define RF_2A4M1_RRM_REPORT_EMPTY   3
#define RF_2A4M1_RRM_HEARD_MAX      64

/* file-local forward declarations */
static bool rf_2a4m1_pno_eq(const uint8_t *a, const uint8_t *b, size_t n);
static bool rf_2a4m1_pno_matches_any(const struct rf_2a4m1_pno_ctx *p,
                            const uint8_t *ssid, size_t ssid_len,
                            int32_t rssi_dbm);
static bool rf_2a4m1_ssid_matches(const struct rf_2a4m1_ibss_state *st, const uint8_t *ssid, uint8_t ssid_len);
static int rf_2a4m1_txpwr_5g_subband(uint8_t ch);
static struct rf_2a4m1_channel_survey *rf_2a4m1_survey_find_or_alloc(struct rf_2a4m1_channel_survey_table *t,
                                                   uint16_t freq_mhz);
static uint8_t rf_2a4m1_mask_for_channel(const struct rf_2a4m1_multivif_sched *s, uint8_t ch);
static void rf_2a4m1_ft_name_sha256(const uint8_t *msg, size_t len, uint8_t out[RF_2A4M1_FT_KEY_NAME_LEN]);
static void rf_2a4m1_upsert_peer(struct rf_2a4m1_ibss_state *st, const rf_2a4m1_mac_addr *peer_mac,
			int8_t rssi_dbm, uint32_t now_ms);

void rf_2a4m1_cqm_init(struct rf_2a4m1_cqm_ctx *c)
{
	if (!c)
		return;
	memset(c, 0, sizeof(*c));
	c->ewma_shift = 2u;       /* alpha = 1/4 */
	c->bcn_miss_limit = 7u;
	c->pkt_loss_limit = 32u;
}

void rf_2a4m1_cqm_reset_link(struct rf_2a4m1_cqm_ctx *c)
{
	if (!c)
		return;
	c->rssi_ewma_q3 = 0;
	c->rssi_valid = false;
	c->last_event_dbm = 0;
	c->rssi_state = RF_2A4M1_CQM_RSSI_UNKNOWN;
	c->bcn_miss_streak = 0;
	c->bcn_loss_fired = false;
	c->pkt_loss_streak = 0;
	c->pkt_loss_fired = false;
}

void rf_2a4m1_cqm_set_rssi_config(struct rf_2a4m1_cqm_ctx *c, int32_t rssi_thold_dbm,
                         uint32_t rssi_hyst_dbm)
{
	if (!c)
		return;
	c->range_enabled = false;
	if (rssi_thold_dbm == 0) {
		c->thold_enabled = false;
		c->rssi_thold_dbm = 0;
		c->rssi_hyst_dbm = 0;
		c->rssi_state = RF_2A4M1_CQM_RSSI_UNKNOWN;
		return;
	}
	c->thold_enabled = true;
	c->rssi_thold_dbm = rssi_thold_dbm;
	c->rssi_hyst_dbm = rssi_hyst_dbm;
	c->rssi_state = RF_2A4M1_CQM_RSSI_UNKNOWN;
}

int32_t rf_2a4m1_cqm_rssi_dbm(const struct rf_2a4m1_cqm_ctx *c)
{
	int32_t v;

	if (!c || !c->rssi_valid)
		return 0;
	v = c->rssi_ewma_q3;
	/* Round to nearest integer dBm (symmetric for negative values). */
	if (v >= 0)
		return (v + 4) / 8;
	return (v - 4) / 8;
}

enum rf_2a4m1_cqm_event rf_2a4m1_cqm_on_rssi(struct rf_2a4m1_cqm_ctx *c, int32_t rssi_dbm)
{
	int32_t sample_q3;
	int32_t avg_dbm;
	uint8_t sh;

	if (!c)
		return RF_2A4M1_CQM_EV_NONE;

	/* Clamp absurd inputs to physical Wi-Fi RSSI bounds [-127, 0] dBm. */
	if (rssi_dbm < -127)
		rssi_dbm = -127;
	else if (rssi_dbm > 0)
		rssi_dbm = 0;

	sample_q3 = rssi_dbm * 8;
	sh = (c->ewma_shift >= 1u && c->ewma_shift <= 4u) ? c->ewma_shift : 2u;
	if (!c->rssi_valid) {
		c->rssi_ewma_q3 = sample_q3;
		c->rssi_valid = true;
	} else {
		int32_t diff = sample_q3 - c->rssi_ewma_q3;
		int32_t step = (diff >= 0) ? (diff >> sh) : -((-diff) >> sh);

		if (step == 0 && diff != 0)
			step = (diff > 0) ? 1 : -1;
		c->rssi_ewma_q3 += step;
	}

	avg_dbm = rf_2a4m1_cqm_rssi_dbm(c);

	if (c->range_enabled) {
		if (avg_dbm < c->range_low_dbm && c->rssi_state != RF_2A4M1_CQM_RSSI_LOW) {
			c->rssi_state = RF_2A4M1_CQM_RSSI_LOW;
			c->last_event_dbm = avg_dbm;
			c->ev_low_count++;
			return RF_2A4M1_CQM_EV_RSSI_LOW;
		}
		if (avg_dbm > c->range_high_dbm && c->rssi_state != RF_2A4M1_CQM_RSSI_HIGH) {
			c->rssi_state = RF_2A4M1_CQM_RSSI_HIGH;
			c->last_event_dbm = avg_dbm;
			c->ev_high_count++;
			return RF_2A4M1_CQM_EV_RSSI_HIGH;
		}
		return RF_2A4M1_CQM_EV_NONE;
	}

	if (!c->thold_enabled)
		return RF_2A4M1_CQM_EV_NONE;

	{
		int32_t hyst = (c->rssi_hyst_dbm > 60u) ? 60 : (int32_t)c->rssi_hyst_dbm;

		if (avg_dbm < c->rssi_thold_dbm) {
			if (c->rssi_state != RF_2A4M1_CQM_RSSI_LOW &&
			    (c->rssi_state == RF_2A4M1_CQM_RSSI_UNKNOWN ||
			     avg_dbm <= c->last_event_dbm - hyst)) {
				c->rssi_state = RF_2A4M1_CQM_RSSI_LOW;
				c->last_event_dbm = avg_dbm;
				c->ev_low_count++;
				return RF_2A4M1_CQM_EV_RSSI_LOW;
			}
		} else if (avg_dbm >= c->rssi_thold_dbm) {
			if (c->rssi_state != RF_2A4M1_CQM_RSSI_HIGH &&
			    (c->rssi_state == RF_2A4M1_CQM_RSSI_UNKNOWN ||
			     avg_dbm >= c->last_event_dbm + hyst)) {
				c->rssi_state = RF_2A4M1_CQM_RSSI_HIGH;
				c->last_event_dbm = avg_dbm;
				c->ev_high_count++;
				return RF_2A4M1_CQM_EV_RSSI_HIGH;
			}
		}
	}

	return RF_2A4M1_CQM_EV_NONE;
}

static void rf_2a4m1_ft_name_sha256(const uint8_t *msg, size_t len, uint8_t out[RF_2A4M1_FT_KEY_NAME_LEN])
{
	uint8_t d[RF_2A4M1_SHA256_DIGEST_LEN];
	rf_2a4m1_sha256(msg, len, d);
	memcpy(out, d, RF_2A4M1_FT_KEY_NAME_LEN);
	rf_2a4m1_crypto_wipe(d, sizeof d);
}

bool rf_2a4m1_ft_derive_pmk_r0(const uint8_t *xxkey, size_t xxkey_len,
                      const uint8_t *ssid, size_t ssid_len,
                      const uint8_t mdid[RF_2A4M1_FT_MDID_LEN],
                      const uint8_t *r0kh_id, size_t r0kh_len,
                      const rf_2a4m1_mac_addr *s0kh_id,
                      uint8_t pmk_r0[RF_2A4M1_FT_PMK_R0_LEN], uint8_t pmk_r0_name[RF_2A4M1_FT_KEY_NAME_LEN])
{
	if (!xxkey || !ssid || !mdid || !r0kh_id || !s0kh_id || !pmk_r0 || !pmk_r0_name)
		return false;
	if (ssid_len > 32 || r0kh_len > 48)
		return false;
	/* context = SSIDlength(1) || SSID || MDID(2) || R0KHlength(1) || R0KH-ID || S0KH-ID(6) */
	uint8_t ctx[1 + 32 + 2 + 1 + 48 + 6];
	size_t p = 0;
	ctx[p++] = (uint8_t)ssid_len;
	memcpy(&ctx[p], ssid, ssid_len);            p += ssid_len;
	memcpy(&ctx[p], mdid, RF_2A4M1_FT_MDID_LEN);         p += RF_2A4M1_FT_MDID_LEN;
	ctx[p++] = (uint8_t)r0kh_len;
	memcpy(&ctx[p], r0kh_id, r0kh_len);         p += r0kh_len;
	memcpy(&ctx[p], s0kh_id->a, RF_2A4M1_ETH_ALEN);      p += RF_2A4M1_ETH_ALEN;

	uint8_t r0_key_data[RF_2A4M1_FT_PMK_R0_LEN + RF_2A4M1_FT_NAME_SALT_LEN];   /* 48: PMK-R0(32) || salt(16) */
	rf_2a4m1_ieee80211_kdf_length(xxkey, xxkey_len, "FT-R0", 5, ctx, p,
	                     r0_key_data, (RF_2A4M1_FT_PMK_R0_LEN + RF_2A4M1_FT_NAME_SALT_LEN) * 8);
	memcpy(pmk_r0, r0_key_data, RF_2A4M1_FT_PMK_R0_LEN);

	/* PMKR0Name = Truncate-128(SHA-256("FT-R0N" || PMK-R0-Name-Salt)) */
	uint8_t nbuf[6 + RF_2A4M1_FT_NAME_SALT_LEN];
	memcpy(nbuf, "FT-R0N", 6);
	memcpy(&nbuf[6], &r0_key_data[RF_2A4M1_FT_PMK_R0_LEN], RF_2A4M1_FT_NAME_SALT_LEN);
	rf_2a4m1_ft_name_sha256(nbuf, sizeof nbuf, pmk_r0_name);

	rf_2a4m1_crypto_wipe(r0_key_data, sizeof r0_key_data);
	rf_2a4m1_crypto_wipe(ctx, sizeof ctx);
	return true;
}

bool rf_2a4m1_ft_derive_pmk_r1(const uint8_t pmk_r0[RF_2A4M1_FT_PMK_R0_LEN],
                      const uint8_t pmk_r0_name[RF_2A4M1_FT_KEY_NAME_LEN],
                      const rf_2a4m1_mac_addr *r1kh_id, const rf_2a4m1_mac_addr *s1kh_id,
                      uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN], uint8_t pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN])
{
	if (!pmk_r0 || !pmk_r0_name || !r1kh_id || !s1kh_id || !pmk_r1 || !pmk_r1_name)
		return false;
	/* PMK-R1 = KDF-256(PMK-R0, "FT-R1", R1KH-ID || S1KH-ID) */
	uint8_t ctx[RF_2A4M1_ETH_ALEN + RF_2A4M1_ETH_ALEN];
	memcpy(&ctx[0], r1kh_id->a, RF_2A4M1_ETH_ALEN);
	memcpy(&ctx[RF_2A4M1_ETH_ALEN], s1kh_id->a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_ieee80211_kdf_length(pmk_r0, RF_2A4M1_FT_PMK_R0_LEN, "FT-R1", 5, ctx, sizeof ctx,
	                     pmk_r1, RF_2A4M1_FT_PMK_R1_LEN * 8);

	/* PMKR1Name = Truncate-128(SHA-256("FT-R1N" || PMKR0Name || R1KH-ID || S1KH-ID)) */
	uint8_t nbuf[6 + RF_2A4M1_FT_KEY_NAME_LEN + RF_2A4M1_ETH_ALEN + RF_2A4M1_ETH_ALEN];
	size_t p = 0;
	memcpy(&nbuf[p], "FT-R1N", 6);              p += 6;
	memcpy(&nbuf[p], pmk_r0_name, RF_2A4M1_FT_KEY_NAME_LEN); p += RF_2A4M1_FT_KEY_NAME_LEN;
	memcpy(&nbuf[p], r1kh_id->a, RF_2A4M1_ETH_ALEN);     p += RF_2A4M1_ETH_ALEN;
	memcpy(&nbuf[p], s1kh_id->a, RF_2A4M1_ETH_ALEN);     p += RF_2A4M1_ETH_ALEN;
	rf_2a4m1_ft_name_sha256(nbuf, p, pmk_r1_name);
	/* wipe KDF context + name input (parity with ft_derive_pmk_r0). */
	rf_2a4m1_crypto_wipe(ctx, sizeof ctx);
	rf_2a4m1_crypto_wipe(nbuf, sizeof nbuf);
	return true;
}

bool rf_2a4m1_ft_derive_ptk_len(const uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN],
                       const uint8_t pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN],
                       const uint8_t snonce[RF_2A4M1_FT_NONCE_LEN], const uint8_t anonce[RF_2A4M1_FT_NONCE_LEN],
                       const rf_2a4m1_mac_addr *bssid, const rf_2a4m1_mac_addr *sta_addr,
                       uint8_t *ptk, size_t ptk_len, uint8_t ptk_name[RF_2A4M1_FT_KEY_NAME_LEN])
{
	if (!pmk_r1 || !pmk_r1_name || !snonce || !anonce || !bssid || !sta_addr ||
	    !ptk || !ptk_name)
		return false;
	if (ptk_len != RF_2A4M1_FT_PTK_LEN && ptk_len != RF_2A4M1_FT_PTK256_LEN)
		return false;
	/* PTK = KDF-(384|512)(PMK-R1, "FT-PTK", SNonce || ANonce || BSSID || STA-ADDR) */
	uint8_t ctx[RF_2A4M1_FT_NONCE_LEN + RF_2A4M1_FT_NONCE_LEN + RF_2A4M1_ETH_ALEN + RF_2A4M1_ETH_ALEN];
	size_t p = 0;
	memcpy(&ctx[p], snonce, RF_2A4M1_FT_NONCE_LEN);   p += RF_2A4M1_FT_NONCE_LEN;
	memcpy(&ctx[p], anonce, RF_2A4M1_FT_NONCE_LEN);   p += RF_2A4M1_FT_NONCE_LEN;
	memcpy(&ctx[p], bssid->a, RF_2A4M1_ETH_ALEN);     p += RF_2A4M1_ETH_ALEN;
	memcpy(&ctx[p], sta_addr->a, RF_2A4M1_ETH_ALEN);  p += RF_2A4M1_ETH_ALEN;
	rf_2a4m1_ieee80211_kdf_length(pmk_r1, RF_2A4M1_FT_PMK_R1_LEN, "FT-PTK", 6, ctx, p, ptk, ptk_len * 8);

	/* PTKName = Truncate-128(SHA-256(PMKR1Name || "FT-PTKN" || SNonce || ANonce || BSSID || STA)) */
	uint8_t nbuf[RF_2A4M1_FT_KEY_NAME_LEN + 7 + RF_2A4M1_FT_NONCE_LEN + RF_2A4M1_FT_NONCE_LEN + RF_2A4M1_ETH_ALEN + RF_2A4M1_ETH_ALEN];
	size_t q = 0;
	memcpy(&nbuf[q], pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN); q += RF_2A4M1_FT_KEY_NAME_LEN;
	memcpy(&nbuf[q], "FT-PTKN", 7);                 q += 7;
	memcpy(&nbuf[q], snonce, RF_2A4M1_FT_NONCE_LEN);         q += RF_2A4M1_FT_NONCE_LEN;
	memcpy(&nbuf[q], anonce, RF_2A4M1_FT_NONCE_LEN);         q += RF_2A4M1_FT_NONCE_LEN;
	memcpy(&nbuf[q], bssid->a, RF_2A4M1_ETH_ALEN);           q += RF_2A4M1_ETH_ALEN;
	memcpy(&nbuf[q], sta_addr->a, RF_2A4M1_ETH_ALEN);        q += RF_2A4M1_ETH_ALEN;
	rf_2a4m1_ft_name_sha256(nbuf, q, ptk_name);

	/* wipe both KDF inputs (ctx was already wiped; nbuf was not). */
	rf_2a4m1_crypto_wipe(ctx, sizeof ctx);
	rf_2a4m1_crypto_wipe(nbuf, sizeof nbuf);
	return true;
}

size_t rf_2a4m1_ft_mde_build(uint8_t *out, size_t cap, uint16_t mdid, uint8_t ft_cap_policy)
{
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_ROAM_EID_MOBILITY_DOMAIN);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_FT_MDE_BODY_LEN);
	rf_2a4m1_wr_le16(&w, mdid);
	rf_2a4m1_wr_u8(&w, ft_cap_policy);
	return rf_2a4m1_wr_done(&w);
}

bool rf_2a4m1_ft_mde_parse(const uint8_t *ie, size_t len, uint16_t *mdid, uint8_t *ft_cap_policy)
{
	if (!ie)
		return false;
	/* EID(1) Len(1) MDID(2,LE) FT-Cap-and-Policy(1) — the fixed 5-octet element off the cursor. */
	struct rf_2a4m1_rd r;
	rf_2a4m1_rd_init(&r, ie, len);
	uint8_t  eid  = rf_2a4m1_rd_u8(&r);
	uint8_t  elen = rf_2a4m1_rd_u8(&r);
	uint16_t md   = rf_2a4m1_rd_le16(&r);
	uint8_t  cap  = rf_2a4m1_rd_u8(&r);
	if (!rf_2a4m1_rd_ok(&r))                                    /* was: len < 2 + FT_MDE_BODY_LEN */
		return false;
	if (eid != RF_2A4M1_ROAM_EID_MOBILITY_DOMAIN || elen != RF_2A4M1_FT_MDE_BODY_LEN)
		return false;
	if (mdid)
		*mdid = md;
	if (ft_cap_policy)
		*ft_cap_policy = cap;
	return true;
}

size_t rf_2a4m1_ft_fte_build(uint8_t *out, size_t cap, const struct rf_2a4m1_ft_fte *f)
{
	if (!f)
		return 0;
	size_t body = RF_2A4M1_FTE_FIXED_LEN;
	if (f->has_r1kh)
		body += 2 + RF_2A4M1_ETH_ALEN;
	if (f->has_r0kh) {
		if (f->r0kh_len == 0 || f->r0kh_len > 48)
			return 0;
		body += 2 + f->r0kh_len;
	}
	if (body > 255)
		return 0;
	/* The FTE MIC field is copied verbatim from f->mic (already computed by ft_fte_mic); this
	 * builder only serializes bytes — no crypto. */
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_ROAM_EID_FAST_BSS_TRANS);
	rf_2a4m1_wr_u8(&w, (uint8_t)body);
	rf_2a4m1_wr_u8(&w, 0);                    /* MIC Control: Reserved */
	rf_2a4m1_wr_u8(&w, f->element_count);     /* MIC Control: Element Count */
	rf_2a4m1_wr_bytes(&w, f->mic, RF_2A4M1_FT_FTE_MIC_LEN);
	rf_2a4m1_wr_bytes(&w, f->anonce, RF_2A4M1_FT_NONCE_LEN);
	rf_2a4m1_wr_bytes(&w, f->snonce, RF_2A4M1_FT_NONCE_LEN);
	if (f->has_r1kh) {
		rf_2a4m1_wr_u8(&w, RF_2A4M1_FTE_SUBELEM_R1KH);
		rf_2a4m1_wr_u8(&w, RF_2A4M1_ETH_ALEN);
		rf_2a4m1_wr_bytes(&w, f->r1kh_id.a, RF_2A4M1_ETH_ALEN);
	}
	if (f->has_r0kh) {
		rf_2a4m1_wr_u8(&w, RF_2A4M1_FTE_SUBELEM_R0KH);
		rf_2a4m1_wr_u8(&w, f->r0kh_len);
		rf_2a4m1_wr_bytes(&w, f->r0kh_id, f->r0kh_len);
	}
	return rf_2a4m1_wr_done(&w);
}

bool rf_2a4m1_ft_fte_mic(const uint8_t kck[16], const rf_2a4m1_mac_addr *sta, const rf_2a4m1_mac_addr *ap, uint8_t seq,
                const uint8_t *rsne, size_t rsne_len,
                const uint8_t *mde, size_t mde_len,
                const uint8_t *fte, size_t fte_len,
                const uint8_t key_name[RF_2A4M1_FT_KEY_NAME_LEN],
                const uint8_t *extra, size_t extra_len, uint8_t mic[RF_2A4M1_FT_FTE_MIC_LEN])
{
	uint8_t buf[6 + 6 + 1 + 257 + 16 + 2 + 255 + RF_2A4M1_FT_KEY_NAME_LEN + RF_2A4M1_FT_FTE_MIC_EXTRA_MAX];
	size_t p = 0;
	/* Out of scope for our frames -- refuse. This MUST be reported: `mic` is left UNWRITTEN,
	 * and a caller that compared it anyway would be matching uninitialised stack (and zeroing
	 * it instead would be worse -- an attacker who triggers this guard and sends an all-zero
	 * FTE MIC would then compare equal and PASS). */
	if (rsne_len > 257 || mde_len > 16 || fte_len > 257 || extra_len > RF_2A4M1_FT_FTE_MIC_EXTRA_MAX)
		return false;
	memcpy(&buf[p], sta->a, RF_2A4M1_ETH_ALEN);       p += RF_2A4M1_ETH_ALEN;
	memcpy(&buf[p], ap->a,  RF_2A4M1_ETH_ALEN);       p += RF_2A4M1_ETH_ALEN;
	buf[p++] = seq;
	/* IEEE 802.11r §13.8.4: the FTE MIC covers the RSNE (when present) BEFORE the MDE. Real APs
	 * (hostapd) include it; the loopback sim carries no RSNE and passes rsne=NULL — byte-identical
	 * to the pre-RSNE behaviour, so the sim gate is unaffected. */
	if (rsne && rsne_len) { memcpy(&buf[p], rsne, rsne_len); p += rsne_len; }
	memcpy(&buf[p], mde, mde_len);           p += mde_len;
	size_t fte_at = p;
	memcpy(&buf[p], fte, fte_len);           p += fte_len;
	if (fte_len >= 2 + 2 + RF_2A4M1_FT_FTE_MIC_LEN)   /* zero the MIC field (element bytes [4..19]) */
		memset(&buf[fte_at + 4], 0, RF_2A4M1_FT_FTE_MIC_LEN);
	/* key_name (PMKR1Name) is a SIM convention — spec-exact callers pass key_name=NULL (the spec
	 * carries the PMKR1Name inside the RSNE's PMKID, already covered above). */
	if (key_name) { memcpy(&buf[p], key_name, RF_2A4M1_FT_KEY_NAME_LEN); p += RF_2A4M1_FT_KEY_NAME_LEN; }
	/* the remaining protected reassociation elements trailing the PMKR1Name (OCI on the Req, the
	 * KEK-wrapped GTK on the Resp) — authenticated so an on-path attacker cannot rewrite them. */
	if (extra && extra_len) { memcpy(&buf[p], extra, extra_len); p += extra_len; }
	rf_2a4m1_aes128_cmac(kck, buf, p, mic);
	return true;
}

bool rf_2a4m1_ft_fte_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_ft_fte *f)
{
	if (!ie || !f)
		return false;
	/* EID(1) Len(1) then Len octets of element body, off the sticky-error cursor. Only the
	 * byte-level field extraction moves here — the FTE MIC (AES-128-CMAC) is computed separately
	 * in ft_fte_mic() and is untouched. */
	struct rf_2a4m1_rd r;
	rf_2a4m1_rd_init(&r, ie, len);
	uint8_t eid  = rf_2a4m1_rd_u8(&r);
	uint8_t elen = rf_2a4m1_rd_u8(&r);
	if (!rf_2a4m1_rd_ok(&r))                                    /* was: len < 2 (subset of len < 2+FIXED) */
		return false;
	if (eid != RF_2A4M1_ROAM_EID_FAST_BSS_TRANS)
		return false;
	if (elen < RF_2A4M1_FTE_FIXED_LEN)
		return false;
	const uint8_t *b = rf_2a4m1_rd_bytes(&r, elen);             /* was: (size_t)(2 + elen) > len */
	if (!b)
		return false;
	/* MIC-Control(2: Reserved, Element-Count) MIC(16) ANonce(32) SNonce(32) = 82 fixed octets. */
	f->element_count = b[1];       /* MIC Control octet 1 */
	memcpy(f->mic, &b[2], RF_2A4M1_FT_FTE_MIC_LEN);
	memcpy(f->anonce, &b[18], RF_2A4M1_FT_NONCE_LEN);
	memcpy(f->snonce, &b[50], RF_2A4M1_FT_NONCE_LEN);
	f->has_r1kh = false;
	f->has_r0kh = false;
	f->r0kh_len = 0;
	/* subelements (id(1) len(1) data[len]) walked over a nested cursor bounded by the element
	 * body (elen), NOT the outer buffer, starting after the 82-octet fixed part. */
	struct rf_2a4m1_rd e;
	rf_2a4m1_rd_init(&e, b, elen);
	rf_2a4m1_rd_skip(&e, RF_2A4M1_FTE_FIXED_LEN);                        /* consume the fixed part (elen >= 82) */
	while (rf_2a4m1_rd_remaining(&e) >= 2) {                    /* was: pos + 2 <= elen */
		uint8_t sid  = rf_2a4m1_rd_u8(&e);
		uint8_t slen = rf_2a4m1_rd_u8(&e);
		const uint8_t *sdata = rf_2a4m1_rd_bytes(&e, slen);
		if (!sdata)                                /* was: pos + 2 + slen > elen — reject */
			return false;
		if (sid == RF_2A4M1_FTE_SUBELEM_R1KH && slen == RF_2A4M1_ETH_ALEN) {
			memcpy(f->r1kh_id.a, sdata, RF_2A4M1_ETH_ALEN);
			f->has_r1kh = true;
		} else if (sid == RF_2A4M1_FTE_SUBELEM_R0KH && slen >= 1 && slen <= 48) {
			memcpy(f->r0kh_id, sdata, slen);
			f->r0kh_len = slen;
			f->has_r0kh = true;
		}
	}
	return true;
}

size_t rf_2a4m1_ft_action_req_build(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *sta, const rf_2a4m1_mac_addr *target,
                           const uint8_t *elems, size_t elems_len)
{
	if (!out || !sta || !target)
		return 0;
	if (elems_len > 255)
		return 0;
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_ROAM_CAT_FT);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_FT_ACTION_REQUEST);
	rf_2a4m1_wr_bytes(&w, sta->a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_wr_bytes(&w, target->a, RF_2A4M1_ETH_ALEN);
	if (elems && elems_len)
		rf_2a4m1_wr_bytes(&w, elems, elems_len);
	return rf_2a4m1_wr_done(&w);
}

bool rf_2a4m1_ft_action_req_parse(const uint8_t *in, size_t len, struct rf_2a4m1_ft_action_req *r)
{
	if (!in || !r)
		return false;
	/* Category(1) Action(1) STA-Address(6) Target-AP-Address(6) then the FT elements span. */
	struct rf_2a4m1_rd rr;
	rf_2a4m1_rd_init(&rr, in, len);
	uint8_t cat = rf_2a4m1_rd_u8(&rr);
	uint8_t act = rf_2a4m1_rd_u8(&rr);
	const uint8_t *sta = rf_2a4m1_rd_bytes(&rr, RF_2A4M1_ETH_ALEN);
	const uint8_t *tgt = rf_2a4m1_rd_bytes(&rr, RF_2A4M1_ETH_ALEN);
	if (!rf_2a4m1_rd_ok(&rr))                                   /* was: len < FT_ACTION_REQ_HDR */
		return false;
	if (cat != RF_2A4M1_ROAM_CAT_FT || act != RF_2A4M1_FT_ACTION_REQUEST)
		return false;
	memcpy(r->sta_addr.a, sta, RF_2A4M1_ETH_ALEN);
	memcpy(r->target_addr.a, tgt, RF_2A4M1_ETH_ALEN);
	r->elems = &rr.p[rr.pos];                          /* &in[FT_ACTION_REQ_HDR] */
	r->elems_len = rf_2a4m1_rd_remaining(&rr);                  /* len - FT_ACTION_REQ_HDR */
	return true;
}

size_t rf_2a4m1_ft_action_resp_build(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *sta, const rf_2a4m1_mac_addr *target,
                            uint16_t status, const uint8_t *elems, size_t elems_len)
{
	if (!out || !sta || !target)
		return 0;
	if (elems_len > 255)
		return 0;
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_ROAM_CAT_FT);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_FT_ACTION_RESPONSE);
	rf_2a4m1_wr_bytes(&w, sta->a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_wr_bytes(&w, target->a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_wr_le16(&w, status);
	if (elems && elems_len)
		rf_2a4m1_wr_bytes(&w, elems, elems_len);
	return rf_2a4m1_wr_done(&w);
}

bool rf_2a4m1_ft_action_resp_parse(const uint8_t *in, size_t len, struct rf_2a4m1_ft_action_resp *r)
{
	if (!in || !r)
		return false;
	/* Category(1) Action(1) STA(6) Target(6) Status-Code(2,LE) then the FT elements span. */
	struct rf_2a4m1_rd rr;
	rf_2a4m1_rd_init(&rr, in, len);
	uint8_t  cat    = rf_2a4m1_rd_u8(&rr);
	uint8_t  act    = rf_2a4m1_rd_u8(&rr);
	const uint8_t *sta = rf_2a4m1_rd_bytes(&rr, RF_2A4M1_ETH_ALEN);
	const uint8_t *tgt = rf_2a4m1_rd_bytes(&rr, RF_2A4M1_ETH_ALEN);
	uint16_t status = rf_2a4m1_rd_le16(&rr);
	if (!rf_2a4m1_rd_ok(&rr))                                   /* was: len < FT_ACTION_RESP_HDR */
		return false;
	if (cat != RF_2A4M1_ROAM_CAT_FT || act != RF_2A4M1_FT_ACTION_RESPONSE)
		return false;
	memcpy(r->sta_addr.a, sta, RF_2A4M1_ETH_ALEN);
	memcpy(r->target_addr.a, tgt, RF_2A4M1_ETH_ALEN);
	r->status = status;
	r->elems = &rr.p[rr.pos];                          /* &in[FT_ACTION_RESP_HDR] */
	r->elems_len = rf_2a4m1_rd_remaining(&rr);                  /* len - FT_ACTION_RESP_HDR */
	return true;
}

size_t rf_2a4m1_ric_rde_build(uint8_t *out, size_t cap, const struct rf_2a4m1_ric_rde *r)
{
	if (!out || !r)
		return 0;
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_RIC_EID_RDE);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_RIC_RDE_BODY_LEN);
	rf_2a4m1_wr_u8(&w, r->rdie_id);
	rf_2a4m1_wr_u8(&w, r->desc_count);
	rf_2a4m1_wr_le16(&w, r->status);
	return rf_2a4m1_wr_done(&w);
}

bool rf_2a4m1_ric_rde_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_ric_rde *r)
{
	if (!ie || !r)
		return false;
	/* EID(1) Len(1) RDIE-Id(1) Desc-Count(1) Status(2,LE) — the fixed 6-octet element. */
	struct rf_2a4m1_rd rr;
	rf_2a4m1_rd_init(&rr, ie, len);
	uint8_t  eid    = rf_2a4m1_rd_u8(&rr);
	uint8_t  elen   = rf_2a4m1_rd_u8(&rr);
	uint8_t  rdie   = rf_2a4m1_rd_u8(&rr);
	uint8_t  count  = rf_2a4m1_rd_u8(&rr);
	uint16_t status = rf_2a4m1_rd_le16(&rr);
	if (!rf_2a4m1_rd_ok(&rr))                                   /* was: len < 2 + RIC_RDE_BODY_LEN */
		return false;
	if (eid != RF_2A4M1_RIC_EID_RDE || elen != RF_2A4M1_RIC_RDE_BODY_LEN)
		return false;
	r->rdie_id    = rdie;
	r->desc_count = count;
	r->status     = status;
	return true;
}

size_t rf_2a4m1_ric_request_build(uint8_t *out, size_t cap, uint8_t rdie_id,
                         const struct rf_2a4m1_tspec *list, size_t n)
{
	if (!out || (!list && n) || n > RF_2A4M1_RIC_MAX_RESOURCES)
		return 0;
	struct rf_2a4m1_ric_rde rde = { rdie_id, (uint8_t)n, RF_2A4M1_RIC_STATUS_SUCCESS };
	size_t p = rf_2a4m1_ric_rde_build(out, cap, &rde);
	if (p == 0)
		return 0;
	for (size_t i = 0; i < n; i++) {
		size_t t = rf_2a4m1_tspec_build(&out[p], cap - p, &list[i]);
		if (t == 0)
			return 0;
		p += t;
	}
	return p;
}

bool rf_2a4m1_ric_request_parse(const uint8_t *in, size_t len, struct rf_2a4m1_ric_request *out)
{
	if (!in || !out)
		return false;
	struct rf_2a4m1_ric_rde rde;
	if (!rf_2a4m1_ric_rde_parse(in, len, &rde) || rde.desc_count > RF_2A4M1_RIC_MAX_RESOURCES)
		return false;
	out->rdie_id = rde.rdie_id;
	out->count   = rde.desc_count;
	/* Walk the TSPEC elements trailing the RDE off the cursor; tspec_parse (the REUSED qos codec)
	 * decodes each body — only the surrounding framing moves to the cursor. */
	struct rf_2a4m1_rd r;
	rf_2a4m1_rd_init(&r, in, len);
	rf_2a4m1_rd_skip(&r, 2 + RF_2A4M1_RIC_RDE_BODY_LEN);                 /* past the RDE (present when rde_parse ok) */
	for (size_t i = 0; i < rde.desc_count; i++) {
		if (rf_2a4m1_rd_remaining(&r) < 2)                  /* was: p + 2 > len */
			return false;
		uint8_t eid  = rf_2a4m1_rd_u8(&r);
		uint8_t dlen = rf_2a4m1_rd_u8(&r);
		if (eid != RF_2A4M1_WLAN_EID_TSPEC)
			return false;
		const uint8_t *tsp = rf_2a4m1_rd_bytes(&r, dlen);   /* was: (size_t)(2 + dlen) > len - p */
		if (!tsp || !rf_2a4m1_tspec_parse(tsp, dlen, &out->rf_2a4m1_tspec[i]))
			return false;
	}
	return true;
}

size_t rf_2a4m1_ric_response_build(uint8_t *out, size_t cap, uint8_t rdie_id, const struct rf_2a4m1_tspec *list,
                          const uint16_t *status, size_t n)
{
	if (!out || !status || (!list && n) || n > RF_2A4M1_RIC_MAX_RESOURCES)
		return 0;
	uint16_t overall = RF_2A4M1_RIC_STATUS_SUCCESS;
	for (size_t i = 0; i < n; i++)
		if (status[i] != RF_2A4M1_RIC_STATUS_SUCCESS) { overall = RF_2A4M1_RIC_STATUS_DENIED; break; }
	struct rf_2a4m1_ric_rde rde = { rdie_id, (uint8_t)n, overall };
	size_t p = rf_2a4m1_ric_rde_build(out, cap, &rde);
	if (p == 0)
		return 0;
	for (size_t i = 0; i < n; i++) {
		if (p + 2 > cap)
			return 0;
		rf_2a4m1_put_le16(&out[p], status[i]);
		p += 2;
		if (status[i] == RF_2A4M1_RIC_STATUS_SUCCESS) {
			size_t t = rf_2a4m1_tspec_build(&out[p], cap - p, &list[i]);
			if (t == 0)
				return 0;
			p += t;
		}
	}
	return p;
}

bool rf_2a4m1_ric_response_parse(const uint8_t *in, size_t len, struct rf_2a4m1_ric_response *out, size_t *consumed)
{
	if (!in || !out)
		return false;
	struct rf_2a4m1_ric_rde rde;
	if (!rf_2a4m1_ric_rde_parse(in, len, &rde) || rde.desc_count > RF_2A4M1_RIC_MAX_RESOURCES)
		return false;
	out->rdie_id = rde.rdie_id;
	out->count   = rde.desc_count;
	/* Per resource: Status(2,LE) then, when granted, the granted TSPEC element (tspec_parse — the
	 * REUSED qos codec — decodes the body). Only the framing moves to the cursor. */
	struct rf_2a4m1_rd r;
	rf_2a4m1_rd_init(&r, in, len);
	rf_2a4m1_rd_skip(&r, 2 + RF_2A4M1_RIC_RDE_BODY_LEN);                 /* past the RDE (present when rde_parse ok) */
	for (size_t i = 0; i < rde.desc_count; i++) {
		if (rf_2a4m1_rd_remaining(&r) < 2)                  /* was: p + 2 > len */
			return false;
		out->status[i]  = rf_2a4m1_rd_le16(&r);
		out->granted[i] = (out->status[i] == RF_2A4M1_RIC_STATUS_SUCCESS);
		if (out->granted[i]) {
			if (rf_2a4m1_rd_remaining(&r) < 2)          /* was: p + 2 > len */
				return false;
			uint8_t eid  = rf_2a4m1_rd_u8(&r);
			uint8_t dlen = rf_2a4m1_rd_u8(&r);
			if (eid != RF_2A4M1_WLAN_EID_TSPEC)
				return false;
			const uint8_t *tsp = rf_2a4m1_rd_bytes(&r, dlen);   /* was: (size_t)(2 + dlen) > len - p */
			if (!tsp || !rf_2a4m1_tspec_parse(tsp, dlen, &out->rf_2a4m1_tspec[i]))
				return false;
		}
	}
	if (consumed)
		*consumed = r.pos;                         /* was: p — total RIC-Response byte length */
	return true;
}

void rf_2a4m1_zero_mem(void *p, size_t n)
{
	uint8_t *b = (uint8_t *)p;

	for (size_t i = 0; i < n; i++)
		b[i] = 0u;
}

void rf_2a4m1_copy_mem(uint8_t *dst, const uint8_t *src, size_t n)
{
	for (size_t i = 0; i < n; i++)
		dst[i] = src[i];
}

int rf_2a4m1_ibss_ie_build(uint8_t *out, size_t cap, uint16_t atim_window)
{
	if (!out || cap < 4u)
		return -1;
	out[0] = RF_2A4M1_IBSS_PARAMS_EID;
	out[1] = RF_2A4M1_IBSS_PARAMS_IE_LEN;
	out[2] = (uint8_t)(atim_window & 0xffu);
	out[3] = (uint8_t)((atim_window >> 8) & 0xffu);
	return 4;
}

void rf_2a4m1_ibss_generate_bssid(const uint8_t seed[RF_2A4M1_ETH_ALEN], rf_2a4m1_mac_addr *bssid_out)
{
	if (!seed || !bssid_out)
		return;
	rf_2a4m1_copy_mem(bssid_out->a, seed, RF_2A4M1_ETH_ALEN);
	/* IEEE 802.11 §11.1.3.2: locally administered (bit 1 = 1), individual (bit 0 = 0). */
	bssid_out->a[0] = (uint8_t)((bssid_out->a[0] & 0xfeu) | 0x02u);
}

void rf_2a4m1_ibss_init(struct rf_2a4m1_ibss_state *st)
{
	if (!st)
		return;
	rf_2a4m1_zero_mem(st, sizeof(*st));
	st->state = (uint8_t)RF_2A4M1_IBSS_STATE_IDLE;
}

rf_2a4m1_s8021x_status rf_2a4m1_ibss_join(struct rf_2a4m1_ibss_state *st,
			const uint8_t *ssid, uint8_t ssid_len,
			const rf_2a4m1_mac_addr *bssid, uint8_t channel,
			uint16_t beacon_int_tu, uint16_t atim_window)
{
	if (!st || !ssid || !bssid || ssid_len == 0u || ssid_len > RF_2A4M1_IBSS_MAX_SSID_LEN || channel == 0u)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_ibss_init(st);
	rf_2a4m1_copy_mem(st->ssid, ssid, ssid_len);
	st->ssid_len = ssid_len;
	st->bssid = *bssid;
	st->channel = channel;
	st->beacon_int_tu = beacon_int_tu ? beacon_int_tu : 100u;
	st->atim_window = atim_window;
	st->state = (uint8_t)RF_2A4M1_IBSS_STATE_JOINED;
	return RF_2A4M1_S8021X_OK;
}

void rf_2a4m1_ibss_leave(struct rf_2a4m1_ibss_state *st)
{
	rf_2a4m1_ibss_init(st);
}

static bool rf_2a4m1_ssid_matches(const struct rf_2a4m1_ibss_state *st, const uint8_t *ssid, uint8_t ssid_len)
{
	if (st->ssid_len != ssid_len)
		return false;
	for (uint8_t i = 0; i < ssid_len; i++) {
		if (st->ssid[i] != ssid[i])
			return false;
	}
	return true;
}

static void rf_2a4m1_upsert_peer(struct rf_2a4m1_ibss_state *st, const rf_2a4m1_mac_addr *peer_mac,
			int8_t rssi_dbm, uint32_t now_ms)
{
	int free_slot = -1;

	for (uint32_t i = 0; i < RF_2A4M1_IBSS_MAX_PEERS; i++) {
		if (st->peers[i].in_use) {
			if (rf_2a4m1_mac_eq(&st->peers[i].mac, peer_mac)) {
				st->peers[i].rssi_dbm = rssi_dbm;
				st->peers[i].last_seen_ms = now_ms;
				return;
			}
		} else if (free_slot < 0) {
			free_slot = (int)i;
		}
	}
	if (free_slot >= 0) {
		st->peers[free_slot].in_use = 1u;
		st->peers[free_slot].mac = *peer_mac;
		st->peers[free_slot].rssi_dbm = rssi_dbm;
		st->peers[free_slot].last_seen_ms = now_ms;
	}
}

rf_2a4m1_s8021x_status rf_2a4m1_ibss_on_beacon(struct rf_2a4m1_ibss_state *st,
			     const rf_2a4m1_mac_addr *peer_mac,
			     const rf_2a4m1_mac_addr *peer_bssid,
			     const uint8_t *ssid, uint8_t ssid_len,
			     uint64_t peer_tsf_us, int8_t rssi_dbm,
			     uint32_t now_ms, bool *merged_out)
{
	bool merged = false;

	if (merged_out)
		*merged_out = false;
	if (!st || !peer_mac || !peer_bssid || !ssid)
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (st->state != RF_2A4M1_IBSS_STATE_JOINED)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (!rf_2a4m1_ssid_matches(st, ssid, ssid_len))
		return RF_2A4M1_S8021X_OK;

	rf_2a4m1_upsert_peer(st, peer_mac, rssi_dbm, now_ms);

	/* IEEE 802.11 §11.1.3.4: adopt strictly larger TSF (and BSSID on split-cell merge). */
	if (peer_tsf_us > st->tsf_us) {
		st->tsf_us = peer_tsf_us;
		if (!rf_2a4m1_mac_eq(&st->bssid, peer_bssid)) {
			st->bssid = *peer_bssid;
			st->merge_count++;
			merged = true;
		}
	}
	if (merged_out)
		*merged_out = merged;
	return RF_2A4M1_S8021X_OK;
}

uint8_t rf_2a4m1_ibss_prune_peers(struct rf_2a4m1_ibss_state *st, uint32_t now_ms, uint32_t timeout_ms)
{
	uint8_t alive = 0u;

	if (!st)
		return 0u;
	for (uint32_t i = 0; i < RF_2A4M1_IBSS_MAX_PEERS; i++) {
		if (!st->peers[i].in_use)
			continue;
		if ((uint32_t)(now_ms - st->peers[i].last_seen_ms) >= timeout_ms)
			st->peers[i].in_use = 0u;
		else
			alive++;
	}
	return alive;
}

static uint8_t rf_2a4m1_mask_for_channel(const struct rf_2a4m1_multivif_sched *s, uint8_t ch)
{
	uint8_t mask = 0u;

	for (uint8_t i = 0; i < RF_2A4M1_MULTIVIF_MAX_VIFS; i++) {
		if (s->vifs[i].in_use && s->vifs[i].active && s->vifs[i].channel == ch)
			mask |= (uint8_t)(1u << i);
	}
	return mask;
}

void rf_2a4m1_multivif_init(struct rf_2a4m1_multivif_sched *s)
{
	if (!s)
		return;
	rf_2a4m1_zero_mem(s, sizeof(*s));
}

int rf_2a4m1_multivif_add(struct rf_2a4m1_multivif_sched *s, enum rf_2a4m1_multivif_type type,
		 const rf_2a4m1_mac_addr *mac, uint8_t channel, uint8_t bw_mhz,
		 uint16_t dwell_ms)
{
	if (!s || !mac || channel == 0u)
		return -1;
	for (uint8_t i = 0; i < RF_2A4M1_MULTIVIF_MAX_VIFS; i++) {
		if (!s->vifs[i].in_use) {
			struct rf_2a4m1_multivif_slot *v = &s->vifs[i];

			rf_2a4m1_zero_mem(v, sizeof(*v));
			v->in_use = 1u;
			v->active = 1u;
			v->type = (uint8_t)type;
			v->mac = *mac;
			v->channel = channel;
			v->bw_mhz = bw_mhz ? bw_mhz : 20u;
			v->dwell_ms = dwell_ms ? dwell_ms : RF_2A4M1_MULTIVIF_DEFAULT_DWELL_MS;
			if (s->cur_channel == 0u) {
				s->cur_channel = channel;
				s->cur_bw_mhz = v->bw_mhz;
				s->cur_vif_idx = i;
			}
			return (int)i;
		}
	}
	return -1;
}

rf_2a4m1_s8021x_status rf_2a4m1_multivif_del(struct rf_2a4m1_multivif_sched *s, uint8_t vif_id)
{
	if (!s || vif_id >= RF_2A4M1_MULTIVIF_MAX_VIFS)
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (!s->vifs[vif_id].in_use)
		return RF_2A4M1_S8021X_ERR_NOTFOUND;
	rf_2a4m1_zero_mem(&s->vifs[vif_id], sizeof(s->vifs[vif_id]));
	if (s->cur_channel != 0u && rf_2a4m1_mask_for_channel(s, s->cur_channel) == 0u) {
		s->cur_channel = 0u;
		s->cur_bw_mhz = 0u;
		s->cur_vif_idx = 0u;
		for (uint8_t i = 0; i < RF_2A4M1_MULTIVIF_MAX_VIFS; i++) {
			if (s->vifs[i].in_use && s->vifs[i].active) {
				s->cur_channel = s->vifs[i].channel;
				s->cur_bw_mhz = s->vifs[i].bw_mhz;
				s->cur_vif_idx = i;
				break;
			}
		}
	}
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_multivif_set_channel(struct rf_2a4m1_multivif_sched *s, uint8_t vif_id,
				   uint8_t channel, uint8_t bw_mhz)
{
	if (!s || vif_id >= RF_2A4M1_MULTIVIF_MAX_VIFS || channel == 0u)
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (!s->vifs[vif_id].in_use)
		return RF_2A4M1_S8021X_ERR_NOTFOUND;
	s->vifs[vif_id].channel = channel;
	s->vifs[vif_id].bw_mhz = bw_mhz ? bw_mhz : 20u;
	if (s->vifs[vif_id].active &&
	    (s->cur_channel == 0u || rf_2a4m1_mask_for_channel(s, s->cur_channel) == 0u)) {
		s->cur_channel = channel;
		s->cur_bw_mhz = s->vifs[vif_id].bw_mhz;
		s->cur_vif_idx = vif_id;
	}
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_multivif_set_active(struct rf_2a4m1_multivif_sched *s, uint8_t vif_id, bool active)
{
	if (!s || vif_id >= RF_2A4M1_MULTIVIF_MAX_VIFS)
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (!s->vifs[vif_id].in_use)
		return RF_2A4M1_S8021X_ERR_NOTFOUND;
	s->vifs[vif_id].active = active ? 1u : 0u;
	return RF_2A4M1_S8021X_OK;
}

uint8_t rf_2a4m1_multivif_active_mask(const struct rf_2a4m1_multivif_sched *s)
{
	if (!s || s->cur_channel == 0u)
		return 0u;
	return rf_2a4m1_mask_for_channel(s, s->cur_channel);
}

void rf_2a4m1_pno_init(struct rf_2a4m1_pno_ctx *p)
{
	if (!p)
		return;
	memset(p, 0, sizeof(*p));
}

void rf_2a4m1_pno_stop(struct rf_2a4m1_pno_ctx *p)
{
	if (!p)
		return;
	p->active = false;
	p->cur_plan = 0;
	p->cur_iter = 0;
}

bool rf_2a4m1_pno_add_matchset(struct rf_2a4m1_pno_ctx *p, const uint8_t *ssid, size_t ssid_len,
                      bool has_rssi_thold, int32_t rssi_thold_dbm)
{
	struct rf_2a4m1_pno_matchset *m;

	if (!p || p->n_matchsets >= RF_2A4M1_PNO_MAX_MATCHSETS || ssid_len > RF_2A4M1_PNO_MAX_SSID_LEN)
		return false;
	if (ssid_len > 0u && !ssid)
		return false;
	m = &p->matchsets[p->n_matchsets++];
	memset(m, 0, sizeof(*m));
	if (ssid_len > 0u)
		memcpy(m->ssid, ssid, ssid_len);
	m->ssid_len = (uint8_t)ssid_len;
	m->has_rssi_thold = has_rssi_thold;
	m->rssi_thold_dbm = rssi_thold_dbm;
	return true;
}

bool rf_2a4m1_pno_add_plan(struct rf_2a4m1_pno_ctx *p, uint32_t interval_ms, uint32_t iterations)
{
	struct rf_2a4m1_pno_plan *pl;

	if (!p || p->n_plans >= RF_2A4M1_PNO_MAX_PLANS || interval_ms == 0u)
		return false;
	pl = &p->plans[p->n_plans++];
	pl->interval_ms = interval_ms;
	pl->iterations = iterations;
	return true;
}

bool rf_2a4m1_pno_start(struct rf_2a4m1_pno_ctx *p, uint64_t reqid,
               bool has_min_rssi, int32_t min_rssi_dbm)
{
	if (!p || p->n_plans == 0u)
		return false;
	p->active = true;
	p->reqid = reqid;
	p->has_min_rssi = has_min_rssi;
	p->min_rssi_dbm = min_rssi_dbm;
	p->cur_plan = 0;
	p->cur_iter = 0;
	rf_2a4m1_pno_clear_results(p);
	return true;
}

uint32_t rf_2a4m1_pno_next_interval_ms(struct rf_2a4m1_pno_ctx *p)
{
	const struct rf_2a4m1_pno_plan *pl;
	uint32_t interval;

	if (!p || !p->active || p->cur_plan >= p->n_plans)
		return 0u;

	pl = &p->plans[p->cur_plan];
	interval = pl->interval_ms;
	p->scans_run++;

	if (pl->iterations > 0u) {
		p->cur_iter++;
		if (p->cur_iter >= pl->iterations) {
			p->cur_plan++;
			p->cur_iter = 0;
			if (p->cur_plan >= p->n_plans)
				p->active = false;
		}
	}
	return interval;
}

void rf_2a4m1_pno_clear_results(struct rf_2a4m1_pno_ctx *p)
{
	if (!p)
		return;
	memset(p->results, 0, sizeof(p->results));
	p->n_results = 0;
}

static bool rf_2a4m1_pno_eq(const uint8_t *a, const uint8_t *b, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++) {
		if (a[i] != b[i])
			return false;
	}
	return true;
}

static bool rf_2a4m1_pno_matches_any(const struct rf_2a4m1_pno_ctx *p,
                            const uint8_t *ssid, size_t ssid_len,
                            int32_t rssi_dbm)
{
	uint8_t i;

	if (p->has_min_rssi && rssi_dbm < p->min_rssi_dbm)
		return false;

	/* No matchsets -> wildcard match (any BSS clearing min_rssi). */
	if (p->n_matchsets == 0u)
		return true;

	for (i = 0; i < p->n_matchsets; i++) {
		const struct rf_2a4m1_pno_matchset *m = &p->matchsets[i];

		if (m->ssid_len == 0u ||
		    (m->ssid_len == ssid_len &&
		     rf_2a4m1_pno_eq(m->ssid, ssid, ssid_len))) {
			if (!m->has_rssi_thold || rssi_dbm >= m->rssi_thold_dbm)
				return true;
		}
	}
	return false;
}

bool rf_2a4m1_pno_on_bss(struct rf_2a4m1_pno_ctx *p, const uint8_t bssid[6],
                const uint8_t *ssid, size_t ssid_len,
                uint8_t channel, int32_t rssi_dbm)
{
	uint8_t i;
	struct rf_2a4m1_pno_result *slot = NULL;
	int32_t worst_rssi = 0;
	uint8_t worst_idx = 0;

	if (!p || !p->active || !bssid || ssid_len > RF_2A4M1_PNO_MAX_SSID_LEN)
		return false;
	if (ssid_len > 0u && !ssid)
		return false;
	if (!rf_2a4m1_pno_matches_any(p, ssid, ssid_len, rssi_dbm))
		return false;

	/* Deduplicate by BSSID; report again only if RSSI improved by >= 3 dB. */
	for (i = 0; i < p->n_results; i++) {
		if (p->results[i].valid &&
		    rf_2a4m1_pno_eq(p->results[i].bssid, bssid, 6u)) {
			if (rssi_dbm >= p->results[i].rssi_dbm + 3) {
				p->results[i].rssi_dbm = rssi_dbm;
				p->results[i].channel = channel;
				p->matches_found++;
				return true;
			}
			return false;
		}
	}

	if (p->n_results < RF_2A4M1_PNO_MAX_RESULTS) {
		slot = &p->results[p->n_results++];
	} else {
		/* Evict weakest entry only if the new BSS is stronger. */
		worst_rssi = p->results[0].rssi_dbm;
		for (i = 1u; i < RF_2A4M1_PNO_MAX_RESULTS; i++) {
			if (p->results[i].rssi_dbm < worst_rssi) {
				worst_rssi = p->results[i].rssi_dbm;
				worst_idx = i;
			}
		}
		if (rssi_dbm <= worst_rssi)
			return false;
		slot = &p->results[worst_idx];
	}

	memset(slot, 0, sizeof(*slot));
	memcpy(slot->bssid, bssid, 6u);
	if (ssid_len > 0u)
		memcpy(slot->ssid, ssid, ssid_len);
	slot->ssid_len = (uint8_t)ssid_len;
	slot->channel = channel;
	slot->rssi_dbm = rssi_dbm;
	slot->valid = true;
	p->matches_found++;
	return true;
}

void rf_2a4m1_rf_freq_cal_init(struct rf_2a4m1_rf_freq_cal *fc, int32_t init_cap,
                      int32_t cap_min, int32_t cap_max,
                      int32_t deadband, int32_t max_step)
{
	if (!fc)
		return;
	memset(fc, 0, sizeof(*fc));
	fc->cap_min = cap_min;
	fc->cap_max = (cap_max >= cap_min) ? cap_max : cap_min;
	if (init_cap < fc->cap_min)
		init_cap = fc->cap_min;
	else if (init_cap > fc->cap_max)
		init_cap = fc->cap_max;
	fc->cap_code = init_cap;
	fc->deadband = (deadband >= 0) ? deadband : 0;
	fc->max_step = (max_step > 0) ? max_step : 1;
	fc->min_samples = 4u;
}

void rf_2a4m1_rf_freq_cal_sample(struct rf_2a4m1_rf_freq_cal *fc, int32_t freq_off)
{
	if (!fc)
		return;
	if (fc->foff_count < 0xffffu) {
		fc->foff_sum += freq_off;
		fc->foff_count++;
	}
}

bool rf_2a4m1_rf_freq_cal_step(struct rf_2a4m1_rf_freq_cal *fc, int32_t *new_cap)
{
	int32_t avg;
	int32_t delta = 0;
	int32_t next;

	if (!fc || fc->foff_count == 0u || fc->foff_count < fc->min_samples)
		return false;

	avg = fc->foff_sum / (int32_t)fc->foff_count;
	fc->foff_sum = 0;
	fc->foff_count = 0;

	if (avg > fc->deadband) {
		delta = avg - fc->deadband;
		if (delta > fc->max_step)
			delta = fc->max_step;
	} else if (avg < -fc->deadband) {
		delta = avg + fc->deadband;
		if (delta < -fc->max_step)
			delta = -fc->max_step;
	} else {
		return false;
	}

	/* Positive RX frequency offset -> decrease XTAL cap code (and vice versa). */
	next = fc->cap_code - delta;
	if (next < fc->cap_min)
		next = fc->cap_min;
	else if (next > fc->cap_max)
		next = fc->cap_max;

	if (next == fc->cap_code)
		return false;

	fc->cap_code = next;
	fc->updates_applied++;
	if (new_cap)
		*new_cap = next;
	return true;
}

void rf_2a4m1_rf_tssi_init(struct rf_2a4m1_rf_tssi_loop *tl, int32_t ref_tssi, int32_t slope_q8,
                  int32_t comp_min_qdbm, int32_t comp_max_qdbm,
                  int32_t step_max_qdbm, int32_t temp_ref)
{
	if (!tl)
		return;
	memset(tl, 0, sizeof(*tl));
	tl->ref_tssi = ref_tssi;
	tl->slope_q8 = (slope_q8 > 0) ? slope_q8 : 256; /* default 1.0 TSSI/qdbm */
	tl->comp_min_qdbm = comp_min_qdbm;
	tl->comp_max_qdbm = (comp_max_qdbm >= comp_min_qdbm)
		? comp_max_qdbm : comp_min_qdbm;
	tl->step_max_qdbm = (step_max_qdbm > 0) ? step_max_qdbm : 1;
	tl->temp_ref = temp_ref;
	tl->temp_last = temp_ref;
}

int32_t rf_2a4m1_rf_tssi_update(struct rf_2a4m1_rf_tssi_loop *tl, int32_t raw_tssi, int32_t temp_now)
{
	int32_t sample_q3;
	int32_t avg_tssi;
	int32_t err_tssi;
	int32_t err_qdbm;
	int32_t step;
	int32_t next;

	if (!tl)
		return 0;

	tl->temp_last = temp_now;
	tl->ticks++;

	/* Smooth TSSI with alpha = 1/4 in q3 fixed point. */
	sample_q3 = raw_tssi * 8;
	if (!tl->tssi_valid) {
		tl->ewma_tssi_q3 = sample_q3;
		tl->tssi_valid = true;
	} else {
		int32_t diff = sample_q3 - tl->ewma_tssi_q3;
		int32_t d = (diff >= 0) ? (diff >> 2) : -((-diff) >> 2);

		if (d == 0 && diff != 0)
			d = (diff > 0) ? 1 : -1;
		tl->ewma_tssi_q3 += d;
	}

	avg_tssi = (tl->ewma_tssi_q3 >= 0)
		? ((tl->ewma_tssi_q3 + 4) / 8)
		: ((tl->ewma_tssi_q3 - 4) / 8);

	/* Positive error (ref > measured) means PA power dropped -> boost comp_qdbm. */
	if (tl->slope_q8 <= 0)
		return tl->comp_qdbm;
	err_tssi = tl->ref_tssi - avg_tssi;
	err_qdbm = (err_tssi * 256) / tl->slope_q8;

	step = err_qdbm;
	if (step > tl->step_max_qdbm)
		step = tl->step_max_qdbm;
	else if (step < -tl->step_max_qdbm)
		step = -tl->step_max_qdbm;

	next = tl->comp_qdbm + step;
	if (next < tl->comp_min_qdbm)
		next = tl->comp_min_qdbm;
	else if (next > tl->comp_max_qdbm)
		next = tl->comp_max_qdbm;

	tl->comp_qdbm = next;
	return next;
}

void rf_2a4m1_survey_init(struct rf_2a4m1_channel_survey_table *t)
{
	if (!t)
		return;
	memset(t, 0, sizeof *t);
}

static struct rf_2a4m1_channel_survey *rf_2a4m1_survey_find_or_alloc(struct rf_2a4m1_channel_survey_table *t,
                                                   uint16_t freq_mhz)
{
	uint32_t i;

	if (!t || freq_mhz == 0u)
		return NULL;
	for (i = 0u; i < t->count; i++) {
		if (t->ch[i].freq_mhz == freq_mhz)
			return &t->ch[i];
	}
	if (t->count >= RF_2A4M1_SURVEY_MAX_CHANNELS)
		return NULL;
	i = t->count++;
	memset(&t->ch[i], 0, sizeof t->ch[i]);
	t->ch[i].freq_mhz = freq_mhz;
	return &t->ch[i];
}

int rf_2a4m1_survey_record_rx(struct rf_2a4m1_channel_survey_table *t, uint16_t freq_mhz,
                     int8_t rssi_dbm, uint32_t air_us, bool is_beacon)
{
	struct rf_2a4m1_channel_survey *s = rf_2a4m1_survey_find_or_alloc(t, freq_mhz);

	if (!s)
		return -1;
	if (s->rx_frames == 0u) {
		s->rssi_ewma = rssi_dbm;
		s->rssi_min  = rssi_dbm;
		s->rssi_max  = rssi_dbm;
	} else {
		/* 3/4 old + 1/4 new EWMA in signed integer arithmetic. */
		int32_t e = ((int32_t)s->rssi_ewma * 3 + (int32_t)rssi_dbm) / 4;
		s->rssi_ewma = (int8_t)e;
		if (rssi_dbm < s->rssi_min)
			s->rssi_min = rssi_dbm;
		if (rssi_dbm > s->rssi_max)
			s->rssi_max = rssi_dbm;
	}
	s->rx_frames++;
	if (is_beacon)
		s->rx_beacons++;
	s->time_rx_ms += (uint64_t)(air_us / 1000u);
	return 0;
}

int rf_2a4m1_survey_record_cca(struct rf_2a4m1_channel_survey_table *t, uint16_t freq_mhz,
                      uint32_t active_ms, uint32_t busy_ms, uint32_t tx_ms,
                      bool noise_valid, int8_t noise_dbm)
{
	struct rf_2a4m1_channel_survey *s = rf_2a4m1_survey_find_or_alloc(t, freq_mhz);

	if (!s)
		return -1;
	s->time_active_ms += (uint64_t)active_ms;
	s->time_busy_ms   += (uint64_t)busy_ms;
	s->time_tx_ms     += (uint64_t)tx_ms;
	if (noise_valid) {
		if (!s->have_noise) {
			s->noise_dbm  = noise_dbm;
			s->have_noise = true;
		} else {
			int32_t n = ((int32_t)s->noise_dbm * 3 + (int32_t)noise_dbm) / 4;
			s->noise_dbm = (int8_t)n;
		}
	}
	return 0;
}

const struct rf_2a4m1_channel_survey *rf_2a4m1_survey_get(const struct rf_2a4m1_channel_survey_table *t,
                                        uint16_t freq_mhz)
{
	uint32_t i;

	if (!t || freq_mhz == 0u)
		return NULL;
	for (i = 0u; i < t->count; i++) {
		if (t->ch[i].freq_mhz == freq_mhz)
			return &t->ch[i];
	}
	return NULL;
}

const struct rf_2a4m1_channel_survey *rf_2a4m1_survey_at(const struct rf_2a4m1_channel_survey_table *t,
                                       uint32_t idx)
{
	if (!t || idx >= t->count)
		return NULL;
	return &t->ch[idx];
}

uint32_t rf_2a4m1_survey_busy_pct(const struct rf_2a4m1_channel_survey *s)
{
	uint64_t a, b;

	if (!s || s->time_active_ms == 0u)
		return 0u;
	a = s->time_active_ms;
	b = (s->time_busy_ms > a) ? a : s->time_busy_ms;
	/* Avoid 64-bit division on 32-bit targets by scaling down into 32-bit range. */
	while (a > 0x00ffffffu) {
		a >>= 8;
		b >>= 8;
	}
	if (a == 0u)
		return 0u;
	return (uint32_t)(((uint32_t)b * 100u) / (uint32_t)a);
}

static int rf_2a4m1_txpwr_5g_subband(uint8_t ch)
{
	if (ch >= 36u && ch <= 48u)
		return 0; /* UNII-1 */
	if (ch >= 52u && ch <= 64u)
		return 1; /* UNII-2 */
	if (ch >= 100u && ch <= 144u)
		return 2; /* UNII-2e */
	if (ch >= 149u && ch <= 165u)
		return 3; /* UNII-3 */
	return -1;
}

void rf_2a4m1_txpwr_init(struct rf_2a4m1_txpwr_ctx *t, int32_t chip_min_qdbm,
                int32_t chip_max_2g_qdbm, int32_t chip_max_5g_qdbm)
{
	unsigned int i;

	if (!t)
		return;
	memset(t, 0, sizeof(*t));
	t->chip_min_qdbm = chip_min_qdbm;
	t->chip_max_2g_qdbm = (chip_max_2g_qdbm >= chip_min_qdbm)
		? chip_max_2g_qdbm : chip_min_qdbm;
	t->chip_max_5g_qdbm = (chip_max_5g_qdbm >= chip_min_qdbm)
		? chip_max_5g_qdbm : chip_min_qdbm;
	for (i = 0; i < RF_2A4M1_TXPWR_2G_CH_MAX; i++)
		t->reg_2g_qdbm[i] = RF_2A4M1_TXPWR_QDBM(20);
	for (i = 0; i < RF_2A4M1_TXPWR_5G_SUBBANDS; i++)
		t->reg_5g_qdbm[i] = RF_2A4M1_TXPWR_QDBM(20);
	t->user_mode = RF_2A4M1_TXPWR_MODE_AUTO;
}

bool rf_2a4m1_txpwr_set_reg_chan(struct rf_2a4m1_txpwr_ctx *t, uint8_t ch, int32_t reg_qdbm)
{
	int sb;

	if (!t || reg_qdbm < 0)
		return false;
	if (ch >= 1u && ch <= RF_2A4M1_TXPWR_2G_CH_MAX) {
		t->reg_2g_qdbm[ch - 1u] = reg_qdbm;
		return true;
	}
	sb = rf_2a4m1_txpwr_5g_subband(ch);
	if (sb >= 0) {
		t->reg_5g_qdbm[sb] = reg_qdbm;
		return true;
	}
	return false;
}

void rf_2a4m1_txpwr_set_sar(struct rf_2a4m1_txpwr_ctx *t, enum rf_2a4m1_txpwr_band_idx band,
                   bool enable, int32_t sar_qdbm)
{
	if (!t)
		return;
	if (band == RF_2A4M1_TXPWR_BAND_2G) {
		t->sar_2g_set = enable;
		t->sar_2g_qdbm = enable ? sar_qdbm : 0;
	} else if (band == RF_2A4M1_TXPWR_BAND_5G) {
		t->sar_5g_set = enable;
		t->sar_5g_qdbm = enable ? sar_qdbm : 0;
	}
}

void rf_2a4m1_txpwr_set_user(struct rf_2a4m1_txpwr_ctx *t, enum rf_2a4m1_txpwr_user_mode mode,
                    int32_t user_qdbm)
{
	if (!t)
		return;
	t->user_mode = (uint8_t)mode;
	t->user_qdbm = user_qdbm;
}

void rf_2a4m1_txpwr_set_thermal_backoff(struct rf_2a4m1_txpwr_ctx *t, int32_t backoff_qdbm)
{
	if (!t)
		return;
	t->thermal_backoff_qdbm = (backoff_qdbm > 0) ? backoff_qdbm : 0;
}

int32_t rf_2a4m1_txpwr_resolve_qdbm(const struct rf_2a4m1_txpwr_ctx *t, uint8_t ch,
                           int32_t rate_offset_qdbm)
{
	int32_t hard_cap;
	int32_t target;
	int sb;

	if (!t)
		return 0;

	if (ch >= 1u && ch <= RF_2A4M1_TXPWR_2G_CH_MAX) {
		hard_cap = t->chip_max_2g_qdbm;
		if (t->reg_2g_qdbm[ch - 1u] < hard_cap)
			hard_cap = t->reg_2g_qdbm[ch - 1u];
		if (t->sar_2g_set && t->sar_2g_qdbm < hard_cap)
			hard_cap = t->sar_2g_qdbm;
	} else {
		sb = rf_2a4m1_txpwr_5g_subband(ch);
		if (sb < 0)
			return t->chip_min_qdbm;
		hard_cap = t->chip_max_5g_qdbm;
		if (t->reg_5g_qdbm[sb] < hard_cap)
			hard_cap = t->reg_5g_qdbm[sb];
		if (t->sar_5g_set && t->sar_5g_qdbm < hard_cap)
			hard_cap = t->sar_5g_qdbm;
	}

	if (t->user_mode == RF_2A4M1_TXPWR_MODE_FIXED) {
		target = t->user_qdbm;
		if (target > hard_cap)
			target = hard_cap;
	} else if (t->user_mode == RF_2A4M1_TXPWR_MODE_LIMIT) {
		target = (t->user_qdbm < hard_cap) ? t->user_qdbm : hard_cap;
	} else {
		target = hard_cap;
	}

	/* Apply per-rate offset (only downward or within hard_cap) + thermal backoff. */
	target += rate_offset_qdbm;
	if (target > hard_cap)
		target = hard_cap;
	target -= t->thermal_backoff_qdbm;

	if (target < t->chip_min_qdbm)
		target = t->chip_min_qdbm;
	return target;
}

