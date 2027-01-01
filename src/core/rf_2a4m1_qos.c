// SPDX-License-Identifier: GPL-2.0
//
// rf-2a4m1 -- GPL Wi-Fi driver for MediaTek MT7601U USB silicon.
// 802.11e QoS/WMM (EDCA, UP->AC, TSPEC admission control)
//
// Copyright (c) GenBasic.
// Licensed under the GNU General Public License, version 2.
//
// This file is machine-generated. Do not hand-edit.


#include "rf_2a4m1_core.h"

/* file-scope constants + helper types */
#define RF_2A4M1_AP_ETH_P_ARP 0x0806u
#define RF_2A4M1_AC_REC_LEN 4
struct rf_2a4m1_ac_default { uint8_t aifsn, ecwmin, ecwmax; uint16_t txop; };

/* file-local forward declarations */
static bool rf_2a4m1_ap_ps_put_head(struct rf_2a4m1_ap_ps_sta *s, const uint8_t *msdu, uint16_t len,
			   uint8_t retries, uint16_t seq11, bool from_direct,
			   uint32_t first_ms);
static bool rf_2a4m1_wmm_hdr_ok(const uint8_t *body, uint8_t dlen, uint8_t subtype, uint8_t min_len);
static int rf_2a4m1_ap_ps_frame_expired(uint32_t first_ms, uint32_t now_ms, uint8_t retries);
static int32_t rf_2a4m1_clamp_deficit(int32_t v);
static rf_2a4m1_s8021x_status rf_2a4m1_charge_common(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id,
				   uint8_t ac, uint32_t duration_us,
				   uint32_t now_ms, bool is_tx);
static struct rf_2a4m1_ts_admission *rf_2a4m1_adm_find(struct rf_2a4m1_qos_admission *a, uint8_t tsid);
static uint16_t rf_2a4m1_clamp_weight(uint16_t weight);
static uint32_t rf_2a4m1_div_ceil_u32(uint32_t num, uint32_t den);
static uint32_t rf_2a4m1_ofdm_ndbps(uint8_t rate_500k);
static void rf_2a4m1_ac_rec_get(const uint8_t *b, struct rf_2a4m1_edca_ac_rec *r);
static void rf_2a4m1_ac_rec_put(uint8_t *b, const struct rf_2a4m1_edca_ac_rec *r);
static void rf_2a4m1_airtime_zero(void *p, size_t n);
static void rf_2a4m1_ap_ps_note_rx(struct rf_2a4m1_ap_ps_sta *s, uint32_t *cls, bool pm);
static void rf_2a4m1_ap_ps_ring_abandon(struct rf_2a4m1_ap_ps_sta *s, uint16_t seq11);
static void rf_2a4m1_tspec_body_get(const uint8_t *b, struct rf_2a4m1_tspec *t);
static void rf_2a4m1_tspec_body_put(uint8_t *b, const struct rf_2a4m1_tspec *t);

uint32_t rf_2a4m1_ts_info_pack(const struct rf_2a4m1_ts_info *i)
{
	uint32_t v = i->traffic_type ? 1u : 0u;
	v |= (uint32_t)(i->tsid & 0x0f) << 1;
	v |= (uint32_t)(i->direction & 0x03) << 5;
	v |= (uint32_t)(i->access_policy & 0x03) << 7;
	if (i->aggregation) v |= 1u << 9;
	if (i->apsd)        v |= 1u << 10;
	v |= (uint32_t)(i->user_priority & 0x07) << 11;
	v |= (uint32_t)(i->ack_policy & 0x03) << 14;
	if (i->schedule)    v |= 1u << 16;
	return v & 0x00ffffffu;
}

void rf_2a4m1_ts_info_unpack(uint32_t v, struct rf_2a4m1_ts_info *out)
{
	out->traffic_type  = (v & 0x1u) != 0;
	out->tsid          = (uint8_t)((v >> 1) & 0x0f);
	out->direction     = (uint8_t)((v >> 5) & 0x03);
	out->access_policy = (uint8_t)((v >> 7) & 0x03);
	out->aggregation   = ((v >> 9) & 0x1u) != 0;
	out->apsd          = ((v >> 10) & 0x1u) != 0;
	out->user_priority = (uint8_t)((v >> 11) & 0x07);
	out->ack_policy    = (uint8_t)((v >> 14) & 0x03);
	out->schedule      = ((v >> 16) & 0x1u) != 0;
}

static void rf_2a4m1_tspec_body_put(uint8_t *b, const struct rf_2a4m1_tspec *t)
{
	uint32_t ti = rf_2a4m1_ts_info_pack(&t->ts);
	b[0] = (uint8_t)ti; b[1] = (uint8_t)(ti >> 8); b[2] = (uint8_t)(ti >> 16);
	b += 3;
	rf_2a4m1_put_le16(b, t->nominal_msdu);  b += 2;
	rf_2a4m1_put_le16(b, t->max_msdu);      b += 2;
	rf_2a4m1_put_le32(b, t->min_si);        b += 4;
	rf_2a4m1_put_le32(b, t->max_si);        b += 4;
	rf_2a4m1_put_le32(b, t->inactivity);    b += 4;
	rf_2a4m1_put_le32(b, t->suspension);    b += 4;
	rf_2a4m1_put_le32(b, t->service_start); b += 4;
	rf_2a4m1_put_le32(b, t->min_rate);      b += 4;
	rf_2a4m1_put_le32(b, t->mean_rate);     b += 4;
	rf_2a4m1_put_le32(b, t->peak_rate);     b += 4;
	rf_2a4m1_put_le32(b, t->burst_size);    b += 4;
	rf_2a4m1_put_le32(b, t->delay_bound);   b += 4;
	rf_2a4m1_put_le32(b, t->min_phy_rate);  b += 4;
	rf_2a4m1_put_le16(b, t->surplus_bw);    b += 2;
	rf_2a4m1_put_le16(b, t->medium_time);
}

static void rf_2a4m1_tspec_body_get(const uint8_t *b, struct rf_2a4m1_tspec *t)
{
	uint32_t ti = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16);
	rf_2a4m1_ts_info_unpack(ti, &t->ts);
	b += 3;
	t->nominal_msdu = rf_2a4m1_get_le16(b); b += 2;
	t->max_msdu     = rf_2a4m1_get_le16(b); b += 2;
	t->min_si       = rf_2a4m1_get_le32(b); b += 4;
	t->max_si       = rf_2a4m1_get_le32(b); b += 4;
	t->inactivity   = rf_2a4m1_get_le32(b); b += 4;
	t->suspension   = rf_2a4m1_get_le32(b); b += 4;
	t->service_start= rf_2a4m1_get_le32(b); b += 4;
	t->min_rate     = rf_2a4m1_get_le32(b); b += 4;
	t->mean_rate    = rf_2a4m1_get_le32(b); b += 4;
	t->peak_rate    = rf_2a4m1_get_le32(b); b += 4;
	t->burst_size   = rf_2a4m1_get_le32(b); b += 4;
	t->delay_bound  = rf_2a4m1_get_le32(b); b += 4;
	t->min_phy_rate = rf_2a4m1_get_le32(b); b += 4;
	t->surplus_bw   = rf_2a4m1_get_le16(b); b += 2;
	t->medium_time  = rf_2a4m1_get_le16(b);
}

size_t rf_2a4m1_tspec_build(uint8_t *out, size_t cap, const struct rf_2a4m1_tspec *t)
{
	if (!out || !t || cap < 2u + RF_2A4M1_TSPEC_BODY_LEN)
		return 0;
	out[0] = RF_2A4M1_WLAN_EID_TSPEC;
	out[1] = RF_2A4M1_TSPEC_BODY_LEN;
	rf_2a4m1_tspec_body_put(out + 2, t);
	return 2u + RF_2A4M1_TSPEC_BODY_LEN;
}

bool rf_2a4m1_tspec_parse(const uint8_t *body, uint8_t dlen, struct rf_2a4m1_tspec *out)
{
	if (!body || !out || dlen != RF_2A4M1_TSPEC_BODY_LEN)
		return false;
	rf_2a4m1_tspec_body_get(body, out);
	return true;
}

size_t rf_2a4m1_addts_req_build(uint8_t *out, size_t cap, uint8_t dialog, const struct rf_2a4m1_tspec *t)
{
	if (!out || !t || cap < 3u + 2u + RF_2A4M1_TSPEC_BODY_LEN)
		return 0;
	out[0] = RF_2A4M1_WLAN_ACTION_CAT_QOS;
	out[1] = RF_2A4M1_QOS_ACTION_ADDTS_REQ;
	out[2] = dialog;
	size_t n = rf_2a4m1_tspec_build(out + 3, cap - 3, t);
	if (n == 0)
		return 0;
	return 3 + n;
}

bool rf_2a4m1_addts_req_parse(const uint8_t *in, size_t len, uint8_t *dialog, struct rf_2a4m1_tspec *out)
{
	if (!in || !out || len < 3u + 2u + RF_2A4M1_TSPEC_BODY_LEN)
		return false;
	if (in[0] != RF_2A4M1_WLAN_ACTION_CAT_QOS || in[1] != RF_2A4M1_QOS_ACTION_ADDTS_REQ)
		return false;
	if (in[3] != RF_2A4M1_WLAN_EID_TSPEC || in[4] != RF_2A4M1_TSPEC_BODY_LEN)
		return false;
	if (dialog)
		*dialog = in[2];
	return rf_2a4m1_tspec_parse(in + 5, in[4], out);
}

size_t rf_2a4m1_addts_rsp_build(uint8_t *out, size_t cap, uint8_t dialog, uint16_t status,
                       const struct rf_2a4m1_tspec *t)
{
	if (!out || !t || cap < 5u + 2u + RF_2A4M1_TSPEC_BODY_LEN)
		return 0;
	out[0] = RF_2A4M1_WLAN_ACTION_CAT_QOS;
	out[1] = RF_2A4M1_QOS_ACTION_ADDTS_RSP;
	out[2] = dialog;
	rf_2a4m1_put_le16(out + 3, status);
	size_t n = rf_2a4m1_tspec_build(out + 5, cap - 5, t);
	if (n == 0)
		return 0;
	return 5 + n;
}

bool rf_2a4m1_addts_rsp_parse(const uint8_t *in, size_t len, uint8_t *dialog, uint16_t *status,
                     struct rf_2a4m1_tspec *out)
{
	if (!in || !out || len < 5u + 2u + RF_2A4M1_TSPEC_BODY_LEN)
		return false;
	if (in[0] != RF_2A4M1_WLAN_ACTION_CAT_QOS || in[1] != RF_2A4M1_QOS_ACTION_ADDTS_RSP)
		return false;
	if (in[5] != RF_2A4M1_WLAN_EID_TSPEC || in[6] != RF_2A4M1_TSPEC_BODY_LEN)
		return false;
	if (dialog)
		*dialog = in[2];
	if (status)
		*status = rf_2a4m1_get_le16(in + 3);
	return rf_2a4m1_tspec_parse(in + 7, in[6], out);
}

size_t rf_2a4m1_delts_build(uint8_t *out, size_t cap, const struct rf_2a4m1_ts_info *ts, uint16_t reason)
{
	if (!out || !ts)
		return 0;
	struct rf_2a4m1_wr w;
	rf_2a4m1_wr_init(&w, out, cap);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_WLAN_ACTION_CAT_QOS);
	rf_2a4m1_wr_u8(&w, RF_2A4M1_QOS_ACTION_DELTS);
	rf_2a4m1_wr_le24(&w, rf_2a4m1_ts_info_pack(ts));   /* TS Info: 3-octet little-endian */
	rf_2a4m1_wr_le16(&w, reason);
	return rf_2a4m1_wr_done(&w);
}

bool rf_2a4m1_delts_parse(const uint8_t *in, size_t len, struct rf_2a4m1_ts_info *ts, uint16_t *reason)
{
	if (!in || !ts || len < 7)
		return false;
	if (in[0] != RF_2A4M1_WLAN_ACTION_CAT_QOS || in[1] != RF_2A4M1_QOS_ACTION_DELTS)
		return false;
	uint32_t ti = (uint32_t)in[2] | ((uint32_t)in[3] << 8) | ((uint32_t)in[4] << 16);
	rf_2a4m1_ts_info_unpack(ti, ts);
	if (reason)
		*reason = rf_2a4m1_get_le16(in + 5);
	return true;
}

void rf_2a4m1_qos_admission_init(struct rf_2a4m1_qos_admission *a)
{
	if (!a)
		return;
	for (int i = 0; i < RF_2A4M1_QOS_ADM_MAX_TS; i++) {
		a->ts[i].in_use      = false;
		a->ts[i].tsid        = 0;
		a->ts[i].ac          = 0;
		a->ts[i].direction   = 0;
		a->ts[i].medium_time = 0;
	}
	for (int ac = 0; ac < RF_2A4M1_QOS_AC_COUNT; ac++) {
		a->ac_total[ac] = 0;
		a->ac_limit[ac] = RF_2A4M1_QOS_ADM_DEFAULT_AC_LIMIT;
	}
}

void rf_2a4m1_qos_admission_set_limit(struct rf_2a4m1_qos_admission *a, uint8_t ac, uint32_t limit)
{
	if (!a || ac >= RF_2A4M1_QOS_AC_COUNT)
		return;
	a->ac_limit[ac] = limit;
}

static struct rf_2a4m1_ts_admission *rf_2a4m1_adm_find(struct rf_2a4m1_qos_admission *a, uint8_t tsid)
{
	for (int i = 0; i < RF_2A4M1_QOS_ADM_MAX_TS; i++)
		if (a->ts[i].in_use && a->ts[i].tsid == tsid)
			return &a->ts[i];
	return NULL;
}

enum rf_2a4m1_qos_admit_result rf_2a4m1_qos_admission_admit(struct rf_2a4m1_qos_admission *a, uint8_t tsid, uint8_t ac,
                                          uint8_t direction, uint16_t medium_time)
{
	if (!a || tsid > 0x0fu || ac >= RF_2A4M1_QOS_AC_COUNT)
		return RF_2A4M1_QOS_ADMIT_REFUSED_ARG;
	if (rf_2a4m1_adm_find(a, tsid))
		return RF_2A4M1_QOS_ADMIT_REFUSED_DUP;          /* double-add: reject, never double-count */

	/* Overflow guard, subtraction form: room = limit - total, compared against `room` (never
	 * total + medium_time) so it cannot wrap upward. The subtraction itself must be guarded:
	 * qos_admission_set_limit() can lower an AC ceiling BELOW the already-admitted total (it
	 * does not evict streams), so total <= limit is NOT an invariant here — clamp to 0 (refuse)
	 * rather than let limit - total underflow to a huge room and wrongly admit an over-budget
	 * stream. Mirrors qos_admission_ac_remaining()'s guard. */
	uint32_t room = (a->ac_limit[ac] >= a->ac_total[ac])
	                    ? a->ac_limit[ac] - a->ac_total[ac]
	                    : 0u;
	if ((uint32_t)medium_time > room)
		return RF_2A4M1_QOS_ADMIT_REFUSED_LIMIT;

	struct rf_2a4m1_ts_admission *slot = NULL;
	for (int i = 0; i < RF_2A4M1_QOS_ADM_MAX_TS; i++) {
		if (!a->ts[i].in_use) { slot = &a->ts[i]; break; }
	}
	if (!slot)
		return RF_2A4M1_QOS_ADMIT_REFUSED_FULL;

	slot->in_use      = true;
	slot->tsid        = tsid;
	slot->ac          = ac;
	slot->direction   = direction;
	slot->medium_time = medium_time;
	a->ac_total[ac] += medium_time;
	return RF_2A4M1_QOS_ADMIT_OK;
}

enum rf_2a4m1_qos_admit_result rf_2a4m1_qos_admission_admit_tspec(struct rf_2a4m1_qos_admission *a, const struct rf_2a4m1_tspec *granted)
{
	if (!a || !granted)
		return RF_2A4M1_QOS_ADMIT_REFUSED_ARG;
	uint8_t ac = rf_2a4m1_qos_up_to_ac(granted->ts.user_priority);
	return rf_2a4m1_qos_admission_admit(a, granted->ts.tsid, ac, granted->ts.direction,
	                           granted->medium_time);
}

bool rf_2a4m1_qos_admission_release(struct rf_2a4m1_qos_admission *a, uint8_t tsid)
{
	if (!a)
		return false;
	struct rf_2a4m1_ts_admission *e = rf_2a4m1_adm_find(a, tsid);
	if (!e)
		return false;                          /* delete-without-add: no-op, no underflow */
	uint8_t ac = e->ac & 0x03u;
	/* The admit-time invariant guarantees total >= this stream's medium_time; clamp anyway
	 * so a corrupted record can never underflow the AC total. */
	if (a->ac_total[ac] >= e->medium_time)
		a->ac_total[ac] -= e->medium_time;
	else
		a->ac_total[ac] = 0;
	e->in_use      = false;
	e->medium_time = 0;
	return true;
}

bool rf_2a4m1_qos_admission_release_ts(struct rf_2a4m1_qos_admission *a, const struct rf_2a4m1_ts_info *ts)
{
	if (!a || !ts)
		return false;
	return rf_2a4m1_qos_admission_release(a, ts->tsid);
}

static void rf_2a4m1_airtime_zero(void *p, size_t n)
{
	uint8_t *b = (uint8_t *)p;

	for (size_t i = 0; i < n; i++)
		b[i] = 0;
}

static uint32_t rf_2a4m1_div_ceil_u32(uint32_t num, uint32_t den)
{
	return (num + den - 1u) / den;
}

static uint32_t rf_2a4m1_ofdm_ndbps(uint8_t rate_500k)
{
	switch (rate_500k) {
	case 12u:  return 24u;   /* 6 Mbps */
	case 18u:  return 36u;   /* 9 Mbps */
	case 24u:  return 48u;   /* 12 Mbps */
	case 36u:  return 72u;   /* 18 Mbps */
	case 48u:  return 96u;   /* 24 Mbps */
	case 72u:  return 144u;  /* 36 Mbps */
	case 96u:  return 192u;  /* 48 Mbps */
	case 108u: return 216u;  /* 54 Mbps */
	default:   return 0u;
	}
}

static const uint16_t rf_2a4m1_ht_ndbps_20[8] = { 26, 52, 78, 104, 156, 208, 234, 260 };

static const uint16_t rf_2a4m1_ht_ndbps_40[8] = { 54, 108, 162, 216, 324, 432, 486, 540 };

uint32_t rf_2a4m1_airtime_calc_tx_us(const struct rf_2a4m1_airtime_tx_spec *spec)
{
	uint32_t bits;
	uint32_t ndbps;
	uint32_t nsym;
	uint32_t preamble_us;
	uint32_t data_us;
	uint32_t sigext_us;

	if (!spec || spec->bytes == 0u)
		return 0u;

	sigext_us = (spec->flags & RF_2A4M1_AIRTIME_F_2GHZ_SIGEXT) ? 6u : 0u;

	switch (spec->phy) {
	case RF_2A4M1_AIRTIME_PHY_CCK: {
		/* IEEE 802.11-2020 §16.3.4: 1/2/5.5/11 Mbps (rate = 2/4/11/22 in 500 kbps). */
		uint32_t r = spec->mcs_or_rate;

		if (r != 2u && r != 4u && r != 11u && r != 22u)
			return 0u;
		/* 1 Mbps always uses long preamble (192 us); 2/5.5/11 may use short (96 us). */
		if ((spec->flags & RF_2A4M1_AIRTIME_F_SHORT_PREAMBLE) && r != 2u)
			preamble_us = 96u;
		else
			preamble_us = 192u;
		/* Duration = ceil(bytes * 8 / (r * 0.5)) = ceil(bytes * 16 / r) us. */
		data_us = rf_2a4m1_div_ceil_u32((uint32_t)spec->bytes * 16u, r);
		return preamble_us + data_us;
	}

	case RF_2A4M1_AIRTIME_PHY_OFDM: {
		/* IEEE 802.11-2020 §17.3.2.4: 20 us preamble + 4 us * ceil((16 + 8*L + 6)/Ndbps). */
		ndbps = rf_2a4m1_ofdm_ndbps(spec->mcs_or_rate);
		if (ndbps == 0u)
			return 0u;
		bits = 16u + (uint32_t)spec->bytes * 8u + 6u;
		nsym = rf_2a4m1_div_ceil_u32(bits, ndbps);
		return 20u + nsym * 4u + sigext_us;
	}

	case RF_2A4M1_AIRTIME_PHY_HT: {
		/* IEEE 802.11-2020 §19.3.9 (HT-MF): MCS 0..31 -> nss = 1 + (mcs / 8). */
		uint8_t mcs = spec->mcs_or_rate;
		uint32_t nss;
		uint8_t idx;

		if (mcs > 31u)
			return 0u;
		nss = (uint32_t)(mcs / 8u) + 1u;
		idx = (uint8_t)(mcs % 8u);
		if (spec->bw_mhz == 20u)
			ndbps = (uint32_t)rf_2a4m1_ht_ndbps_20[idx] * nss;
		else if (spec->bw_mhz == 40u)
			ndbps = (uint32_t)rf_2a4m1_ht_ndbps_40[idx] * nss;
		else
			return 0u;
		/* HT-MF preamble: 32 us + 4 us * nss (HT-LTFs). */
		preamble_us = 32u + 4u * nss;
		bits = 16u + (uint32_t)spec->bytes * 8u + 6u;
		nsym = rf_2a4m1_div_ceil_u32(bits, ndbps);
		if (spec->flags & RF_2A4M1_AIRTIME_F_SHORT_GI)
			data_us = rf_2a4m1_div_ceil_u32(nsym * 36u, 10u);
		else
			data_us = nsym * 4u;
		return preamble_us + data_us + sigext_us;
	}



	default:
		return 0u;
	}
}

uint32_t rf_2a4m1_airtime_overhead_us(uint8_t phy, uint8_t is_2ghz, uint8_t is_block_ack)
{
	struct rf_2a4m1_airtime_tx_spec ack;
	uint32_t sifs_us = is_2ghz ? 10u : 16u;

	rf_2a4m1_airtime_zero(&ack, sizeof(ack));
	ack.bytes = is_block_ack ? 32u : 14u;
	if (phy == RF_2A4M1_AIRTIME_PHY_CCK) {
		ack.phy = RF_2A4M1_AIRTIME_PHY_CCK;
		ack.mcs_or_rate = 4u; /* 2 Mbps control response */
	} else {
		ack.phy = RF_2A4M1_AIRTIME_PHY_OFDM;
		ack.mcs_or_rate = 12u; /* 6 Mbps control response */
		if (is_2ghz)
			ack.flags = RF_2A4M1_AIRTIME_F_2GHZ_SIGEXT;
	}
	return sifs_us + rf_2a4m1_airtime_calc_tx_us(&ack);
}

void rf_2a4m1_airtime_sched_init(struct rf_2a4m1_airtime_sched *sched, uint32_t quantum_us)
{
	if (!sched)
		return;
	rf_2a4m1_airtime_zero(sched, sizeof(*sched));
	sched->quantum_us = (quantum_us == 0u) ? RF_2A4M1_AIRTIME_DEFAULT_QUANTUM_US : quantum_us;
}

static uint16_t rf_2a4m1_clamp_weight(uint16_t weight)
{
	if (weight == 0u)
		return RF_2A4M1_AIRTIME_DEFAULT_WEIGHT;
	if (weight < RF_2A4M1_AIRTIME_MIN_WEIGHT)
		return RF_2A4M1_AIRTIME_MIN_WEIGHT;
	if (weight > RF_2A4M1_AIRTIME_MAX_WEIGHT)
		return RF_2A4M1_AIRTIME_MAX_WEIGHT;
	return weight;
}

static int32_t rf_2a4m1_clamp_deficit(int32_t v)
{
	if (v > RF_2A4M1_AIRTIME_MAX_DEFICIT_US)
		return RF_2A4M1_AIRTIME_MAX_DEFICIT_US;
	if (v < RF_2A4M1_AIRTIME_MIN_DEFICIT_US)
		return RF_2A4M1_AIRTIME_MIN_DEFICIT_US;
	return v;
}

rf_2a4m1_s8021x_status rf_2a4m1_airtime_sta_add(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id, uint16_t weight)
{
	struct rf_2a4m1_airtime_sta *s;

	if (!sched || sta_id >= RF_2A4M1_AIRTIME_MAX_STAS)
		return RF_2A4M1_S8021X_ERR_INVAL;
	s = &sched->stas[sta_id];
	rf_2a4m1_airtime_zero(s, sizeof(*s));
	s->in_use = 1u;
	s->weight = rf_2a4m1_clamp_weight(weight);
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_airtime_sta_del(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id)
{
	if (!sched || sta_id >= RF_2A4M1_AIRTIME_MAX_STAS)
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (!sched->stas[sta_id].in_use)
		return RF_2A4M1_S8021X_ERR_NOTFOUND;
	rf_2a4m1_airtime_zero(&sched->stas[sta_id], sizeof(sched->stas[sta_id]));
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_airtime_sta_set_weight(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id, uint16_t weight)
{
	if (!sched || sta_id >= RF_2A4M1_AIRTIME_MAX_STAS)
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (!sched->stas[sta_id].in_use)
		return RF_2A4M1_S8021X_ERR_NOTFOUND;
	sched->stas[sta_id].weight = rf_2a4m1_clamp_weight(weight);
	return RF_2A4M1_S8021X_OK;
}

static rf_2a4m1_s8021x_status rf_2a4m1_charge_common(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id,
				   uint8_t ac, uint32_t duration_us,
				   uint32_t now_ms, bool is_tx)
{
	struct rf_2a4m1_airtime_sta *s;
	int32_t charge;
	int64_t next;

	if (!sched || sta_id >= RF_2A4M1_AIRTIME_MAX_STAS || ac >= RF_2A4M1_AIRTIME_NUM_AC)
		return RF_2A4M1_S8021X_ERR_INVAL;
	s = &sched->stas[sta_id];
	if (!s->in_use)
		return RF_2A4M1_S8021X_ERR_NOTFOUND;

	/* Bound single charge to avoid int32 overflow on absurd caller values. */
	charge = (duration_us > (uint32_t)RF_2A4M1_AIRTIME_MAX_DEFICIT_US * 4u)
		 ? (int32_t)(RF_2A4M1_AIRTIME_MAX_DEFICIT_US * 4u)
		 : (int32_t)duration_us;
	next = (int64_t)s->deficit_us[ac] - (int64_t)charge;
	s->deficit_us[ac] = rf_2a4m1_clamp_deficit((next < RF_2A4M1_AIRTIME_MIN_DEFICIT_US)
					  ? RF_2A4M1_AIRTIME_MIN_DEFICIT_US
					  : (int32_t)next);
	s->last_active_ms = now_ms;
	if (is_tx) {
		s->tx_airtime_us[ac] += duration_us;
		sched->total_tx_us += duration_us;
	} else {
		s->rx_airtime_us[ac] += duration_us;
		sched->total_rx_us += duration_us;
	}
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_airtime_charge_tx(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id,
				uint8_t ac, uint32_t duration_us, uint32_t now_ms)
{
	return rf_2a4m1_charge_common(sched, sta_id, ac, duration_us, now_ms, true);
}

rf_2a4m1_s8021x_status rf_2a4m1_airtime_charge_rx(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id,
				uint8_t ac, uint32_t duration_us, uint32_t now_ms)
{
	return rf_2a4m1_charge_common(sched, sta_id, ac, duration_us, now_ms, false);
}

void rf_2a4m1_airtime_decay_idle(struct rf_2a4m1_airtime_sched *sched, uint32_t now_ms, uint32_t idle_timeout_ms)
{
	if (!sched)
		return;
	for (uint8_t id = 0; id < RF_2A4M1_AIRTIME_MAX_STAS; id++) {
		struct rf_2a4m1_airtime_sta *s = &sched->stas[id];

		if (!s->in_use)
			continue;
		if ((uint32_t)(now_ms - s->last_active_ms) < idle_timeout_ms)
			continue;
		for (uint8_t ac = 0; ac < RF_2A4M1_AIRTIME_NUM_AC; ac++) {
			if (s->deficit_us[ac] > 0)
				s->deficit_us[ac] = 0;
		}
	}
}

bool rf_2a4m1_ap_arp_m2u_needed(uint16_t ethertype, const uint8_t *da)
{
	int i;

	if (!da || ethertype != RF_2A4M1_AP_ETH_P_ARP)
		return false;
	/* Exactly the broadcast address — ff:ff:ff:ff:ff:ff. A IPv4 broadcast is all-ones
	 * at L3 too, but this is decided on the L2 destination: a frame to
	 * 01:00:5e:… (a multicast MAC, which is what an IPv6 NS actually uses) is
	 * group-addressed and NOT broadcast, and converting it is the over-reach the
	 * paragraph above refuses. is_broadcast_ether_addr() in the kernel is the same
	 * all-ones test; the core cannot include <linux/etherdevice.h>. */
	for (i = 0; i < RF_2A4M1_AP_M2U_ADDR_LEN; i++)
		if (da[i] != 0xffu)
			return false;
	return true;
}

int rf_2a4m1_ap_arp_m2u_plan(const struct rf_2a4m1_ap_m2u_sta *stas, int n,
                    unsigned int *out, int out_max)
{
	int i, made = 0;

	if (!stas || !out || n <= 0 || out_max <= 0)
		return 0;
	for (i = 0; i < n; i++) {
		/* Both tests, and they are different questions. `used` is a slot this AP
		 * has associated a station into; `keyed` is that its pairwise key is in
		 * the hardware. A unicast copy is encrypted with that pairwise key, so a
		 * used-but-unkeyed slot would receive a frame it cannot open — mid-4-way
		 * that is the normal state, and the group frame still reaches it. */
		if (!stas[i].used || !stas[i].keyed)
			continue;
		if (made >= out_max)
			break;	/* the caller's buffer is its own bound; never write past it */
		out[made++] = (unsigned int)i;
	}
	return made;
}

uint16_t rf_2a4m1_qos_ctrl_pack(const struct rf_2a4m1_qos_ctrl *q)
{
	uint16_t v = (uint16_t)(q->tid & 0x0f);
	if (q->eosp)
		v |= 0x0010;
	v |= (uint16_t)((q->ack_policy & 0x03) << 5);
	if (q->amsdu)
		v |= 0x0080;
	v |= (uint16_t)((uint16_t)q->hi << 8);
	return v;
}

void rf_2a4m1_qos_ctrl_unpack(uint16_t v, struct rf_2a4m1_qos_ctrl *out)
{
	out->tid        = (uint8_t)(v & 0x0f);
	out->eosp       = (v & 0x0010) != 0;
	out->ack_policy = (uint8_t)((v >> 5) & 0x03);
	out->amsdu      = (v & 0x0080) != 0;
	out->hi         = (uint8_t)(v >> 8);
}

size_t rf_2a4m1_qos_ctrl_build(uint8_t *out, size_t cap, const struct rf_2a4m1_qos_ctrl *q)
{
	if (!out || !q || cap < 2)
		return 0;
	rf_2a4m1_put_le16(out, rf_2a4m1_qos_ctrl_pack(q));
	return 2;
}

bool rf_2a4m1_qos_ctrl_parse(const uint8_t *in, size_t len, struct rf_2a4m1_qos_ctrl *out)
{
	if (!in || !out || len < 2)
		return false;
	rf_2a4m1_qos_ctrl_unpack(rf_2a4m1_get_le16(in), out);
	return true;
}

static void rf_2a4m1_ac_rec_put(uint8_t *b, const struct rf_2a4m1_edca_ac_rec *r)
{
	b[0] = r->aci_aifsn;
	b[1] = r->ecw;
	rf_2a4m1_put_le16(b + 2, r->txop_limit);
}

static void rf_2a4m1_ac_rec_get(const uint8_t *b, struct rf_2a4m1_edca_ac_rec *r)
{
	r->aci_aifsn  = b[0];
	r->ecw        = b[1];
	r->txop_limit = rf_2a4m1_get_le16(b + 2);
}

size_t rf_2a4m1_wmm_param_build(uint8_t *out, size_t cap, const struct rf_2a4m1_edca_param *p)
{
	if (!out || !p || cap < 2u + RF_2A4M1_WMM_PARAM_BODY_LEN)
		return 0;
	uint8_t *b = out;
	*b++ = RF_2A4M1_WLAN_EID_VENDOR_SPECIFIC;
	*b++ = RF_2A4M1_WMM_PARAM_BODY_LEN;
	*b++ = RF_2A4M1_WMM_OUI_0; *b++ = RF_2A4M1_WMM_OUI_1; *b++ = RF_2A4M1_WMM_OUI_2;
	*b++ = RF_2A4M1_WMM_OUI_TYPE;
	*b++ = RF_2A4M1_WMM_OUI_SUBTYPE_PARAM;
	*b++ = RF_2A4M1_WMM_VERSION;
	*b++ = p->qos_info;
	*b++ = 0;                         /* Reserved */
	for (int i = 0; i < RF_2A4M1_QOS_AC_COUNT; i++) {
		rf_2a4m1_ac_rec_put(b, &p->ac[i]);
		b += RF_2A4M1_AC_REC_LEN;
	}
	return 2u + RF_2A4M1_WMM_PARAM_BODY_LEN;
}

static bool rf_2a4m1_wmm_hdr_ok(const uint8_t *body, uint8_t dlen, uint8_t subtype, uint8_t min_len)
{
	if (!body || dlen < min_len)
		return false;
	return body[0] == RF_2A4M1_WMM_OUI_0 && body[1] == RF_2A4M1_WMM_OUI_1 && body[2] == RF_2A4M1_WMM_OUI_2 &&
	       body[3] == RF_2A4M1_WMM_OUI_TYPE && body[4] == subtype && body[5] == RF_2A4M1_WMM_VERSION;
}

bool rf_2a4m1_wmm_param_parse(const uint8_t *body, uint8_t dlen, struct rf_2a4m1_edca_param *out)
{
	if (!out || dlen != RF_2A4M1_WMM_PARAM_BODY_LEN ||
	    !rf_2a4m1_wmm_hdr_ok(body, dlen, RF_2A4M1_WMM_OUI_SUBTYPE_PARAM, RF_2A4M1_WMM_PARAM_BODY_LEN))
		return false;
	out->qos_info = body[6];
	/* body[7] = Reserved */
	const uint8_t *r = body + 8;
	for (int i = 0; i < RF_2A4M1_QOS_AC_COUNT; i++) {
		rf_2a4m1_ac_rec_get(r, &out->ac[i]);
		r += RF_2A4M1_AC_REC_LEN;
	}
	return true;
}

size_t rf_2a4m1_wmm_info_build(uint8_t *out, size_t cap, uint8_t qos_info)
{
	if (!out || cap < 2u + RF_2A4M1_WMM_INFO_BODY_LEN)
		return 0;
	uint8_t *b = out;
	*b++ = RF_2A4M1_WLAN_EID_VENDOR_SPECIFIC;
	*b++ = RF_2A4M1_WMM_INFO_BODY_LEN;
	*b++ = RF_2A4M1_WMM_OUI_0; *b++ = RF_2A4M1_WMM_OUI_1; *b++ = RF_2A4M1_WMM_OUI_2;
	*b++ = RF_2A4M1_WMM_OUI_TYPE;
	*b++ = RF_2A4M1_WMM_OUI_SUBTYPE_INFO;
	*b++ = RF_2A4M1_WMM_VERSION;
	*b++ = qos_info;
	return 2u + RF_2A4M1_WMM_INFO_BODY_LEN;
}

bool rf_2a4m1_wmm_info_parse(const uint8_t *body, uint8_t dlen, uint8_t *qos_info_out)
{
	if (!qos_info_out || dlen != RF_2A4M1_WMM_INFO_BODY_LEN ||
	    !rf_2a4m1_wmm_hdr_ok(body, dlen, RF_2A4M1_WMM_OUI_SUBTYPE_INFO, RF_2A4M1_WMM_INFO_BODY_LEN))
		return false;
	*qos_info_out = body[6];
	return true;
}

bool rf_2a4m1_edca_param_parse(const uint8_t *body, uint8_t dlen, struct rf_2a4m1_edca_param *out)
{
	if (!body || !out || dlen != RF_2A4M1_EDCA_PARAM_BODY_LEN)
		return false;
	out->qos_info = body[0];
	/* body[1] = Reserved */
	const uint8_t *r = body + 2;
	for (int i = 0; i < RF_2A4M1_QOS_AC_COUNT; i++) {
		rf_2a4m1_ac_rec_get(r, &out->ac[i]);
		r += RF_2A4M1_AC_REC_LEN;
	}
	return true;
}

bool rf_2a4m1_pspoll_parse(const uint8_t *in, size_t len, uint16_t *aid,
                  rf_2a4m1_mac_addr *bssid, rf_2a4m1_mac_addr *ta)
{
	if (!in || len < RF_2A4M1_PSPOLL_LEN)
		return false;
	if (rf_2a4m1_get_le16(in) != RF_2A4M1_PSPOLL_FC)
		return false;                          /* not a PS-Poll */
	if (aid)
		*aid = (uint16_t)(rf_2a4m1_get_le16(in + 2) & 0x3fff);
	if (bssid)
		memcpy(bssid->a, in + 4, RF_2A4M1_ETH_ALEN);
	if (ta)
		memcpy(ta->a, in + 10, RF_2A4M1_ETH_ALEN);
	return true;
}

void rf_2a4m1_ap_ps_sta_init(struct rf_2a4m1_ap_ps_sta *s)
{
	int i;

	if (!s)
		return;
	s->doze = false;
	s->woke_recent = false;
	s->head = s->tail = s->count = 0;
	s->n_doze_on = s->n_doze_off = 0;
	s->n_queued = s->n_released = 0;
	s->n_dropped = s->n_pspoll = s->n_rejected = 0;
	s->n_retry = s->n_retry_ok = s->n_retry_drop = s->n_fail_awake = 0;
	s->n_fail_awake_retry = s->n_fail_awake_retry_ok = 0;
	s->n_fail_awake_retry_drop = s->n_doze_byfail = s->n_ref_retry_direct = 0;
	/* The two bounds and the budget the age spent. Listed here because this function is
	 * the whole reset: a counter the init forgets survives a re-association and the next
	 * station's run reads as if the previous one's frames aged out. */
	s->n_age_drop = s->n_cap_drop = s->n_max_requeues = 0;
	s->n_rel_pm0 = s->n_rel_pspoll = s->n_rel_retry = 0;
	s->n_ref_beacon = s->n_halt_pm1 = 0;
	s->n_pm1_rx = s->n_pm0_rx = 0;
	s->n_rx_null = s->n_rx_qnull = s->n_rx_data = s->n_rx_mgmt = s->n_rx_other = 0;
	for (i = 0; i < RF_2A4M1_AP_PS_INFLIGHT_N; i++) {
		s->it_used[i] = false;
		s->it_direct[i] = false;
		s->it[i].first_ms = 0;   /* a stale age must not answer for a new frame */
	}
}

void rf_2a4m1_ap_ps_set_doze(struct rf_2a4m1_ap_ps_sta *s, bool doze)
{
	if (!s || s->doze == doze)
		return;
	s->doze = doze;
	if (doze) {
		s->woke_recent = false;
		s->n_doze_on++;
	} else {
		s->woke_recent = true;
		s->n_doze_off++;
	}
}

enum rf_2a4m1_ap_ps_verdict rf_2a4m1_ap_ps_admit(struct rf_2a4m1_ap_ps_sta *s, const uint8_t *msdu, uint16_t len)
{
	struct rf_2a4m1_ap_ps_frame *fr;
	bool dropped = false;

	if (!s || !msdu || !len)
		return RF_2A4M1_AP_PS_REJECTED;
	if (!s->doze)
		return RF_2A4M1_AP_PS_SEND;
	if (len > RF_2A4M1_AP_PS_FRAME_MAX) {   /* unbufferable: it would not fit on release either */
		s->n_rejected++;
		return RF_2A4M1_AP_PS_REJECTED;
	}
	if (s->count >= RF_2A4M1_AP_PS_Q_MAX) { /* drop-OLDEST: the newest frame is the one the peer waits for */
		s->head = (uint8_t)((s->head + 1) % RF_2A4M1_AP_PS_Q_MAX);
		s->count--;
		s->n_dropped++;
		dropped = true;
	}
	fr = &s->f[s->tail];
	fr->len = len;
	/* A frame that has never been on the air: no attempts spent, no sequence number to
	 * honour. Cleared here rather than trusted from the caller, because a stale
	 * has_seq on a brand-new frame would make its first transmission read as a
	 * retransmission of whatever last used this slot — and a stale from_direct would
	 * refuse such a frame the retry cadence for a failure it never had. */
	fr->retries = 0;
	fr->has_seq = false;
	fr->seq11 = 0;
	fr->from_direct = false;
	fr->first_ms = 0;   /* never on the air yet: the age clock starts at its first submit */
	memcpy(fr->data, msdu, len);
	s->tail = (uint8_t)((s->tail + 1) % RF_2A4M1_AP_PS_Q_MAX);
	s->count++;
	s->n_queued++;
	return dropped ? RF_2A4M1_AP_PS_QUEUED_DROP : RF_2A4M1_AP_PS_QUEUED;
}

const uint8_t *rf_2a4m1_ap_ps_head(const struct rf_2a4m1_ap_ps_sta *s, uint16_t *len)
{
	if (len)
		*len = 0;
	if (!s || !s->count)
		return NULL;
	if (len)
		*len = s->f[s->head].len;
	return s->f[s->head].data;
}

const struct rf_2a4m1_ap_ps_frame *rf_2a4m1_ap_ps_frame_head(const struct rf_2a4m1_ap_ps_sta *s)
{
	if (!s || !s->count)
		return NULL;
	return &s->f[s->head];
}

bool rf_2a4m1_ap_ps_release(struct rf_2a4m1_ap_ps_sta *s, uint8_t *out, size_t cap, bool *more)
{
	const struct rf_2a4m1_ap_ps_frame *fr;

	if (more)
		*more = false;
	if (!s || !out || !s->count)
		return false;
	fr = &s->f[s->head];
	if (cap < fr->len)
		return false;          /* head untouched — the caller may retry bigger */
	memcpy(out, fr->data, fr->len);
	if (more)
		*more = (uint8_t)(s->count - 1) != 0;
	s->head = (uint8_t)((s->head + 1) % RF_2A4M1_AP_PS_Q_MAX);
	s->count--;
	s->n_released++;
	return true;
}

void rf_2a4m1_ap_ps_flush(struct rf_2a4m1_ap_ps_sta *s)
{
	if (!s)
		return;
	s->head = s->tail = s->count = 0;   /* counters survive: a flush is not a delivery */
	rf_2a4m1_ap_ps_inflight_clear(s);           /* and a deauth does not deliver what was in the air */
}

void rf_2a4m1_ap_ps_inflight_clear(struct rf_2a4m1_ap_ps_sta *s)
{
	int i;

	if (!s)
		return;
	for (i = 0; i < RF_2A4M1_AP_PS_INFLIGHT_N; i++)
		s->it_used[i] = false;
}

int rf_2a4m1_ap_ps_inflight_find(const struct rf_2a4m1_ap_ps_sta *s, uint16_t seq11)
{
	int i;

	if (!s)
		return -1;
	for (i = 0; i < RF_2A4M1_AP_PS_INFLIGHT_N; i++) {
		if (s->it_used[i] && s->it_seq11[i] == seq11)
			return i;
	}
	return -1;
}

void rf_2a4m1_ap_ps_inflight_drop(struct rf_2a4m1_ap_ps_sta *s, uint16_t seq11)
{
	int i = rf_2a4m1_ap_ps_inflight_find(s, seq11);

	if (i >= 0)
		s->it_used[i] = false;
}

void rf_2a4m1_ap_ps_note_tx(struct rf_2a4m1_ap_ps_sta *s, const uint8_t *msdu, uint16_t len,
		   uint16_t seq11, uint8_t retries, bool sleeping, uint32_t first_ms)
{
	int i, free_i = -1, oldest = 0;
	bool fresh = false;

	if (!s || !msdu || !len || len > RF_2A4M1_AP_PS_FRAME_MAX)
		return;
	/* A frame released a SECOND time out of the ring carries the same Sequence Control
	 * as its first release, so it must land in the slot it already occupies: taking a
	 * second slot for it would put one frame the MAC can report twice in flight, spend
	 * the window on a copy, and let two in-flight entries answer the same report. The
	 * frame's history (it_direct) is preserved across the re-release for the same
	 * reason — a frame that failed as a direct send keeps being booked in the
	 * fail_awake_retry family, whichever state it fails in next. */
	i = rf_2a4m1_ap_ps_inflight_find(s, seq11);
	if (i >= 0) {
		free_i = i;
	} else {
		fresh = true;
		for (i = 0; i < RF_2A4M1_AP_PS_INFLIGHT_N; i++) {
			if (!s->it_used[i]) {
				free_i = i;
				break;
			}
		}
	}
	if (free_i < 0) {
		/* More frames in flight than tags: the driver bounds this by tagging at
		 * most AP_PS_INFLIGHT_N frames, so arriving here means that bound broke.
		 * Overwrite the oldest rather than lose the new one — the newer frame is
		 * the one a report will come back for. */
		free_i = oldest;
	}
	if (fresh)
		s->it_direct[free_i] = false;   /* a recycled slot still has the last frame's flag */
	s->it_used[free_i] = true;
	s->it_seq11[free_i] = seq11;
	s->it[free_i].len = len;
	s->it[free_i].retries = retries;
	s->it[free_i].has_seq = true;
	s->it[free_i].seq11 = seq11;
	memcpy(s->it[free_i].data, msdu, len);
	s->it_sleeping[free_i] = sleeping;
	/* The age of a frame is the oldest clock value ever seen for its Sequence Control.
	 * One seq at one station is one MSDU, so a re-release out of the ring must not reset
	 * what the expiry measures against; a slot reused for a different frame (or recycled
	 * off the oldest) carries no age at all and takes the caller's. 0 means "not on the
	 * air yet", and any known value beats it. */
	if (fresh || !s->it[free_i].first_ms ||
	    (int32_t)(first_ms - s->it[free_i].first_ms) < 0)
		s->it[free_i].first_ms = first_ms;
}

static bool rf_2a4m1_ap_ps_put_head(struct rf_2a4m1_ap_ps_sta *s, const uint8_t *msdu, uint16_t len,
			   uint8_t retries, uint16_t seq11, bool from_direct,
			   uint32_t first_ms)
{
	struct rf_2a4m1_ap_ps_frame *fr;

	if (!s || !msdu || !len || len > RF_2A4M1_AP_PS_FRAME_MAX)
		return false;
	if (s->count >= RF_2A4M1_AP_PS_Q_MAX) {
		/* Same policy as ap_ps_admit(): the oldest goes, never the newest. */
		s->head = (uint8_t)((s->head + 1) % RF_2A4M1_AP_PS_Q_MAX);
		s->count--;
		s->n_dropped++;
	}
	if (!s->count) {
		fr = &s->f[s->head];
		s->tail = (uint8_t)((s->head + 1) % RF_2A4M1_AP_PS_Q_MAX);
		s->count = 1;
	} else {
		s->head = (uint8_t)((s->head + RF_2A4M1_AP_PS_Q_MAX - 1) % RF_2A4M1_AP_PS_Q_MAX);
		fr = &s->f[s->head];
		s->count++;
	}
	fr->len = len;
	fr->retries = retries;
	fr->has_seq = true;
	fr->seq11 = seq11;
	fr->from_direct = from_direct;
	fr->first_ms = first_ms;
	/* Both callers pass s->it[i].data (the in-flight table, i from the bounded
	 * ap_ps_inflight_find) and fr is &s->f[head] (the ring): two distinct member arrays of
	 * *s, so the buffers cannot overlap. gcc -fanalyzer reports
	 * -Wanalyzer-overlapping-buffers on this copy anyway (2026-12-07, path through
	 * ap_ps_tx_report); scoped to this one copy so a real overlap elsewhere still fails. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wanalyzer-overlapping-buffers"
	memcpy(fr->data, msdu, len);
#pragma GCC diagnostic pop
	s->n_queued++;
	return true;
}

static void rf_2a4m1_ap_ps_ring_abandon(struct rf_2a4m1_ap_ps_sta *s, uint16_t seq11)
{
	const struct rf_2a4m1_ap_ps_frame *fr;

	if (!s || !s->count)
		return;
	fr = &s->f[s->head];
	if (fr->has_seq && fr->seq11 == seq11 && fr->from_direct) {
		s->head = (uint8_t)((s->head + 1) % RF_2A4M1_AP_PS_Q_MAX);
		s->count--;
	}
}

static int rf_2a4m1_ap_ps_frame_expired(uint32_t first_ms, uint32_t now_ms, uint8_t retries)
{
	if (first_ms && (uint32_t)(now_ms - first_ms) > (uint32_t)RF_2A4M1_AP_PS_MAX_AGE_MS)
		return 2;
	if (retries >= (uint8_t)RF_2A4M1_AP_PS_RETRY_CAP)
		return 1;
	return 0;
}

enum rf_2a4m1_ap_ps_retry_action rf_2a4m1_ap_ps_tx_report(struct rf_2a4m1_ap_ps_sta *s, uint16_t seq11,
					bool success, uint32_t now_ms)
{
	int i, why;
	uint8_t retries;
	uint32_t first_ms;
	bool sleeping, direct;

	if (!s)
		return RF_2A4M1_AP_PS_RETRY_NONE;
	i = rf_2a4m1_ap_ps_inflight_find(s, seq11);
	if (i < 0)
		/* A report for a frame this queue holds nothing against: it went out untagged
		 * (so no report was ever coming), its slot was already answered, or the aging
		 * pass closed it. Retrying it would duplicate traffic the peer may well have
		 * taken, so the answer is NONE and the driver's fold-mismatch counter is what
		 * says whether this was expected. */
		return RF_2A4M1_AP_PS_RETRY_NONE;
	retries = s->it[i].retries;
	sleeping = s->it_sleeping[i];
	direct = s->it_direct[i];
	first_ms = s->it[i].first_ms;

	if (success) {
		/* The retry that worked is the number the whole policy is judged on, and
		 * it counts only when an earlier attempt failed — otherwise the PS-off
		 * control arm would inflate it. A frame whose history includes a failed
		 * direct send is booked in its own family, so n_retry_ok stays the measure
		 * of the ring policy alone. */
		if (retries) {
			if (direct)
				s->n_fail_awake_retry_ok++;
			else
				s->n_retry_ok++;
		}
		s->it_used[i] = false;
		s->it_direct[i] = false;
		return RF_2A4M1_AP_PS_RETRY_NONE;
	}
	if (!sleeping)
		/* Every report that came back unACKed while we believed this station awake,
		 * whether or not the frame was then requeued: the historical control-arm
		 * count, kept as a count of REPORTS so a round can still separate "the client
		 * was awake and we lost it anyway" from "we called it awake and it was not". */
		s->n_fail_awake++;
	if (!sleeping || direct) {
		/* The doze-on-fail requeue (C15, the pmf8g2 reading). The station was believed
		 * awake and the frame went out as a DIRECT send; MT_TX_STAT_FIFO_EXT now says
		 * what happened to those — the MAC attempted each of them sixteen times
		 * (ext_retry=16 on success=0) and every attempt fell in the same few-millisecond
		 * window. So another attempt on this clock is those sixteen again. What changes
		 * hands instead is the AP's belief: the frame is treated as never having been
		 * sent — buffered at the HEAD of the ring under the SAME Sequence Control
		 * (§9.3.1.2), the TIM bit set by the driver's beacon update, and the station
		 * marked dozing so the only thing that can take it out is its own wake
		 * (§11.2.3.1: PwrMgt clear, or a PS-Poll). The doze mark is the AP's inference,
		 * not the station's announcement, so it is counted apart from n_doze_on; and it
		 * does not stick — the next PwrMgt=0 frame clears it through ap_ps_set_doze()
		 * like any other doze. */
		why = rf_2a4m1_ap_ps_frame_expired(first_ms, now_ms, retries);
		if (why) {
			/* The frame's budget is spent — by age, or by the cap under it.
			 * Dropping here is the result, not a failure of the policy: upper layers
			 * retransmit, and an AP that keeps a frame forever advertises a TIM bit
			 * the station can never satisfy. */
			if (why == 2)
				s->n_age_drop++;
			else
				s->n_cap_drop++;
			s->n_fail_awake_retry_drop++;
			s->it_used[i] = false;
			s->it_direct[i] = false;
			rf_2a4m1_ap_ps_ring_abandon(s, seq11);   /* the ring copy goes with it */
			return RF_2A4M1_AP_PS_RETRY_DROP;
		}
		if (s->count && s->f[s->head].has_seq &&
		    s->f[s->head].seq11 == seq11 && s->f[s->head].from_direct) {
			/* This frame is already sitting at the head from an earlier verdict on
			 * the same submit (a duplicate report, or a re-note with no release in
			 * between). Inserting again would put TWO copies of one MSDU on the air
			 * under one Sequence Control — the duplicate §9.3.1.2 exists to prevent —
			 * so only the attempt count moves. Only the head is examined: a requeued
			 * frame is inserted at the head and leaves from the head, so a frame this
			 * verdict is about is either at the head or not in the ring at all. */
			s->f[s->head].retries = (uint8_t)(retries + 1);
			s->f[s->head].first_ms = first_ms;
		} else if (!rf_2a4m1_ap_ps_put_head(s, s->it[i].data, s->it[i].len,
					  (uint8_t)(retries + 1), seq11, true, first_ms)) {
			s->n_fail_awake_retry_drop++;
			s->it_used[i] = false;
			s->it_direct[i] = false;
			rf_2a4m1_ap_ps_ring_abandon(s, seq11);
			return RF_2A4M1_AP_PS_RETRY_DROP;
		}
		if (!s->doze) {
			s->doze = true;
			s->woke_recent = false;
			s->n_doze_byfail++;
		}
		s->n_fail_awake_retry++;
		if ((uint32_t)(retries + 1) > s->n_max_requeues)
			s->n_max_requeues = (uint32_t)(retries + 1);
		/* The in-flight slot is HELD across this requeue, unlike the ring path below:
		 * this frame never left the queue, and retiring the slot here would strand its
		 * history — a later release would take a fresh slot with it_direct clear and the
		 * frame's reports would migrate families mid-frame. It comes back on the frame's
		 * next verdict, or when the aging pass closes a tag that will never speak again. */
		s->it[i].retries = (uint8_t)(retries + 1);
		s->it_direct[i] = true;
		return RF_2A4M1_AP_PS_RETRY_REQUEUE;
	}
	why = rf_2a4m1_ap_ps_frame_expired(first_ms, now_ms, retries);
	if (why) {
		/* The same two answers as the direct branch above: the age is the policy —
		 * the peer had its wakes and this frame was not for it — and the cap is the
		 * net that keeps a station which ACKs nothing from holding the ring open. */
		if (why == 2)
			s->n_age_drop++;
		else
			s->n_cap_drop++;
		s->n_retry_drop++;
		s->it_used[i] = false;
		return RF_2A4M1_AP_PS_RETRY_DROP;
	}
	if (!rf_2a4m1_ap_ps_put_head(s, s->it[i].data, s->it[i].len, (uint8_t)(retries + 1),
			    seq11, false, first_ms)) {
		s->n_retry_drop++;
		s->it_used[i] = false;
		return RF_2A4M1_AP_PS_RETRY_DROP;
	}
	/* The budget the age bound actually spent, as opposed to the one it allowed: this
	 * is the number a later round reads to know whether 2000 ms bought two attempts or
	 * twelve. */
	if ((uint32_t)(retries + 1) > s->n_max_requeues)
		s->n_max_requeues = (uint32_t)(retries + 1);
	s->n_retry++;
	s->it_used[i] = false;
	return RF_2A4M1_AP_PS_RETRY_REQUEUE;
}

uint8_t rf_2a4m1_ap_ps_pending(const struct rf_2a4m1_ap_ps_sta *s)
{
	return s ? s->count : 0;
}

uint32_t rf_2a4m1_ap_ps_max_age_ms(void)
{
	return (uint32_t)RF_2A4M1_AP_PS_MAX_AGE_MS;
}

uint32_t rf_2a4m1_ap_ps_retry_cap(void)
{
	return (uint32_t)RF_2A4M1_AP_PS_RETRY_CAP;
}

bool rf_2a4m1_ap_ps_may_release_pm0(const struct rf_2a4m1_ap_ps_sta *s)
{
	return s && s->count && !s->doze;
}

bool rf_2a4m1_ap_ps_may_release_pspoll(const struct rf_2a4m1_ap_ps_sta *s)
{
	/* The poll is the wake event: the station asked for what the TIM advertised. */
	return s != NULL && s->count != 0;
}

bool rf_2a4m1_ap_ps_may_release_retry(const struct rf_2a4m1_ap_ps_sta *s, const struct rf_2a4m1_ap_ps_frame *head)
{
	if (!s || !s->count || !head)
		return false;
	if (!head->retries)
		return false;               /* never attempted: not a retransmission */
	if (head->from_direct) {
		((struct rf_2a4m1_ap_ps_sta *)s)->n_ref_retry_direct++;
		return false;     /* its sixteen attempts already happened in this wake */
	}
	return true;
}

bool rf_2a4m1_ap_ps_may_release_beacon(const struct rf_2a4m1_ap_ps_sta *s)
{
	if (s && s->count)
		((struct rf_2a4m1_ap_ps_sta *)s)->n_ref_beacon++;
	return false;
}

void rf_2a4m1_ap_ps_note_released_pm0(struct rf_2a4m1_ap_ps_sta *s, uint32_t n)
{
	if (s)
		s->n_rel_pm0 += n;
}

void rf_2a4m1_ap_ps_note_released_pspoll(struct rf_2a4m1_ap_ps_sta *s, uint32_t n)
{
	if (s)
		s->n_rel_pspoll += n;
}

void rf_2a4m1_ap_ps_note_released_retry(struct rf_2a4m1_ap_ps_sta *s, uint32_t n)
{
	if (s)
		s->n_rel_retry += n;
}

void rf_2a4m1_ap_ps_note_halt_pm1(struct rf_2a4m1_ap_ps_sta *s)
{
	if (s)
		s->n_halt_pm1++;
}

static void rf_2a4m1_ap_ps_note_rx(struct rf_2a4m1_ap_ps_sta *s, uint32_t *cls, bool pm)
{
	if (!s || !cls)
		return;
	(*cls)++;
	if (pm)
		s->n_pm1_rx++;
	else
		s->n_pm0_rx++;
}

void rf_2a4m1_ap_ps_note_rx_null(struct rf_2a4m1_ap_ps_sta *s, bool qos, bool pm)
{
	if (!s)
		return;
	rf_2a4m1_ap_ps_note_rx(s, qos ? &s->n_rx_qnull : &s->n_rx_null, pm);
}

void rf_2a4m1_ap_ps_note_rx_data(struct rf_2a4m1_ap_ps_sta *s, bool pm)
{
	rf_2a4m1_ap_ps_note_rx(s, s ? &s->n_rx_data : NULL, pm);
}

void rf_2a4m1_ap_ps_note_rx_mgmt(struct rf_2a4m1_ap_ps_sta *s, bool pm)
{
	rf_2a4m1_ap_ps_note_rx(s, s ? &s->n_rx_mgmt : NULL, pm);
}

void rf_2a4m1_ap_ps_note_rx_other(struct rf_2a4m1_ap_ps_sta *s, bool pm)
{
	rf_2a4m1_ap_ps_note_rx(s, s ? &s->n_rx_other : NULL, pm);
}

bool rf_2a4m1_ap_ps_tim_bit(const struct rf_2a4m1_ap_ps_sta *s, uint16_t aid)
{
	/* AID 0 is the TIM's broadcast bit (group buffering is milestone 2), and AIDs
	 * above the bitmap we advertise cannot be signalled at all. */
	return s && s->count && aid >= 1 && aid <= (uint16_t)(RF_2A4M1_AP_PS_TIM_OCTETS * 8);
}

bool rf_2a4m1_tim_bit_set(uint8_t *pvb, uint8_t pvb_len, uint16_t aid, bool set)
{
	uint16_t octet = (uint16_t)(aid >> 3);
	uint8_t  bit   = (uint8_t)(1u << (aid & 0x07));

	if (!pvb || !pvb_len || octet >= pvb_len)
		return false;
	if (set)
		pvb[octet] = (uint8_t)(pvb[octet] | bit);
	else
		pvb[octet] = (uint8_t)(pvb[octet] & (uint8_t)~bit);
	return true;
}

size_t rf_2a4m1_tim_build(uint8_t *out, size_t cap, uint8_t dtim_count, uint8_t dtim_period,
                 uint8_t bitmap_ctrl, const uint8_t *pvb, uint8_t pvb_len)
{
	/* §9.4.2.5: the body is DTIM Count + DTIM Period + Bitmap Control + AT LEAST one
	 * Partial Virtual Bitmap octet, and the bitmap's own length is what bounds the
	 * AIDs this beacon can speak for — so a pvb_len of 0 is not a valid TIM. */
	if (!out || !pvb || !pvb_len)
		return 0;
	if (cap < (size_t)(3 + pvb_len))
		return 0;
	out[0] = dtim_count;
	out[1] = dtim_period;
	out[2] = bitmap_ctrl;   /* bit 0 = broadcast/multicast buffered, bits 1-7 = the PVB offset/2 */
	memcpy(out + 3, pvb, pvb_len);
	return (size_t)(3 + pvb_len);
}

void rf_2a4m1_ap_ps_group_init(struct rf_2a4m1_ap_ps_group *g, uint8_t dtim_period)
{
	if (!g)
		return;
	g->head = g->tail = g->count = 0;
	g->dtim_period = dtim_period ? dtim_period : 1;
	/* dtim_count is the value the NEXT beacon's TIM carries, and §9.4.2.5 defines it as
	 * the number of beacons INCLUDING that one until the next DTIM beacon. The first
	 * beacon of a cycle is therefore period-1 beacons from a DTIM — and with period 1 it
	 * is 0, because a period of 1 means every beacon is a DTIM beacon and a beacon that
	 * claimed otherwise would have stations sleeping through the broadcast the bitmap
	 * just advertised. Getting this one wrong is not a cosmetic bug: the DTIM Count is
	 * the only thing that tells a sleeping station WHEN to be awake. */
	g->dtim_count = (uint8_t)(g->dtim_period - 1);
	g->n_queued = g->n_released = g->n_dropped = g->n_dtim = 0;
}

bool rf_2a4m1_ap_ps_any_dozing(struct rf_2a4m1_ap_ps_sta *const *stas, int n)
{
	int i;

	if (!stas)
		return false;
	for (i = 0; i < n; i++)
		if (stas[i] && stas[i]->doze)
			return true;
	return false;
}

enum rf_2a4m1_ap_ps_verdict rf_2a4m1_ap_grp_admit(struct rf_2a4m1_ap_ps_group *g, const uint8_t *msdu,
                                uint16_t len, bool any_doze)
{
	struct rf_2a4m1_ap_ps_frame *fr;
	bool dropped = false;

	if (!g || !msdu || !len)
		return RF_2A4M1_AP_PS_REJECTED;
	/* The negative control lives on this branch. With nobody asleep the BSS must behave
	 * exactly as it did before this file existed — one copy on the air, immediately — and
	 * a queue that fills while everyone is listening would add a beacon interval of delay
	 * to every broadcast for no benefit, then get blamed for the ARP timeouts. Measured
	 * with the gate forced open: the no-dozer arm fails (frame queued, n_queued 1, AID-0
	 * advertised). */
	if (!any_doze)
		return RF_2A4M1_AP_PS_SEND;
	if (len > RF_2A4M1_AP_PS_FRAME_MAX) {
		/* Unbufferable. Reported as REJECTED so the caller sends it rather than
		 * believing it is queued — a broadcast dropped here is an ARP that never was,
		 * with no counter anywhere to explain it. */
		return RF_2A4M1_AP_PS_REJECTED;
	}
	if (g->count >= RF_2A4M1_AP_GRP_Q_MAX) { /* drop-OLDEST, as the unicast ring does */
		g->head = (uint8_t)((g->head + 1) % RF_2A4M1_AP_GRP_Q_MAX);
		g->count--;
		g->n_dropped++;
		dropped = true;
	}
	fr = &g->f[g->tail];
	fr->len = len;
	/* No attempt count and no sequence to honour: a group frame is radiated once and no
	 * report ever comes back for it (ACKREQ=0), so there is nothing to key a retry on.
	 * Cleared rather than assumed — a stale has_seq would read as a retransmission of a
	 * frame that has never been on the air. */
	fr->retries = 0;
	fr->has_seq = false;
	fr->seq11 = 0;
	fr->first_ms = 0;   /* no age bound applies: nothing reports a group frame back */
	memcpy(fr->data, msdu, len);
	g->tail = (uint8_t)((g->tail + 1) % RF_2A4M1_AP_GRP_Q_MAX);
	g->count++;
	g->n_queued++;
	return dropped ? RF_2A4M1_AP_PS_QUEUED_DROP : RF_2A4M1_AP_PS_QUEUED;
}

const uint8_t *rf_2a4m1_ap_grp_head(const struct rf_2a4m1_ap_ps_group *g, uint16_t *len)
{
	if (len)
		*len = 0;
	if (!g || !g->count)
		return NULL;
	if (len)
		*len = g->f[g->head].len;
	return g->f[g->head].data;
}

bool rf_2a4m1_ap_grp_release(struct rf_2a4m1_ap_ps_group *g, uint8_t *out, size_t cap, bool *more)
{
	const struct rf_2a4m1_ap_ps_frame *fr;

	if (more)
		*more = false;
	if (!g || !out || !g->count)
		return false;
	fr = &g->f[g->head];
	if (cap < fr->len)
		return false;              /* head untouched — retry with a bigger buffer */
	memcpy(out, fr->data, fr->len);
	if (more)
		*more = (uint8_t)(g->count - 1) != 0;
	g->head = (uint8_t)((g->head + 1) % RF_2A4M1_AP_GRP_Q_MAX);
	g->count--;
	g->n_released++;
	return true;
}

uint8_t rf_2a4m1_ap_grp_pending(const struct rf_2a4m1_ap_ps_group *g)
{
	return g ? g->count : 0;
}

void rf_2a4m1_ap_grp_flush(struct rf_2a4m1_ap_ps_group *g)
{
	if (!g)
		return;
	g->head = g->tail = g->count = 0;  /* counters survive: a flush is not a delivery */
}

bool rf_2a4m1_ap_grp_beacon_tick(struct rf_2a4m1_ap_ps_group *g)
{
	bool dtim;

	if (!g)
		return false;
	if (!g->dtim_period)
		g->dtim_period = 1;
	/* Called once per beacon, before the TIM that beacon carries is built: the count
	 * already in the state IS this beacon's answer, so the tick reads it, counts it, and
	 * queues the next beacon's value — after a DTIM the following beacon is period-1
	 * beacons from the next one. Sequence for period 3: 2, 1, 0(DTIM), 2, 1, 0 — which is
	 * what §9.4.2.5 requires, the beacon immediately before a DTIM carrying 1. */
	dtim = (g->dtim_count == 0);
	if (dtim)
		g->n_dtim++;
	g->dtim_count = dtim ? (uint8_t)(g->dtim_period - 1)
			     : (uint8_t)(g->dtim_count - 1);
	return dtim;
}

uint8_t rf_2a4m1_ap_grp_dtim_count(const struct rf_2a4m1_ap_ps_group *g)
{
	return g ? g->dtim_count : 0;
}

bool rf_2a4m1_ap_grp_tim_bit(const struct rf_2a4m1_ap_ps_group *g)
{
	return g && g->count != 0;
}

size_t rf_2a4m1_ap_grp_tim_build(struct rf_2a4m1_ap_ps_group *g, uint8_t *out, size_t cap,
                        uint8_t *pvb, uint8_t pvb_len)
{
	uint8_t ctrl = 0;

	if (!g || !out || !pvb || !pvb_len)
		return 0;
	if (!rf_2a4m1_tim_bit_set(pvb, pvb_len, 0, rf_2a4m1_ap_grp_tim_bit(g)))
		return 0;   /* a bitmap too short to reach AID 0 cannot speak for broadcast */
	if (rf_2a4m1_ap_grp_tim_bit(g))
		ctrl = 1;   /* §9.4.2.5 Bitmap Control bit 0 — the same fact twice by design */
	return rf_2a4m1_tim_build(out, cap, rf_2a4m1_ap_grp_dtim_count(g), g->dtim_period, ctrl,
			 pvb, pvb_len);
}

void rf_2a4m1_ap_txstat_init(struct rf_2a4m1_ap_txstat *t)
{
	uint8_t i;

	if (!t)
		return;
	t->tx_ok = t->tx_fail = t->no_status = t->ackreq = 0;
	t->dup_report = t->wcid_mismatch = 0;
	t->n_ext_read = 0;
	t->max_ext_retry = 0;
	for (i = 0; i < (uint8_t)(sizeof(t->retry_hist) / sizeof(t->retry_hist[0])); i++)
		t->retry_hist[i] = 0;
	for (i = 0; i < (uint8_t)(sizeof(t->mac_retry_hist) /
				 sizeof(t->mac_retry_hist[0])); i++)
		t->mac_retry_hist[i] = 0;
}

enum rf_2a4m1_ap_txstat_verdict rf_2a4m1_ap_txstat_classify(bool reported, bool success, uint8_t reports,
                                         uint16_t expected_wcid, uint16_t report_wcid)
{
	/* Order matters and each step is a different failure of the instrument itself.
	 * No report is PENDING, not FAIL: the MAC may simply not have finished the frame,
	 * and the aging path is what decides it. A WCID that disagrees is refused before
	 * success is even looked at, because accepting it would credit another peer's ACK
	 * (or another peer's failure) to this submit. reports == 0 alongside reported is
	 * an inconsistent caller, and the conservative reading of "we cannot say how many
	 * reports this collected" is the unreported bucket, not the one-report bucket. */
	if (!reported)
		return RF_2A4M1_AP_TXSTAT_PENDING;
	if (expected_wcid != report_wcid)
		return RF_2A4M1_AP_TXSTAT_WCID_MISMATCH;
	if (reports == 0)
		return RF_2A4M1_AP_TXSTAT_NOSTAT;
	return success ? RF_2A4M1_AP_TXSTAT_OK : RF_2A4M1_AP_TXSTAT_FAIL;
}

void rf_2a4m1_ap_txstat_note(struct rf_2a4m1_ap_txstat *t, enum rf_2a4m1_ap_txstat_verdict v, uint8_t reports,
                    bool ackreq)
{
	uint8_t bucket = reports < (uint8_t)(sizeof(((struct rf_2a4m1_ap_txstat *)0)->retry_hist) /
					    sizeof(((struct rf_2a4m1_ap_txstat *)0)->retry_hist[0]))
			 ? reports
			 : (uint8_t)(sizeof(((struct rf_2a4m1_ap_txstat *)0)->retry_hist) /
				    sizeof(((struct rf_2a4m1_ap_txstat *)0)->retry_hist[0]) - 1);

	if (!t)
		return;
	switch (v) {
	case RF_2A4M1_AP_TXSTAT_OK:
		t->tx_ok++;
		if (ackreq)
			t->ackreq++;
		t->retry_hist[bucket]++;
		break;
	case RF_2A4M1_AP_TXSTAT_FAIL:
		/* The negative control lives on this branch: a report that says NOT
		 * success must land in tx_fail and leave tx_ok alone. If it ever shared a
		 * counter with OK the instrument would report a sleeping peer as a working
		 * link, which is the exact question this exists to answer — measured, with
		 * this branch counting fail as ok: 50/55, failing exactly t.tx_fail == 1,
		 * t.tx_ok == 0, t.tx_fail == 2, b.tx_fail == 1, b.tx_ok == 0. */
		t->tx_fail++;
		if (ackreq)
			t->ackreq++;
		t->retry_hist[bucket]++;
		break;
	case RF_2A4M1_AP_TXSTAT_NOSTAT:
		t->no_status++;
		t->retry_hist[0]++;
		break;
	case RF_2A4M1_AP_TXSTAT_WCID_MISMATCH:
		t->wcid_mismatch++;
		break;
	case RF_2A4M1_AP_TXSTAT_PENDING:
	default:
		break;
	}
}

void rf_2a4m1_ap_txstat_dup(struct rf_2a4m1_ap_txstat *t, uint8_t reports)
{
	uint8_t n = (uint8_t)(sizeof(((struct rf_2a4m1_ap_txstat *)0)->retry_hist) /
			     sizeof(((struct rf_2a4m1_ap_txstat *)0)->retry_hist[0]));

	if (!t)
		return;
	t->dup_report++;
	t->retry_hist[reports < n ? reports : (uint8_t)(n - 1)]++;
}

uint8_t rf_2a4m1_ap_txstat_ext_retry(uint32_t ext)
{
	/* Only bits 7:0 of MT_TX_STAT_FIFO_EXT are claimed by the register definition
	 * (mt7601u regs.h MT_TX_STAT_FIFO_EXT_RETRY = GENMASK(7,0)). Whatever else lives in
	 * the word is deliberately NOT decoded here: nothing has established what it is, and
	 * a field we invent would be indistinguishable from a field the chip set. */
	return (uint8_t)(ext & RF_2A4M1_AP_TXSTAT_EXT_RETRY_MASK);
}

void rf_2a4m1_ap_txstat_note_retry(struct rf_2a4m1_ap_txstat *t, uint8_t retry)
{
	uint8_t n = (uint8_t)(sizeof(((struct rf_2a4m1_ap_txstat *)0)->mac_retry_hist) /
			     sizeof(((struct rf_2a4m1_ap_txstat *)0)->mac_retry_hist[0]));

	if (!t)
		return;
	/* Counted even when the chip says zero, so that `all reports read retry=0` is a
	 * measurement rather than the absence of one; that distinction is the whole point of
	 * reading a register mainline never touches. */
	t->n_ext_read++;
	t->mac_retry_hist[retry < n ? retry : (uint8_t)(n - 1)]++;
	if (retry > t->max_ext_retry)
		t->max_ext_retry = retry;
}

static const uint8_t rf_2a4m1_k_up_to_ac[8] = {
	RF_2A4M1_QOS_AC_BE, RF_2A4M1_QOS_AC_BK, RF_2A4M1_QOS_AC_BK, RF_2A4M1_QOS_AC_BE,
	RF_2A4M1_QOS_AC_VI, RF_2A4M1_QOS_AC_VI, RF_2A4M1_QOS_AC_VO, RF_2A4M1_QOS_AC_VO,
};

static const uint8_t rf_2a4m1_k_ac_to_aci[RF_2A4M1_QOS_AC_COUNT] = {
	[RF_2A4M1_QOS_AC_BK] = RF_2A4M1_QOS_ACI_BK, [RF_2A4M1_QOS_AC_BE] = RF_2A4M1_QOS_ACI_BE,
	[RF_2A4M1_QOS_AC_VI] = RF_2A4M1_QOS_ACI_VI, [RF_2A4M1_QOS_AC_VO] = RF_2A4M1_QOS_ACI_VO,
};

static const uint8_t rf_2a4m1_k_aci_to_ac[RF_2A4M1_QOS_AC_COUNT] = {
	[RF_2A4M1_QOS_ACI_BE] = RF_2A4M1_QOS_AC_BE, [RF_2A4M1_QOS_ACI_BK] = RF_2A4M1_QOS_AC_BK,
	[RF_2A4M1_QOS_ACI_VI] = RF_2A4M1_QOS_AC_VI, [RF_2A4M1_QOS_ACI_VO] = RF_2A4M1_QOS_AC_VO,
};

uint8_t rf_2a4m1_qos_up_to_ac(uint8_t up)  { return rf_2a4m1_k_up_to_ac[up & 0x07]; }

static const struct rf_2a4m1_ac_default rf_2a4m1_k_defaults[RF_2A4M1_QOS_AC_COUNT] = {
	[RF_2A4M1_QOS_AC_BK] = { 7, 4, 10, 0 },
	[RF_2A4M1_QOS_AC_BE] = { 3, 4, 10, 0 },
	[RF_2A4M1_QOS_AC_VI] = { 2, 3, 4, 94 },
	[RF_2A4M1_QOS_AC_VO] = { 2, 2, 3, 47 },
};

void rf_2a4m1_edca_defaults(struct rf_2a4m1_edca_param *p)
{
	if (!p)
		return;
	p->qos_info = 0;
	for (int aci = 0; aci < RF_2A4M1_QOS_AC_COUNT; aci++) {
		uint8_t ac = rf_2a4m1_k_aci_to_ac[aci];
		const struct rf_2a4m1_ac_default *d = &rf_2a4m1_k_defaults[ac];
		p->ac[aci].aci_aifsn  = (uint8_t)((d->aifsn & RF_2A4M1_EDCA_AIFSN_MASK) |
		                                  ((aci & 0x03) << RF_2A4M1_EDCA_ACI_SHIFT));
		p->ac[aci].ecw        = rf_2a4m1_edca_ecw(d->ecwmin, d->ecwmax);
		p->ac[aci].txop_limit = d->txop;
	}
}

void rf_2a4m1_edca_fill_lmac_defaults(struct rf_2a4m1_edca_ac *out)
{
	if (!out)
		return;
	for (int ac = 0; ac < RF_2A4M1_QOS_AC_COUNT; ac++) {
		const struct rf_2a4m1_ac_default *d = &rf_2a4m1_k_defaults[ac];
		out[ac].cw_min = rf_2a4m1_edca_cw_from_ecw(d->ecwmin);
		out[ac].cw_max = rf_2a4m1_edca_cw_from_ecw(d->ecwmax);
		out[ac].aifsn  = d->aifsn;
		out[ac].txop   = d->txop;
	}
}

void rf_2a4m1_edca_apply_to_lmac(const struct rf_2a4m1_edca_param *p, struct rf_2a4m1_edca_ac *out)
{
	if (!p || !out)
		return;
	/* Records are placed by the ACI carried IN the record, not by array order — so the four
	 * records do NOT necessarily cover the four ACs. An advertised set whose records all carry
	 * the SAME ACI (nothing on the wire prevents that; beacons are unauthenticated and exempt
	 * from source binding by design) writes one entry four times and leaves the other three
	 * untouched.
	 *
	 * This function must therefore leave every entry DEFINED rather than depending on the caller
	 * having pre-filled `out`. That contract was honoured at one call site (sme_lower_mac_sync
	 * seeds edca_fill_lmac_defaults first) and violated at the other: apply_ap_edca in
	 * wmm_regs_from_edca then reads all four and writes them to MT_WMM_AIFSN/CWMIN/CWMAX — so an
	 * off-air beacon turned uninitialised stack into radio timing registers. Guaranteeing
	 * coverage here fixes both callers and any future one. */
	uint8_t written = 0;
	for (int i = 0; i < RF_2A4M1_QOS_AC_COUNT; i++) {
		const struct rf_2a4m1_edca_ac_rec *r = &p->ac[i];
		uint8_t aci = (uint8_t)((r->aci_aifsn & RF_2A4M1_EDCA_ACI_MASK) >> RF_2A4M1_EDCA_ACI_SHIFT);
		uint8_t ac  = rf_2a4m1_k_aci_to_ac[aci & 0x03];
		out[ac].cw_min = rf_2a4m1_edca_cw_from_ecw(rf_2a4m1_edca_ecwmin(r->ecw));
		out[ac].cw_max = rf_2a4m1_edca_cw_from_ecw(rf_2a4m1_edca_ecwmax(r->ecw));
		out[ac].aifsn  = (uint8_t)(r->aci_aifsn & RF_2A4M1_EDCA_AIFSN_MASK);
		out[ac].txop   = r->txop_limit;
		written |= (uint8_t)(1u << ac);
	}
	if (written != 0x0fu) {                    /* some AC was never placed — define it */
		struct rf_2a4m1_edca_ac def[RF_2A4M1_QOS_AC_COUNT];
		rf_2a4m1_edca_fill_lmac_defaults(def);
		for (int ac = 0; ac < RF_2A4M1_QOS_AC_COUNT; ac++)
			if (!(written & (1u << ac)))
				out[ac] = def[ac];
	}
}

