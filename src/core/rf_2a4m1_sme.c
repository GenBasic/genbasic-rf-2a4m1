// SPDX-License-Identifier: GPL-2.0
//
// rf-2a4m1 -- GPL Wi-Fi driver for MediaTek MT7601U USB silicon.
// SME / MLME station+AP connect state machine (scan/auth/assoc/4-way, SAE/OWE, FT/TDLS transport)
//
// Copyright (c) GenBasic.
// Licensed under the GNU General Public License, version 2.
//
// This file is machine-generated. Do not hand-edit.


#include "rf_2a4m1_core.h"

/* file-scope constants + helper types */
#define RF_2A4M1_SME_INT_TAG      0x03u
#define RF_2A4M1_SME_INT_ENC(t)   ((uint8_t)(((t) << 2) | RF_2A4M1_SME_INT_TAG))
#define RF_2A4M1_SME_INT_IS(b)    (((b) & 0x03u) == RF_2A4M1_SME_INT_TAG)
#define RF_2A4M1_SME_INT_TYPE(b)  ((uint8_t)((b) >> 2))
#define RF_2A4M1_SME_PFX_TYPE 0
#define RF_2A4M1_SME_PFX_ADDR 1
#define RF_2A4M1_SME_PFX_LEN  7
#define RF_2A4M1_SME_RX_VIEW_MAX (RF_2A4M1_SME_PFX_LEN + 400)
#define RF_2A4M1_SME_MGMT_MAX (RF_2A4M1_MGMT_HDR_LEN + 6 + 2 + RF_2A4M1_MGMT_SSID_MAX + 2 + (int)sizeof rf_2a4m1_supp_rates_11g + 240)
#define RF_2A4M1_SME_LISTEN_INTERVAL 10
#define RF_2A4M1_SME_AP_AID 1
#define RF_2A4M1_EO_VERSION     0
#define RF_2A4M1_EO_PKTTYPE     1
#define RF_2A4M1_EO_BODYLEN     2
#define RF_2A4M1_EO_DESCTYPE    4
#define RF_2A4M1_EO_KEYINFO     5
#define RF_2A4M1_EO_KEYLEN      7
#define RF_2A4M1_EO_REPLAY      9
#define RF_2A4M1_EO_NONCE      17
#define RF_2A4M1_EO_IV         49
#define RF_2A4M1_EO_RSC        65
#define RF_2A4M1_EO_RESERVED   73
#define RF_2A4M1_EO_MIC        81
#define RF_2A4M1_EO_KEYDATALEN 97
#define RF_2A4M1_EO_KEYDATA    99
#define RF_2A4M1_EAPOL_BODY_FIXED (RF_2A4M1_EAPOL_FIXED_LEN - EAPOL_HDR_LEN)
#define RF_2A4M1_SME_KEY_LEN_CCMP 16
#define RF_2A4M1_SME_DATA_PN_LEN 6
#define RF_2A4M1_GTK_KDE_LEN 24
#define RF_2A4M1_EAPOL_SNAP_LEN 8
#define RF_2A4M1_DOT11_DATA_HDR_LEN 24
#define RF_2A4M1_DOT11_FC0_DATA     0x08
#define RF_2A4M1_DOT11_FC1_TODS     0x01
#define RF_2A4M1_DOT11_FC1_FROMDS   0x02
enum { RF_2A4M1_F_PROBE_REQ = 1, RF_2A4M1_F_PROBE_RESP, RF_2A4M1_F_AUTH_REQ, RF_2A4M1_F_AUTH_RESP, RF_2A4M1_F_ASSOC_REQ, RF_2A4M1_F_ASSOC_RESP,
       RF_2A4M1_F_M1, RF_2A4M1_F_M2, RF_2A4M1_F_M3, RF_2A4M1_F_M4, RF_2A4M1_F_DATA, RF_2A4M1_F_QOS_DATA,
        
       RF_2A4M1_F_G1, RF_2A4M1_F_G2,
        
       RF_2A4M1_F_FT_AUTH1, RF_2A4M1_F_FT_AUTH2, RF_2A4M1_F_FT_REASSOC_REQ, RF_2A4M1_F_FT_REASSOC_RESP,
        
       RF_2A4M1_F_FT_DS_REQ, RF_2A4M1_F_FT_DS_RESP,
        
       RF_2A4M1_F_FILS_AUTH1, RF_2A4M1_F_FILS_AUTH2, RF_2A4M1_F_FILS_ASSOC_REQ, RF_2A4M1_F_FILS_ASSOC_RESP,
        
       RF_2A4M1_F_ADDBA_REQ, RF_2A4M1_F_ADDBA_RSP, RF_2A4M1_F_DELBA, RF_2A4M1_F_TWT_SETUP, RF_2A4M1_F_TWT_RESP,
        
       RF_2A4M1_F_ADDTS_REQ, RF_2A4M1_F_ADDTS_RSP, RF_2A4M1_F_DELTS,
        
       RF_2A4M1_F_REASSOC_REQ, RF_2A4M1_F_REASSOC_RESP, RF_2A4M1_F_SA_QUERY_REQ, RF_2A4M1_F_SA_QUERY_RESP,
        
       RF_2A4M1_F_BEACON,
       RF_2A4M1_F__MAX };
#define RF_2A4M1_SME_EAPOL_SNAP_LEN     8
#define RF_2A4M1_SME_EAPOL_DATA_HDR_LEN 24
#define RF_2A4M1_SME_EAPOL_FC0_DATA     0x08
#define RF_2A4M1_SME_EAPOL_FC1_TODS     0x01
#define RF_2A4M1_SME_EAPOL_FC1_FROMDS   0x02
#define RF_2A4M1_SME_FT_AUTH1        0u
#define RF_2A4M1_SME_FT_AUTH2        1u
#define RF_2A4M1_SME_FT_REASSOC_REQ  2u
#define RF_2A4M1_SME_FT_REASSOC_RESP 3u
#define RF_2A4M1_SME_FT_DS_REQ       4u
#define RF_2A4M1_SME_FT_DS_RESP      5u
#define RF_2A4M1_FT_MDE_LEN 5
#define RF_2A4M1_SME_QOS_ADDTS_REQ 0u
#define RF_2A4M1_SME_QOS_ADDTS_RSP 1u
#define RF_2A4M1_SME_QOS_DELTS     2u
#define RF_2A4M1_SME_ADDTS_STATUS_ADMITTED 0
#define RF_2A4M1_SME_ADDTS_STATUS_REFUSED  37
#define RF_2A4M1_TDLS_SNAP_LEN  8
#define RF_2A4M1_TDLS_BODY_MAX  160
#define RF_2A4M1_SME_SAE_AC_ANSWER_MAX 4

/* file-local forward declarations */
__attribute__((warn_unused_result))
static bool rf_2a4m1_ft_gen_nonce32(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_FT_NONCE_LEN], uint64_t salt);
__attribute__((warn_unused_result))
static bool rf_2a4m1_sa_query_gen_tid(struct rf_2a4m1_sme *s, uint16_t *tid);
__attribute__((warn_unused_result))
static bool rf_2a4m1_tdls_gen_nonce32(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_TDLS_NONCE_LEN], uint64_t salt);
static bool rf_2a4m1_beacon_bip_ok(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len);
static bool rf_2a4m1_bytes_eq(const uint8_t *a, const uint8_t *b, size_t n);
static bool rf_2a4m1_bytes_zero(const uint8_t *p, size_t n);
static bool rf_2a4m1_eapol_akm_wpa3(const struct rf_2a4m1_sme *s);
static bool rf_2a4m1_eapol_bytes_lt(const uint8_t *a, const uint8_t *b, size_t n);
static bool rf_2a4m1_eapol_mic_ok(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len);
static bool rf_2a4m1_eapol_mic_ok_ptk(struct rf_2a4m1_sme *s, const uint8_t *ptk, const uint8_t *pdu, size_t pdu_len);
static bool rf_2a4m1_ft_locate(const uint8_t *body, size_t len,
                      const uint8_t **rsne, size_t *rsne_len,
                      uint16_t *mdid,
                      const uint8_t **mde, size_t *mde_len,
                      const uint8_t **fte, size_t *fte_len,
                      const uint8_t **trailing, size_t *trailing_len);
static bool rf_2a4m1_ft_mac_eq(const rf_2a4m1_mac_addr *a, const rf_2a4m1_mac_addr *b);
static bool rf_2a4m1_ft_mac_is_zero(const rf_2a4m1_mac_addr *a);
static bool rf_2a4m1_ft_roam_begin(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *target, uint64_t salt);
static bool rf_2a4m1_gtk_kde_parse_len(const uint8_t *in, size_t len, uint8_t *gtk, size_t expected_len);
static bool rf_2a4m1_ies_has_eid(const uint8_t *ies, size_t len, uint8_t eid);
static bool rf_2a4m1_mac_is_zero(const rf_2a4m1_mac_addr *m);
static bool rf_2a4m1_pmksa_ct_eq(const uint8_t *a, const uint8_t *b, size_t n);
static bool rf_2a4m1_pmksa_entry_expired(const struct rf_2a4m1_pmksa_entry *e, uint64_t now_ms);
static bool rf_2a4m1_rsn_bytes_equal(const uint8_t *a, const uint8_t *b, size_t n);
static bool rf_2a4m1_rsn_kde_find(const uint8_t *kd, size_t len, const uint8_t **body, size_t *blen);
static bool rf_2a4m1_rx_dot11_data(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len);
static bool rf_2a4m1_sme_bip_suite_supported(uint8_t suite);
static bool rf_2a4m1_sme_owe_dh_find(const uint8_t *ies, size_t len, uint16_t *group,
                            const uint8_t **pub_x, uint8_t *pub_x_len);
static bool rf_2a4m1_sme_rsne_offers_ocv(const struct rf_2a4m1_sme *s);
static bool rf_2a4m1_sme_sae_send_ac_commit(struct rf_2a4m1_sme *s, const uint8_t *token);
static bool rf_2a4m1_sme_sae_tx_confirm(struct rf_2a4m1_sme *s);
static bool rf_2a4m1_sme_sae_tx_confirm_sc(struct rf_2a4m1_sme *s, uint16_t sc);
static bool rf_2a4m1_sme_src_is_known_peer(const struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src);
static bool rf_2a4m1_sme_type_allows_foreign_src(uint8_t type);
static bool rf_2a4m1_sme_type_is_sim_internal(uint8_t type);
static bool rf_2a4m1_tdls_body_lid(const uint8_t *body, size_t len, struct rf_2a4m1_tdls_link_id *out);
static bool rf_2a4m1_tdls_is_encap(const uint8_t *payload, size_t plen);
static bool rf_2a4m1_tdls_mac_eq(const rf_2a4m1_mac_addr *a, const rf_2a4m1_mac_addr *b);
static bool rf_2a4m1_tdls_relay_src_ok(const struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src,
                              const uint8_t *body, size_t len);
static int rf_2a4m1_sme_mgmt_aead_decrypt(const struct rf_2a4m1_sme *s, const uint8_t *in, size_t in_len,
                                 size_t hdr_len, uint8_t *out, size_t out_cap, uint64_t *pn_out);
static rf_2a4m1_s8021x_status rf_2a4m1_tx_protected_group_mgmt(struct rf_2a4m1_sme *s, uint8_t subtype, uint16_t reason);
static size_t rf_2a4m1_eapol_put_data_hdr(struct rf_2a4m1_sme *s, uint8_t *f, uint16_t seq_ctrl);
static size_t rf_2a4m1_ft_build_mde_fte(struct rf_2a4m1_sme *s, uint8_t *buf, size_t cap, bool set_a, bool set_s,
                               const rf_2a4m1_mac_addr *r1kh, size_t *fte_off, size_t *mde_len);
static size_t rf_2a4m1_ft_build_reassoc_req_extra(struct rf_2a4m1_sme *s, uint8_t *out, size_t cap);
static size_t rf_2a4m1_ft_ds_target_process(struct rf_2a4m1_sme *t, const rf_2a4m1_mac_addr *sta, const rf_2a4m1_mac_addr *target,
                                   const uint8_t snonce[RF_2A4M1_FT_NONCE_LEN],
                                   const uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN],
                                   const uint8_t pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN],
                                   uint8_t *resp_out, size_t resp_cap);
static size_t rf_2a4m1_rsn_kde_build(uint8_t *out, size_t cap, const uint8_t *rsne, size_t rsne_len);
static size_t rf_2a4m1_sme_ap_append_rsnxe(struct rf_2a4m1_sme *s, uint8_t *f, size_t cap, size_t n);
static size_t rf_2a4m1_sme_mgmt_aead_encrypt(struct rf_2a4m1_sme *s, uint8_t *out, size_t out_cap,
                                    const uint8_t *hdr, size_t hdr_len,
                                    const uint8_t *body, size_t body_len);
static size_t rf_2a4m1_sme_sae_confirm_build(struct rf_2a4m1_sme *s, uint16_t sc, uint8_t *f, size_t cap);
static uint16_t rf_2a4m1_eapol_ki_m2(const struct rf_2a4m1_sme *s);
static uint16_t rf_2a4m1_eapol_ki_m4(const struct rf_2a4m1_sme *s);
static uint16_t rf_2a4m1_pmf_negotiate_ies(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t len);
static uint64_t rf_2a4m1_get_pn48(const uint8_t *p);
static uint8_t rf_2a4m1_addts_ac_up(uint8_t ac);
static uint8_t rf_2a4m1_sme_oci_op_class(uint8_t chan);
static void rf_2a4m1_arm_ba_reorder_earliest(struct rf_2a4m1_sme_timers *st);
static void rf_2a4m1_assoc_resend(struct rf_2a4m1_sme *s);
static void rf_2a4m1_ba_on_addba_req(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_ba_on_delba(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_ba_recip_deliver(void *ctx, uint16_t sn);
static void rf_2a4m1_eapol_compute_mic_ptk(struct rf_2a4m1_sme *s, const uint8_t *ptk, uint8_t mic[RF_2A4M1_SME_MIC_LEN],
                                  const uint8_t *pdu, size_t pdu_len);
static void rf_2a4m1_eapol_set_mic_ptk(struct rf_2a4m1_sme *s, const uint8_t *ptk, uint8_t *pdu, size_t pdu_len);
static void rf_2a4m1_ft_fill_fte(struct rf_2a4m1_sme *s, struct rf_2a4m1_ft_fte *f, bool set_anonce, bool set_snonce,
                        const rf_2a4m1_mac_addr *r1kh);
static void rf_2a4m1_ft_tx(struct rf_2a4m1_sme *s, uint8_t kind, const uint8_t *payload, size_t plen);
static void rf_2a4m1_ft_tx_auth1(struct rf_2a4m1_sme *s);
static void rf_2a4m1_ft_tx_auth2(struct rf_2a4m1_sme *s);
static void rf_2a4m1_ft_tx_ds_request(struct rf_2a4m1_sme *s);
static void rf_2a4m1_ft_tx_reassoc(struct rf_2a4m1_sme *s, uint8_t type, uint8_t seq, const rf_2a4m1_mac_addr *r1kh,
                          const uint8_t *extra, size_t extra_len);
static void rf_2a4m1_gencap_default_ht_cap(struct rf_2a4m1_ht_cap *c);
static void rf_2a4m1_gencap_default_ht_oper(struct rf_2a4m1_ht_oper *o);
static void rf_2a4m1_gencap_sta_ht_cap(const struct rf_2a4m1_sme_radio *r, struct rf_2a4m1_ht_cap *c);
static void rf_2a4m1_on_assoc_retx(void *ctx, uint32_t id, uint64_t now_ms);
static void rf_2a4m1_on_ba_reorder_timeout(void *ctx, uint32_t id, uint64_t now_ms);
static void rf_2a4m1_on_phase_timeout(void *ctx, uint32_t id, uint64_t now_ms);
static void rf_2a4m1_on_sa_query_timeout(void *ctx, uint32_t id, uint64_t now_ms);
static void rf_2a4m1_on_wnm_sleep_wake(void *ctx, uint32_t id, uint64_t now_ms);
static void rf_2a4m1_pmksa_entry_wipe(struct rf_2a4m1_pmksa_entry *e);
static void rf_2a4m1_put_pn48(uint8_t *o, uint64_t pn)          /* big-endian, PN[0] = MSB */;
static void rf_2a4m1_rsne_capture(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_rx_bss_announce(struct rf_2a4m1_sme *s, const struct rf_2a4m1_mgmt_hdr *h);
static void rf_2a4m1_rx_data(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len);
static void rf_2a4m1_rx_dot11_mgmt(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len, const struct rf_2a4m1_mgmt_hdr *h);
static void rf_2a4m1_rx_qos_data(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len);
static void rf_2a4m1_sa_query_tx(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len);
static void rf_2a4m1_sme_demux(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *in, size_t len);
static void rf_2a4m1_sme_derive_ptk(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_derive_ptk_into(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_SME_PTK256_LEN]);
static void rf_2a4m1_sme_fill_tx_params(struct rf_2a4m1_tx_params *tp, uint8_t ac, uint8_t tid);
static void rf_2a4m1_sme_hal_rx(struct rf_2a4m1_hal *h, const struct rf_2a4m1_rxinfo *rx, void *ctx);
static void rf_2a4m1_sme_sae_enter_authed(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_sae_retx_arm(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_sae_retx_disarm(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sta_tx_m2(struct rf_2a4m1_sme *s, const uint8_t *m2_ptk, uint64_t replay);
static void rf_2a4m1_tdls_encap_tx(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len);
static void rf_2a4m1_tdls_reset(struct rf_2a4m1_sme *s);
static void rf_2a4m1_tdls_sta_deliver(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len);
static void rf_2a4m1_tx_assoc_req(struct rf_2a4m1_sme *s);
static void rf_2a4m1_tx_assoc_resp(struct rf_2a4m1_sme *s);
static void rf_2a4m1_tx_eapol_ptk_rsc(struct rf_2a4m1_sme *s, const uint8_t *mic_ptk, uint16_t key_info,
                             uint16_t key_len, uint64_t replay, const uint8_t *nonce,
                             uint64_t key_rsc, const uint8_t *key_data, uint16_t key_data_len);
static void rf_2a4m1_tx_eapol_rsc(struct rf_2a4m1_sme *s, uint16_t key_info, uint16_t key_len, uint64_t replay,
                         const uint8_t *nonce, uint64_t key_rsc, const uint8_t *key_data,
                         uint16_t key_data_len);
static void rf_2a4m1_tx_mgmt(struct rf_2a4m1_sme *s, uint8_t type);
static void rf_2a4m1_tx_mgmt_ie(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *ie, size_t ie_len);
static void rf_2a4m1_tx_mgmt_to(struct rf_2a4m1_sme *s, uint8_t type, const rf_2a4m1_mac_addr *da,
                       const uint8_t *ie, size_t ie_len);
static void rf_2a4m1_tx_raw_ac(struct rf_2a4m1_sme *s, uint8_t *f, size_t len, uint8_t ac, uint8_t tid);
static void rf_2a4m1_zero_bytes(void *dst, size_t n);

uint16_t rf_2a4m1_sme_cap_info(void)
{
	return (uint16_t)(RF_2A4M1_WLAN_CAPABILITY_ESS | RF_2A4M1_WLAN_CAPABILITY_SHORT_PREAMBLE |
	                  RF_2A4M1_WLAN_CAPABILITY_PRIVACY);
}

uint16_t rf_2a4m1_sme_next_seq(struct rf_2a4m1_sme *s)
{
	return (uint16_t)((s->seq++ & 0x0fff) << 4);
}

static bool rf_2a4m1_bytes_eq(const uint8_t *a, const uint8_t *b, size_t n)
{
	uint8_t diff = 0;
	for (size_t i = 0; i < n; i++)
		diff |= (uint8_t)(a[i] ^ b[i]);
	return diff == 0;
}

static bool rf_2a4m1_bytes_zero(const uint8_t *p, size_t n)
{
	uint8_t any = 0;
	for (size_t i = 0; i < n; i++)
		any |= p[i];
	return any == 0;
}

static bool rf_2a4m1_mac_is_zero(const rf_2a4m1_mac_addr *m)
{
	uint8_t acc = 0;
	for (int i = 0; i < RF_2A4M1_ETH_ALEN; i++)
		acc |= m->a[i];
	return acc == 0;
}

static void rf_2a4m1_put_pn48(uint8_t *o, uint64_t pn)          /* big-endian, PN[0] = MSB */
{
	for (int i = 0; i < RF_2A4M1_SME_DATA_PN_LEN; i++)
		o[i] = (uint8_t)(pn >> (8 * (RF_2A4M1_SME_DATA_PN_LEN - 1 - i)));
}

static uint64_t rf_2a4m1_get_pn48(const uint8_t *p)
{
	uint64_t v = 0;
	for (int i = 0; i < RF_2A4M1_SME_DATA_PN_LEN; i++)
		v = (v << 8) | p[i];
	return v;
}

void rf_2a4m1_sme_install_data_key(struct rf_2a4m1_sme *s)
{
	const uint8_t *tk = &s->ptk[RF_2A4M1_SME_TK_OFF];
	size_t tkl = rf_2a4m1_sme_tk_len(s);
	if (s->data_key_valid && rf_2a4m1_bytes_eq(s->installed_tk, tk, tkl))
		return;                          /* same TK re-installed → keep the RX replay state */
	/* A key that is not the roam's ends whatever roam key is still staged, installed or not: a
	 * replayed Reassoc frame must not bring that one back with its packet numbers starting over.
	 * The exception is a rekey with the current AP while a roam is in flight. */
	rf_2a4m1_sme_ft_on_install_tk(s, tk, tkl);
	rf_2a4m1_pn_replay_reset(&s->data_rx_replay);
	/* data_tx_pn goes on counting: a frame may already have gone out under the new key. */
	s->mgmt_rx_pn_valid = false;             /* a new TK starts a new PN space */
	rf_2a4m1_crypto_wipe(s->installed_tk, sizeof s->installed_tk);
	memcpy(s->installed_tk, tk, tkl);
	s->data_key_valid = true;
}

void rf_2a4m1_sme_group_keys_wipe(struct rf_2a4m1_sme *s)
{
	rf_2a4m1_pmf_igtk_wipe(&s->igtk);
	rf_2a4m1_pmf_igtk_wipe(&s->bigtk);
	rf_2a4m1_sme_wnm_wipe_all(s);
	(void)s;
}

void rf_2a4m1_sme_data_keys_wipe(struct rf_2a4m1_sme *s)
{
	rf_2a4m1_crypto_wipe(s->ptk, sizeof s->ptk);
	rf_2a4m1_crypto_wipe(s->gtk, sizeof s->gtk);
	s->gtk_tx_pn = 0;
	rf_2a4m1_crypto_wipe(s->installed_tk, sizeof s->installed_tk);   /* the raw copy the drivers read */
	s->data_key_valid = false;
	s->ptk_installed = false;
	s->gtk_installed = false;
	s->m3_sent = false;
	s->mfp_active = false;   /* agreed for this association; left on, it drops the next one's Deauth */
	rf_2a4m1_sme_ft_drop_roam(s);
}

uint8_t rf_2a4m1_sme_rsn_akm(const struct rf_2a4m1_sme *s)
{
	if (s->akm == RF_2A4M1_SME_AKM_SAE) return RF_2A4M1_PMF_AKM_SAE;
	if (s->akm == RF_2A4M1_SME_AKM_OWE) return RF_2A4M1_PMF_AKM_OWE;
	(void)s; return RF_2A4M1_PMF_AKM_PSK;
}

uint16_t rf_2a4m1_sme_rsn_caps(const struct rf_2a4m1_sme *s)
{
	uint16_t caps = rf_2a4m1_pmf_mode_caps((enum rf_2a4m1_pmf_mode)s->rf_2a4m1_pmf_mode);

	if (s->ocv_enabled)
		caps |= RF_2A4M1_PMF_RSN_CAP_OCVC;
	return caps;
}

static const uint8_t rf_2a4m1_rsnxe_h2e[] = { 0xf4, 0x01, 0x20 };

__attribute__((warn_unused_result))
bool rf_2a4m1_sme_gen_material(struct rf_2a4m1_sme *s, uint8_t *dst, size_t n, uint64_t salt)
{
	(void)s; (void)salt;
	return rf_2a4m1_crypto_random_bytes(dst, n);
}

static bool rf_2a4m1_sme_bip_suite_supported(uint8_t suite)
{
	switch (suite) {
	case RF_2A4M1_PMF_BIP_CMAC128:
	case RF_2A4M1_PMF_BIP_CMAC256:
	case RF_2A4M1_PMF_BIP_GMAC128:
	case RF_2A4M1_PMF_BIP_GMAC256:
		return true;
	default:
		return false;
	}
}

enum rf_2a4m1_pmf_bip_suite rf_2a4m1_sme_active_bip_suite(const struct rf_2a4m1_sme *s)
{
	if (s && s->bip_suite && rf_2a4m1_sme_bip_suite_supported(s->bip_suite))
		return (enum rf_2a4m1_pmf_bip_suite)s->bip_suite;
	return RF_2A4M1_PMF_BIP_CMAC128;
}

size_t rf_2a4m1_sme_bip_key_len(enum rf_2a4m1_pmf_bip_suite suite)
{
	return (suite == RF_2A4M1_PMF_BIP_CMAC256 || suite == RF_2A4M1_PMF_BIP_GMAC256) ? RF_2A4M1_BIP_IGTK256_LEN : RF_2A4M1_BIP_IGTK_LEN;
}

static void rf_2a4m1_sme_fill_tx_params(struct rf_2a4m1_tx_params *tp, uint8_t ac, uint8_t tid)
{
	memset(tp, 0, sizeof *tp);
	tp->wcid = 0xff;
	tp->ac = ac;
	tp->tid = tid;
	tp->gen = RF_2A4M1_HAL_GEN_LEGACY;
	tp->phy_mode = RF_2A4M1_HAL_PHY_OFDM;
	tp->mcs = 0;               /* DESC_RATE 6M via OFDM mcs 0 ladder */
	tp->bw_mhz = 20;
	tp->n_ss = 1;
	tp->key_slot = 0xff;
}

void rf_2a4m1_sme_tx_raw(struct rf_2a4m1_sme *s, uint8_t *f, size_t len)
{
	struct rf_2a4m1_mpdu m = { f, (uint16_t)len, (uint16_t)len };
	struct rf_2a4m1_tx_params tp;
	rf_2a4m1_sme_fill_tx_params(&tp, /*ac=*/1, /*tid=*/0xff);
	rf_2a4m1_hal_tx(s->rf_2a4m1_hal, &m, &tp);
}

static void rf_2a4m1_tx_raw_ac(struct rf_2a4m1_sme *s, uint8_t *f, size_t len, uint8_t ac, uint8_t tid)
{
	struct rf_2a4m1_mpdu m = { f, (uint16_t)len, (uint16_t)len };
	struct rf_2a4m1_tx_params tp;
	rf_2a4m1_sme_fill_tx_params(&tp, ac, tid);
	rf_2a4m1_hal_tx(s->rf_2a4m1_hal, &m, &tp);
}

static void rf_2a4m1_tx_mgmt_to(struct rf_2a4m1_sme *s, uint8_t type, const rf_2a4m1_mac_addr *da,
                       const uint8_t *ie, size_t ie_len)
{
	uint8_t f[RF_2A4M1_SME_MGMT_MAX];
	uint16_t sc = rf_2a4m1_sme_next_seq(s);
	/* CCK does not exist above channel 14. */
	const uint8_t *rates = s->channel > 14 ? rf_2a4m1_supp_rates_11a : rf_2a4m1_supp_rates_11g;
	size_t n = 0;

	if (ie_len > 240)
		return;
	switch (type) {
	case RF_2A4M1_F_PROBE_REQ:
		/* A scan: DA and BSSID are both the target (a directed probe) or both broadcast (the
		 * wildcard probe every AP answers) when no BSSID was requested. */
		n = rf_2a4m1_mgmt_build_probe_req(f, sizeof f, da, &s->self, da, sc,
		                         s->ssid, s->ssid_len, rates, sizeof rf_2a4m1_supp_rates_11g);
		break;
	case RF_2A4M1_F_PROBE_RESP:
		n = rf_2a4m1_mgmt_build_probe_resp(f, sizeof f, da, &s->self, sc, /*timestamp=*/0,
		                          /*beacon_int=*/100, rf_2a4m1_sme_cap_info(), s->ssid, s->ssid_len,
		                          s->channel, rates, sizeof rf_2a4m1_supp_rates_11g, NULL, 0);
		n = rf_2a4m1_sme_ap_append_rsnxe(s, f, sizeof f, n);
		break;
	case RF_2A4M1_F_BEACON:
		n = rf_2a4m1_mgmt_build_beacon(f, sizeof f, &s->self, sc, /*timestamp=*/0, /*beacon_int=*/100,
		                      rf_2a4m1_sme_cap_info(), s->ssid, s->ssid_len, s->channel,
		                      rates, sizeof rf_2a4m1_supp_rates_11g, NULL, 0);
		n = rf_2a4m1_sme_ap_append_rsnxe(s, f, sizeof f, n);
		break;
	case RF_2A4M1_F_AUTH_REQ:
		n = rf_2a4m1_mgmt_build_auth_open(f, sizeof f, da, &s->self, sc);
		break;
	case RF_2A4M1_F_AUTH_RESP:
		n = rf_2a4m1_mgmt_build_auth_resp(f, sizeof f, da, &s->self, sc, RF_2A4M1_WLAN_AUTH_OPEN,
		                         RF_2A4M1_WLAN_STATUS_SUCCESS);
		break;
	case RF_2A4M1_F_ASSOC_REQ:
		n = rf_2a4m1_mgmt_build_assoc_req(f, sizeof f, da, &s->self, sc,
		                         rf_2a4m1_sme_cap_info() | (s->assoc_rm ? 1u << 12 : 0) /* Radio Measurement */,
		                         RF_2A4M1_SME_LISTEN_INTERVAL, s->ssid, s->ssid_len,
		                         rates, sizeof rf_2a4m1_supp_rates_11g,
		                         /*rsn=*/NULL, 0, ie, (uint8_t)ie_len);
		break;
	case RF_2A4M1_F_ASSOC_RESP:
		n = rf_2a4m1_mgmt_build_assoc_resp(f, sizeof f, da, &s->self, sc, rf_2a4m1_sme_cap_info(),
		                          RF_2A4M1_WLAN_STATUS_SUCCESS, RF_2A4M1_SME_AP_AID,
		                          rates, sizeof rf_2a4m1_supp_rates_11g, ie, (uint8_t)ie_len);
		break;
	default:
		return;
	}
	if (n)
		rf_2a4m1_sme_tx_raw(s, f, n);
}

static void rf_2a4m1_tx_mgmt_ie(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *ie, size_t ie_len)
{
	rf_2a4m1_tx_mgmt_to(s, type, &s->peer, ie, ie_len);
}

static void rf_2a4m1_tx_mgmt(struct rf_2a4m1_sme *s, uint8_t type) { rf_2a4m1_tx_mgmt_ie(s, type, NULL, 0); }

void rf_2a4m1_sme_set_akm(struct rf_2a4m1_sme *s, enum rf_2a4m1_sme_akm akm)
{
	if (!s)
		return;
	s->akm = (uint8_t)akm;
	/* SAE mandates MFP; agree with the AKM we are about to advertise so the RSNE caps, the RSNXE
	 * and the 4-way cannot describe two different associations. */
	if (akm == RF_2A4M1_SME_AKM_SAE)
		rf_2a4m1_sme_set_pmf(s, RF_2A4M1_PMF_MODE_REQUIRED);
}

void rf_2a4m1_sme_set_assoc_rsne(struct rf_2a4m1_sme *s, const uint8_t *ie, size_t len)
{
	size_t i, cnt;
	uint8_t sel;
	enum rf_2a4m1_sme_akm akm;

	if (!s)
		return;
	s->assoc_rsne_len = 0;                 /* nothing is adopted until every check below passes */
	if (!ie || len < 8 || len > RF_2A4M1_SME_ASSOC_RSNE_MAX)
		return;
	if (ie[0] != RF_2A4M1_PMF_EID_RSN || ie[1] != (uint8_t)(len - 2))
		return;                        /* not an RSNE, or it disagrees with its own len byte */

	i   = 2 + 2;                           /* skip id+len + Version */
	if (len < i + 4)
		return;
	i += 4;                                /* Group Data Cipher Suite */
	if (len < i + 2)
		return;
	cnt = (size_t)(ie[i] | ((size_t)ie[i + 1] << 8)); i += 2;
	if (cnt > 16 || len < i + cnt * 4)
		return;                        /* pairwise list does not fit: truncated or hostile */
	i += cnt * 4;
	if (len < i + 2)
		return;
	cnt = (size_t)(ie[i] | ((size_t)ie[i + 1] << 8)); i += 2;
	/* Exactly one AKM. Every consumer downstream -- sme_rsn_akm()'s PMF-required rule, the RSNXE
	 * H2E rule, the 4-way's PMKID handling -- reasons about ONE suite, and a multi-AKM IE is where
	 * an AKM-downgrade argument hides. Refuse it rather than pick one. */
	if (cnt != 1 || len < i + 4)
		return;
	sel = ie[i + 3];
	if (sel == RF_2A4M1_PMF_AKM_SAE)
		akm = RF_2A4M1_SME_AKM_SAE;
	else if (sel == RF_2A4M1_PMF_AKM_OWE)
		akm = RF_2A4M1_SME_AKM_OWE;
	else if (sel == RF_2A4M1_PMF_AKM_PSK)
		akm = RF_2A4M1_SME_AKM_PSK;
	else
		return;                        /* FT/FILS/OWE-variant/unknown: not this SME's to claim */

	memcpy(s->assoc_rsne, ie, len);
	s->assoc_rsne_len = (uint8_t)len;
	rf_2a4m1_sme_set_akm(s, akm);                   /* the SME and the IE now describe the same association */
	/* ... including its MFP policy. Without this a PSK connect advertised the supplicant's MFPC
	 * or MFPR and then ran with PMF off. SAE and OWE keep the REQUIRED that sme_set_akm() set. */
	if (akm == RF_2A4M1_SME_AKM_PSK) {
		uint16_t caps = 0;
		bool gm = false;

		if (!rf_2a4m1_pmf_rsne_parse(ie, len, &caps, &gm))
			caps = 0;
		s->rf_2a4m1_pmf_mode = rf_2a4m1_pmf_caps_mfpr(caps) ? RF_2A4M1_PMF_MODE_REQUIRED :
		              rf_2a4m1_pmf_caps_mfpc(caps) ? RF_2A4M1_PMF_MODE_OPTIONAL : RF_2A4M1_PMF_MODE_DISABLED;
	}
}

static bool rf_2a4m1_sme_rsne_offers_ocv(const struct rf_2a4m1_sme *s)
{
	uint16_t caps = 0;
	bool gm = false;

	if (!s->assoc_rsne_len)
		return true;                   /* we build the RSNE ourselves, OCVC included */
	return rf_2a4m1_pmf_rsne_parse(s->assoc_rsne, s->assoc_rsne_len, &caps, &gm) && rf_2a4m1_pmf_caps_ocvc(caps);
}

size_t rf_2a4m1_sme_assoc_rsne_ie(const struct rf_2a4m1_sme *s, uint8_t *out, size_t cap)
{
	if (!s || !out)
		return 0;
	if (s->assoc_rsne_len) {
		if (cap < s->assoc_rsne_len)
			return 0;                /* never emit a truncated RSNE */
		memcpy(out, s->assoc_rsne, s->assoc_rsne_len);
		return s->assoc_rsne_len;
	}
	{
		uint8_t c = rf_2a4m1_sme_pairwise_cipher(s);
		return rf_2a4m1_pmf_rsne_build_suites(out, cap, c, c,
		                             rf_2a4m1_sme_rsn_akm(s), rf_2a4m1_sme_rsn_caps(s), s->bip_suite);
	}
}

static void rf_2a4m1_tx_assoc_req(struct rf_2a4m1_sme *s)
{
	uint8_t ie[240];   
	size_t n = 0;
	/* Always emit RSNE first (SoftMAC / hostapd order: RSN before WMM).
	 * The RSNE is the supplicant's verbatim when the connect request carried one (a supplicant-run
	 * SAE negotiates AKM 00-0F-AC-08 and the association must say so -- see sme_set_assoc_rsne);
	 * with no IE handed down the SME builds it here: AKM = PSK or SAE, caps follow local pmf_mode
	 * (SAE forces REQUIRED). Either way sme_assoc_rsne_ie() is the only thing that decides it. */
	n += rf_2a4m1_sme_assoc_rsne_ie(s, &ie[n], sizeof ie - n);
	/* SAE-H2E: hostapd sae_pwe=1 requires RSNXE bit 5 or it rejects the assoc. */
	if (s->akm == RF_2A4M1_SME_AKM_SAE && n + sizeof rf_2a4m1_rsnxe_h2e <= sizeof ie) {
		memcpy(&ie[n], rf_2a4m1_rsnxe_h2e, sizeof rf_2a4m1_rsnxe_h2e);
		n += sizeof rf_2a4m1_rsnxe_h2e;
	}
	/* OWE: RSN(OWE) + OWE DH Parameter (group 19, our public X). */
	if (s->akm == RF_2A4M1_SME_AKM_OWE && s->owe_kp_ok) {
		size_t dn = rf_2a4m1_sme_owe_dh_ie_build(&ie[n], sizeof ie - n, s->owe_pub);
		if (dn) {
			n += dn;
			s->owe_dh_tx++;
		}
	}
	if (s->assoc_ies_len && n + s->assoc_ies_len <= sizeof ie) {
		memcpy(&ie[n], s->assoc_ies, s->assoc_ies_len);
		n += s->assoc_ies_len;
	}
	if (s->qos_advertise)
		n += rf_2a4m1_wmm_info_build(&ie[n], sizeof ie - n, 0x00 /* STA QoS Info: U-APSD off */);
	n = rf_2a4m1_gencap_build_caps(s, ie, sizeof ie, n);   
	if (n)
		rf_2a4m1_tx_mgmt_ie(s, RF_2A4M1_F_ASSOC_REQ, ie, n);
	else
		rf_2a4m1_tx_mgmt(s, RF_2A4M1_F_ASSOC_REQ);
}

static void rf_2a4m1_tx_assoc_resp(struct rf_2a4m1_sme *s)
{
	uint8_t ie[240];
	size_t n = 0;
	if (s->qos_enabled) {
		struct rf_2a4m1_edca_param adv;
		if (s->edca_advert_set)
			adv = s->edca_advert;
		else
			rf_2a4m1_edca_defaults(&adv);
		n += rf_2a4m1_wmm_param_build(&ie[n], sizeof ie - n, &adv);
	}
	if (s->rf_2a4m1_pmf_mode != RF_2A4M1_PMF_MODE_DISABLED) {
		uint8_t c = rf_2a4m1_sme_pairwise_cipher(s);
		n += rf_2a4m1_pmf_rsne_build_suites(&ie[n], sizeof ie - n, c, c,
		                           RF_2A4M1_PMF_AKM_PSK,
		                           rf_2a4m1_pmf_mode_caps((enum rf_2a4m1_pmf_mode)s->rf_2a4m1_pmf_mode),
		                           s->bip_suite);
	}
	n = rf_2a4m1_gencap_build_opers(s, ie, sizeof ie, n);   
	if (n)
		rf_2a4m1_tx_mgmt_ie(s, RF_2A4M1_F_ASSOC_RESP, ie, n);
	else
		rf_2a4m1_tx_mgmt(s, RF_2A4M1_F_ASSOC_RESP);
}

static size_t rf_2a4m1_sme_mgmt_aead_encrypt(struct rf_2a4m1_sme *s, uint8_t *out, size_t out_cap,
                                    const uint8_t *hdr, size_t hdr_len,
                                    const uint8_t *body, size_t body_len)
{
	const uint8_t *tk = &s->ptk[RF_2A4M1_SME_TK_OFF];
	uint64_t pn = s->tx_pn_fn ? s->tx_pn_fn(s->tx_pn_ctx) : ++s->data_tx_pn;

	switch (rf_2a4m1_sme_pairwise_cipher(s)) {
	case RF_2A4M1_PMF_CIPHER_CCMP256:
		return rf_2a4m1_ccmp256_encrypt(out, out_cap, hdr, hdr_len, body, body_len, tk, 0, pn);
	case RF_2A4M1_PMF_CIPHER_GCMP128:
		return rf_2a4m1_gcmp_encrypt_mpdu(out, out_cap, hdr, hdr_len, body, body_len, tk, 0, pn);
	case RF_2A4M1_PMF_CIPHER_GCMP256:
		return rf_2a4m1_gcmp256_encrypt_mpdu(out, out_cap, hdr, hdr_len, body, body_len, tk, 0, pn);
	default:
		return rf_2a4m1_ccmp_encrypt(out, out_cap, hdr, hdr_len, body, body_len, tk, 0, pn);
	}
}

static int rf_2a4m1_sme_mgmt_aead_decrypt(const struct rf_2a4m1_sme *s, const uint8_t *in, size_t in_len,
                                 size_t hdr_len, uint8_t *out, size_t out_cap, uint64_t *pn_out)
{
	const uint8_t *tk = &s->ptk[RF_2A4M1_SME_TK_OFF];
	switch (rf_2a4m1_sme_pairwise_cipher(s)) {
	case RF_2A4M1_PMF_CIPHER_CCMP256:
		return rf_2a4m1_ccmp256_decrypt(in, in_len, hdr_len, tk, out, out_cap, pn_out);
	case RF_2A4M1_PMF_CIPHER_GCMP128:
		return rf_2a4m1_gcmp_decrypt_rx(in, in_len, hdr_len, tk, out, out_cap, pn_out, NULL);
	case RF_2A4M1_PMF_CIPHER_GCMP256:
		return rf_2a4m1_gcmp256_decrypt_rx(in, in_len, hdr_len, tk, out, out_cap, pn_out, NULL);
	default:
		return rf_2a4m1_ccmp_decrypt(in, in_len, hdr_len, tk, out, out_cap, pn_out);
	}
}

static void rf_2a4m1_assoc_resend(struct rf_2a4m1_sme *s)
{
	if (s->role != RF_2A4M1_SME_ROLE_STA || s->state != RF_2A4M1_SME_AUTHED)
		return;
	rf_2a4m1_sme_tx_assoc_req(s);
}

void rf_2a4m1_sme_tx_assoc_req(struct rf_2a4m1_sme *s)
{
	rf_2a4m1_tx_assoc_req(s);                 /* advertise WMM/QoS + per-gen Capabilities  */
	s->assoc_resend_fn = rf_2a4m1_assoc_resend;
}

void rf_2a4m1_sme_set_assoc_ies(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t len)
{
	size_t i;
	bool rm = false;

	s->assoc_ies_len = 0;
	s->assoc_rm = false;
	if (!ies || !len || len > sizeof s->assoc_ies)
		return;
	for (i = 0; i < len; i += 2u + ies[i + 1]) {
		if (len - i < 2 || !ies[i + 1] || 2u + ies[i + 1] > len - i)
			return;
		if (ies[i] != 59 && ies[i] != 70 && ies[i] != 127)
			return;
		rm |= ies[i] == 70;
	}
	memcpy(s->assoc_ies, ies, len);
	s->assoc_ies_len = (uint8_t)len;
	s->assoc_rm = rm;
}

void rf_2a4m1_sme_set_action_rx(struct rf_2a4m1_sme *s, sme_action_rx_fn fn, void *ctx)
{
	s->action_rx = fn;
	s->action_rx_ctx = ctx;
}

void rf_2a4m1_sme_set_tx_pn(struct rf_2a4m1_sme *s, uint64_t (*fn)(void *ctx), void *ctx)
{
	s->tx_pn_fn = fn;
	s->tx_pn_ctx = ctx;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_tx_action_body(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	if (s->role != RF_2A4M1_SME_ROLE_STA || s->state != RF_2A4M1_SME_CONNECTED)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (!body || len < 2 || len > RF_2A4M1_SME_ACTION_BODY_MAX)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_sme_tx_action_dot11(s, body, len);
	return RF_2A4M1_S8021X_OK;
}

void rf_2a4m1_sme_tx_action_dot11(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len)
{
	uint8_t hdr[24], out[256];
	uint16_t sc = rf_2a4m1_sme_next_seq(s);

	if (!body || body_len == 0 || body_len > RF_2A4M1_SME_ACTION_BODY_MAX)
		return;
	memset(hdr, 0, sizeof hdr);
	hdr[0] = (uint8_t)((RF_2A4M1_WLAN_FC_TYPE_MGMT << 2) | (RF_2A4M1_WLAN_FC_STYPE_ACTION << 4));
	hdr[1] = 0x00;
	if (s->role == RF_2A4M1_SME_ROLE_AP) {
		memcpy(hdr + 4, s->peer.a, RF_2A4M1_ETH_ALEN);    /* DA = STA */
		memcpy(hdr + 10, s->self.a, RF_2A4M1_ETH_ALEN);   /* SA = AP */
		memcpy(hdr + 16, s->self.a, RF_2A4M1_ETH_ALEN);   /* BSSID = AP */
	} else {
		memcpy(hdr + 4, s->peer.a, RF_2A4M1_ETH_ALEN);    /* DA = BSSID */
		memcpy(hdr + 10, s->self.a, RF_2A4M1_ETH_ALEN);   /* SA = STA */
		memcpy(hdr + 16, s->peer.a, RF_2A4M1_ETH_ALEN);   /* BSSID */
	}
	hdr[22] = (uint8_t)(sc & 0xff);
	hdr[23] = (uint8_t)((sc >> 8) & 0xff);
	if (s->mfp_active && s->ptk_installed) {
		size_t n = rf_2a4m1_sme_mgmt_aead_encrypt(s, out, sizeof out, hdr, 24, body, body_len);
		if (!n)
			return;
		rf_2a4m1_sme_tx_raw(s, out, n);
		return;
	}
	if (24 + body_len > sizeof out)
		return;
	memcpy(out, hdr, 24);
	memcpy(out + 24, body, body_len);
	rf_2a4m1_sme_tx_raw(s, out, 24 + body_len);
}

static uint8_t rf_2a4m1_sme_oci_op_class(uint8_t chan)
{
	if (chan == 14)
		return 82;
	if (chan >= 1 && chan <= 13)
		return 81;
	return 0;
}

static uint16_t rf_2a4m1_pmf_negotiate_ies(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t len)
{
	const uint8_t *p = ies;
	size_t rem = len;
	s->dbg_pmf_walk++;
	while (rem >= 2) {
		uint8_t eid = p[0], elen = p[1];
		if ((size_t)2 + elen > rem)
			break;
		if (eid == RF_2A4M1_PMF_EID_RSN) {
			struct rf_2a4m1_pmf_rsne_info rinfo;
			if (rf_2a4m1_pmf_rsne_parse_suites(p, (size_t)2 + elen, &rinfo)) {
				uint16_t caps = rinfo.rsn_caps;
				s->pmf_peer_caps = caps;
				s->dbg_pmf_rsne++;
				s->dbg_pmf_caps = caps;
				if (s->role == RF_2A4M1_SME_ROLE_STA && !s->bip_suite &&
				    rinfo.has_group_mgmt && rf_2a4m1_sme_bip_suite_supported(rinfo.group_mgmt_cipher))
					s->bip_suite = rinfo.group_mgmt_cipher;
				if (s->role == RF_2A4M1_SME_ROLE_STA && !s->pairwise_cipher && !s->tk_len &&
				    (rinfo.pairwise_cipher == RF_2A4M1_PMF_CIPHER_CCMP128 ||
				     rinfo.pairwise_cipher == RF_2A4M1_PMF_CIPHER_CCMP256
				     || rinfo.pairwise_cipher == RF_2A4M1_PMF_CIPHER_GCMP128 ||
				     rinfo.pairwise_cipher == RF_2A4M1_PMF_CIPHER_GCMP256
				    ))
					rf_2a4m1_sme_set_pairwise_cipher(s, rinfo.pairwise_cipher);
				/* OCV is the AP's decision, read off the channel. An AP with OCV on
				 * advertises OCVC (RSN Capabilities bit 14) in the RSNE it puts in its
				 * Beacon / Probe-Response (hostapd src/ap/wpa_auth_ie.c sets
				 * WPA_CAPABILITY_OCVC when conf->ocv is set) and the STA answers in kind
				 * in the (Re)Assoc-Req RSNE and in M2. Nothing used to READ that bit, so on
				 * silicon the station never offered OCV and the whole 4-way OCI check
				 * stayed dead code however the AP was configured.
				 *
				 * Enable only when we can name our own channel: OCVC is a promise to put an
				 * OCI into M2, and hostapd answers an M2 with no OCI by NOT sending M3
				 * (src/ap/ieee802_11.c, the OCI_NOT_FOUND path out of
				 * ocv_verify_tx_params), so advertising the capability without the octet
				 * behind it breaks the association. No announce => channel 0 =>
				 * pmf_oci_freq_mhz() refuses it => we do not advertise what we cannot do.
				 * An explicit sme_set_ocv() still overrides either way (unit tests and the
				 * AP-role rigs set it by hand). */
				if (s->role == RF_2A4M1_SME_ROLE_STA) {
					int f_mhz = 0;
					uint8_t oc = rf_2a4m1_sme_oci_op_class(s->channel);

					if (rf_2a4m1_pmf_caps_ocvc(caps) && rf_2a4m1_sme_rsne_offers_ocv(s) &&
					    rf_2a4m1_pmf_oci_freq_mhz(oc, s->channel, &f_mhz)) {
						s->oci_local.op_class  = oc;
						s->oci_local.prim_chan = s->channel;
						s->oci_local.seg1_freq = 0;   /* 20 MHz: no segment split */
						s->ocv_enabled = true;
						s->ocv_auto = true;
					} else if (!rf_2a4m1_pmf_caps_ocvc(caps) && s->ocv_auto) {
						/* The AP does not do OCV, so nothing is coming to check.
						 * Only what auto-enabled may be auto-disabled: an explicit
						 * sme_set_ocv() is a local decision (a test, an AP-role rig,
						 * a caller that means it) and silently undoing it here would
						 * be the same class of bug as the unlearned channel — a
						 * second answer to "is OCV on", arriving later than the first.
						 * On a real AP that does not do OCV the extra KDE is inert
						 * anyway: hostapd reads the M2 OCI only for a STA it enabled
						 * OCV for (src/ap/ieee802_11.c, `if (use_ctwin || ocv)`). */
						s->ocv_enabled = false;
						s->ocv_auto = false;
					}
				}
				bool active = false;
				uint16_t st = rf_2a4m1_pmf_negotiate((enum rf_2a4m1_pmf_mode)s->rf_2a4m1_pmf_mode, caps, &active);
				s->mfp_active = active;
				return st;
			}
		}
		p += (size_t)2 + elen;
		rem -= (size_t)2 + elen;
	}
	/* no RSNE found in the peer's IEs — do NOT wave it through as SUCCESS with mfp_active
	 * left false. A MITM that strips the ENTIRE RSN element (EID 48) from the AP's
	 * (Re)Assoc-Resp/Beacon would otherwise downgrade a PMF-REQUIRED STA (every WPA3-SAE/OWE
	 * connection forces pmf_mode=REQUIRED, connect.c sme_set_sae/sme_set_owe) to mfp_active=false
	 * and let it CONNECT — the management-protection downgrade (unprotected Deauth eviction)
	 * MFP-required exists to prevent, and the sibling bits-cleared case is already refused.
	 * Negotiate against ZERO peer caps so pmf_negotiate() returns PMF_STATUS_MFP_VIOLATION for a
	 * REQUIRED local policy (§12.6.4); both assoc gates already refuse on non-SUCCESS. DISABLED
	 * and OPTIONAL still return SUCCESS (open + non-MFP connections unaffected). */
	{
		bool active = false;
		s->dbg_pmf_zero_caps++;
		uint16_t st = rf_2a4m1_pmf_negotiate((enum rf_2a4m1_pmf_mode)s->rf_2a4m1_pmf_mode, 0, &active);
		s->mfp_active = active;
		return st;
	}
}

static bool rf_2a4m1_ies_has_eid(const uint8_t *ies, size_t len, uint8_t eid)
{
	size_t i = 0;

	while (i + 2 <= len) {
		uint8_t elen = ies[i + 1];
		if ((size_t)2 + elen > len)
			return false;
		if (ies[i] == eid)
			return true;
		i += (size_t)2 + elen;
	}
	return false;
}

int rf_2a4m1_sme_mgmt_unwrap(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len, uint8_t *plain, size_t cap)
{
	uint64_t pn = 0;
	int bl;

	size_t mic_len = (rf_2a4m1_sme_pairwise_cipher(s) == RF_2A4M1_PMF_CIPHER_CCMP128) ? 8u : 16u;
	if (len <= RF_2A4M1_BIP_MGMT_HDR_LEN + 8 + mic_len) {
		/* Claims protection but is too short to hold an AEAD header + MIC. */
		s->mgmt_prot_badmic++;
		return -1;
	}
	if (s->rx_hw_decrypted) {
		/* Plaintext between the CCMP header and the MIC; the replay check is still ours. */
		const uint8_t *c = frame + RF_2A4M1_BIP_MGMT_HDR_LEN;

		bl = (int)(len - RF_2A4M1_BIP_MGMT_HDR_LEN - 8 - mic_len);
		if ((c[3] & 0xe0) != 0x20 || (size_t)bl > cap) {     /* ExtIV, Key ID 0 */
			s->mgmt_prot_badmic++;
			return -1;
		}
		pn = c[0] | (uint64_t)c[1] << 8 | (uint64_t)c[4] << 16 | (uint64_t)c[5] << 24 |
		     (uint64_t)c[6] << 32 | (uint64_t)c[7] << 40;
		memcpy(plain, c + 8, (size_t)bl);
	} else {
		/* Host-sim has no FCS; SoftMAC live RX often appends APP_FCS. Try the full frame
		 * first, then len-4 (FCS strip) if the MIC fails. */
		bl = rf_2a4m1_sme_mgmt_aead_decrypt(s, frame, len, RF_2A4M1_BIP_MGMT_HDR_LEN, plain, cap, &pn);
	}
	if (bl < 0 && len > RF_2A4M1_BIP_MGMT_HDR_LEN + 8 + mic_len + 4)
		bl = rf_2a4m1_sme_mgmt_aead_decrypt(s, frame, len - 4, RF_2A4M1_BIP_MGMT_HDR_LEN, plain, cap, &pn);
	if (bl < 0) {
		s->mgmt_prot_badmic++;
		return -1;
	}
	if (s->mgmt_rx_pn_valid && pn <= s->mgmt_rx_pn) {
		s->mgmt_prot_replay++;
		return -1;
	}
	s->mgmt_rx_pn = pn;
	s->mgmt_rx_pn_valid = true;
	return bl;
}

void rf_2a4m1_sme_tx_reassoc_comeback(struct rf_2a4m1_sme *s, const uint8_t *resp, size_t resp_len)
{
	if (!s || !resp || resp_len == 0 || resp_len > 16)
		return;
	uint8_t f[RF_2A4M1_SME_PFX_LEN + 16];
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(RF_2A4M1_F_REASSOC_RESP);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	memcpy(&f[RF_2A4M1_SME_PFX_LEN], resp, resp_len);
	rf_2a4m1_sme_tx_raw(s, f, RF_2A4M1_SME_PFX_LEN + resp_len);
}

static void rf_2a4m1_rx_qos_data(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len)
{
	if (s->state != RF_2A4M1_SME_CONNECTED || len < RF_2A4M1_SME_PFX_LEN + 2 + RF_2A4M1_SME_DATA_PN_LEN + RF_2A4M1_SME_MIC_LEN)
		return;
	size_t body = len - RF_2A4M1_SME_MIC_LEN;
	size_t plen = body - RF_2A4M1_SME_PFX_LEN - 2 - RF_2A4M1_SME_DATA_PN_LEN;
	if (plen > RF_2A4M1_SME_DATA_MAX)
		return;
	uint8_t mic[RF_2A4M1_SME_MIC_LEN];
	s->crypto->mic(mic, &s->ptk[RF_2A4M1_SME_TK_OFF], in, body);       /* MIC over [pfx][qos-ctrl][PN][payload] */
	if (!rf_2a4m1_bytes_eq(mic, &in[body], RF_2A4M1_SME_MIC_LEN)) { s->bad_mic++; return; }
	struct rf_2a4m1_qos_ctrl qc;
	if (!rf_2a4m1_qos_ctrl_parse(&in[RF_2A4M1_SME_PFX_LEN], 2, &qc))
		return;
	/* MIC-before-replay: only after the MIC verifies do we consult the per-TID PN counter (the
	 * QoS TID keys its own slot). A replayed / out-of-order-old PN is rejected, never delivered. */
	uint64_t pn = rf_2a4m1_get_pn48(&in[RF_2A4M1_SME_PFX_LEN + 2]);
	if (!rf_2a4m1_pn_replay_ok(&s->data_rx_replay, qc.tid, pn)) { s->data_replay++; return; }
	rf_2a4m1_pn_replay_commit(&s->data_rx_replay, qc.tid, pn);
	/* MIC verified and replay cleared -> decipher (see rx_data for the ordering rationale). */
	if (plen > RF_2A4M1_SME_DATA_MAX)
		return;
	{
		rf_2a4m1_mac_addr src_mac;
		memcpy(src_mac.a, &in[RF_2A4M1_SME_PFX_ADDR], RF_2A4M1_ETH_ALEN);
		memcpy(s->rf_2a4m1_rx_data, &in[RF_2A4M1_SME_PFX_LEN + 2 + RF_2A4M1_SME_DATA_PN_LEN], plen);
		s->crypto->data_crypt(s->rf_2a4m1_rx_data, plen, &s->ptk[RF_2A4M1_SME_TK_OFF], &src_mac, pn);
	}
	s->rx_tid = qc.tid;
	s->rx_ac  = rf_2a4m1_qos_up_to_ac(qc.tid);
	s->rx_data_len = (uint16_t)plen;   /* rx_data already holds the DECIPHERED payload above */
	s->data_rx++;
}

void rf_2a4m1_sme_tx_protected_data(struct rf_2a4m1_sme *s, const uint8_t *payload, size_t len)
{
	if (!s || s->state != RF_2A4M1_SME_CONNECTED || !payload || len == 0 || len > 256)
		return;
	uint8_t f[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN + 256 + RF_2A4M1_SME_MIC_LEN];
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(RF_2A4M1_F_DATA);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_put_pn48(&f[RF_2A4M1_SME_PFX_LEN], ++s->data_tx_pn);
	memcpy(&f[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN], payload, len);
	size_t blen = RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN + len;
	s->crypto->data_crypt(&f[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN], len,
	                      &s->ptk[RF_2A4M1_SME_TK_OFF], &s->self, s->data_tx_pn);
	s->crypto->mic(&f[blen], &s->ptk[RF_2A4M1_SME_TK_OFF], f, blen);
	rf_2a4m1_sme_tx_raw(s, f, blen + RF_2A4M1_SME_MIC_LEN);
}

static void rf_2a4m1_rx_data(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len)
{
	if (s->state != RF_2A4M1_SME_CONNECTED || len < RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN + RF_2A4M1_SME_MIC_LEN)
		return;
	size_t body = len - RF_2A4M1_SME_MIC_LEN;             /* [pfx][PN][payload], trailing MIC excluded */
	size_t plen = body - RF_2A4M1_SME_PFX_LEN - RF_2A4M1_SME_DATA_PN_LEN;
	uint8_t mic[RF_2A4M1_SME_MIC_LEN];
	s->crypto->mic(mic, &s->ptk[RF_2A4M1_SME_TK_OFF], in, body);       /* MIC over [pfx][PN][payload] */
	if (!rf_2a4m1_bytes_eq(mic, &in[body], RF_2A4M1_SME_MIC_LEN)) { s->bad_mic++; return; }
	/* MIC-before-replay: a non-QoS data frame keys the shared non-QoS/mgmt replay slot. */
	uint64_t pn = rf_2a4m1_get_pn48(&in[RF_2A4M1_SME_PFX_LEN]);
	if (!rf_2a4m1_pn_replay_ok(&s->data_rx_replay, RF_2A4M1_PN_REPLAY_NONQOS, pn)) { s->data_replay++; return; }
	rf_2a4m1_pn_replay_commit(&s->data_rx_replay, RF_2A4M1_PN_REPLAY_NONQOS, pn);
	/* MIC verified and replay cleared -> now decipher. The MIC covered the CIPHERTEXT, so this
	 * is the encrypt-then-MAC inverse: nothing is deciphered until it is known authentic.
	 * `in` is const and the transform is in place, so it lands in a local. The sender's MAC
	 * (the frame's own prefix) and PN key the keystream, exactly as at TX. */
	uint8_t ptbuf[512];
	if (plen > sizeof ptbuf)
		return;
	rf_2a4m1_mac_addr src_mac;
	memcpy(src_mac.a, &in[RF_2A4M1_SME_PFX_ADDR], RF_2A4M1_ETH_ALEN);
	memcpy(ptbuf, &in[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN], plen);
	s->crypto->data_crypt(ptbuf, plen, &s->ptk[RF_2A4M1_SME_TK_OFF], &src_mac, pn);
	const uint8_t *payload = ptbuf;
	if (rf_2a4m1_sme_tdls_rx_data(s, &src_mac, payload, plen))
		return;
	if (plen > RF_2A4M1_SME_DATA_MAX)
		return;
	memcpy(s->rf_2a4m1_rx_data, payload, plen);
	s->rx_data_len = (uint16_t)plen;
	s->data_rx++;
}

void rf_2a4m1_sme_tx_ft_frame(struct rf_2a4m1_sme *s, uint8_t kind, const uint8_t *payload, size_t plen)
{
	static const uint8_t rf_2a4m1_ft_types[] = {
		RF_2A4M1_F_FT_AUTH1, RF_2A4M1_F_FT_AUTH2, RF_2A4M1_F_FT_REASSOC_REQ, RF_2A4M1_F_FT_REASSOC_RESP,
		RF_2A4M1_F_FT_DS_REQ, RF_2A4M1_F_FT_DS_RESP,
	};
	uint8_t f[RF_2A4M1_SME_PFX_LEN + 448];
	if (!s || !payload || (unsigned)kind >= sizeof rf_2a4m1_ft_types || plen > sizeof f - RF_2A4M1_SME_PFX_LEN)
		return;
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(rf_2a4m1_ft_types[kind]);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	memcpy(&f[RF_2A4M1_SME_PFX_LEN], payload, plen);
	rf_2a4m1_sme_tx_raw(s, f, RF_2A4M1_SME_PFX_LEN + plen);
}

static void rf_2a4m1_ba_recip_deliver(void *ctx, uint16_t sn)
{
	struct rf_2a4m1_sme *s = (struct rf_2a4m1_sme *)ctx;
	if (s->ba_rel_n < RF_2A4M1_BA_REL_MAX)
		s->ba_rel_sn[s->ba_rel_n++] = sn;
	s->ba_reorder_out++;
}

static void rf_2a4m1_ba_on_addba_req(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	uint8_t dt, tid; bool amsdu, immediate; uint16_t bufsz, timeout, ssn;
	uint8_t rsp[16];
	struct rf_2a4m1_ba_rx_session *sess;
	size_t n;
	if (!rf_2a4m1_ba_parse_addba_req(body, len, &dt, &tid, &amsdu, &immediate, &bufsz, &timeout, &ssn))
		return;
	s->ba_rx_req++;
	if (s->ba_responder_off)
		return;                        /* A/B isolator: parse + count, never answer */
	if (bufsz == 0 || bufsz > BA_MAX_WIN)
		bufsz = BA_MAX_WIN;
	amsdu     = false;                     /* no A-MSDU de-aggregation under this core */
	immediate = true;                      /* Immediate Block Ack only */

	/* TIDs OUTSIDE the range mac80211 opens a session on are DECLINED, exactly as
	 * mainline declines them: net/mac80211/agg-rx.c:293 refuses tid >=
	 * IEEE80211_FIRST_TSPEC_TSID (8, include/linux/ieee80211.h:244) and falls straight to
	 * the Response with status REQUEST_DECLINED. TIDs 8-15 are the TSPEC/HCCA TSID space,
	 * which this core does not implement. The caller then delivers that TID's MPDUs
	 * unreordered, which is what happens today for any TID with no agreement. */
	if (tid >= RF_2A4M1_BA_RX_TID_MAX) {
		s->ba_addba_declined++;
		n = rf_2a4m1_ba_build_addba_rsp(rsp, sizeof rsp, dt, WLAN_STATUS_REQUEST_DECLINED,
		                       tid, amsdu, immediate, bufsz, timeout);
		if (n == 0)
			return;
		rf_2a4m1_sme_tx_action_dot11(s, rsp, n);
		s->ba_tx_rsp++;
		return;
	}

	/* /an ADDBA Request that arrives while a recipient agreement is ALREADY LIVE
	 * ON THAT TID must NOT be handled by blindly re-running ba_reorder_init(): that drags
	 * WinStart to the SSN the request declares, and a request replayed after the window has
	 * advanced REWINDS it — manufacturing a hole at an SN that will never arrive and
	 * apart (TID 7, TID 6, TID 0, all dialog token 1) and MAC-retransmits some of them.
	 *
	 * Mainline splits the cases explicitly, and this now mirrors it EXACTLY, because each
	 * TID owns its own session:
	 *   - same TID, SAME dialog token  -> a RETRANSMISSION / no-op update. mac80211 answers
	 *     again and leaves the session alone (net/mac80211/agg-rx.c:352-372, "updated AddBA
	 *     Req"); the frame usually never even reaches it, because the RX duplicate filter
	 *     drops a retry with a seen sequence-control first.
	 *   - same TID, DIFFERENT dialog token -> a genuine RE-NEGOTIATION. mac80211 stops the
	 *     existing Rx BA session (agg-rx.c:378-381 __ieee80211_stop_rx_ba_session) and
	 *     installs a fresh one at the newly parsed SSN (agg-rx.c:435-436). So do we —
	 *     falling through re-inits THIS TID's window and touches no other.
	 *   - a DIFFERENT TID -> an INDEPENDENT session, held in its own slot
	 *     (mainline: rcu_assign_pointer(sta->ampdu_mlme.tid_rx[tid], …), agg-rx.c:448).
	 *
	 * the downlink because this AP opens TID 7 first and carries its data on TID 0
	 * window per TID neither question arises — nothing is adopted, nothing is declined, and
	 * right, and is KEPT below, is the dialog-token dedup. */
	sess = &s->ba_rx[tid];
	if (sess->valid) {
		if (dt == sess->dt) {
			/* Retransmission: answer again (the originator plainly did not
			 * hear our first Response) and leave the window ALONE. */
			s->ba_addba_dup++;
			n = rf_2a4m1_ba_build_addba_rsp(rsp, sizeof rsp, dt, 0 /* success */,
			                       tid, amsdu, immediate,
			                       sess->bufsize, timeout);
			if (n == 0)
				return;
			rf_2a4m1_sme_tx_action_dot11(s, rsp, n);
			s->ba_tx_rsp++;
			return;
		}
		s->ba_addba_reneg++;   /* new dialog token: restart THIS TID on the new SSN */
	} else {
		s->ba_addba_open++;    /* a session on a TID that had none */
	}

	n = rf_2a4m1_ba_build_addba_rsp(rsp, sizeof rsp, dt, 0 /* success */,
	                       tid, amsdu, immediate, bufsz, timeout);
	if (n == 0)
		return;
	if (!sess->valid) {
		sess->valid = true;
		sess->rx_n  = 0;
		s->ba_rx_sess++;
		if (s->ba_rx_sess > s->ba_rx_sess_max)
			s->ba_rx_sess_max = s->ba_rx_sess;
	}
	s->ba_recipient     = true;
	s->ba_recip_tid     = tid;
	sess->dt            = dt;
	sess->bufsize       = bufsz;
	sess->ssn           = ssn;
	sess->stall         = 0;
	/* WinStart = the ORIGINATOR's SSN. Never 0-by-default. */
	rf_2a4m1_ba_reorder_init(&sess->reorder, ssn, bufsz, rf_2a4m1_ba_recip_deliver, s);
	rf_2a4m1_sme_tx_action_dot11(s, rsp, n);   /* real 802.11 Action ADDBA Response */
	s->ba_tx_rsp++;
}

static void rf_2a4m1_ba_on_delba(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	uint8_t tid; bool initiator; uint16_t reason;
	if (!rf_2a4m1_ba_parse_delba(body, len, &tid, &initiator, &reason))
		return;
	s->ba_delba_rx++;
	/* The Initiator bit names the sender's role: set, the originator ends the agreement we receive
	 * on; clear, the recipient ends the one we originate. The other direction stays up.
	 * and only the TID it names: every other TID's session keeps running (mainline:
	 * __ieee80211_stop_rx_ba_session clears only tid_rx[tid], net/mac80211/agg-rx.c:305-306). */
	if (initiator && tid < RF_2A4M1_BA_RX_TID_MAX && s->ba_rx[tid].valid) {
		s->ba_rel_n = 0;
		rf_2a4m1_ba_reorder_flush(&s->ba_rx[tid].reorder);  /* release what is held, in order */
		s->ba_rx[tid].valid = false;
		if (s->ba_rx_sess)
			s->ba_rx_sess--;
		s->ba_recipient = (s->ba_rx_sess != 0);
	}
	if (!initiator && s->ba.state != RF_2A4M1_BA_IDLE && s->ba.tid == tid)
		s->ba.state = RF_2A4M1_BA_IDLE;                     /* our originator agreement is gone */
}

void rf_2a4m1_sme_tx_qos_frame(struct rf_2a4m1_sme *s, uint8_t kind, const uint8_t *payload, size_t plen)
{
	static const uint8_t rf_2a4m1_qos_types[] = { RF_2A4M1_F_ADDTS_REQ, RF_2A4M1_F_ADDTS_RSP, RF_2A4M1_F_DELTS };
	uint8_t f[RF_2A4M1_SME_PFX_LEN + 96];
	if (!s || !payload || kind >= sizeof rf_2a4m1_qos_types || plen > sizeof f - RF_2A4M1_SME_PFX_LEN)
		return;
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(rf_2a4m1_qos_types[kind]);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	memcpy(&f[RF_2A4M1_SME_PFX_LEN], payload, plen);
	rf_2a4m1_sme_tx_raw(s, f, RF_2A4M1_SME_PFX_LEN + plen);
}

void rf_2a4m1_sme_init(struct rf_2a4m1_sme *s, enum rf_2a4m1_sme_role role, const rf_2a4m1_mac_addr *self,
              const uint8_t pmk[RF_2A4M1_SME_PMK_LEN], const struct rf_2a4m1_sme_crypto *crypto,
              uint64_t nonce_salt)
{
	memset(s, 0, sizeof(*s));
	s->role = (uint8_t)role;
	s->state = RF_2A4M1_SME_INIT;
	/* C1 entropy admission. The draw happens HERE, once, so the answer exists before any
	 * frame is built; sme_entropy_gate() below re-runs it at link-start because entropy
	 * present at init is not entropy present now, and a stale `true` would let this gate
	 * certify a source it has not seen since. */
	s->entropy_ok = rf_2a4m1_crypto_entropy_ok();
	s->self = *self;
	memcpy(s->pmk, pmk, RF_2A4M1_SME_PMK_LEN);
	s->crypto = crypto;
	s->nonce_salt = nonce_salt;
	s->qos_advertise = true;   /* announce WMM/QoS by default (real STAs/APs do) */
	rf_2a4m1_qos_admission_init(&s->admission);   /* zero the admitted-TS table + set per-AC budgets to default */
	/* PMF SA Query : the AP's spurious-(Re)Assoc transaction context — up to 3 Requests spaced
	 * one caller tick apart before the transaction times out (the peer is declared gone). */
	rf_2a4m1_pmf_sa_query_init(&s->sa_query, /*max_retries=*/3, /*timeout_ticks=*/1);
	/* announce each compiled-in Wi-Fi generation's Capabilities by default , so a target
	 * with the gen enabled advertises it out of the box — mirroring s->qos_advertise. */
	s->ht_advertise = true;
	/* answer a peer's ADDBA Request by default (both roles). A STA that does not is a
	 * STA its AP cannot aggregate toward. */
	s->ba_responder_off = false;
	s->ba_rx_stall_max  = 16;   /* MPDUs, not milliseconds — this core has no clock */
}

void rf_2a4m1_sme_set_peer(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *peer) { s->peer = *peer; }

void rf_2a4m1_sme_set_pairwise_cipher(struct rf_2a4m1_sme *s, uint8_t cipher)
{
	if (!s)
		return;
	if (cipher == 4u || cipher == 8u) {
		s->pairwise_cipher = cipher;
		s->tk_len = RF_2A4M1_SME_TK_LEN;
	} else if (cipher == 9u || cipher == 10u) {
		s->pairwise_cipher = cipher;
		s->tk_len = RF_2A4M1_SME_TK256_LEN;
	}
}

void rf_2a4m1_sme_set_ssid(struct rf_2a4m1_sme *s, const uint8_t *ssid, uint8_t len)
{
	if (len > RF_2A4M1_MGMT_SSID_MAX)
		return;
	if (len && ssid)
		memcpy(s->ssid, ssid, len);
	s->ssid_len = len;
}

bool rf_2a4m1_sme_entropy_gate(struct rf_2a4m1_sme *s)
{
	if (!s->entropy_ok)
		return false;                  /* refused at sme_init, or latched off since */
	if (!rf_2a4m1_crypto_entropy_ok()) {
		s->entropy_ok = false;         /* present at init, gone now — latch it */
		return false;
	}
	return true;
}

static void rf_2a4m1_sme_hal_rx(struct rf_2a4m1_hal *h, const struct rf_2a4m1_rxinfo *rx, void *ctx)
{
	(void)h;
	struct rf_2a4m1_sme *s = (struct rf_2a4m1_sme *)ctx;

	s->rx_hw_decrypted = rx->crypto_ok;
	rf_2a4m1_sme_rx(s, rx->data, rx->len);
	s->rx_hw_decrypted = false;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_bind_hal(struct rf_2a4m1_sme *s, struct rf_2a4m1_hal *rf_2a4m1_hal)
{
	if (!s || !rf_2a4m1_hal)
		return RF_2A4M1_S8021X_ERR_INVAL;
	struct rf_2a4m1_hal_cfg cfg = { 0 };
	cfg.addr = s->self;
	cfg.opmode = (s->role == RF_2A4M1_SME_ROLE_AP) ? RF_2A4M1_HAL_OPMODE_AP : RF_2A4M1_HAL_OPMODE_STA;
	cfg.rx_cb = rf_2a4m1_sme_hal_rx;
	cfg.rx_ctx = s;
	int rc = rf_2a4m1_hal_start(rf_2a4m1_hal, &cfg);     /* registers sme_hal_rx as the HAL's RX callback */
	if (rc != 0) {
		s->rf_2a4m1_hal = NULL;
		return rc < 0 ? (rf_2a4m1_s8021x_status)rc : RF_2A4M1_S8021X_ERR_STATE;
	}
	s->rf_2a4m1_hal = rf_2a4m1_hal;
	return RF_2A4M1_S8021X_OK;
}

void rf_2a4m1_sme_set_time_ms(struct rf_2a4m1_sme *s, uint64_t now_ms)
{
	if (s)
		s->now_ms = now_ms;
}

void rf_2a4m1_sme_notify_timers(struct rf_2a4m1_sme *s)
{
	if (s && s->timers && s->timers_sync_fn)
		s->timers_sync_fn(s->timers, s->now_ms);
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_connect_start(struct rf_2a4m1_sme *s)
{
	static const rf_2a4m1_mac_addr rf_2a4m1_bcast = {{ 0xff, 0xff, 0xff, 0xff, 0xff, 0xff }};
	if (s->role != RF_2A4M1_SME_ROLE_STA)
		return RF_2A4M1_S8021X_ERR_INVAL;
	/* C1: refuse to ASSOCIATE rather than fail per-draw. Without this the STA probes,
	 * authenticates, associates and only then discovers it cannot make an SNonce —
	 * having already told an AP it is joining. */
	if (!rf_2a4m1_sme_entropy_gate(s))
		return RF_2A4M1_S8021X_ERR_NOENTROPY;
	rf_2a4m1_sme_eapol_restart(s);
	s->mfp_active = false;       /* the old link may still be up; the new one agrees its own */
	rf_2a4m1_sme_ft_drop_roam(s);
	rf_2a4m1_sme_wnm_sta_wipe(s);   /* a new association starts awake */
	s->assoc_resend_fn = NULL;
	s->state = RF_2A4M1_SME_SCANNING;
	/* A BSSID requested through sme_set_peer() gets a DIRECTED probe; with none requested we
	 * scan with the wildcard (broadcast) probe every AP answers. Either way a Beacon from the
	 * BSS is now an equally good way to leave SCANNING (rx_bss_announce). */
	rf_2a4m1_tx_mgmt_to(s, RF_2A4M1_F_PROBE_REQ, rf_2a4m1_mac_is_zero(&s->peer) ? &rf_2a4m1_bcast : &s->peer, NULL, 0);
	rf_2a4m1_sme_notify_timers(s);
	return RF_2A4M1_S8021X_OK;
}

static size_t rf_2a4m1_sme_ap_append_rsnxe(struct rf_2a4m1_sme *s, uint8_t *f, size_t cap, size_t n)
{
	if (!s)
		return n;
	if (s->ap_rsnxe_len && n + 2 + (size_t)s->ap_rsnxe_len <= cap) {
		f[n++] = 244;                        /* RSNXE */
		f[n++] = s->ap_rsnxe_len;
		memcpy(f + n, s->ap_rsnxe, s->ap_rsnxe_len);
		n += s->ap_rsnxe_len;
	}
	/* The AP role's advertised RSNE (EID 48), armed by sme_ap_set_rsne(). It belongs in the
	 * Beacon / Probe-Response -- that is where a hostapd SAE/PSK AP puts it and where the
	 * STA's MFP decision reads it -- and NOT in the (Re)Assoc-Resp, which is the fiction the
	 * suite used to run on (see the (Re)Assoc-Resp MFP gate).
	 */
	if (s->ap_extra_len && n + (size_t)s->ap_extra_len <= cap) {
		memcpy(f + n, s->ap_extra, s->ap_extra_len);
		n += s->ap_extra_len;
	}
	return n;
}

static bool rf_2a4m1_beacon_bip_ok(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len)
{
	if (s->role != RF_2A4M1_SME_ROLE_STA || !s->bigtk.installed)
		return true;
	if (s->state != RF_2A4M1_SME_CONNECTED && s->state != RF_2A4M1_SME_ASSOCED)
		return true;                                    /* nothing to protect yet */
	if (len < RF_2A4M1_BIP_MGMT_HDR_LEN)
		return false;
	if (!rf_2a4m1_bytes_eq(frame + 10, s->peer.a, RF_2A4M1_ETH_ALEN))
		return true;                    /* another BSS's Beacon: the BSSID gate handles it */
	/* The MME trails the frame: EID 76 with 16-octet body (BIP-CMAC-128) or 24-octet body
	 * (BIP-GMAC-128/256, BIP-CMAC-256). Its ABSENCE is its own counter — an unprotected Beacon
	 * from a protected AP is a different event from a protected one whose MIC does not verify. */
	size_t mmie_len;
	uint8_t mmie_body;
	rf_2a4m1_sme_bip_mmie_shape(&s->bigtk, &mmie_len, &mmie_body);
	if (len < RF_2A4M1_BIP_MGMT_HDR_LEN + mmie_len ||
	    frame[len - mmie_len] != RF_2A4M1_BIP_MMIE_EID ||
	    frame[len - mmie_len + 1] != mmie_body) {
		s->bigtk_no_mmie++;
		return false;
	}
	int st = rf_2a4m1_pmf_beacon_verify(&s->bigtk, frame, len);

	if (st == RF_2A4M1_BIP_OK) {
		s->bigtk_ok++;
		s->bigtk_fail_streak = 0;
		return true;
	}
	if (st == RF_2A4M1_BIP_ERR_REPLAY) {
		s->bigtk_replay++;
		return false;
	}
	s->bigtk_fail++;
	s->bigtk_fail_streak++;
	return false;
}

static void rf_2a4m1_rx_bss_announce(struct rf_2a4m1_sme *s, const struct rf_2a4m1_mgmt_hdr *h)
{
	s->bss_ann_total++;                        /* counted BEFORE every gate: "did one arrive at all" */
	if (s->role != RF_2A4M1_SME_ROLE_STA || s->state != RF_2A4M1_SME_SCANNING)
		return;
	if (!rf_2a4m1_mac_is_zero(&s->peer) && !rf_2a4m1_bytes_eq(h->addr3.a, s->peer.a, RF_2A4M1_ETH_ALEN))
		return;                            /* not the BSS we were asked to join */
	s->bss_ann_peer_ok++;                      /* from our target BSSID */
	/* The parser's INPUTS, captured before it runs: the span it is given, and the first
	 * bytes it will read. A short span over a whole buffer and a truncated buffer with an
	 * honest span produce the SAME empty parse, and need different fixes. */
	s->bss_ann_subtype  = h->subtype;
	s->bss_ann_body_len = h->body_len;
	{
		uint16_t n = h->body_len < 16 ? h->body_len : 16;
		uint16_t i;
		for (i = 0; i < 16; i++)
			s->bss_ann_body0[i] = 0;
		for (i = 0; i < n; i++)
			s->bss_ann_body0[i] = h->body[i];
	}
	/* RSNXE = EID 244, len 1, Ext-RSN-Cap with BIT 5 = SAE-H2E -- the same three bytes the
	 * core already ships for its own assoc-req (rsnxe_h2e[] = { 0xf4, 0x01, 0x20 } above) and
	 * what sae_pwe_method_for_peer_ex() reads (rsnxe[0] bit 5). The first cut of this capture
	 * looked for EID 255 + OUI 00-0F-AC + subtype 1 + bit 0 -- a KDE-shaped element, not this
	 * one -- which is why it matched nothing on air (rsnxe=0/0 against an AP that does
	 * advertise H2E). The walked element IDs and the body length are recorded too: "no
	 * RSNXE" and "the body we walked was truncated before it" otherwise print identically,
	 * and that ambiguity is what cost the last two rounds.
	 */
	{
		uint16_t ie = 12;
		s->dbg_ann_ie_count = 0;
		s->dbg_ann_body_len = h->body_len;
		while ((uint16_t)(ie + 2) <= h->body_len) {
			uint8_t eid = h->body[ie], elen = h->body[ie + 1];
			if (s->dbg_ann_ie_count < sizeof s->dbg_ann_ie_ids)
				s->dbg_ann_ie_ids[s->dbg_ann_ie_count++] = eid;
			if (eid == 244 && elen >= 1 && (uint16_t)(ie + 2 + elen) <= h->body_len) {
				uint16_t k = elen > sizeof s->sae_rsnxe ? sizeof s->sae_rsnxe : elen;
				uint16_t j;
				for (j = 0; j < k; j++)
					s->sae_rsnxe[j] = h->body[ie + 2 + j];
				s->sae_rsnxe_len = (uint8_t)k;
				s->dbg_rsnxe_seen = 1;
			}
			/* The announced RSNE, kept WHOLE (id+len+body): it is both the MFP decision's
			 * source (the (Re)Assoc-Resp MFP gate) and the reference the authenticated copy
			 * in M3 is compared against (§12.7.6.4). Keeping only parsed caps was enough
			 * while nothing verified the authenticated copy.
			 */
			if (eid == RF_2A4M1_WLAN_EID_RSN && elen >= 2 &&
			    (uint16_t)(ie + 2 + elen) <= h->body_len) {
				uint16_t k = (uint16_t)(elen + 2);
				if (k > sizeof s->ann_rsne)
					k = sizeof s->ann_rsne;
				memcpy(s->ann_rsne, &h->body[ie], k);
				s->ann_rsne_len = (uint8_t)k;
			}
			if (elen == 0)
				break;   /* malformed tail: stop rather than walk off into the frame */
			ie = (uint16_t)(ie + 2 + elen);
		}
	}
	struct rf_2a4m1_beacon_info bi;
	if (!rf_2a4m1_mgmt_parse_beacon(h->body, h->body_len, &bi))
		return;
	/* What the announce SUPPLIED, recorded before the compare consumes it. */
	s->bss_ann_ssid_len = bi.ssid_len;
	if (bi.ssid_len)
		memcpy(s->bss_ann_ssid, bi.ssid, bi.ssid_len);
	/* An SSID set through sme_set_ssid() is a filter; with none set, adopt the BSS's own SSID so
	 * the (Re)Assoc Request carries the SSID this AP actually advertises (an AP rejects an assoc
	 * whose SSID element does not match its own). */
	if (s->ssid_len) {
		if (bi.ssid_len != s->ssid_len || !rf_2a4m1_bytes_eq(bi.ssid, s->ssid, s->ssid_len))
			return;
	} else if (bi.ssid_len) {
		memcpy(s->ssid, bi.ssid, bi.ssid_len);
		s->ssid_len = bi.ssid_len;
	}
	if (bi.channel)
		s->channel = bi.channel;
	s->peer = h->addr3;                        /* the BSSID (== addr2 on a beacon/probe-resp) */
	/* Pre-negotiate MFP from the Beacon/Probe-Resp RSN (hostapd often only
	 * advertises MFPC there; Assoc-Resp may still carry the full RSNE but
	 * Beacon is the reliable source for optional-PMF APs). */
	if (s->rf_2a4m1_pmf_mode != RF_2A4M1_PMF_MODE_DISABLED && h->body_len > 12)
		(void)rf_2a4m1_pmf_negotiate_ies(s, h->body + 12, (size_t)h->body_len - 12);
	if (s->akm == RF_2A4M1_SME_AKM_SAE) {
		/* C17: an announce (Beacon or Probe-Resp) heard while SCANNING is NOT a trigger
		 * to (re)start Dragonfly. This call ran once per announce -- 84 announces, 28
		 * Commits on air -- and every one of them used to draw a fresh scalar+element, so
		 * the AP was answering a point we no longer held and sae_process_commit() refused
		 * its Commit (fail=2, confirm_rx=0). Retransmission is the timer's job, and it
		 * replays the stored frame; an announce does nothing at all once we are committed.
		 */
		if (s->sae_phase == 0 && !rf_2a4m1_sme_sae_tx_commit(s)) {
			s->dbg_fail_reason = 5;   /* C17: our own Commit could not be transmitted */
			s->state = RF_2A4M1_SME_FAILED;
		}
		return;
	}
	rf_2a4m1_tx_mgmt(s, RF_2A4M1_F_AUTH_REQ);                    /* BSS discovered: open-system authenticate */
}

static void rf_2a4m1_rx_dot11_mgmt(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len, const struct rf_2a4m1_mgmt_hdr *h)
{
	uint8_t type;
	const uint8_t *ies;
	size_t ies_len;
	(void)in; (void)len;

	/* Deauth / Disassoc: BIP group-mgmt drop policy (not the connect ladder). */
	if (h->subtype == RF_2A4M1_PMF_STYPE_DEAUTH || h->subtype == RF_2A4M1_PMF_STYPE_DISASSOC) {
		if (len >= RF_2A4M1_BIP_MGMT_HDR_LEN)
			rf_2a4m1_rx_robust_mgmt(s, in, len);
		return;
	}
	/* Action: real 802.11 Action frames (BA / SA Query). Under MFP individual
	 * Action is SW-CCMP (Protected bit) — decrypt first, then demux by category.
	 * SoftMAC helpers no longer required for the --sme path. */
	if (h->subtype == RF_2A4M1_WLAN_FC_STYPE_ACTION || h->subtype == 14 /* Action No Ack */) {
		const uint8_t *abody = h->body;
		size_t ablen = h->body_len;
		uint8_t plain[256];      /* a BSS Transition Management Request lists its candidates */
		uint8_t view[RF_2A4M1_SME_RX_VIEW_MAX];
		uint8_t cat, act;

		/* The two branches below must be EXHAUSTIVE over (Protected bit, length) under an active
		 * MFP SA. They previously were not: the decrypt branch also required len > 24+8+8 and the
		 * drop branch also required !(FC[1] & 0x40), so a frame that SET the Protected bit and
		 * stayed <= 40 octets matched neither, fell through with `abody` still pointing at the raw
		 * cleartext body, and was demuxed as trusted. Both types demuxed here are inside that
		 * window (SA Query 24+4 = 28, ADDBA 24+9 = 33), and the Protected bit is unauthenticated
		 * attacker-controlled header data — so the frame that claims protection most loudly was
		 * the one that skipped the check. Never derive "this frame is protected" from the bit;
		 * derive it from a successful CCMP decrypt, as the PMF plane does. */
		if (s->mfp_active && s->ptk_installed && (in[1] & 0x40)) {
			int bl = rf_2a4m1_sme_mgmt_unwrap(s, in, len, plain, sizeof plain);

			if (bl < 0)
				return;      /* too short, a bad MIC, or a replay: never cleartext */
			abody = plain;
			ablen = (size_t)bl;
		} else if (s->mfp_active && ablen >= 2 &&
		           rf_2a4m1_pmf_is_robust_mgmt(h->fc, abody, ablen)) {
			/* Robust Action under MFP that the branch above did not decrypt — either the
			 * Protected bit is clear, or it is set with no PTK installed to check it
			 * against. Neither is protected, so the RX policy applies to both. */
			if (!rf_2a4m1_pmf_rx_unprotected_ok(h->fc, abody, ablen, true)) {
				s->mgmt_unprot_dropped++;
				return;
			}
		}
		if (ablen < 2)
			return;
		cat = abody[0];
		act = abody[1];
		type = 0;
		if (cat == WLAN_ACTION_BLOCK_ACK) {
			if (act == WLAN_BA_ACTION_ADDBA_REQ)
				type = RF_2A4M1_F_ADDBA_REQ;
			else if (act == WLAN_BA_ACTION_ADDBA_RSP)
				type = RF_2A4M1_F_ADDBA_RSP;
			else if (act == WLAN_BA_ACTION_DELBA)
				type = RF_2A4M1_F_DELBA;   /* either direction tears an agreement down */
		}
		if (cat == RF_2A4M1_PMF_ACTION_SA_QUERY) {
			if (act == RF_2A4M1_PMF_SA_QUERY_REQUEST)
				type = RF_2A4M1_F_SA_QUERY_REQ;
			else if (act == RF_2A4M1_PMF_SA_QUERY_RESPONSE)
				type = RF_2A4M1_F_SA_QUERY_RESP;
		}
		if (!type) {
			uint32_t sc = 0x10000u | in[22] | (uint32_t)in[23] << 8;

			if (!s->action_rx || s->role != RF_2A4M1_SME_ROLE_STA || s->state != RF_2A4M1_SME_CONNECTED ||
			    !rf_2a4m1_mac_eq(&h->addr1, &s->self) || !rf_2a4m1_mac_eq(&h->addr2, &s->peer))
				return;
			/* The AP repeats a frame whose ACK it missed: hand it up once. */
			if ((in[1] & 0x08) && sc == s->action_rx_sc)
				return;
			s->action_rx_sc = sc;
			s->action_rx(s->action_rx_ctx, in, abody, ablen);
			return;
		}
		if (RF_2A4M1_SME_PFX_LEN + ablen > sizeof view)
			return;
		memset(view, 0, sizeof view);
		view[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(type);
		memcpy(&view[RF_2A4M1_SME_PFX_ADDR], h->addr2.a, RF_2A4M1_ETH_ALEN);
		memcpy(&view[RF_2A4M1_SME_PFX_LEN], abody, ablen);
		rf_2a4m1_sme_demux(s, type, view, RF_2A4M1_SME_PFX_LEN + ablen);
		return;
	}
	switch (h->subtype) {
	case RF_2A4M1_WLAN_FC_STYPE_BEACON:
		/* A protected AP's Beacons authenticate themselves, or they are dropped BEFORE
		 * anything parses them — see beacon_bip_ok(). Written as its own arm rather than a
		 * fall-through into PROBE_RESP so the refusal is one visible return. */
		if (!rf_2a4m1_beacon_bip_ok(s, in, len))
			return;
		rf_2a4m1_rx_bss_announce(s, h);             /* the scan: BSSID gate + SSID learn + leave SCANNING */
		return;
	case RF_2A4M1_WLAN_FC_STYPE_PROBE_RESP:
		rf_2a4m1_rx_bss_announce(s, h);
		return;
	case RF_2A4M1_WLAN_FC_STYPE_PROBE_REQ:
		if (s->role == RF_2A4M1_SME_ROLE_AP)
			rf_2a4m1_tx_mgmt_to(s, RF_2A4M1_F_PROBE_RESP, &h->addr2, NULL, 0);   /* discoverable: answer it */
		return;
	case RF_2A4M1_WLAN_FC_STYPE_AUTH: {
		uint16_t algo = 0, txn = 0, status = 0;
		s->dbg_rx_auth++;
		/* Keep the REFUSED body, not just the refusal: a 6-byte body is well-formed and a
		 * 2-byte one is the FCS-strip hypothesis, and only the bytes tell them apart. */
		s->dbg_rx_auth_blen = h->body_len;
		{
			uint16_t n = h->body_len < 8 ? h->body_len : 8;
			uint16_t i;
			for (i = 0; i < 8; i++)
				s->dbg_rx_auth_body0[i] = 0;
			for (i = 0; i < n; i++)
				s->dbg_rx_auth_body0[i] = h->body[i];
		}
		if (!rf_2a4m1_mgmt_parse_auth(h->body, h->body_len, &algo, &txn, &status)) {
			s->dbg_rx_auth_drop++;
			s->dbg_rx_auth_d_parse++;
			return;
		}
		/* SAE Commit/Confirm ride a dedicated path (not the open-auth ladder). */
		if (algo == RF_2A4M1_WLAN_AUTH_SAE) {
			rf_2a4m1_sme_sae_rx_auth(s, h);
			return;
		}
		if (algo != RF_2A4M1_WLAN_AUTH_OPEN) {
			s->dbg_rx_auth_drop++;
			s->dbg_rx_auth_d_algo++;
			return;
		}
		if (txn == 1) {
			type = RF_2A4M1_F_AUTH_REQ;
		} else if (txn == 2) {
			if (status != RF_2A4M1_WLAN_STATUS_SUCCESS) {
				/* Only the AP we are actually authenticating against may fail us.
				 * SME_FAILED is TERMINAL -- sme_rx() and sme_demux() both return on
				 * it and nothing in the frame path clears it -- so without this gate a
				 * single spoofed Auth-Resp from anyone in radio range permanently
				 * wedges the STA, pre-association and with no crypto required. Mirrors
				 * the peer gate in sme_sae_rx_auth() / rx_bss_announce().
				 *
				 * And only while we are waiting for the answer, and only if it is ours:
				 * the frame is never protected, so honouring it later lets one spoofed
				 * Auth-Resp end a PMF link that refuses a spoofed Deauth. */
				if (s->state == RF_2A4M1_SME_SCANNING && rf_2a4m1_mac_eq(&h->addr1, &s->self) &&
				    !rf_2a4m1_mac_is_zero(&s->peer) && rf_2a4m1_bytes_eq(h->addr2.a, s->peer.a, RF_2A4M1_ETH_ALEN)) {
					s->dbg_fail_reason = 6;   /* C17: the AP refused to authenticate us */
					s->state = RF_2A4M1_SME_FAILED;   /* the AP refused to authenticate us */
				}
				return;
			}
			type = RF_2A4M1_F_AUTH_RESP;
			s->dbg_rx_auth_ok++;
		} else {
			s->dbg_rx_auth_drop++;
			s->dbg_rx_auth_d_txn++;
			return;
		}
		ies = h->body + 6; ies_len = (size_t)h->body_len - 6;
		break;
	}
	case RF_2A4M1_WLAN_FC_STYPE_ASSOC_REQ:
	case RF_2A4M1_WLAN_FC_STYPE_REASSOC_REQ:
		if (h->body_len < 4)               /* Capability + Listen Interval */
			return;
		type = (h->subtype == RF_2A4M1_WLAN_FC_STYPE_ASSOC_REQ) ? RF_2A4M1_F_ASSOC_REQ : RF_2A4M1_F_REASSOC_REQ;
		ies = h->body + 4; ies_len = (size_t)h->body_len - 4;
		break;
	case RF_2A4M1_WLAN_FC_STYPE_ASSOC_RESP:
	case RF_2A4M1_WLAN_FC_STYPE_REASSOC_RESP: {
		uint16_t cap = 0, status = 0, aid = 0;
		if (!rf_2a4m1_mgmt_parse_assoc_resp(h->body, h->body_len, &cap, &status, &aid))
			return;
		if (status != RF_2A4M1_WLAN_STATUS_SUCCESS) {
			/* Same terminal-state reasoning as the Auth-Resp failure above: only the AP
			 * we are actually associating with may drive us into SME_FAILED, and only
			 * as the answer to our own request. */
			bool asked = s->state == RF_2A4M1_SME_AUTHED;
			if (asked && rf_2a4m1_mac_eq(&h->addr1, &s->self) &&
			    !rf_2a4m1_mac_is_zero(&s->peer) && rf_2a4m1_bytes_eq(h->addr2.a, s->peer.a, RF_2A4M1_ETH_ALEN)) {
				s->dbg_fail_reason = 7;   /* C17: the AP refused the association */
				s->state = RF_2A4M1_SME_FAILED;   /* the AP refused the association */
			}
			return;
		}
		if (rf_2a4m1_mac_eq(&h->addr1, &s->self) && rf_2a4m1_sme_src_is_known_peer(s, &h->addr2))
			s->aid = aid;              /* another AP's answer must not renumber us */
		type = (h->subtype == RF_2A4M1_WLAN_FC_STYPE_ASSOC_RESP) ? RF_2A4M1_F_ASSOC_RESP : RF_2A4M1_F_REASSOC_RESP;
		ies = h->body + 6; ies_len = (size_t)h->body_len - 6;
		break;
	}
	default:
		return;                            /* a subtype this state machine does not drive */
	}

	/* Zeroed, not merely bounds-checked: this buffer is handed to the element scanners, which
	 * walk attacker-controlled frames. The length arithmetic below already keeps them inside the
	 * copied span, but a scratch buffer that carries hostile bytes into a parse loop should never
	 * have an undefined tail to reason about at all. */
	uint8_t view[RF_2A4M1_SME_RX_VIEW_MAX] = { 0 };
	if (RF_2A4M1_SME_PFX_LEN + ies_len > sizeof view)
		return;
	view[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(type);
	memcpy(&view[RF_2A4M1_SME_PFX_ADDR], h->addr2.a, RF_2A4M1_ETH_ALEN);   /* src = the transmitter */
	if (ies_len)
		memcpy(&view[RF_2A4M1_SME_PFX_LEN], ies, ies_len);
	rf_2a4m1_sme_demux(s, type, view, RF_2A4M1_SME_PFX_LEN + ies_len);
}

static bool rf_2a4m1_rx_dot11_data(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len)
{
	size_t hdr, body_off;
	const uint8_t *pdu;
	size_t pdu_len;
	uint16_t ki = 0;
	bool qos;

	if (len < RF_2A4M1_DOT11_DATA_HDR_LEN + RF_2A4M1_EAPOL_SNAP_LEN)
		return false;
	if ((in[0] & 0x03) != 0 || ((in[0] >> 2) & 0x03) != 2)   /* Protocol Version 0, Type = Data */
		return false;
	/* Protected bit: 4-way M1..M4 are cleartext EAPOL (M3 MIC is over the PDU, not CCMP). */
	if (in[1] & 0x40)
		return true;
	/* SoftMAC extract_eapol: RA (addr1) must be us (or group). BSSID (addr2 on
	 * FromDS) must match the peer once known. */
	if (!(in[4] & 0x01) && !rf_2a4m1_bytes_eq(in + 4, s->self.a, RF_2A4M1_ETH_ALEN))
		return true;
	if (!rf_2a4m1_mac_is_zero(&s->peer) && !rf_2a4m1_bytes_eq(in + 10, s->peer.a, RF_2A4M1_ETH_ALEN) &&
	    !rf_2a4m1_bytes_eq(in + 16, s->peer.a, RF_2A4M1_ETH_ALEN))
		return true;
	qos = ((in[0] >> 4) & 0x08) != 0;
	hdr = RF_2A4M1_DOT11_DATA_HDR_LEN + (qos ? 2u : 0u);
	if (in[1] & 0x80)
		hdr += 4;                              /* Order / HT Control */
	if (len < hdr + RF_2A4M1_EAPOL_SNAP_LEN)
		return true;
	body_off = hdr;
	if (!rf_2a4m1_bytes_eq(in + body_off, rf_2a4m1_llc_snap_eapol, RF_2A4M1_EAPOL_SNAP_LEN))
		return true;                   /* an 802.11 Data frame, but not EAPOL */
	pdu = in + body_off + RF_2A4M1_EAPOL_SNAP_LEN;
	pdu_len = len - body_off - RF_2A4M1_EAPOL_SNAP_LEN;
	/* Prefer the on-wire EAPOL body-length when sane (excl. 4-octet 802.1X hdr).
	 * This also drops a trailing APP_FCS (4 B) on SoftMAC station RCR without
	 * corrupting host-sim frames that have no FCS trailer. */
	if (pdu_len >= 4) {
		uint16_t eapol_bl = (uint16_t)(((uint16_t)pdu[2] << 8) | pdu[3]);
		uint16_t eapol_total = (uint16_t)(4u + eapol_bl);
		if (eapol_total >= 95 && eapol_total <= pdu_len)
			pdu_len = eapol_total;
	}
	if (!rf_2a4m1_sme_eapol_key_decode(pdu, pdu_len, &ki, NULL, NULL, NULL, 0, NULL))
		return true;                   /* not a well-formed EAPOL-Key PDU */

	bool mic = (ki & RF_2A4M1_SME_KI_MIC) != 0, ack = (ki & RF_2A4M1_SME_KI_ACK) != 0,
	     sec = (ki & RF_2A4M1_SME_KI_SECURE) != 0;
	bool pairwise = (ki & RF_2A4M1_SME_KI_PAIRWISE) != 0;
	uint8_t type;
	/* /S8-3: Key Type bit — Group Key Handshake (including FILS AES-SIV where MIC=0,
	 * SEC=1, ENC=1) must not classify as 4-way M3/M4. */
	if (!pairwise) {
		bool enc = (ki & RF_2A4M1_SME_KI_ENCRYPTED) != 0;
		if ((mic || (sec && enc)) && ack)       type = RF_2A4M1_F_G1;   /* Group message 1 (AP→STA) */
		else if ((mic || (sec && enc)) && !ack) type = RF_2A4M1_F_G2;   /* Group message 2 (STA→AP) */
		else                                    return true;
	} else if (!mic && ack)      type = RF_2A4M1_F_M1;
	else if (mic && !sec) type = RF_2A4M1_F_M2;
	else if (mic && ack)  type = RF_2A4M1_F_M3;
	else if (mic)         type = RF_2A4M1_F_M4;
	else                  return true;     /* no message of the 4-way looks like this */

	uint8_t view[RF_2A4M1_SME_RX_VIEW_MAX] = { 0 };   /* zeroed for the reason above */
	if (RF_2A4M1_SME_PFX_LEN + pdu_len > sizeof view)
		return true;
	view[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(type);
	memcpy(&view[RF_2A4M1_SME_PFX_ADDR], in + 10, RF_2A4M1_ETH_ALEN);      /* addr2 = the transmitter */
	memcpy(&view[RF_2A4M1_SME_PFX_LEN], pdu, pdu_len);
	rf_2a4m1_sme_demux(s, type, view, RF_2A4M1_SME_PFX_LEN + pdu_len);
	return true;
}

static bool rf_2a4m1_sme_type_is_sim_internal(uint8_t type)
{
	switch (type) {
	case RF_2A4M1_F_DATA:
	case RF_2A4M1_F_QOS_DATA:
	case RF_2A4M1_F_REASSOC_RESP:
	case RF_2A4M1_F_FT_AUTH1:
	case RF_2A4M1_F_FT_AUTH2:
	case RF_2A4M1_F_FT_REASSOC_REQ:
	case RF_2A4M1_F_FT_REASSOC_RESP:
	case RF_2A4M1_F_FT_DS_REQ:
	case RF_2A4M1_F_FT_DS_RESP:
	case RF_2A4M1_F_ADDTS_REQ:
	case RF_2A4M1_F_ADDTS_RSP:
	case RF_2A4M1_F_DELTS:
	case RF_2A4M1_F_TWT_SETUP:
	case RF_2A4M1_F_TWT_RESP:
		return true;
	default:
		return false;
	}
}

void rf_2a4m1_sme_rx(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len)
{
	if (len == 0 || s->state == RF_2A4M1_SME_FAILED) {
		if (s->state == RF_2A4M1_SME_FAILED)
			s->dbg_rx_entry_failed++;   /* C17: every later frame is deaf, by design */
		return;
	}
	s->dbg_rx_calls++;
	struct rf_2a4m1_mgmt_hdr h;
	if (len <= 0xffff && rf_2a4m1_mgmt_parse_hdr(in, (uint16_t)len, &h)) {
		s->dbg_rx_mgmt++;
		rf_2a4m1_rx_dot11_mgmt(s, in, len, &h);
		rf_2a4m1_sme_notify_timers(s);
		return;
	}
	if (rf_2a4m1_rx_dot11_data(s, in, len)) {
		rf_2a4m1_sme_notify_timers(s);
		return;
	}
	if (s->rf_2a4m1_hal && !s->rf_2a4m1_hal->caps.is_sim)
		return;                            /* real HAL: never accept PV3 internal frames */
	if (len < RF_2A4M1_SME_PFX_LEN || !RF_2A4M1_SME_INT_IS(in[RF_2A4M1_SME_PFX_TYPE]))
		return;                            /* neither real 802.11 nor one of ours */
	uint8_t int_type = RF_2A4M1_SME_INT_TYPE(in[RF_2A4M1_SME_PFX_TYPE]);
	if (!rf_2a4m1_sme_type_is_sim_internal(int_type))
		return;                            /* real-wire type: must arrive via PV0 + PMF */
	rf_2a4m1_sme_demux(s, int_type, in, len);
	rf_2a4m1_sme_notify_timers(s);
}

static bool rf_2a4m1_sme_type_allows_foreign_src(uint8_t type)
{
	switch (type) {
	case RF_2A4M1_F_PROBE_REQ:                        /* AP: any STA may probe us */
	case RF_2A4M1_F_PROBE_RESP:                       /* STA: a scan hears every AP */
	case RF_2A4M1_F_BEACON:                           /* STA: a scan hears every AP */
	case RF_2A4M1_F_AUTH_REQ:                         /* AP: first contact — the STA is learned HERE */
	case RF_2A4M1_F_FILS_AUTH1:                       /* AP: FILS first contact */
	case RF_2A4M1_F_FT_AUTH1:                         /* AP: a roaming-in STA's first contact */
	case RF_2A4M1_F_REASSOC_REQ:                      /* AP: the SA Query defence EXPECTS a stranger */
		return true;
	default:
		return false;
	}
}

static bool rf_2a4m1_sme_src_is_known_peer(const struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src)
{
	if (rf_2a4m1_mac_eq(src, &s->peer))
		return true;
	if (rf_2a4m1_sme_ft_is_target(s, src))
		return true;
	return false;
}

static void rf_2a4m1_sme_demux(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *in, size_t len)
{
	if (len < RF_2A4M1_SME_PFX_LEN || s->state == RF_2A4M1_SME_FAILED) {
		if (s->state == RF_2A4M1_SME_FAILED)
			s->dbg_demux_failed++;
		else
			s->dbg_demux_short++;
		return;
	}
	if (s->state == RF_2A4M1_SME_CONNECTED && type != RF_2A4M1_F_DATA && type != RF_2A4M1_F_QOS_DATA
	    && type != RF_2A4M1_F_M1 && type != RF_2A4M1_F_G1 && type != RF_2A4M1_F_G2 /* /S8-1: PTK rekey M1 + Group Key HS G1/G2 */
	    && type != RF_2A4M1_F_M3                   /* the rekey's confirming M3 (gated on rekey_pending) */
	    && (type < RF_2A4M1_F_FT_AUTH1 || type > RF_2A4M1_F_FT_DS_RESP)
	    && type != RF_2A4M1_F_ADDBA_REQ && type != RF_2A4M1_F_ADDBA_RSP   /* Block-Ack  */
	    && type != RF_2A4M1_F_DELBA                              /* Block-Ack teardown  */
	    && type != RF_2A4M1_F_ADDTS_REQ && type != RF_2A4M1_F_ADDTS_RSP   /* QoS admission  */
	    && type != RF_2A4M1_F_DELTS
	    /* the spurious-(Re)Assoc SA Query defence : a (Re)Assoc-Req + the SA Query action
	     * frames flow while CONNECTED (the AP defends without tearing the SA down). */
	    && type != RF_2A4M1_F_REASSOC_REQ && type != RF_2A4M1_F_SA_QUERY_REQ
	    && type != RF_2A4M1_F_SA_QUERY_RESP
	   )
		return;                                  
	rf_2a4m1_mac_addr src;
	memcpy(src.a, &in[RF_2A4M1_SME_PFX_ADDR], RF_2A4M1_ETH_ALEN);

	
	if (!rf_2a4m1_mac_is_zero(&s->peer) && !rf_2a4m1_sme_src_is_known_peer(s, &src) &&
	    !rf_2a4m1_sme_type_allows_foreign_src(type)) {
		s->dbg_peer_drop++;             /* C17: the transmitter was neither peer nor first-contact */
		return;                                  /* not our peer, and not a first-contact type */
	}

	/* the EAPOL-Key PDU (if any) begins right after the 7-byte prefix. */
	const uint8_t *pdu = &in[RF_2A4M1_SME_PFX_LEN];
	size_t pdu_len = len - RF_2A4M1_SME_PFX_LEN;
	uint16_t rx_ki = 0, rx_kdl = 0;
	uint64_t rx_replay = 0;
	uint8_t  rx_nonce[RF_2A4M1_SME_NONCE_LEN];
	uint8_t  rx_kd[RF_2A4M1_SME_KDE_MAX];
	bool eapol_ok = false;
	if ((type >= RF_2A4M1_F_M1 && type <= RF_2A4M1_F_M4) || type == RF_2A4M1_F_G1 || type == RF_2A4M1_F_G2)
		eapol_ok = rf_2a4m1_sme_eapol_key_decode(pdu, pdu_len, &rx_ki, &rx_replay, rx_nonce,
		                                rx_kd, sizeof(rx_kd), &rx_kdl);

	if (s->role == RF_2A4M1_SME_ROLE_AP) {
		switch (type) {
		case RF_2A4M1_F_PROBE_REQ:
			rf_2a4m1_tx_mgmt(s, RF_2A4M1_F_PROBE_RESP);        /* AP is discoverable: answer the scan */
			break;
		case RF_2A4M1_F_AUTH_REQ:
			/* First contact is exactly where the STA is LEARNED, so F_AUTH_REQ is in
			 * sme_type_allows_foreign_src by design and the central peer gate cannot cover it.
			 * But the assignment was unconditional, so a stranger's Auth-Req arriving while a
			 * handshake was already underway with a DIFFERENT STA re-pointed `s->peer` at the
			 * stranger and killed the legitimate STA's exchange. A genuine retry comes from the
			 * same MAC; anything else mid-handshake is not first contact. */
			if (!rf_2a4m1_mac_is_zero(&s->peer) && !rf_2a4m1_mac_eq(&src, &s->peer) &&
			    s->state != RF_2A4M1_SME_INIT && s->state != RF_2A4M1_SME_SCANNING) {
				s->auth_req_foreign_drop++;
				break;
			}
			s->peer = src;                       /* learn the STA */
			s->ap_auth_ticks = 0;                /* S8-23: start pre-CONNECTED handshake timer */
			rf_2a4m1_tx_mgmt(s, RF_2A4M1_F_AUTH_RESP);
			s->state = RF_2A4M1_SME_AUTHED;
			break;
		case RF_2A4M1_F_ASSOC_REQ:
			/* QoS negotiation: a WMM Info Element in the assoc-req marks the STA QoS-capable;
			 * answer with our advertised WMM Parameter Set. */
			if (s->qos_advertise) {
				bool wmm = false, edca = false; struct rf_2a4m1_edca_param tmp;
				if (rf_2a4m1_qos_scan_ies(&in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN, &wmm, &tmp, &edca) && wmm)
					s->qos_enabled = true;
			}
			/* MFP negotiation : parse the STA's RSNE Capabilities, decide the MFP state
			 * (mfp_active) — the AP then advertises its own RSNE in the (Re)Assoc-Resp.
			 * §12.6.4: a REQUIRED-vs-not-capable mismatch is a violation — REFUSE (do not tx the
			 * resp / start the 4-way) rather than associate a STA whose mandatory MFP we cannot
			 * honor. */
			if (rf_2a4m1_pmf_negotiate_ies(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN) != RF_2A4M1_PMF_STATUS_SUCCESS) {
				/* This station is refused, not the AP: SME_FAILED would deafen it to all. */
				memset(&s->peer, 0, sizeof s->peer);
				s->state = RF_2A4M1_SME_INIT;
				break;
			}
			
			rf_2a4m1_gencap_scan_ies(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN, /*sta=*/false);
			rf_2a4m1_tx_assoc_resp(s);
			if (rf_2a4m1_bytes_zero(s->pmk, RF_2A4M1_SME_PMK_LEN))
				break;   /* no PMK: see sta_on_m1() */
			/* start the 4-way: generate ANonce, send M1 (ACK, no MIC) */
			if (!rf_2a4m1_sme_gen_material(s, s->anonce, RF_2A4M1_SME_NONCE_LEN, s->nonce_salt))
				break;   /* no entropy -> no ANonce: do not start the 4-way */
			s->replay++;
			s->m3_sent = false;
			s->ap_auth_ticks = 0;                /* S8-23: handshake advanced to 4-way */
			rf_2a4m1_tx_eapol(s, RF_2A4M1_SME_KI_M1, rf_2a4m1_sme_tk_len(s), s->replay,
			         s->anonce, NULL, 0);
			s->state = RF_2A4M1_SME_4WAY;
			break;
		case RF_2A4M1_F_M2:
			if (eapol_ok)
				rf_2a4m1_sme_ap_on_m2(s, pdu, pdu_len, rx_replay, rx_nonce, rx_kd, rx_kdl);
			break;
		case RF_2A4M1_F_M4:
			if (eapol_ok)
				rf_2a4m1_sme_ap_on_m4(s, pdu, pdu_len, rx_replay);
			break;
		case RF_2A4M1_F_G2:
			if (eapol_ok)
				rf_2a4m1_sme_ap_on_g2(s, pdu, pdu_len, rx_ki, rx_replay, rx_kd, rx_kdl);
			break;
		case RF_2A4M1_F_DATA:
			rf_2a4m1_rx_data(s, in, len);                 /* TK-protected data plane */
			break;
		case RF_2A4M1_F_QOS_DATA:
			rf_2a4m1_rx_qos_data(s, in, len);             /* QoS-Data plane (QoS Control + TID/AC) */
			break;
		case RF_2A4M1_F_FT_AUTH1:                         /* FT-over-air: STA→AP Authentication seq 1 */
			rf_2a4m1_ft_ap_on_auth1(s, &src, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			break;
		case RF_2A4M1_F_FT_REASSOC_REQ:                   /* FT Reassociation Req → install keys, no 4-way */
			rf_2a4m1_ft_ap_on_reassoc(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			break;
		case RF_2A4M1_F_FT_DS_REQ:                        /* FT-over-DS: STA→current-AP FT Request Action */
			rf_2a4m1_ft_ap_on_ds_request(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			break;
		case RF_2A4M1_F_ADDBA_REQ:                        /* Block-Ack : STA→AP ADDBA Request */
			rf_2a4m1_ba_on_addba_req(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			break;
		case RF_2A4M1_F_ADDBA_RSP:                        /* Block-Ack : the peer's answer to an ADDBA
		                                          * WE originated. Originating is role-neutral (an
		                                          * AP asks its STA for a downlink agreement), so
		                                          * the response handler must be too. */
			if (s->ba.state == RF_2A4M1_BA_PENDING) {
				s->ba_rx_rsp++;
				if (rf_2a4m1_ba_originator_on_addba_rsp(&s->ba, &in[RF_2A4M1_SME_PFX_LEN],
				                               len - RF_2A4M1_SME_PFX_LEN) == RF_2A4M1_S8021X_OK ||
				    s->ba.state == RF_2A4M1_BA_ESTABLISHED)
					s->ba_ok++;
			}
			break;
		case RF_2A4M1_F_DELBA:                            /* Block-Ack : agreement teardown */
			rf_2a4m1_ba_on_delba(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			break;
		case RF_2A4M1_F_ADDTS_REQ:                        /* QoS admission : STA→AP ADDTS Request */
			rf_2a4m1_addts_ap_on_req(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			break;
		case RF_2A4M1_F_DELTS:                            /* QoS admission : DELTS teardown → free budget */
			rf_2a4m1_addts_on_delts(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			break;
		case RF_2A4M1_F_REASSOC_REQ:                      /* PMF : a spurious (Re)Assoc-Req → status-30 + SA Query */
			rf_2a4m1_pmf_ap_on_spurious_reassoc(s, &src);
			break;
		case RF_2A4M1_F_SA_QUERY_RESP:                    /* PMF : the genuine STA answered → the SA is proven alive */
			if (s->mfp_active &&
			    rf_2a4m1_pmf_sa_query_on_response(&s->sa_query, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN))
				s->sa_query_resolved++;
			break;
		case RF_2A4M1_F_SA_QUERY_REQ:                     /* PMF : an AP that also holds a live SA answers a Request */
			if (s->mfp_active)
				rf_2a4m1_sa_query_sta_respond(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			break;
		default: break;
		}
		return;
	}

	/* STA */
	switch (type) {
	case RF_2A4M1_F_PROBE_RESP:
		if (s->state == RF_2A4M1_SME_SCANNING) {         /* AP discovered: learn it, then authenticate */
			s->peer = src;
			if (s->akm == RF_2A4M1_SME_AKM_SAE) {
				/* A scan announce must NOT (re)start Dragonfly once our Commit is on the
				 * air: the retransmission is the timer's job and replays the stored frame.
				 * Hearing another beacon mid-exchange used to re-enter tx_commit and, with it,
				 * a fresh scalar -- which is what made the AP's Commit unverifiable.
				 */
				if (s->sae_phase == 0 && !rf_2a4m1_sme_sae_tx_commit(s)) {
					s->dbg_fail_reason = 9;   /* C17: Commit TX failed on the discovered BSS */
					s->state = RF_2A4M1_SME_FAILED;
				}
				break;
			}
			rf_2a4m1_tx_mgmt(s, RF_2A4M1_F_AUTH_REQ);
		}
		break;
	case RF_2A4M1_F_AUTH_RESP:
		/* Only the first AUTH_RESP advances the ladder. AP retransmits of
		 * auth-resp must NOT re-fire Assoc-Req (hostapd then logs multiple
		 * "associated" + AP-STA-POSSIBLE-PSK-MISMATCH as 4-way collides with
		 * re-assoc). An unanswered one is sent again by SME_TMR_ASSOC_RETX. */
		/* a WPA3-SAE STA authenticates via SAE (algo 3) frames, NEVER via open-system auth —
		 * but it sits in SME_SCANNING throughout the Dragonfly exchange, so without this gate an
		 * injected open-auth success (spoofed BSSID, no crypto) would fire Assoc-Req + advance to
		 * SME_AUTHED, ABANDONING the in-progress SAE — a pre-association DoS on every WPA3 connect.
		 * OWE uses open-system auth and is unaffected. */
		if (s->akm == RF_2A4M1_SME_AKM_SAE)
			break;
		if (s->state != RF_2A4M1_SME_SCANNING && s->state != RF_2A4M1_SME_INIT)
			break;
		rf_2a4m1_sme_tx_assoc_req(s);
		s->state = RF_2A4M1_SME_AUTHED;
		break;
	case RF_2A4M1_F_ASSOC_RESP:
		/* an Assoc-Resp is only valid after the STA has authenticated AND sent an Assoc-Req —
		 * i.e. in SME_AUTHED. The handler had no state gate, so an injected Assoc-Resp while a SAE
		 * STA is mid-Dragonfly (SME_SCANNING) ran the PMF/OWE parse and advanced to SME_ASSOCED,
		 * abandoning SAE — the second route of the same pre-association DoS (and it ignores stray
		 * retransmits once already ASSOCED). */
		if (s->state != RF_2A4M1_SME_AUTHED) {
			s->dbg_assoc_resp_nostate++;
			break;
		}
		s->dbg_assoc_resp_rx++;
		s->dbg_assoc_resp_ies = (uint16_t)(len - RF_2A4M1_SME_PFX_LEN);
		/* Parse the AP's advertised WMM/EDCA Parameter Set, store it, and push the negotiated
		 * per-AC EDCA down to the radio's lower MAC. */
		{
			bool wmm = false, edca = false;
			if (s->qos_advertise &&
			    rf_2a4m1_qos_scan_ies(&in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN, &wmm, &s->edca, &edca) && edca) {
				s->qos_enabled = true;
				rf_2a4m1_qos_apply_lmac(s);
			}
		}
		/* MFP negotiation : parse the AP's advertised RSNE Capabilities → mfp_active.
		 * §12.6.4: a REQUIRED-vs-not-capable policy mismatch is a violation — REFUSE the
		 * association (do NOT proceed to the 4-way). Without this, a MITM stripping the AP's
		 * advertised MFPC/MFPR downgrades a required-MFP STA to mfp_active=false, after which an
		 * unprotected Deauth can evict it — the exact attack MFP-required prevents.
		 *
		 * C17 (2026-11-02) settled WHICH element this check may read. §9.4.1.10 puts an RSNE
		 * in the (Re)Assoc-Resp only for FT (where it is the (Re)Assoc contract) and for OWE
		 * (whose AP DH parameter rides with it); a hostapd 2.10 SAE/PSK AP sends NONE. Reading
		 * pmf_negotiate(REQUIRED, 0) is a violation -- so the SME refused every real WPA3 AP.
		 * Measured on air: `rx assoc-resp: status=0 aid=0xc001` accepted one line earlier,
		 * dbg_fail_reason=10, then `4-way stages: m1_rx=0`; the suite's synthetic AP, which
		 * does put an RSNE there, passed. For a non-FT AKM the AP's RSN capabilities come from
		 * its Beacon / Probe-Response RSNE, which the announce path already parsed into
		 * s->pmf_peer_caps -- so that is what the decision is taken from when this frame
		 * carries no RSNE.
		 *
		 * What is deliberately NOT relaxed: if we never saw an RSNE from this BSSID at all
		 * (pmf_peer_caps == 0), or the AKM is OWE (its Assoc-Resp RSNE is load-bearing), the
		 * The residual exposure is named, not argued away: a Beacon RSNE is unauthenticated, so
		 * a STA that trusts it is relying on the 4-way's RSNE KDE to catch a downgrade -- the
		 * authenticated place, and one our M1 path does not yet verify (named, not claimed).
		 */
		{
			uint16_t st;

			if (rf_2a4m1_ies_has_eid(&in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN, RF_2A4M1_PMF_EID_RSN)) {
				st = rf_2a4m1_pmf_negotiate_ies(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			} else {
				bool need_resp_rsne = (s->pmf_peer_caps == 0);
				if (s->akm == RF_2A4M1_SME_AKM_OWE)
					need_resp_rsne = true;
				s->dbg_assoc_resp_no_rsne++;
				if (need_resp_rsne) {
					st = rf_2a4m1_pmf_negotiate_ies(s, &in[RF_2A4M1_SME_PFX_LEN],
					                         len - RF_2A4M1_SME_PFX_LEN);
				} else {
					bool active = false;

					st = rf_2a4m1_pmf_negotiate((enum rf_2a4m1_pmf_mode)s->rf_2a4m1_pmf_mode,
					                   s->pmf_peer_caps, &active);
					s->mfp_active = active;
				}
			}
			if (st != RF_2A4M1_PMF_STATUS_SUCCESS) {
				s->dbg_assoc_resp_reject++;
				s->dbg_fail_reason = 10;  /* C17: the MFP gate refused this (Re)Assoc-Resp */
				s->state = RF_2A4M1_SME_FAILED;
				break;
			}
		}
		
		rf_2a4m1_gencap_scan_ies(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN, /*sta=*/true);
		/* OWE: AP DH in Assoc-Resp → ECDH+HKDF PMK before the 4-way (must precede M1). */
		if (s->akm == RF_2A4M1_SME_AKM_OWE) {
			if (!rf_2a4m1_sme_owe_on_assoc_resp(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN)) {
				s->dbg_fail_reason = 11;  /* C17: OWE DH/KDF failed on the Assoc-Resp */
				s->state = RF_2A4M1_SME_FAILED;
				break;
			}
		}
		s->state = RF_2A4M1_SME_ASSOCED;                  /* now wait for M1 */
		/* SoftMAC race: hostapd often TX'd M1 already (stashed while AUTHED). */
		if (s->early_m1_valid) {
			s->early_m1_valid = false;
			rf_2a4m1_sta_on_m1(s, s->early_m1, s->early_m1_len);
		}
		break;
	case RF_2A4M1_F_M1:
		if (eapol_ok)
			rf_2a4m1_sme_sta_on_m1_frame(s, pdu, pdu_len, rx_ki);
		break;
	case RF_2A4M1_F_M3:
		if (eapol_ok)
			rf_2a4m1_sme_sta_on_m3(s, pdu, pdu_len, rx_replay, rx_nonce, rx_kd, rx_kdl);
		break;
	case RF_2A4M1_F_G1:
		if (eapol_ok)
			rf_2a4m1_sme_sta_on_g1(s, pdu, pdu_len, rx_ki, rx_replay, rx_kd, rx_kdl);
		break;
	case RF_2A4M1_F_DATA:
		rf_2a4m1_rx_data(s, in, len);                     /* TK-protected data plane */
		break;
	case RF_2A4M1_F_QOS_DATA:
		rf_2a4m1_rx_qos_data(s, in, len);                 /* QoS-Data plane (QoS Control + TID/AC) */
		break;
	case RF_2A4M1_F_FT_AUTH2:                             /* FT-over-air: AP→STA Authentication seq 2 */
		rf_2a4m1_ft_sta_on_auth2(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
		break;
	case RF_2A4M1_F_FT_REASSOC_RESP:                      /* FT Reassociation Resp → install keys, no 4-way */
		rf_2a4m1_ft_sta_on_reassoc(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
		break;
	case RF_2A4M1_F_FT_DS_RESP:                          /* FT-over-DS: current-AP→STA FT Response Action */
		rf_2a4m1_ft_sta_on_ds_response(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
		break;
	case RF_2A4M1_F_ADDBA_REQ:                            /* Block-Ack : AP→STA DOWNLINK ADDBA Request.
	                                              * A managed STA MUST answer this or the AP cannot
	                                              * aggregate toward it — the whole of . */
		rf_2a4m1_ba_on_addba_req(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
		break;
	case RF_2A4M1_F_DELBA:                                /* Block-Ack : agreement teardown */
		rf_2a4m1_ba_on_delba(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
		break;
	case RF_2A4M1_F_ADDBA_RSP:                            /* Block-Ack : AP→STA ADDBA Response */
		if (s->ba.state == RF_2A4M1_BA_PENDING) {
			s->ba_rx_rsp++;
			if (rf_2a4m1_ba_originator_on_addba_rsp(&s->ba, &in[RF_2A4M1_SME_PFX_LEN],
			                               len - RF_2A4M1_SME_PFX_LEN) == RF_2A4M1_S8021X_OK ||
			    s->ba.state == RF_2A4M1_BA_ESTABLISHED)
				s->ba_ok++;
		}
		break;
	case RF_2A4M1_F_ADDTS_RSP:                            /* QoS admission : AP→STA ADDTS Response */
		rf_2a4m1_addts_sta_on_resp(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
		break;
	case RF_2A4M1_F_DELTS:                                /* QoS admission : AP→STA DELTS teardown */
		rf_2a4m1_addts_on_delts(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
		break;
	case RF_2A4M1_F_SA_QUERY_REQ:                         /* PMF : AP→STA SA Query Request → answer with a Response */
		if (s->mfp_active)
			rf_2a4m1_sa_query_sta_respond(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
		break;
	case RF_2A4M1_F_SA_QUERY_RESP:                        /* PMF: STA-initiated SA Query Response (or AP-side resolve) */
		if (s->mfp_active &&
		    rf_2a4m1_pmf_sa_query_on_response(&s->sa_query, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN)) {
			s->saq_rx_rsp++;
			s->saq_ok++;
		}
		break;
	default: break;
	}
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_data_tx(struct rf_2a4m1_sme *s, const uint8_t *payload, uint16_t len)
{
	if (s->state != RF_2A4M1_SME_CONNECTED)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (len > RF_2A4M1_SME_DATA_MAX)
		return RF_2A4M1_S8021X_ERR_INVAL;
	uint8_t f[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN + RF_2A4M1_SME_DATA_MAX + RF_2A4M1_SME_MIC_LEN];
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(RF_2A4M1_F_DATA);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_put_pn48(&f[RF_2A4M1_SME_PFX_LEN], ++s->data_tx_pn);              /* fresh per-frame 48-bit PN */
	if (len)
		memcpy(&f[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN], payload, len);
	size_t body = RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN + len;
	/* encrypt-then-MAC: the payload is enciphered first, so the MIC below covers CIPHERTEXT. */
	s->crypto->data_crypt(&f[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN], len,
	                      &s->ptk[RF_2A4M1_SME_TK_OFF], &s->self, s->data_tx_pn);
	s->crypto->mic(&f[body], &s->ptk[RF_2A4M1_SME_TK_OFF], f, body);   /* MIC over [pfx][PN][ciphertext] */
	rf_2a4m1_sme_tx_raw(s, f, body + RF_2A4M1_SME_MIC_LEN);
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_data_tx_qos(struct rf_2a4m1_sme *s, const uint8_t *payload, uint16_t len, uint8_t up)
{
	if (s->state != RF_2A4M1_SME_CONNECTED)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (len > RF_2A4M1_SME_DATA_MAX)
		return RF_2A4M1_S8021X_ERR_INVAL;
	if (!s->qos_enabled)
		return rf_2a4m1_sme_data_tx(s, payload, len);      /* peer is not QoS-capable */

	uint8_t f[RF_2A4M1_SME_PFX_LEN + 2 + RF_2A4M1_SME_DATA_PN_LEN + RF_2A4M1_SME_DATA_MAX + RF_2A4M1_SME_MIC_LEN];
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(RF_2A4M1_F_QOS_DATA);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	struct rf_2a4m1_qos_ctrl qc = { .tid = (uint8_t)(up & 0x07), .eosp = false,
	                       .ack_policy = RF_2A4M1_QOS_ACK_NORMAL, .amsdu = false, .hi = 0 };
	rf_2a4m1_qos_ctrl_build(&f[RF_2A4M1_SME_PFX_LEN], 2, &qc);
	rf_2a4m1_put_pn48(&f[RF_2A4M1_SME_PFX_LEN + 2], ++s->data_tx_pn);          /* fresh per-frame 48-bit PN */
	if (len)
		memcpy(&f[RF_2A4M1_SME_PFX_LEN + 2 + RF_2A4M1_SME_DATA_PN_LEN], payload, len);
	size_t body = RF_2A4M1_SME_PFX_LEN + 2 + RF_2A4M1_SME_DATA_PN_LEN + len;
	/* encrypt-then-MAC: the payload is enciphered first, so the MIC below covers CIPHERTEXT. */
	s->crypto->data_crypt(&f[RF_2A4M1_SME_PFX_LEN + 2 + RF_2A4M1_SME_DATA_PN_LEN], len,
	                      &s->ptk[RF_2A4M1_SME_TK_OFF], &s->self, s->data_tx_pn);
	s->crypto->mic(&f[body], &s->ptk[RF_2A4M1_SME_TK_OFF], f, body);   /* MIC over [pfx][qos-ctrl][PN][ct] */
	rf_2a4m1_tx_raw_ac(s, f, body + RF_2A4M1_SME_MIC_LEN, rf_2a4m1_qos_up_to_ac(up), (uint8_t)(up & 0x07));
	return RF_2A4M1_S8021X_OK;
}

static const uint8_t rf_2a4m1_eapol_rsnxe_h2e[3] = { 0xf4, 1, 0x20 };

static bool rf_2a4m1_eapol_bytes_lt(const uint8_t *a, const uint8_t *b, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		if (a[i] < b[i]) return true;
		if (a[i] > b[i]) return false;
	}
	return false;
}

static bool rf_2a4m1_eapol_akm_wpa3(const struct rf_2a4m1_sme *s)
{
	return s->akm == RF_2A4M1_SME_AKM_SAE || s->akm == RF_2A4M1_SME_AKM_OWE;
}

static uint16_t rf_2a4m1_eapol_ki_m2(const struct rf_2a4m1_sme *s)
{
	return rf_2a4m1_eapol_akm_wpa3(s) ? (uint16_t)(RF_2A4M1_SME_KI_VER_AKM | RF_2A4M1_SME_KI_PAIRWISE | RF_2A4M1_SME_KI_MIC)
	                         : (uint16_t)RF_2A4M1_SME_KI_M2;
}

static uint16_t rf_2a4m1_eapol_ki_m4(const struct rf_2a4m1_sme *s)
{
	return rf_2a4m1_eapol_akm_wpa3(s)
		? (uint16_t)(RF_2A4M1_SME_KI_VER_AKM | RF_2A4M1_SME_KI_PAIRWISE | RF_2A4M1_SME_KI_MIC | RF_2A4M1_SME_KI_SECURE)
		: (uint16_t)RF_2A4M1_SME_KI_M4;
}

size_t rf_2a4m1_sme_eapol_key_encode(uint8_t *out, size_t cap, uint16_t key_info,
                            uint16_t key_len, uint64_t replay,
                            const uint8_t nonce[RF_2A4M1_SME_NONCE_LEN],
                            const uint8_t *key_data, uint16_t key_data_len)
{
	size_t total = (size_t)RF_2A4M1_EAPOL_FIXED_LEN + key_data_len;
	if (cap < total)
		return 0;
	memset(out, 0, total);
	out[RF_2A4M1_EO_VERSION] = RF_2A4M1_EAPOL_VERSION;
	out[RF_2A4M1_EO_PKTTYPE] = RF_2A4M1_EAPOL_TYPE_KEY;
	rf_2a4m1_put_be16(&out[RF_2A4M1_EO_BODYLEN], (uint16_t)(RF_2A4M1_EAPOL_BODY_FIXED + key_data_len));
	out[RF_2A4M1_EO_DESCTYPE] = RF_2A4M1_EAPOL_DESC_RSN;
	rf_2a4m1_put_be16(&out[RF_2A4M1_EO_KEYINFO], key_info);
	rf_2a4m1_put_be16(&out[RF_2A4M1_EO_KEYLEN], key_len);
	rf_2a4m1_put_be64(&out[RF_2A4M1_EO_REPLAY], replay);
	if (nonce)
		memcpy(&out[RF_2A4M1_EO_NONCE], nonce, RF_2A4M1_SME_NONCE_LEN);
	rf_2a4m1_put_be16(&out[RF_2A4M1_EO_KEYDATALEN], key_data_len);
	if (key_data_len && key_data)
		memcpy(&out[RF_2A4M1_EO_KEYDATA], key_data, key_data_len);
	return total;
}

bool rf_2a4m1_sme_eapol_key_decode(const uint8_t *in, size_t len, uint16_t *key_info,
                          uint64_t *replay, uint8_t nonce[RF_2A4M1_SME_NONCE_LEN],
                          uint8_t *key_data, uint16_t key_data_cap,
                          uint16_t *key_data_len)
{
	if (len < RF_2A4M1_EAPOL_FIXED_LEN)
		return false;
	if ((in[RF_2A4M1_EO_VERSION] != 1 && in[RF_2A4M1_EO_VERSION] != RF_2A4M1_EAPOL_VERSION) ||
	    in[RF_2A4M1_EO_PKTTYPE] != RF_2A4M1_EAPOL_TYPE_KEY)
		return false;
	if (in[RF_2A4M1_EO_DESCTYPE] != RF_2A4M1_EAPOL_DESC_RSN)
		return false;
	uint16_t kdl = rf_2a4m1_get_be16(&in[RF_2A4M1_EO_KEYDATALEN]);
	if ((size_t)RF_2A4M1_EAPOL_FIXED_LEN + kdl > len)
		return false;
	if (key_info)
		*key_info = rf_2a4m1_get_be16(&in[RF_2A4M1_EO_KEYINFO]);
	if (replay)
		*replay = rf_2a4m1_get_be64(&in[RF_2A4M1_EO_REPLAY]);
	if (nonce)
		memcpy(nonce, &in[RF_2A4M1_EO_NONCE], RF_2A4M1_SME_NONCE_LEN);
	if (key_data) {
		if (kdl > key_data_cap)
			return false;
		if (kdl)
			memcpy(key_data, &in[RF_2A4M1_EO_KEYDATA], kdl);
	}
	if (key_data_len)
		*key_data_len = kdl;
	return true;
}

static void rf_2a4m1_eapol_compute_mic_ptk(struct rf_2a4m1_sme *s, const uint8_t *ptk, uint8_t mic[RF_2A4M1_SME_MIC_LEN],
                                  const uint8_t *pdu, size_t pdu_len)
{
	if (s->akm == RF_2A4M1_SME_AKM_SAE) {
		rf_2a4m1_aes128_cmac(&ptk[RF_2A4M1_SME_KCK_OFF], pdu, pdu_len, mic);
		return;
	}
	if (s->akm == RF_2A4M1_SME_AKM_OWE) {
		uint8_t full[RF_2A4M1_SHA256_DIGEST_LEN];
		rf_2a4m1_hmac_sha256(&ptk[RF_2A4M1_SME_KCK_OFF], RF_2A4M1_SME_KCK_LEN, pdu, pdu_len, full);
		memcpy(mic, full, RF_2A4M1_SME_MIC_LEN);
		return;
	}
	s->crypto->mic(mic, &ptk[RF_2A4M1_SME_KCK_OFF], pdu, pdu_len);
}

static void rf_2a4m1_eapol_set_mic_ptk(struct rf_2a4m1_sme *s, const uint8_t *ptk, uint8_t *pdu, size_t pdu_len)
{
	uint8_t mic[RF_2A4M1_SME_MIC_LEN];
	rf_2a4m1_eapol_compute_mic_ptk(s, ptk, mic, pdu, pdu_len);
	memcpy(&pdu[RF_2A4M1_EO_MIC], mic, RF_2A4M1_SME_MIC_LEN);
}

static bool rf_2a4m1_eapol_mic_ok_ptk(struct rf_2a4m1_sme *s, const uint8_t *ptk, const uint8_t *pdu, size_t pdu_len)
{
	uint8_t tmp[RF_2A4M1_SME_FRAME_MAX];
	uint8_t mic[RF_2A4M1_SME_MIC_LEN];
	if (pdu_len > sizeof(tmp))
		return false;
	if (rf_2a4m1_sme_bytes_zero(&ptk[RF_2A4M1_SME_KCK_OFF], RF_2A4M1_SME_KCK_LEN))
		return false;
	memcpy(tmp, pdu, pdu_len);
	memset(&tmp[RF_2A4M1_EO_MIC], 0, RF_2A4M1_EAPOL_MIC_LEN);
	rf_2a4m1_eapol_compute_mic_ptk(s, ptk, mic, tmp, pdu_len);
	return rf_2a4m1_sme_bytes_eq(mic, &pdu[RF_2A4M1_EO_MIC], RF_2A4M1_SME_MIC_LEN);
}

static bool rf_2a4m1_eapol_mic_ok(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len)
{
	return rf_2a4m1_eapol_mic_ok_ptk(s, s->ptk, pdu, pdu_len);
}

static void rf_2a4m1_sme_derive_ptk_into(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_SME_PTK256_LEN])
{
	memset(out, 0, RF_2A4M1_SME_PTK256_LEN);
	if (s->akm == RF_2A4M1_SME_AKM_SAE || s->akm == RF_2A4M1_SME_AKM_OWE || rf_2a4m1_sme_tk_len(s) == RF_2A4M1_SME_TK256_LEN) {
		uint8_t ctx[2 * RF_2A4M1_ETH_ALEN + 2 * RF_2A4M1_SME_NONCE_LEN];
		const uint8_t *lo = s->self.a, *hi = s->peer.a;
		const uint8_t *nlo = s->anonce, *nhi = s->snonce;
		if (rf_2a4m1_eapol_bytes_lt(s->peer.a, s->self.a, RF_2A4M1_ETH_ALEN)) {
			lo = s->peer.a; hi = s->self.a;
		}
		if (rf_2a4m1_eapol_bytes_lt(s->snonce, s->anonce, RF_2A4M1_SME_NONCE_LEN)) {
			nlo = s->snonce; nhi = s->anonce;
		}
		memcpy(ctx, lo, RF_2A4M1_ETH_ALEN);
		memcpy(ctx + RF_2A4M1_ETH_ALEN, hi, RF_2A4M1_ETH_ALEN);
		memcpy(ctx + 2 * RF_2A4M1_ETH_ALEN, nlo, RF_2A4M1_SME_NONCE_LEN);
		memcpy(ctx + 2 * RF_2A4M1_ETH_ALEN + RF_2A4M1_SME_NONCE_LEN, nhi, RF_2A4M1_SME_NONCE_LEN);
		unsigned bits = (rf_2a4m1_sme_tk_len(s) == RF_2A4M1_SME_TK256_LEN) ? 512u : 384u;
		rf_2a4m1_ieee80211_kdf_length(s->pmk, RF_2A4M1_SME_PMK_LEN, "Pairwise key expansion", 22,
		                     ctx, sizeof ctx, out, bits);
		return;
	}
	s->crypto->kdf(out, s->pmk, s->anonce, s->snonce, &s->self, &s->peer);
}

static void rf_2a4m1_sme_derive_ptk(struct rf_2a4m1_sme *s) { rf_2a4m1_sme_derive_ptk_into(s, s->ptk); }

void rf_2a4m1_sme_rekey_abort(struct rf_2a4m1_sme *s)
{
	rf_2a4m1_crypto_wipe(s->rekey_ptk, sizeof s->rekey_ptk);
	s->rekey_replay = 0;
	s->rekey_pending = false;
	s->group_rekey_pending = false;
	s->group_rekey_replay = 0;
}

void rf_2a4m1_sme_eapol_restart(struct rf_2a4m1_sme *s)
{
	rf_2a4m1_sme_rekey_abort(s);
	s->replay = 0;
}

size_t rf_2a4m1_gtk_kde_build_len(uint8_t *out, size_t cap, const uint8_t *gtk,
                         size_t gtk_len, uint8_t keyid)
{
	if ((gtk_len != RF_2A4M1_SME_GTK_LEN && gtk_len != RF_2A4M1_SME_GTK256_LEN) || cap < 8 + gtk_len)
		return 0;
	out[0] = 0xdd;
	out[1] = (uint8_t)(6 + gtk_len);
	out[2] = 0x00; out[3] = 0x0f; out[4] = 0xac;
	out[5] = 0x01;
	out[6] = (uint8_t)(keyid & 0x03);
	out[7] = 0x00;
	memcpy(&out[8], gtk, gtk_len);
	return 8 + gtk_len;
}

static bool rf_2a4m1_gtk_kde_parse_len(const uint8_t *in, size_t len, uint8_t *gtk, size_t expected_len)
{
	if (expected_len != RF_2A4M1_SME_GTK_LEN && expected_len != RF_2A4M1_SME_GTK256_LEN)
		return false;
	if (len < 8 + expected_len || in[0] != 0xdd || in[1] != (uint8_t)(6 + expected_len))
		return false;
	if (in[2] != 0x00 || in[3] != 0x0f || in[4] != 0xac || in[5] != 0x01)
		return false;
	memcpy(gtk, &in[8], expected_len);
	return true;
}

bool rf_2a4m1_gtk_kde_find_len(const uint8_t *kd, size_t len, uint8_t *gtk,
                      size_t expected_len, uint8_t *keyid)
{
	size_t off = 0;
	while (off + 2 <= len) {
		uint8_t t = kd[off], l = kd[off + 1];
		size_t klen = (size_t)2 + l;
		if (t == 0x00)
			break;
		if (off + klen > len)
			break;
		if (t == 0xdd && rf_2a4m1_gtk_kde_parse_len(kd + off, klen, gtk, expected_len)) {
			*keyid = kd[off + 6] & 0x03;
			return true;
		}
		off += klen;
	}
	return false;
}

static size_t rf_2a4m1_rsn_kde_build(uint8_t *out, size_t cap, const uint8_t *rsne, size_t rsne_len)
{
	size_t body, tot;

	if (!rsne || rsne_len < 2 || rsne[0] != RF_2A4M1_PMF_EID_RSN)
		return 0;
	body = rsne_len - 2;
	tot = (size_t)2 + 3 + 1 + body;
	if (body == 0 || tot > cap || tot > RF_2A4M1_SME_KDE_MAX)
		return 0;
	out[0] = 0xdd;
	out[1] = (uint8_t)(3 + 1 + body);
	out[2] = 0x00; out[3] = 0x0f; out[4] = 0xac;
	out[5] = RF_2A4M1_PMF_EID_RSN;
	memcpy(out + 6, rsne + 2, body);
	return tot;
}

static bool rf_2a4m1_rsn_bytes_equal(const uint8_t *a, const uint8_t *b, size_t n)
{
	for (size_t i = 0; i < n; i++)
		if (a[i] != b[i])
			return false;
	return true;
}

static void rf_2a4m1_rsne_capture(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	size_t n = len < sizeof s->dbg_m3_kde ? len : sizeof s->dbg_m3_kde;
	s->dbg_m3_kde_len = (uint8_t)(len > 255 ? 255 : len);
	for (size_t i = 0; i < n; i++)
		s->dbg_m3_kde[i] = body[i];
}

static bool rf_2a4m1_rsn_kde_find(const uint8_t *kd, size_t len, const uint8_t **body, size_t *blen)
{
	size_t off = 0;
	while (off + 2 <= len) {
		uint8_t t = kd[off], l = kd[off + 1];
		size_t klen = (size_t)2 + l;
		if (t == 0x00)
			break;
		if (off + klen > len)
			break;
		if (t == RF_2A4M1_PMF_EID_RSN) {
			*body = kd + off + 2;
			*blen = l;
			return true;
		}
		if (t == 0xdd && l >= 4 && kd[off + 2] == 0x00 && kd[off + 3] == 0x0f &&
		    kd[off + 4] == 0xac && kd[off + 5] == RF_2A4M1_PMF_EID_RSN) {
			*body = kd + off + 6;
			*blen = (size_t)l - 4;
			return true;
		}
		off += klen;
	}
	return false;
}

static size_t rf_2a4m1_eapol_put_data_hdr(struct rf_2a4m1_sme *s, uint8_t *f, uint16_t seq_ctrl)
{
	bool ap = (s->role == RF_2A4M1_SME_ROLE_AP);
	f[0] = RF_2A4M1_SME_EAPOL_FC0_DATA;
	f[1] = ap ? RF_2A4M1_SME_EAPOL_FC1_FROMDS : RF_2A4M1_SME_EAPOL_FC1_TODS;
	f[2] = 0; f[3] = 0;
	memcpy(f + 4,  s->peer.a, RF_2A4M1_ETH_ALEN);
	memcpy(f + 10, s->self.a, RF_2A4M1_ETH_ALEN);
	memcpy(f + 16, ap ? s->self.a : s->peer.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_put_le16(f + 22, seq_ctrl);
	return RF_2A4M1_SME_EAPOL_DATA_HDR_LEN;
}

static void rf_2a4m1_tx_eapol_ptk_rsc(struct rf_2a4m1_sme *s, const uint8_t *mic_ptk, uint16_t key_info,
                             uint16_t key_len, uint64_t replay, const uint8_t *nonce,
                             uint64_t key_rsc, const uint8_t *key_data, uint16_t key_data_len)
{
	uint8_t f[RF_2A4M1_SME_FRAME_MAX];
	size_t o = rf_2a4m1_eapol_put_data_hdr(s, f, rf_2a4m1_sme_next_seq(s));
	memcpy(f + o, rf_2a4m1_llc_snap_eapol, RF_2A4M1_SME_EAPOL_SNAP_LEN);
	o += RF_2A4M1_SME_EAPOL_SNAP_LEN;
	uint8_t *pdu = &f[o];
	size_t pdu_len = rf_2a4m1_sme_eapol_key_encode(pdu, sizeof(f) - o, key_info,
	                                       key_len, replay, nonce, key_data, key_data_len);
	if (pdu_len == 0)
		return;
	if (key_rsc)
		rf_2a4m1_put_le48(&pdu[RF_2A4M1_EO_RSC], key_rsc & 0x0000ffffffffffffULL);
	if (key_info & RF_2A4M1_SME_KI_MIC)
		rf_2a4m1_eapol_set_mic_ptk(s, mic_ptk, pdu, pdu_len);
	rf_2a4m1_sme_tx_raw(s, f, o + pdu_len);
}

void rf_2a4m1_tx_eapol_ptk(struct rf_2a4m1_sme *s, const uint8_t *mic_ptk, uint16_t key_info,
                  uint16_t key_len, uint64_t replay, const uint8_t *nonce,
                  const uint8_t *key_data, uint16_t key_data_len)
{
	rf_2a4m1_tx_eapol_ptk_rsc(s, mic_ptk, key_info, key_len, replay, nonce, 0, key_data, key_data_len);
}

void rf_2a4m1_tx_eapol(struct rf_2a4m1_sme *s, uint16_t key_info, uint16_t key_len, uint64_t replay,
              const uint8_t *nonce, const uint8_t *key_data, uint16_t key_data_len)
{
	rf_2a4m1_tx_eapol_ptk_rsc(s, s->ptk, key_info, key_len, replay, nonce, 0, key_data, key_data_len);
}

static void rf_2a4m1_tx_eapol_rsc(struct rf_2a4m1_sme *s, uint16_t key_info, uint16_t key_len, uint64_t replay,
                         const uint8_t *nonce, uint64_t key_rsc, const uint8_t *key_data,
                         uint16_t key_data_len)
{
	rf_2a4m1_tx_eapol_ptk_rsc(s, s->ptk, key_info, key_len, replay, nonce, key_rsc, key_data, key_data_len);
}

static void rf_2a4m1_sta_tx_m2(struct rf_2a4m1_sme *s, const uint8_t *m2_ptk, uint64_t replay)
{
	uint8_t m2buf[RF_2A4M1_SME_FRAME_MAX - RF_2A4M1_SME_EAPOL_DATA_HDR_LEN - RF_2A4M1_SME_EAPOL_SNAP_LEN
	              - RF_2A4M1_EAPOL_FIXED_LEN - 32u];
	uint16_t m2kl = 0;

	m2kl = (uint16_t)rf_2a4m1_sme_assoc_rsne_ie(s, m2buf, sizeof m2buf);
	if (!m2kl) {
		uint8_t c = rf_2a4m1_sme_pairwise_cipher(s);
		m2kl = (uint16_t)rf_2a4m1_pmf_rsne_build_suites(m2buf, sizeof m2buf, c, c,
		                                       rf_2a4m1_sme_rsn_akm(s), rf_2a4m1_sme_rsn_caps(s), s->bip_suite);
	}
	if (s->akm == RF_2A4M1_SME_AKM_SAE &&
	    (size_t)m2kl + sizeof rf_2a4m1_eapol_rsnxe_h2e <= sizeof m2buf) {
		memcpy(m2buf + m2kl, rf_2a4m1_eapol_rsnxe_h2e, sizeof rf_2a4m1_eapol_rsnxe_h2e);
		m2kl = (uint16_t)(m2kl + sizeof rf_2a4m1_eapol_rsnxe_h2e);
	}
	if (s->ocv_enabled && s->mfp_active &&
	    (size_t)m2kl + 9u <= sizeof m2buf)
		m2kl = (uint16_t)(m2kl + rf_2a4m1_pmf_oci_kde_build(
			m2buf + m2kl, sizeof m2buf - m2kl, &s->oci_local));
	rf_2a4m1_tx_eapol_ptk(s, m2_ptk, rf_2a4m1_eapol_ki_m2(s), 0, replay, s->snonce,
	             m2kl ? m2buf : NULL, m2kl);
	s->eapol_m2_tx++;
}

void rf_2a4m1_sme_install_mgmt_group_keys(struct rf_2a4m1_sme *s, const uint8_t *kde, size_t kl)
{
	uint8_t rf_2a4m1_key[RF_2A4M1_BIP_IGTK256_LEN];
	size_t key_len = 0;
	uint16_t kid = 4;
	uint64_t ipn = 0;
	enum rf_2a4m1_pmf_bip_suite suite = rf_2a4m1_sme_active_bip_suite(s);

	if (rf_2a4m1_pmf_igtk_kde_find_len(kde, kl, rf_2a4m1_key, sizeof rf_2a4m1_key, &key_len, &kid, &ipn)) {
		enum rf_2a4m1_pmf_bip_suite use = suite;
		if (!s->bip_suite && key_len == RF_2A4M1_BIP_IGTK256_LEN)
			use = RF_2A4M1_PMF_BIP_CMAC256;
		rf_2a4m1_pmf_igtk_install_suite(&s->igtk, use, rf_2a4m1_key, key_len, kid, ipn);
	}
	kid = 6;
	ipn = 0;
	key_len = 0;
	if (rf_2a4m1_pmf_bigtk_kde_find_len(kde, kl, rf_2a4m1_key, sizeof rf_2a4m1_key, &key_len, &kid, &ipn)) {
		enum rf_2a4m1_pmf_bip_suite use = suite;
		if (!s->bip_suite && key_len == RF_2A4M1_BIP_IGTK256_LEN)
			use = RF_2A4M1_PMF_BIP_CMAC256;
		rf_2a4m1_pmf_igtk_install_suite(&s->bigtk, use, rf_2a4m1_key, key_len, kid, ipn);
		s->bigtk_installed++;
	}
	rf_2a4m1_crypto_wipe(rf_2a4m1_key, sizeof rf_2a4m1_key);
}

void rf_2a4m1_sta_on_m1(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len)
{
	uint16_t rx_ki = 0, rx_kdl = 0;
	uint64_t rx_replay = 0;
	uint8_t  rx_nonce[RF_2A4M1_SME_NONCE_LEN];
	uint8_t  rx_kd[RF_2A4M1_SME_KDE_MAX];

	if (rf_2a4m1_sme_bytes_zero(s->pmk, RF_2A4M1_SME_PMK_LEN))
		return;
	if (!rf_2a4m1_sme_eapol_key_decode(pdu, pdu_len, &rx_ki, &rx_replay, rx_nonce,
	                          rx_kd, sizeof rx_kd, &rx_kdl))
		return;
	bool same_anonce = rf_2a4m1_sme_bytes_eq(rx_nonce, s->anonce, RF_2A4M1_SME_NONCE_LEN);

	if (s->role == RF_2A4M1_SME_ROLE_STA && s->state == RF_2A4M1_SME_CONNECTED && s->rekey_pending &&
	    same_anonce && rx_replay > s->replay) {
		rf_2a4m1_sta_tx_m2(s, s->rekey_ptk, rx_replay);
		s->eapol_m1_retx++;
		return;
	}
	if (s->role == RF_2A4M1_SME_ROLE_STA && s->state == RF_2A4M1_SME_4WAY && same_anonce) {
		rf_2a4m1_sta_tx_m2(s, s->ptk, rx_replay);
		s->eapol_m1_retx++;
		return;
	}
	if ((s->state == RF_2A4M1_SME_4WAY || s->state == RF_2A4M1_SME_CONNECTED) && rx_replay <= s->replay) {
		s->eapol_replay_drop++;
		return;
	}
	s->eapol_m1_rx++;
	bool rekey = (s->state == RF_2A4M1_SME_CONNECTED);
	memcpy(s->anonce, rx_nonce, RF_2A4M1_SME_NONCE_LEN);
	if ((s->state == RF_2A4M1_SME_ASSOCED || s->state == RF_2A4M1_SME_CONNECTED) &&
	    !rf_2a4m1_sme_gen_material(s, s->snonce, RF_2A4M1_SME_NONCE_LEN, s->nonce_salt))
		return;
	const uint8_t *m2_ptk;
	if (rekey) {
		rf_2a4m1_sme_derive_ptk_into(s, s->rekey_ptk);
		m2_ptk = s->rekey_ptk;
	} else {
		rf_2a4m1_sme_derive_ptk_into(s, s->ptk);
		m2_ptk = s->ptk;
	}
	rf_2a4m1_sta_tx_m2(s, m2_ptk, rx_replay);
	if (rekey) {
		s->rekey_replay = rx_replay;
		s->rekey_pending = true;
	} else {
		s->state = RF_2A4M1_SME_4WAY;
	}
}

void rf_2a4m1_sme_ap_on_m2(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len,
                  uint64_t rx_replay, const uint8_t rx_nonce[RF_2A4M1_SME_NONCE_LEN],
                  const uint8_t *rx_kd, uint16_t rx_kdl)
{
	if (s->state != RF_2A4M1_SME_4WAY || rx_replay != s->replay)
		return;
	s->ap_auth_ticks = 0;
	memcpy(s->snonce, rx_nonce, RF_2A4M1_SME_NONCE_LEN);
	rf_2a4m1_sme_derive_ptk(s);
	if (!rf_2a4m1_eapol_mic_ok(s, pdu, pdu_len)) { s->bad_mic++; return; }
	if (s->ocv_enabled && s->mfp_active) {
		struct rf_2a4m1_pmf_oci sta_oci;
		if (!rf_2a4m1_pmf_oci_kde_find(rx_kd, rx_kdl, &sta_oci) ||
		    !rf_2a4m1_pmf_ocv_verify(&sta_oci, &s->oci_local)) {
			s->ocv_fail++;
			return;
		}
	}
	size_t tkl = rf_2a4m1_sme_tk_len(s);
	if (!s->gtk_installed || rf_2a4m1_sme_bytes_zero(s->gtk, tkl)) {
		if (!rf_2a4m1_sme_gen_material(s, s->gtk, tkl, s->nonce_salt + 1))
			return;
		s->gtk_keyid = 1;
		s->gtk_tx_pn = 0;
	}
	uint8_t kde[RF_2A4M1_SME_KDE_MAX];
	size_t klen = 0;
	{
		const uint8_t *r = s->ap_m3_rsne;
		size_t rl = s->ap_m3_rsne_len;
		size_t n = rf_2a4m1_rsn_kde_build(kde, sizeof kde - 8, r, rl);
		if (n)
			klen = n;
	}
	klen += rf_2a4m1_gtk_kde_build_len(&kde[klen], sizeof kde - klen, s->gtk, tkl,
	                          s->gtk_keyid ? s->gtk_keyid : 1u);
	if (!s->gtk_keyid)
		s->gtk_keyid = 1;
	if (s->mfp_active) {
		enum rf_2a4m1_pmf_bip_suite suite = rf_2a4m1_sme_active_bip_suite(s);
		size_t blen = rf_2a4m1_sme_bip_key_len(suite);
		uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN];
		if (!rf_2a4m1_sme_gen_material(s, igtk, blen, s->nonce_salt + 3))
			return;
		rf_2a4m1_pmf_igtk_install_suite(&s->igtk, suite, igtk, blen, 4, 0);
		klen += rf_2a4m1_pmf_igtk_kde_build_len(&kde[klen], sizeof kde - klen, igtk, blen, 4, 0);
		rf_2a4m1_crypto_wipe(igtk, sizeof igtk);
		if (s->beacon_prot_enabled) {
			uint8_t bigtk[RF_2A4M1_BIP_IGTK256_LEN];
			if (!rf_2a4m1_sme_gen_material(s, bigtk, blen, s->nonce_salt + 5))
				return;
			rf_2a4m1_pmf_igtk_install_suite(&s->bigtk, suite, bigtk, blen, 6, 0);
			klen += rf_2a4m1_pmf_bigtk_kde_build_len(&kde[klen], sizeof kde - klen, bigtk, blen, 6, 0);
			rf_2a4m1_crypto_wipe(bigtk, sizeof bigtk);
		}
		if (s->ocv_enabled)
			klen += rf_2a4m1_pmf_oci_kde_build(&kde[klen], sizeof kde - klen, &s->oci_local);
		if (s->td_advertise)
			klen += rf_2a4m1_pmf_td_kde_build(&kde[klen], sizeof kde - klen, s->td_advert_bitmap);
		if (klen % 8) {
			kde[klen++] = 0xdd;
			while (klen % 8)
				kde[klen++] = 0x00;
		}
	}
	if (klen % 8) {
		if (klen + 8 > sizeof kde)
			return;
		kde[klen++] = 0xdd;
		while (klen % 8)
			kde[klen++] = 0x00;
	}
	uint8_t wrapped[RF_2A4M1_SME_KDE_MAX];
	size_t wl = s->crypto->key_wrap(wrapped, sizeof wrapped,
	                                &s->ptk[RF_2A4M1_SME_KEK_OFF], kde, klen);
	rf_2a4m1_crypto_wipe(kde, sizeof kde);
	if (wl == 0)
		return;
	s->replay++;
	rf_2a4m1_tx_eapol_rsc(s, RF_2A4M1_SME_KI_M3, rf_2a4m1_sme_tk_len(s), s->replay,
	             s->anonce, s->gtk_tx_pn, wrapped, (uint16_t)wl);
	rf_2a4m1_crypto_wipe(wrapped, sizeof wrapped);
	s->m3_sent = true;
}

void rf_2a4m1_sme_ap_on_m4(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len, uint64_t rx_replay)
{
	if (s->state != RF_2A4M1_SME_4WAY || rx_replay != s->replay)
		return;
	if (!s->m3_sent)
		return;
	if (!rf_2a4m1_eapol_mic_ok(s, pdu, pdu_len)) { s->bad_mic++; return; }
	s->m3_sent = false;
	s->ap_auth_ticks = 0;
	s->ptk_installed = s->gtk_installed = true;
	rf_2a4m1_sme_install_data_key(s);
	s->connected = true;
	s->state = RF_2A4M1_SME_CONNECTED;
	rf_2a4m1_sme_ft_on_connected(s);
}

void rf_2a4m1_sme_ap_on_g2(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len,
                  uint16_t rx_ki, uint64_t rx_replay,
                  const uint8_t *rx_kd, uint16_t rx_kdl)
{
	if (s->state != RF_2A4M1_SME_CONNECTED || !s->group_rekey_pending)
		return;
	if ((rx_ki & RF_2A4M1_SME_KI_PAIRWISE) != 0)
		return;
	if (rx_replay != s->group_rekey_replay)
		return;
	const uint8_t *g2_kd = rx_kd;
	size_t g2_kdl = rx_kdl;
	if (!rf_2a4m1_eapol_mic_ok(s, pdu, pdu_len)) { s->bad_mic++; return; }
	if (s->mfp_active && s->ocv_enabled) {
		struct rf_2a4m1_pmf_oci sta_oci;
		bool have = rf_2a4m1_pmf_oci_kde_find(g2_kd, g2_kdl, &sta_oci);
		if (!have || !rf_2a4m1_pmf_ocv_verify(&sta_oci, &s->oci_local)) {
			if (!have)
				s->ocv_missing++;
			s->ocv_fail++;
			return;
		}
		s->ocv_ok++;
	}
	s->group_rekey_pending = false;
	s->eapol_g2_rx++;
	s->group_rekeys++;
}

void rf_2a4m1_sme_sta_on_m1_frame(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len, uint16_t rx_ki)
{
	if (s->state != RF_2A4M1_SME_ASSOCED && s->state != RF_2A4M1_SME_4WAY && s->state != RF_2A4M1_SME_CONNECTED) {
		if (s->role == RF_2A4M1_SME_ROLE_STA && pdu_len <= sizeof s->early_m1) {
			memcpy(s->early_m1, pdu, pdu_len);
			s->early_m1_len = (uint16_t)pdu_len;
			s->early_m1_valid = true;
			s->eapol_m1_early++;
		}
		return;
	}
	if (!(rx_ki & RF_2A4M1_SME_KI_PAIRWISE))
		return;
	rf_2a4m1_sta_on_m1(s, pdu, pdu_len);
}

void rf_2a4m1_sme_sta_on_m3(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len,
                   uint64_t rx_replay, const uint8_t rx_nonce[RF_2A4M1_SME_NONCE_LEN],
                   const uint8_t *rx_kd, uint16_t rx_kdl)
{
	bool rekey = (s->state == RF_2A4M1_SME_CONNECTED && s->rekey_pending);
	const uint8_t *m3_ptk = rekey ? s->rekey_ptk : s->ptk;

	if (s->role == RF_2A4M1_SME_ROLE_STA && s->state == RF_2A4M1_SME_CONNECTED && !rekey &&
	    rf_2a4m1_sme_bytes_eq(rx_nonce, s->anonce, RF_2A4M1_SME_NONCE_LEN)) {
		if (rx_replay < s->replay)
			return;
		if (!rf_2a4m1_eapol_mic_ok(s, pdu, pdu_len)) { s->bad_mic++; return; }
		s->replay = rx_replay;
		rf_2a4m1_tx_eapol(s, rf_2a4m1_eapol_ki_m4(s), 0, s->replay, NULL, NULL, 0);
		s->eapol_m4_tx++;
		s->eapol_m3_retx++;
		return;
	}
	if (s->state != RF_2A4M1_SME_4WAY && !rekey)
		return;
	if (rx_replay <= s->replay)
		return;
	if (!rf_2a4m1_eapol_mic_ok_ptk(s, m3_ptk, pdu, pdu_len)) {
		s->bad_mic++;
		if (rekey) rf_2a4m1_sme_rekey_abort(s);
		return;
	}
	s->eapol_m3_rx++;
	uint8_t kde[RF_2A4M1_SME_KDE_MAX];
	size_t kl = s->crypto->key_unwrap(kde, sizeof kde, &m3_ptk[RF_2A4M1_SME_KEK_OFF],
	                                  rx_kd, rx_kdl);
	if (kl == 0) { s->bad_mic++; if (rekey) rf_2a4m1_sme_rekey_abort(s); return; }
	size_t tkl = rf_2a4m1_sme_tk_len(s);
	uint8_t gtk[RF_2A4M1_SME_GTK256_LEN], gtk_kid = 0;
	bool gtk_ok = rf_2a4m1_gtk_kde_find_len(kde, kl, gtk, tkl, &gtk_kid);
	bool ocv_reject = false;
	bool rsne_reject = false;
	bool rsne_cmp = s->ann_rsne_len >= 4 && s->ann_rsne_len == (size_t)s->ann_rsne[1] + 2;
	if (rf_2a4m1_sme_ft_is_enabled(s))
		rsne_cmp = false;
	if (rsne_cmp) {
		const uint8_t *m3b = NULL;
		size_t m3bl = 0;
		if (!rf_2a4m1_rsn_kde_find(kde, kl, &m3b, &m3bl)) {
			s->dbg_m3_rsne_absent++;
			s->dbg_m3_kde_len = 0;
			s->dbg_ann_rsne_len = s->ann_rsne_len;
			rf_2a4m1_rsne_capture(s, NULL, 0);
			rsne_reject = s->m3_rsne_required;
		} else if (m3bl != (size_t)s->ann_rsne_len - 2 ||
			   !rf_2a4m1_rsn_bytes_equal(m3b, s->ann_rsne + 2, m3bl)) {
			s->dbg_m3_rsne_mismatch++;
			s->dbg_m3_rsne_mismatch_len = (uint16_t)m3bl;
			s->dbg_ann_rsne_len = s->ann_rsne_len;
			rf_2a4m1_rsne_capture(s, m3b, m3bl);
			rsne_reject = true;
		}
	}
	if (rsne_reject) {
		s->dbg_fail_reason = 12;
		s->state = RF_2A4M1_SME_FAILED;
		if (rekey)
			rf_2a4m1_sme_rekey_abort(s);
		rf_2a4m1_crypto_wipe(kde, sizeof kde);
		rf_2a4m1_crypto_wipe(gtk, sizeof gtk);
		return;
	}
	if (gtk_ok && s->mfp_active) {
		if (s->ocv_enabled) {
			struct rf_2a4m1_pmf_oci ap_oci;
			if (!rf_2a4m1_pmf_oci_kde_find(kde, kl, &ap_oci)) {
				s->ocv_missing++;
				s->ocv_fail++;
				ocv_reject = true;
			} else if (!rf_2a4m1_pmf_ocv_verify(&ap_oci, &s->oci_local)) {
				s->ocv_fail++;
				ocv_reject = true;
			} else {
				s->ocv_ok++;
			}
		}
		if (!ocv_reject)
			rf_2a4m1_sme_install_mgmt_group_keys(s, kde, kl);
		uint8_t tdbm;
		if (rf_2a4m1_pmf_td_kde_find(kde, kl, &tdbm)) {
			s->td_bitmap = tdbm;
			s->td_received = true;
		}
	}
	rf_2a4m1_crypto_wipe(kde, sizeof kde);
	if (!gtk_ok) { rf_2a4m1_crypto_wipe(gtk, sizeof gtk); if (rekey) rf_2a4m1_sme_rekey_abort(s); return; }
	if (ocv_reject) { rf_2a4m1_crypto_wipe(gtk, sizeof gtk); if (rekey) rf_2a4m1_sme_rekey_abort(s); return; }
	if (rekey) {
		rf_2a4m1_crypto_wipe(s->ptk, sizeof s->ptk);
		memcpy(s->ptk, s->rekey_ptk, rf_2a4m1_sme_ptk_len(s));
		rf_2a4m1_crypto_wipe(s->rekey_ptk, sizeof s->rekey_ptk);
		s->rekey_replay = 0;
		s->rekey_pending = false;
	}
	s->replay = rx_replay;
	rf_2a4m1_crypto_wipe(s->gtk, sizeof s->gtk);
	memcpy(s->gtk, gtk, tkl);
	s->gtk_keyid = gtk_kid;
	s->gtk_rsc = rf_2a4m1_get_le48(&pdu[RF_2A4M1_EO_RSC]);
	rf_2a4m1_crypto_wipe(gtk, sizeof gtk);
	s->ptk_installed = s->gtk_installed = true;
	rf_2a4m1_sme_install_data_key(s);
	rf_2a4m1_tx_eapol(s, rf_2a4m1_eapol_ki_m4(s), 0, s->replay, NULL, NULL, 0);
	s->eapol_m4_tx++;
	s->connected = true;
	s->state = RF_2A4M1_SME_CONNECTED;
	rf_2a4m1_sme_ft_on_connected(s);
}

void rf_2a4m1_sme_sta_on_g1(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len,
                   uint16_t rx_ki, uint64_t rx_replay,
                   const uint8_t *rx_kd, uint16_t rx_kdl)
{
	if (s->state != RF_2A4M1_SME_CONNECTED)
		return;
	if ((rx_ki & RF_2A4M1_SME_KI_PAIRWISE) != 0)
		return;
	if (rx_replay <= s->replay)
		return;
	uint8_t gkde[RF_2A4M1_SME_KDE_MAX];
	size_t gkl = 0;
	{
		if (!rf_2a4m1_eapol_mic_ok(s, pdu, pdu_len)) { s->bad_mic++; return; }
		gkl = s->crypto->key_unwrap(gkde, sizeof gkde, &s->ptk[RF_2A4M1_SME_KEK_OFF],
		                            rx_kd, rx_kdl);
		if (gkl == 0) { s->bad_mic++; return; }
	}
	size_t tkl = rf_2a4m1_sme_tk_len(s);
	uint8_t ggtk[RF_2A4M1_SME_GTK256_LEN], ggtk_kid = 0;
	bool gok = rf_2a4m1_gtk_kde_find_len(gkde, gkl, ggtk, tkl, &ggtk_kid);
	uint8_t g2kd[16];
	uint16_t g2kl = 0;
	if (gok && s->mfp_active) {
		if (s->ocv_enabled) {
			struct rf_2a4m1_pmf_oci oci;
			bool have = rf_2a4m1_pmf_oci_kde_find(gkde, gkl, &oci);
			if (!have || !rf_2a4m1_pmf_ocv_verify(&oci, &s->oci_local)) {
				if (!have)
					s->ocv_missing++;
				s->ocv_fail++;
				gok = false;
			} else {
				s->ocv_ok++;
				g2kl = (uint16_t)rf_2a4m1_pmf_oci_kde_build(g2kd, sizeof g2kd, &s->oci_local);
			}
		}
		if (gok)
			rf_2a4m1_sme_install_mgmt_group_keys(s, gkde, gkl);
	}
	rf_2a4m1_crypto_wipe(gkde, sizeof gkde);
	if (!gok) { rf_2a4m1_crypto_wipe(ggtk, sizeof ggtk); return; }
	s->replay = rx_replay;
	rf_2a4m1_crypto_wipe(s->gtk, sizeof s->gtk);
	memcpy(s->gtk, ggtk, tkl);
	s->gtk_keyid = ggtk_kid;
	s->gtk_rsc = rf_2a4m1_get_le48(&pdu[RF_2A4M1_EO_RSC]);
	rf_2a4m1_crypto_wipe(ggtk, sizeof ggtk);
	s->gtk_installed = true;
	{
		uint16_t g2ki = rf_2a4m1_eapol_akm_wpa3(s)
			? (uint16_t)(RF_2A4M1_SME_KI_VER_AKM | RF_2A4M1_SME_KI_MIC | RF_2A4M1_SME_KI_SECURE)
			: (uint16_t)(RF_2A4M1_SME_KI_VER_AES | RF_2A4M1_SME_KI_MIC | RF_2A4M1_SME_KI_SECURE);
		rf_2a4m1_tx_eapol(s, g2ki, 0, s->replay, NULL, g2kl ? g2kd : NULL, g2kl);
	}
	s->eapol_g1_rx++;
	s->eapol_g2_tx++;
}

static bool rf_2a4m1_ft_mac_eq(const rf_2a4m1_mac_addr *a, const rf_2a4m1_mac_addr *b)
{
	return rf_2a4m1_sme_bytes_eq(a->a, b->a, RF_2A4M1_ETH_ALEN);
}

static bool rf_2a4m1_ft_mac_is_zero(const rf_2a4m1_mac_addr *a)
{
	return rf_2a4m1_sme_bytes_zero(a->a, RF_2A4M1_ETH_ALEN);
}

void rf_2a4m1_sme_ft_attach(struct rf_2a4m1_sme *s, struct rf_2a4m1_sme_ft *ft)
{
	if (!s)
		return;
	if (ft)
		memset(ft, 0, sizeof *ft);
	s->ft = ft;
}

bool rf_2a4m1_sme_ft_is_enabled(const struct rf_2a4m1_sme *s)
{
	return s && s->ft && s->ft->enabled;
}

bool rf_2a4m1_sme_ft_is_target(const struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src)
{
	return s && s->ft && src && !rf_2a4m1_ft_mac_is_zero(&s->ft->target) &&
	       rf_2a4m1_ft_mac_eq(src, &s->ft->target);
}

void rf_2a4m1_sme_ft_on_install_tk(struct rf_2a4m1_sme *s, const uint8_t *tk, size_t tkl)
{
	if (!s || !s->ft)
		return;
	if (!s->ft->roam_pending && !rf_2a4m1_sme_bytes_eq(tk, &s->ft->ptk[RF_2A4M1_SME_TK_OFF], tkl)) {
		rf_2a4m1_crypto_wipe(s->ft->ptk, sizeof s->ft->ptk);
		s->ft->reassoc_armed = false;
	}
}

void rf_2a4m1_sme_ft_on_connected(struct rf_2a4m1_sme *s)
{
	if (s && s->ft && s->ft->enabled)
		rf_2a4m1_sme_ft_establish(s);
}

void rf_2a4m1_sme_ft_drop_roam(struct rf_2a4m1_sme *s)
{
	if (!s || !s->ft)
		return;
	rf_2a4m1_crypto_wipe(s->ft->ptk, sizeof s->ft->ptk);
	rf_2a4m1_crypto_wipe(s->ft->ptk_name, sizeof s->ft->ptk_name);
	rf_2a4m1_crypto_wipe(s->ft->snonce, sizeof s->ft->snonce);
	memset(&s->ft->target, 0, sizeof s->ft->target);
	s->ft->reassoc_armed = false;
	s->ft->roam_pending = false;
}

static void rf_2a4m1_ft_fill_fte(struct rf_2a4m1_sme *s, struct rf_2a4m1_ft_fte *f, bool set_anonce, bool set_snonce,
                        const rf_2a4m1_mac_addr *r1kh)
{
	memset(f, 0, sizeof *f);
	f->element_count = 3;                       /* MIC Control: # of protected IEs (RSNE+MDE+FTE) */
	if (set_anonce)
		memcpy(f->anonce, s->ft->anonce, RF_2A4M1_FT_NONCE_LEN);
	if (set_snonce)
		memcpy(f->snonce, s->ft->snonce, RF_2A4M1_FT_NONCE_LEN);
	if (r1kh) { f->r1kh_id = *r1kh; f->has_r1kh = true; }
	if (s->ft->r0kh_len) {
		memcpy(f->r0kh_id, s->ft->r0kh_id, s->ft->r0kh_len);
		f->r0kh_len = s->ft->r0kh_len;
		f->has_r0kh = true;
	}
}

__attribute__((warn_unused_result))
static bool rf_2a4m1_ft_gen_nonce32(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_FT_NONCE_LEN], uint64_t salt)
{
	return rf_2a4m1_sme_gen_material(s, out, RF_2A4M1_FT_NONCE_LEN, salt);
}

static void rf_2a4m1_ft_tx(struct rf_2a4m1_sme *s, uint8_t kind, const uint8_t *payload, size_t plen)
{
	rf_2a4m1_sme_tx_ft_frame(s, kind, payload, plen);
}

static bool rf_2a4m1_ft_locate(const uint8_t *body, size_t len,
                      const uint8_t **rsne, size_t *rsne_len,
                      uint16_t *mdid,
                      const uint8_t **mde, size_t *mde_len,
                      const uint8_t **fte, size_t *fte_len,
                      const uint8_t **trailing, size_t *trailing_len)
{
	uint8_t pol;
	if (rsne)     *rsne = NULL;
	if (rsne_len) *rsne_len = 0;
	if (len >= 2 && body[0] == 48u) {
		size_t rlen = (size_t)2 + body[1];
		if (rlen > len)
			return false;
		if (rsne)     *rsne = body;
		if (rsne_len) *rsne_len = rlen;
		body += rlen;
		len  -= rlen;
	}
	if (len < RF_2A4M1_FT_MDE_LEN || !rf_2a4m1_ft_mde_parse(body, len, mdid, &pol))
		return false;
	const uint8_t *fp = body + RF_2A4M1_FT_MDE_LEN;
	size_t rem = len - RF_2A4M1_FT_MDE_LEN;
	if (rem < 2)
		return false;
	size_t felen = (size_t)2 + fp[1];
	if (felen > rem)
		return false;
	*mde = body; *mde_len = RF_2A4M1_FT_MDE_LEN;
	*fte = fp;   *fte_len = felen;
	*trailing = fp + felen; *trailing_len = rem - felen;
	return true;
}

static size_t rf_2a4m1_ft_build_mde_fte(struct rf_2a4m1_sme *s, uint8_t *buf, size_t cap, bool set_a, bool set_s,
                               const rf_2a4m1_mac_addr *r1kh, size_t *fte_off, size_t *mde_len)
{
	size_t n = rf_2a4m1_ft_mde_build(buf, cap, s->ft->mdid, RF_2A4M1_FT_MDE_CAP_FT_OVER_DS);
	if (n == 0)
		return 0;
	*mde_len = n;
	*fte_off = n;
	struct rf_2a4m1_ft_fte f;
	rf_2a4m1_ft_fill_fte(s, &f, set_a, set_s, r1kh);
	size_t fn = rf_2a4m1_ft_fte_build(&buf[n], cap - n, &f);
	if (fn == 0)
		return 0;
	return n + fn;
}

static size_t rf_2a4m1_ft_build_reassoc_req_extra(struct rf_2a4m1_sme *s, uint8_t *out, size_t cap)
{
	size_t n = 0;
	if (s->ocv_enabled) {
		size_t o = rf_2a4m1_pmf_oci_element_build(&out[n], cap - n, &s->oci_local);
		if (o == 0)
			return n;
		n += o;
	}
	if (s->ft->ric_request_on) {
		size_t r = rf_2a4m1_ric_request_build(&out[n], cap - n, /*rdie_id=*/1, &s->ft->ric_req, 1);
		if (r == 0)
			return n;
		n += r;
	}
	return n;
}

static void rf_2a4m1_ft_tx_auth1(struct rf_2a4m1_sme *s)
{
	uint8_t buf[220];
	size_t fte_off = 0, mde_len = 0;
	size_t n = rf_2a4m1_ft_build_mde_fte(s, buf, sizeof buf, false, true, NULL, &fte_off, &mde_len);
	if (n == 0 || n + RF_2A4M1_FT_KEY_NAME_LEN > sizeof buf)
		return;
	memcpy(&buf[n], s->ft->pmk_r0_name, RF_2A4M1_FT_KEY_NAME_LEN);
	n += RF_2A4M1_FT_KEY_NAME_LEN;
	rf_2a4m1_ft_tx(s, RF_2A4M1_SME_FT_AUTH1, buf, n);
}

static void rf_2a4m1_ft_tx_auth2(struct rf_2a4m1_sme *s)
{
	uint8_t buf[220];
	size_t fte_off = 0, mde_len = 0;
	size_t n = rf_2a4m1_ft_build_mde_fte(s, buf, sizeof buf, true, true, &s->self, &fte_off, &mde_len);
	if (n == 0)
		return;
	rf_2a4m1_ft_tx(s, RF_2A4M1_SME_FT_AUTH2, buf, n);
}

static void rf_2a4m1_ft_tx_reassoc(struct rf_2a4m1_sme *s, uint8_t type, uint8_t seq, const rf_2a4m1_mac_addr *r1kh,
                          const uint8_t *extra, size_t extra_len)
{
	uint8_t buf[448];
	size_t rsne_len = 0, fte_off = 0, mde_len = 0;
	{
		uint8_t c = rf_2a4m1_sme_pairwise_cipher(s);
		rsne_len = rf_2a4m1_pmf_rsne_build_suites(buf, sizeof buf, c, c,
		                                 rf_2a4m1_sme_rsn_akm(s), rf_2a4m1_sme_rsn_caps(s), s->bip_suite);
	}
	size_t mf_len = rf_2a4m1_ft_build_mde_fte(s, &buf[rsne_len], sizeof buf - rsne_len,
	                                 true, true, r1kh, &fte_off, &mde_len);
	if (mf_len == 0)
		return;
	fte_off += rsne_len;
	size_t n = rsne_len + mf_len;
	size_t fte_len = n - fte_off;
	if (n + RF_2A4M1_FT_KEY_NAME_LEN + extra_len > sizeof buf)
		return;
	/* the STA is the S1KH; the AP address is the R1KH (target on the STA, self on the AP). */
	const rf_2a4m1_mac_addr *sta = (s->role == RF_2A4M1_SME_ROLE_STA) ? &s->self : &s->peer;
	uint8_t mic[RF_2A4M1_FT_FTE_MIC_LEN];
	/* the FTE MIC covers RSNE + MDE + FTE(MIC=0) + PMKR1Name + trailing protected elements. */
	if (!rf_2a4m1_ft_fte_mic(&s->ft->ptk[RF_2A4M1_SME_KCK_OFF], sta, r1kh, seq,
	                rsne_len ? buf : NULL, rsne_len,
	                &buf[rsne_len], mde_len,
	                &buf[fte_off], fte_len, s->ft->pmk_r1_name, extra, extra_len, mic))
		return;                          /* refused -> `mic` is unwritten; emit nothing */
	memcpy(&buf[fte_off + 4], mic, RF_2A4M1_FT_FTE_MIC_LEN);   /* FTE MIC field: EID(0)Len(1)Ctl(2,3)MIC(4..) */
	memcpy(&buf[n], s->ft->pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN);
	n += RF_2A4M1_FT_KEY_NAME_LEN;
	if (extra_len) {
		memcpy(&buf[n], extra, extra_len);
		n += extra_len;
	}
	rf_2a4m1_ft_tx(s, type, buf, n);
}

void rf_2a4m1_ft_ap_on_auth1(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src, const uint8_t *body, size_t len)
{
	if (!s || !s->ft || !s->ft->enabled)
		return;
	uint16_t mdid; const uint8_t *mde, *fte, *tr; size_t mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(body, len, NULL, NULL, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft->mdid || trl < RF_2A4M1_FT_KEY_NAME_LEN)
		return;
	if (rf_2a4m1_sme_bytes_zero(s->pmk, RF_2A4M1_SME_PMK_LEN))
		return;   /* no PMK: anybody can derive the hierarchy below it */
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	/* Stage on the stack; commit only after PMKR0Name verifies. */
	uint8_t snonce[RF_2A4M1_FT_NONCE_LEN];
	uint8_t pmk_r0[RF_2A4M1_FT_PMK_R0_LEN], pmk_r0_name[RF_2A4M1_FT_KEY_NAME_LEN];
	uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN], pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN];
	uint8_t anonce[RF_2A4M1_FT_NONCE_LEN], ptk[RF_2A4M1_FT_PTK256_LEN], ptk_name[RF_2A4M1_FT_KEY_NAME_LEN];
	memset(ptk, 0, sizeof ptk);
	size_t plen = rf_2a4m1_sme_ptk_len(s);
	memcpy(snonce, f.snonce, RF_2A4M1_FT_NONCE_LEN);
	uint8_t mdid_le[2] = { (uint8_t)s->ft->mdid, (uint8_t)(s->ft->mdid >> 8) };
	if (!rf_2a4m1_ft_derive_pmk_r0(s->pmk, RF_2A4M1_SME_PMK_LEN, s->ft->ssid, s->ft->ssid_len, mdid_le,
	                      s->ft->r0kh_id, s->ft->r0kh_len, src,
	                      pmk_r0, pmk_r0_name))
		return;
	if (!rf_2a4m1_sme_bytes_eq(pmk_r0_name, tr, RF_2A4M1_FT_KEY_NAME_LEN)) {
		rf_2a4m1_crypto_wipe(pmk_r0, sizeof pmk_r0);
		rf_2a4m1_crypto_wipe(pmk_r0_name, sizeof pmk_r0_name);
		return;                                       /* wrong MD/key — leave s->* untouched */
	}
	if (!rf_2a4m1_ft_derive_pmk_r1(pmk_r0, pmk_r0_name, &s->self, src, pmk_r1, pmk_r1_name)) {
		rf_2a4m1_crypto_wipe(pmk_r0, sizeof pmk_r0);
		rf_2a4m1_crypto_wipe(pmk_r0_name, sizeof pmk_r0_name);
		return;
	}
	if (!rf_2a4m1_ft_gen_nonce32(s, anonce, s->nonce_salt + 10)) {
		rf_2a4m1_crypto_wipe(pmk_r0, sizeof pmk_r0);
		rf_2a4m1_crypto_wipe(pmk_r0_name, sizeof pmk_r0_name);
		rf_2a4m1_crypto_wipe(pmk_r1, sizeof pmk_r1);
		return;   /* no entropy -> no FT ANonce: refuse the roam */
	}
	if (!rf_2a4m1_ft_derive_ptk_len(pmk_r1, pmk_r1_name, snonce, anonce, &s->self, src, ptk, plen, ptk_name)) {
		rf_2a4m1_crypto_wipe(pmk_r0, sizeof pmk_r0);
		rf_2a4m1_crypto_wipe(pmk_r0_name, sizeof pmk_r0_name);
		rf_2a4m1_crypto_wipe(pmk_r1, sizeof pmk_r1);
		return;
	}
	/* Commit: peer + R0/R1 staged keys + nonces. Live ptk is installed only after Reassoc MIC. */
	s->peer = *src;
	memcpy(s->ft->snonce, snonce, RF_2A4M1_FT_NONCE_LEN);
	memcpy(s->ft->anonce, anonce, RF_2A4M1_FT_NONCE_LEN);
	memcpy(s->ft->pmk_r0, pmk_r0, RF_2A4M1_FT_PMK_R0_LEN);
	memcpy(s->ft->pmk_r0_name, pmk_r0_name, RF_2A4M1_FT_KEY_NAME_LEN);
	memcpy(s->ft->pmk_r1, pmk_r1, RF_2A4M1_FT_PMK_R1_LEN);
	memcpy(s->ft->pmk_r1_name, pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN);
	rf_2a4m1_crypto_wipe(s->ft->ptk, sizeof s->ft->ptk);
	memcpy(s->ft->ptk, ptk, plen);
	memcpy(s->ft->ptk_name, ptk_name, RF_2A4M1_FT_KEY_NAME_LEN);
	s->ft->r0_valid = true;
	s->ft->reassoc_armed = true;   /* a real FT Auth-1 staged ft_ptk — reassoc may now install it */
	rf_2a4m1_crypto_wipe(pmk_r0, sizeof pmk_r0);
	rf_2a4m1_crypto_wipe(pmk_r0_name, sizeof pmk_r0_name);
	rf_2a4m1_crypto_wipe(pmk_r1, sizeof pmk_r1);
	rf_2a4m1_crypto_wipe(ptk, sizeof ptk);
	rf_2a4m1_ft_tx_auth2(s);
}

void rf_2a4m1_ft_ap_on_reassoc(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	if (!s || !s->ft || !s->ft->enabled)
		return;
	uint16_t mdid; const uint8_t *rsne, *mde, *fte, *tr; size_t rsnel, mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(body, len, &rsne, &rsnel, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft->mdid || trl < RF_2A4M1_FT_KEY_NAME_LEN)
		return;
	/* a reassoc is only valid after a real FT Auth-1 staged ft_ptk for this transition. Without
	 * this guard a forged reassoc would verify its FTE-MIC against the zero-init ft_ptk (zero KCK) and
	 * install an attacker-known all-zero PTK. The flag cannot be set without passing FT Auth-1. */
	if (!s->ft->reassoc_armed)
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	if (!rf_2a4m1_sme_bytes_eq(tr, s->ft->pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN))
		return;                                       /* wrong PMKR1Name — reject */
	uint8_t mic[RF_2A4M1_FT_FTE_MIC_LEN];
	/* verify over RSNE||MDE||FTE||PMKR1Name||(trailing OCI) — RSNE and trailing OCI are MIC-covered. */
	/* a refusal leaves `mic` unwritten -- treat it as a MIC failure, never compare it */
	if (!rf_2a4m1_ft_fte_mic(&s->ft->ptk[RF_2A4M1_SME_KCK_OFF], &s->peer, &s->self, 5, rsne, rsnel, mde, mdel, fte, ftel,
	                s->ft->pmk_r1_name, tr + RF_2A4M1_FT_KEY_NAME_LEN, trl - RF_2A4M1_FT_KEY_NAME_LEN, mic) ||
	    !rf_2a4m1_sme_bytes_eq(mic, f.mic, RF_2A4M1_FT_FTE_MIC_LEN)) { s->bad_mic++; return; }   /* FTE MIC fail */
	/* S8-2: negotiate PMF from the MIC-verified STA RSNE before committing the roam. */
	bool new_mfp = false;
	{
		uint16_t peer_caps = 0;
		bool gm = false;
		if (rsnel > 0 && !rf_2a4m1_pmf_rsne_parse(rsne, rsnel, &peer_caps, &gm))
			return;                                   /* malformed RSNE — reject */
		if (rf_2a4m1_pmf_negotiate((enum rf_2a4m1_pmf_mode)s->rf_2a4m1_pmf_mode, peer_caps, &new_mfp) != RF_2A4M1_PMF_STATUS_SUCCESS)
			return;                                   /* PMF policy mismatch — reject */
	}
	/* OCV : validate the STA's OCI element (trailing the PMKR1Name) against our channel. */
	if (s->ocv_enabled) {
		struct rf_2a4m1_pmf_oci sta_oci;
		if (!rf_2a4m1_pmf_oci_element_parse(tr + RF_2A4M1_FT_KEY_NAME_LEN, trl - RF_2A4M1_FT_KEY_NAME_LEN, &sta_oci) ||
		    !rf_2a4m1_pmf_ocv_verify(&sta_oci, &s->oci_local)) {
			s->ocv_fail++;
			return;                                   /* channel mismatch — reject the reassoc */
		}
	}
	/* The FTE MIC verified under the staged PTK and OCV (if on) agreed, so the STA has proven it
	 * holds PMK-R1: NOW the roam's key becomes the live one. Everything below — the GTK key-wrap and
	 * the Reassoc-Resp MIC — keys off the live `ptk` from here, and a Reassoc-Req that failed either
	 * check above left the AP's existing association untouched. */
	rf_2a4m1_crypto_wipe(s->ptk, sizeof s->ptk);
	memcpy(s->ptk, s->ft->ptk, rf_2a4m1_sme_ptk_len(s));
	/* ft_tx_reassoc still MICs from the staging buffer, so it stays live until the Resp is sent. */
	/* RIC (resource reservation): if the STA's Reassoc-Req carried a RIC-Request (an RDE, EID 57 —
	 * possibly after the OCI element) in the protected trailing, grant/deny each resource and answer
	 * with a RIC-Response inside the Reassoc-Resp. Scan the trailing-after-name for the RDE. */
	/* The Reassoc-Resp trailing after the PMKR1Name = [RIC-Response (if any)][KEK-wrapped GTK] —
	 * both inside the FTE-MIC scope. Build both directly into respextra to keep the stack frame
	 * below CONFIG_FRAME_WARN=2048 under KASAN. */
	uint8_t respextra[RF_2A4M1_SME_KDE_MAX + 128]; size_t ric_resp_len = 0;
	{
		const uint8_t *region = tr + RF_2A4M1_FT_KEY_NAME_LEN;
		size_t region_len = trl - RF_2A4M1_FT_KEY_NAME_LEN;
		size_t pos = 0;
		while (pos + 2 <= region_len) {
			uint8_t eid = region[pos], elen = region[pos + 1];
			if ((size_t)(2 + elen) > region_len - pos)
				break;
			if (eid == RF_2A4M1_RIC_EID_RDE) {
				struct rf_2a4m1_ric_request rq;
				if (rf_2a4m1_ric_request_parse(&region[pos], region_len - pos, &rq) &&
				    rq.count >= 1 && rq.count <= RF_2A4M1_RIC_MAX_RESOURCES) {
					uint16_t st[RF_2A4M1_RIC_MAX_RESOURCES];
					for (size_t i = 0; i < rq.count && i < RF_2A4M1_RIC_MAX_RESOURCES; i++) {
						st[i] = s->ft->ric_ap_deny ? RF_2A4M1_RIC_STATUS_DENIED : RF_2A4M1_RIC_STATUS_SUCCESS;
						if (s->ft->ric_ap_deny) s->ft->ric_ap_denials++; else s->ft->ric_ap_grants++;
					}
					ric_resp_len = rf_2a4m1_ric_response_build(respextra, 128, rq.rdie_id,
					                                  rq.rf_2a4m1_tspec, st, rq.count);
				}
				break;
			}
			pos += (size_t)2 + elen;
		}
	}

	/* install keys WITHOUT a 4-way: generate + wrap the GTK (+ IGTK/BIGTK under PMF), send the
	 * Reassoc-Resp. A repeated request gets the keys in use: a STA that has finished the roam
	 * ignores a second answer. */
	size_t tkl = rf_2a4m1_sme_tk_len(s);
	bool repeat = s->connected && s->data_key_valid &&
	              rf_2a4m1_sme_bytes_eq(s->installed_tk, &s->ft->ptk[RF_2A4M1_SME_TK_OFF], tkl);
	if (!repeat && !rf_2a4m1_sme_gen_material(s, s->gtk, tkl, s->nonce_salt + 21))
		return;   /* no entropy -> no GTK: refuse rather than ship a derivable one */
	if (!repeat)
		s->gtk_tx_pn = 0;
	uint8_t kde[RF_2A4M1_SME_KDE_MAX];
	size_t kl = rf_2a4m1_gtk_kde_build_len(kde, sizeof kde, s->gtk, tkl, 1);
	s->gtk_keyid = 1;
	s->mfp_active = new_mfp;
	if (new_mfp) {
		enum rf_2a4m1_pmf_bip_suite suite = rf_2a4m1_sme_active_bip_suite(s);
		size_t blen = rf_2a4m1_sme_bip_key_len(suite);
		if (!repeat || !s->igtk.installed) {
			uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN];
			if (!rf_2a4m1_sme_gen_material(s, igtk, blen, s->nonce_salt + 23)) {
				rf_2a4m1_crypto_wipe(kde, sizeof kde);
				return;
			}
			rf_2a4m1_pmf_igtk_install_suite(&s->igtk, suite, igtk, blen, 4, 0);
			rf_2a4m1_crypto_wipe(igtk, sizeof igtk);
		}
		kl += rf_2a4m1_pmf_igtk_kde_build_len(&kde[kl], sizeof kde - kl,
		                             s->igtk.rf_2a4m1_key, s->igtk.key_len, s->igtk.key_id, s->igtk.ipn_tx);
		if (s->beacon_prot_enabled) {
			if (!repeat || !s->bigtk.installed) {
				uint8_t bigtk[RF_2A4M1_BIP_IGTK256_LEN];
				if (!rf_2a4m1_sme_gen_material(s, bigtk, blen, s->nonce_salt + 25)) {
					rf_2a4m1_crypto_wipe(kde, sizeof kde);
					return;
				}
				rf_2a4m1_pmf_igtk_install_suite(&s->bigtk, suite, bigtk, blen, 6, 0);
				rf_2a4m1_crypto_wipe(bigtk, sizeof bigtk);
			}
			kl += rf_2a4m1_pmf_bigtk_kde_build_len(&kde[kl], sizeof kde - kl,
			                              s->bigtk.rf_2a4m1_key, s->bigtk.key_len, s->bigtk.key_id, s->bigtk.ipn_tx);
		}
		if (kl % 8) {
			kde[kl++] = 0xdd;
			while (kl % 8)
				kde[kl++] = 0x00;
		}
	} else {
		rf_2a4m1_pmf_igtk_wipe(&s->igtk);
		rf_2a4m1_pmf_igtk_wipe(&s->bigtk);
	}
	size_t wl = s->crypto->key_wrap(&respextra[ric_resp_len], sizeof respextra - ric_resp_len,
	                                &s->ptk[RF_2A4M1_SME_KEK_OFF], kde, kl);
	rf_2a4m1_crypto_wipe(kde, sizeof kde);
	if (wl == 0) {
		rf_2a4m1_crypto_wipe(respextra, sizeof respextra);
		return;
	}
	rf_2a4m1_ft_tx_reassoc(s, RF_2A4M1_SME_FT_REASSOC_RESP, 6, &s->self, respextra, ric_resp_len + wl);
	rf_2a4m1_crypto_wipe(respextra, sizeof respextra);
	s->ptk_installed = s->gtk_installed = true;
	rf_2a4m1_sme_install_data_key(s);                          /* KRACK: keep RX PN state on a same-TK reinstall */
	s->connected = true;
	s->ft->completed = true;
	s->ft->reassocs++;
	s->state = RF_2A4M1_SME_CONNECTED;
}

void rf_2a4m1_ft_sta_on_auth2(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	if (!s || !s->ft || !s->ft->enabled || !s->ft->r0_valid)
		return;
	if (!s->ft->roam_pending)
		return;                                       /* no roam asked for this answer */
	uint16_t mdid; const uint8_t *mde, *fte, *tr; size_t mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(body, len, NULL, NULL, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft->mdid)
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	if (!rf_2a4m1_sme_bytes_eq(f.snonce, s->ft->snonce, RF_2A4M1_FT_NONCE_LEN))
		return;                                       /* the AP must echo our SNonce */
	memcpy(s->ft->anonce, f.anonce, RF_2A4M1_FT_NONCE_LEN);
	if (!rf_2a4m1_ft_derive_pmk_r1(s->ft->pmk_r0, s->ft->pmk_r0_name, &s->ft->target, &s->self,
	                      s->ft->pmk_r1, s->ft->pmk_r1_name))
		return;
	rf_2a4m1_crypto_wipe(s->ft->ptk, sizeof s->ft->ptk);
	if (!rf_2a4m1_ft_derive_ptk_len(s->ft->pmk_r1, s->ft->pmk_r1_name, s->ft->snonce, s->ft->anonce,
	                       &s->ft->target, &s->self, s->ft->ptk, rf_2a4m1_sme_ptk_len(s), s->ft->ptk_name))
		return;
	s->ft->reassoc_armed = true;   /* a real FT Auth-2 staged ft_ptk — reassoc-resp may install it */
	/* Carry the OCI element (OCV) + a RIC-Request (resource reservation) in the FT Reassoc-Req
	 * — both inside the FTE-MIC scope. */
	uint8_t extra[220];
	size_t extra_len = rf_2a4m1_ft_build_reassoc_req_extra(s, extra, sizeof extra);
	rf_2a4m1_ft_tx_reassoc(s, RF_2A4M1_SME_FT_REASSOC_REQ, 5, &s->ft->target, extra_len ? extra : NULL, extra_len);
}

void rf_2a4m1_ft_sta_on_reassoc(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	if (!s || !s->ft || !s->ft->enabled || !s->ft->r0_valid)
		return;
	uint16_t mdid; const uint8_t *rsne, *mde, *fte, *tr; size_t rsnel, mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(body, len, &rsne, &rsnel, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft->mdid || trl < RF_2A4M1_FT_KEY_NAME_LEN)
		return;
	/* only accept a Reassoc-Resp after a real FT Auth-2 (or FT-over-DS resp) staged ft_ptk —
	 * else a rogue AP's forged resp would MIC-verify against the zero-init ft_ptk and install a
	 * zero PTK on this STA. Cannot be armed without passing the crypto-gated FT Auth. */
	/* ft_roam_pending: once the roam is complete a repeat has nothing to add, and would put its old
	 * GTK back. */
	if (!s->ft->reassoc_armed || !s->ft->roam_pending)
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	uint8_t mic[RF_2A4M1_FT_FTE_MIC_LEN];
	/* verify over RSNE||MDE||FTE||PMKR1Name||(trailing KEK-wrapped GTK[/IGTK/BIGTK]). */
	/* a refusal leaves `mic` unwritten -- treat it as a MIC failure, never compare it */
	if (!rf_2a4m1_ft_fte_mic(&s->ft->ptk[RF_2A4M1_SME_KCK_OFF], &s->self, &s->ft->target, 6, rsne, rsnel, mde, mdel, fte, ftel,
	                s->ft->pmk_r1_name, tr + RF_2A4M1_FT_KEY_NAME_LEN, trl - RF_2A4M1_FT_KEY_NAME_LEN, mic) ||
	    !rf_2a4m1_sme_bytes_eq(mic, f.mic, RF_2A4M1_FT_FTE_MIC_LEN)) { s->bad_mic++; return; }
	/* S8-2: negotiate PMF against the target AP's MIC-verified RSNE before committing the roam. */
	bool new_mfp = false;
	{
		uint16_t ap_caps = 0;
		bool gm = false;
		if (rsnel > 0 && !rf_2a4m1_pmf_rsne_parse(rsne, rsnel, &ap_caps, &gm))
			return;                                   /* malformed RSNE — reject */
		if (rf_2a4m1_pmf_negotiate((enum rf_2a4m1_pmf_mode)s->rf_2a4m1_pmf_mode, ap_caps, &new_mfp) != RF_2A4M1_PMF_STATUS_SUCCESS)
			return;                                   /* PMF policy mismatch — keep old link */
	}
	/* the trailing after the PMKR1Name = [RIC-Response (iff we sent a RIC-Request)][KEK-wrapped GTK].
	 * Consume the RIC-Response first (it is self-delimiting), then the wrapped GTK is the rest. */
	const uint8_t *region = tr + RF_2A4M1_FT_KEY_NAME_LEN;
	size_t region_len = trl - RF_2A4M1_FT_KEY_NAME_LEN;
	size_t ric_consumed = 0;
	if (s->ft->ric_request_on) {
		struct rf_2a4m1_ric_response rr;
		if (rf_2a4m1_ric_response_parse(region, region_len, &rr, &ric_consumed) && rr.count >= 1) {
			s->ft->ric_resp_received = true;
			s->ft->ric_status  = rr.status[0];
			s->ft->ric_granted = rr.granted[0];
			if (rr.granted[0])
				s->ft->ric_granted_tspec = rr.rf_2a4m1_tspec[0];
		} else {
			ric_consumed = 0;
		}
	}
	const uint8_t *wrapped = region + ric_consumed;
	size_t wlen = region_len - ric_consumed;
	uint8_t kde[RF_2A4M1_SME_KDE_MAX];
	size_t kl = s->crypto->key_unwrap(kde, sizeof kde, &s->ft->ptk[RF_2A4M1_SME_KEK_OFF], wrapped, wlen);
	if (kl == 0) { s->bad_mic++; return; }
	size_t tkl = rf_2a4m1_sme_tk_len(s);
	uint8_t gtk[RF_2A4M1_SME_GTK256_LEN];
	uint8_t gtk_kid = 0;
	bool gtk_ok = rf_2a4m1_gtk_kde_find_len(kde, kl, gtk, tkl, &gtk_kid);
	if (!gtk_ok) { rf_2a4m1_crypto_wipe(kde, sizeof kde); rf_2a4m1_crypto_wipe(gtk, sizeof gtk); return; }
	if (new_mfp) {
		uint8_t igtk_chk[RF_2A4M1_BIP_IGTK256_LEN];
		size_t igtk_len = 0;
		uint16_t igtk_kid = 0;
		uint64_t igtk_ipn = 0;
		bool have_igtk = rf_2a4m1_pmf_igtk_kde_find_len(kde, kl, igtk_chk, sizeof igtk_chk,
		                                       &igtk_len, &igtk_kid, &igtk_ipn);
		rf_2a4m1_crypto_wipe(igtk_chk, sizeof igtk_chk);
		if (!have_igtk) {
			rf_2a4m1_crypto_wipe(kde, sizeof kde);
			rf_2a4m1_crypto_wipe(gtk, sizeof gtk);
			return;                               /* target promised PMF but omitted IGTK */
		}
	}
	s->mfp_active = new_mfp;
	if (new_mfp) {
		/* Switching AP: wipe the old AP's IGTK/BIGTK replay counters before installing target's. */
		if (!rf_2a4m1_ft_mac_eq(&s->peer, &s->ft->target)) {
			rf_2a4m1_pmf_igtk_wipe(&s->igtk);
			rf_2a4m1_pmf_igtk_wipe(&s->bigtk);
		}
		rf_2a4m1_sme_install_mgmt_group_keys(s, kde, kl);
	} else {
		/* S8-2: roaming off a PMF link to a non-PMF target clears old AP's IGTK/BIGTK. */
		rf_2a4m1_pmf_igtk_wipe(&s->igtk);
		rf_2a4m1_pmf_igtk_wipe(&s->bigtk);
	}
	rf_2a4m1_crypto_wipe(kde, sizeof kde);
	rf_2a4m1_crypto_wipe(s->gtk, sizeof s->gtk);
	memcpy(s->gtk, gtk, tkl);
	s->gtk_keyid = gtk_kid;
	s->gtk_rsc = 0;                                  /* this response carries no Key RSC */
	rf_2a4m1_crypto_wipe(gtk, sizeof gtk);
	rf_2a4m1_sme_wnm_sta_wipe(s);                 /* the old AP's sleep does not follow us */
	/* the FTE MIC above verified under the staged PTK, so the target has proven it holds PMK-R1:
	 * NOW the roam's key becomes the live one. Before this point a failed or forged roam left the
	 * current association's TK untouched. */
	rf_2a4m1_crypto_wipe(s->ptk, sizeof s->ptk);
	memcpy(s->ptk, s->ft->ptk, rf_2a4m1_sme_ptk_len(s));
	rf_2a4m1_sme_eapol_restart(s);
	/* ft_ptk is not wiped HERE: it holds the value now live in `ptk` anyway. The next key that is
	 * not this one wipes it (sme_install_data_key), and so do a new roam, a new connection and the
	 * two teardown sites (sme_ft_drop_roam), always together with `ft_reassoc_armed`. */
	s->ft->roam_pending = false;
	s->peer = s->ft->target;                           /* switch to the new AP */
	s->ptk_installed = s->gtk_installed = true;
	rf_2a4m1_sme_install_data_key(s);                          /* KRACK: keep RX PN state on a same-TK reinstall */
	s->connected = true;
	s->ft->completed = true;
	s->ft->reassocs++;
	s->state = RF_2A4M1_SME_CONNECTED;
}

static size_t rf_2a4m1_ft_ds_target_process(struct rf_2a4m1_sme *t, const rf_2a4m1_mac_addr *sta, const rf_2a4m1_mac_addr *target,
                                   const uint8_t snonce[RF_2A4M1_FT_NONCE_LEN],
                                   const uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN],
                                   const uint8_t pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN],
                                   uint8_t *resp_out, size_t resp_cap)
{
	if (!t || !t->ft || !t->ft->enabled || !rf_2a4m1_sme_bytes_eq(target->a, t->self.a, RF_2A4M1_ETH_ALEN))
		return 0;                                     /* the request must target THIS AP */
	t->peer = *sta;                                       /* learn the STA (S1KH) */
	memcpy(t->ft->snonce, snonce, RF_2A4M1_FT_NONCE_LEN);
	memcpy(t->ft->pmk_r1, pmk_r1, RF_2A4M1_FT_PMK_R1_LEN);          /* PMK-R1 PUSHED over the DS — not rederived */
	memcpy(t->ft->pmk_r1_name, pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN);
	if (!rf_2a4m1_ft_gen_nonce32(t, t->ft->anonce, t->nonce_salt + 12))
		return 0;   /* no entropy -> no FT ANonce */
	rf_2a4m1_crypto_wipe(t->ft->ptk, sizeof t->ft->ptk);
	if (!rf_2a4m1_ft_derive_ptk_len(t->ft->pmk_r1, t->ft->pmk_r1_name, t->ft->snonce, t->ft->anonce,
	                       &t->self, &t->peer, t->ft->ptk, rf_2a4m1_sme_ptk_len(t), t->ft->ptk_name))
		return 0;
	t->ft->reassoc_armed = true;   /* target AP staged ft_ptk over DS — its reassoc handler may install it */
	/* build the FT Response: MDE + FTE(ANonce, SNonce, R1KH=self, R0KH) + PMKR1Name. */
	uint8_t elems[220];
	size_t fte_off = 0, mde_len = 0;
	size_t n = rf_2a4m1_ft_build_mde_fte(t, elems, sizeof elems, true, true, &t->self, &fte_off, &mde_len);
	if (n == 0 || n + RF_2A4M1_FT_KEY_NAME_LEN > sizeof elems)
		return 0;
	memcpy(&elems[n], t->ft->pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN);
	n += RF_2A4M1_FT_KEY_NAME_LEN;
	return rf_2a4m1_ft_action_resp_build(resp_out, resp_cap, sta, &t->self, /*status=*/0, elems, n);
}

void rf_2a4m1_ft_ap_on_ds_request(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	if (!s || !s->ft || !s->ft->enabled)
		return;
	struct rf_2a4m1_ft_action_req req;
	if (!rf_2a4m1_ft_action_req_parse(body, len, &req))
		return;
	uint16_t mdid; const uint8_t *mde, *fte, *tr; size_t mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(req.elems, req.elems_len, NULL, NULL, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft->mdid || trl < RF_2A4M1_FT_KEY_NAME_LEN || !s->ft->r0_valid || !s->ft->ds_target)
		return;
	/* Body STA-Address must be the associated peer (S1KH); refuse free-form S1KH. */
	if (rf_2a4m1_ft_mac_is_zero(&s->peer) || !rf_2a4m1_ft_mac_eq(&req.sta_addr, &s->peer))
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	if (!rf_2a4m1_sme_bytes_eq(tr, s->ft->pmk_r0_name, RF_2A4M1_FT_KEY_NAME_LEN))
		return;                                       /* wrong PMKR0Name (wrong MD/key) — do not relay */
	/* R0KH derives PMK-R1 for the target R1KH-ID (= req.target_addr) + S1KH (= peer). */
	uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN], pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN];
	if (!rf_2a4m1_ft_derive_pmk_r1(s->ft->pmk_r0, s->ft->pmk_r0_name, &req.target_addr, &s->peer,
	                      pmk_r1, pmk_r1_name)) {
		rf_2a4m1_crypto_wipe(pmk_r1, sizeof pmk_r1);
		return;
	}
	uint8_t resp[260];
	size_t rlen = rf_2a4m1_ft_ds_target_process(s->ft->ds_target, &s->peer, &req.target_addr, f.snonce,
	                                   pmk_r1, pmk_r1_name, resp, sizeof resp);
	rf_2a4m1_crypto_wipe(pmk_r1, sizeof pmk_r1);
	if (rlen == 0)
		return;
	rf_2a4m1_ft_tx(s, RF_2A4M1_SME_FT_DS_RESP, resp, rlen);               /* forward the FT Response to the STA over the air */
}

static void rf_2a4m1_ft_tx_ds_request(struct rf_2a4m1_sme *s)
{
	uint8_t elems[220];
	size_t fte_off = 0, mde_len = 0;
	size_t n = rf_2a4m1_ft_build_mde_fte(s, elems, sizeof elems, false, true, NULL, &fte_off, &mde_len);
	if (n == 0 || n + RF_2A4M1_FT_KEY_NAME_LEN > sizeof elems)
		return;
	memcpy(&elems[n], s->ft->pmk_r0_name, RF_2A4M1_FT_KEY_NAME_LEN);
	n += RF_2A4M1_FT_KEY_NAME_LEN;
	uint8_t body_buf[280];
	size_t body = rf_2a4m1_ft_action_req_build(body_buf, sizeof body_buf,
	                                  &s->self, &s->ft->target, elems, n);
	if (body == 0)
		return;
	rf_2a4m1_ft_tx(s, RF_2A4M1_SME_FT_DS_REQ, body_buf, body);              /* to the current AP (peer) over the air */
}

void rf_2a4m1_ft_sta_on_ds_response(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	if (!s || !s->ft || !s->ft->enabled || !s->ft->r0_valid)
		return;
	if (!s->ft->roam_pending)
		return;                                       /* no roam asked for this answer */
	struct rf_2a4m1_ft_action_resp resp;
	if (!rf_2a4m1_ft_action_resp_parse(body, len, &resp) || resp.status != 0)
		return;
	uint16_t mdid; const uint8_t *mde, *fte, *tr; size_t mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(resp.elems, resp.elems_len, NULL, NULL, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft->mdid)
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	if (!rf_2a4m1_sme_bytes_eq(f.snonce, s->ft->snonce, RF_2A4M1_FT_NONCE_LEN))
		return;                                       /* the target must echo our SNonce */
	memcpy(s->ft->anonce, f.anonce, RF_2A4M1_FT_NONCE_LEN);
	if (!rf_2a4m1_ft_derive_pmk_r1(s->ft->pmk_r0, s->ft->pmk_r0_name, &s->ft->target, &s->self,
	                      s->ft->pmk_r1, s->ft->pmk_r1_name))
		return;
	rf_2a4m1_crypto_wipe(s->ft->ptk, sizeof s->ft->ptk);
	if (!rf_2a4m1_ft_derive_ptk_len(s->ft->pmk_r1, s->ft->pmk_r1_name, s->ft->snonce, s->ft->anonce,
	                       &s->ft->target, &s->self, s->ft->ptk, rf_2a4m1_sme_ptk_len(s), s->ft->ptk_name))
		return;
	s->ft->reassoc_armed = true;   /* FT-over-DS staged ft_ptk — the target's reassoc-resp may install it */
	/* reuse the over-air FT Reassociation at the target (OCI + RIC ride the same extra). */
	uint8_t extra[220];
	size_t extra_len = rf_2a4m1_ft_build_reassoc_req_extra(s, extra, sizeof extra);
	rf_2a4m1_ft_tx_reassoc(s, RF_2A4M1_SME_FT_REASSOC_REQ, 5, &s->ft->target, extra_len ? extra : NULL, extra_len);
}

void rf_2a4m1_sme_set_ft(struct rf_2a4m1_sme *s, uint16_t mdid, const uint8_t *ssid, size_t ssid_len,
                const uint8_t *r0kh_id, size_t r0kh_len)
{
	if (!s || !s->ft)
		return;
	s->ft->enabled = true;
	s->ft->mdid = mdid;
	if (ssid_len > sizeof s->ft->ssid) ssid_len = sizeof s->ft->ssid;
	if (ssid && ssid_len) memcpy(s->ft->ssid, ssid, ssid_len);
	s->ft->ssid_len = (uint8_t)ssid_len;
	if (r0kh_len > sizeof s->ft->r0kh_id) r0kh_len = sizeof s->ft->r0kh_id;
	if (r0kh_id && r0kh_len) memcpy(s->ft->r0kh_id, r0kh_id, r0kh_len);
	s->ft->r0kh_len = (uint8_t)r0kh_len;
}

void rf_2a4m1_sme_ft_establish(struct rf_2a4m1_sme *s)
{
	if (!s || !s->ft || !s->ft->enabled || rf_2a4m1_sme_bytes_zero(s->pmk, RF_2A4M1_SME_PMK_LEN))
		return;
	/* S0KH-ID = the STA MAC: self on the STA, the associated peer on the AP. */
	const rf_2a4m1_mac_addr *s0kh = (s->role == RF_2A4M1_SME_ROLE_STA) ? &s->self : &s->peer;
	uint8_t mdid_le[2] = { (uint8_t)s->ft->mdid, (uint8_t)(s->ft->mdid >> 8) };
	if (rf_2a4m1_ft_derive_pmk_r0(s->pmk, RF_2A4M1_SME_PMK_LEN, s->ft->ssid, s->ft->ssid_len, mdid_le,
	                     s->ft->r0kh_id, s->ft->r0kh_len, s0kh,
	                     s->ft->pmk_r0, s->ft->pmk_r0_name))
		s->ft->r0_valid = true;
}

static bool rf_2a4m1_ft_roam_begin(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *target, uint64_t salt)
{
	uint8_t snonce[RF_2A4M1_FT_NONCE_LEN];

	if (!rf_2a4m1_ft_gen_nonce32(s, snonce, salt))
		return false;
	rf_2a4m1_sme_ft_drop_roam(s);                                   /* an earlier roam's answer is void */
	s->ft->completed = false;
	s->ft->ric_resp_received = false;
	s->ft->ric_granted = false;
	memcpy(s->ft->snonce, snonce, sizeof s->ft->snonce);
	s->ft->target = *target;
	s->ft->roam_pending = true;
	return true;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_ft_roam(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *target)
{
	if (!s || !s->ft || s->role != RF_2A4M1_SME_ROLE_STA || !s->ft->enabled || !s->ft->r0_valid ||
	    s->state != RF_2A4M1_SME_CONNECTED || !target)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (!rf_2a4m1_ft_roam_begin(s, target, s->nonce_salt + 30))
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_ft_tx_auth1(s);
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_ft_roam_over_ds(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *target)
{
	if (!s || !s->ft || s->role != RF_2A4M1_SME_ROLE_STA || !s->ft->enabled || !s->ft->r0_valid ||
	    s->state != RF_2A4M1_SME_CONNECTED || !target)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (!rf_2a4m1_ft_roam_begin(s, target, s->nonce_salt + 40))     /* distinct from over-air */
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_ft_tx_ds_request(s);                                  /* FT Request → the current AP over the air */
	return RF_2A4M1_S8021X_OK;
}

void rf_2a4m1_sme_set_ric_request(struct rf_2a4m1_sme *s, const struct rf_2a4m1_tspec *t)
{
	if (s && s->ft && t) { s->ft->ric_req = *t; s->ft->ric_request_on = true; }
}

void rf_2a4m1_sme_set_ric_deny(struct rf_2a4m1_sme *s, bool deny) { if (s && s->ft) s->ft->ric_ap_deny = deny; }

static void rf_2a4m1_gencap_default_ht_cap(struct rf_2a4m1_ht_cap *c)
{
	memset(c, 0, sizeof *c);
	c->cap_info = HT_CAP_SUP_WIDTH_20_40 | HT_CAP_SGI_20 | HT_CAP_SGI_40;
	c->mcs_set[0] = 0xff;                 /* MCS 0-7 (one spatial stream) */
}

static void rf_2a4m1_gencap_sta_ht_cap(const struct rf_2a4m1_sme_radio *r, struct rf_2a4m1_ht_cap *c)
{
	uint8_t exp = r->ampdu_exp > 3 ? 3 : r->ampdu_exp;

	rf_2a4m1_gencap_default_ht_cap(c);
	if (!r->bw_mhz)
		return;
	if (r->bw_mhz < 40)
		c->cap_info &= (uint16_t)~(HT_CAP_SUP_WIDTH_20_40 | HT_CAP_SGI_40);
	c->cap_info |= (uint16_t)((r->rx_stbc & 3u) << HT_CAP_RX_STBC_SHIFT);
	c->ampdu_params = (uint8_t)(exp | ((r->ampdu_density & 7u) << 2));
}

static void rf_2a4m1_gencap_default_ht_oper(struct rf_2a4m1_ht_oper *o)
{
	memset(o, 0, sizeof *o);
	o->primary_chan = 1;
	o->basic_mcs_set[0] = 0xff;
}

void rf_2a4m1_gencap_scan_ies(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t len, bool sta)
{
	const uint8_t *p = ies;
	size_t rem = len;
	while (rem >= 2) {
		uint8_t eid = p[0], elen = p[1];
		if ((size_t)2 + elen > rem)
			break;                                  /* declared length overruns -> stop */
		const uint8_t *body = p + 2;
		if (eid == WLAN_EID_HT_CAP) {
			struct rf_2a4m1_ht_cap c;
			if (rf_2a4m1_ht_cap_parse(body, elen, &c)) {
				s->ht_peer_cap = c; s->ht_peer_cap_set = true;
				if (!sta) s->ht_enabled = true;     /* AP: the STA is HT-capable */
			}
		} else if (eid == WLAN_EID_HT_OPERATION) {
			struct rf_2a4m1_ht_oper o;
			if (rf_2a4m1_ht_oper_parse(body, elen, &o) && sta) { s->rf_2a4m1_ht_oper = o; s->ht_enabled = true; }
		}
		p += (size_t)2 + elen;
		rem -= (size_t)2 + elen;
	}
}

size_t rf_2a4m1_gencap_build_caps(struct rf_2a4m1_sme *s, uint8_t *ie, size_t cap, size_t n)
{
	if (s->ht_advertise) {
		struct rf_2a4m1_ht_cap c; rf_2a4m1_gencap_sta_ht_cap(&s->radio, &c);
		n += rf_2a4m1_ht_cap_build(&ie[n], cap - n, &c);
	}
	return n;
}

size_t rf_2a4m1_gencap_build_opers(struct rf_2a4m1_sme *s, uint8_t *ie, size_t cap, size_t n)
{
	if (s->ht_enabled) {
		struct rf_2a4m1_ht_oper o;
		if (s->ht_oper_advert_set) o = s->ht_oper_advert; else rf_2a4m1_gencap_default_ht_oper(&o);
		n += rf_2a4m1_ht_oper_build(&ie[n], cap - n, &o);
		if (s->ht_peer_cap_set)
			n += rf_2a4m1_ht_cap_build(&ie[n], cap - n, &s->ht_peer_cap);   /* echo the STA's HT Cap */
	}
	return n;
}

void rf_2a4m1_sme_set_ht_advertise(struct rf_2a4m1_sme *s, bool on) { s->ht_advertise = on; }

void rf_2a4m1_sme_set_ht_oper(struct rf_2a4m1_sme *s, const struct rf_2a4m1_ht_oper *o)
{ if (o) { s->ht_oper_advert = *o; s->ht_oper_advert_set = true; } }

rf_2a4m1_s8021x_status rf_2a4m1_sme_ba_establish(struct rf_2a4m1_sme *s, uint8_t tid, uint16_t ssn)
{
	uint8_t body[16];
	size_t n;
	if (s->state != RF_2A4M1_SME_CONNECTED)
		return RF_2A4M1_S8021X_ERR_STATE;
	/* originator ADDBA through the REUSED ht/block_ack state machine (IDLE→PENDING).
	 *
	 * @ssn is LOAD-BEARING and used to be hard-coded 0: it is the sequence number of
	 * the FIRST MPDU this originator will send on @tid, and the recipient sets its
	 * reorder window to [ssn, ssn+buf_size). Declare 0 while the transmitter's TID
	 * sequence counter is already past 0 (e.g. a chip-stamped HW sequence) and
	 * every MPDU lands INSIDE a window whose WinStart never advances until 64 frames
	 * have gone by — the recipient buffers them and forwards nothing. Measured on
	 * carried ZERO bytes at every rate the moment the agreement came up. mac80211
	 * passes sta->tid_seq[tid] >> 4 here for exactly this reason. */
	n = rf_2a4m1_ba_originator_addba(&s->ba, body, sizeof body,
	                        /*dialog_token=*/1, tid, /*amsdu=*/false, /*immediate=*/true,
	                        /*buf_size=*/64, /*timeout=*/0, ssn);
	if (n == 0)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_sme_tx_action_dot11(s, body, n);   /* real 802.11 Action ADDBA Request */
	s->ba_tx_req++;
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_ba_rx_data(struct rf_2a4m1_sme *s, uint8_t tid, uint16_t sn)
{
	struct rf_2a4m1_ba_rx_session *sess;
	uint16_t before;
	rf_2a4m1_s8021x_status rc;
	s->ba_rel_n = 0;
	/* the MPDU is routed to ITS OWN TID's window. Before this, one window served
	 * whichever TID negotiated last and every other TID's data bypassed reordering. */
	if (tid >= RF_2A4M1_BA_RX_TID_MAX || !s->ba_rx[tid].valid)
		return RF_2A4M1_S8021X_ERR_STATE;       /* no agreement on this TID — deliver immediately */
	sess = &s->ba_rx[tid];
	before = sess->reorder.win_start;
	rc = rf_2a4m1_ba_reorder_rx(&sess->reorder, sn);
	if (rc != RF_2A4M1_S8021X_OK) {
		s->ba_reorder_drop++;          /* duplicate or below the window: the caller drops it */
		return rc;
	}
	s->ba_reorder_in++;
	sess->rx_n++;
	/* TIME-FREE stall guard. mac80211 arms a reorder timer; this core has no clock, so it
	 * counts MPDUs instead: N consecutive accepted MPDUs that did not advance WinStart while
	 * something is held means the MPDU at WinStart is lost for good. Flush it out rather than
	 * park the window forever (the §4.10 failure mode, in the receive direction). */
	if (sess->reorder.win_start == before && rf_2a4m1_ba_reorder_pending(&sess->reorder) > 0) {
		if (s->ba_rx_stall_max && ++sess->stall >= s->ba_rx_stall_max) {
			/* Release the HOLE (one SN), not the whole window: ba_reorder_flush
			 * advances WinStartB by win_size, which throws it AHEAD of the
			 * peer's live sequence numbers and makes every subsequent MPDU
			 * "below the window" — measured as an 86.6 % loss on silicon. */
			rf_2a4m1_ba_reorder_release_hole(&sess->reorder);
			sess->stall = 0;
		}
	} else {
		sess->stall = 0;
	}
	return RF_2A4M1_S8021X_OK;
}

size_t rf_2a4m1_sme_ba_rx_released(const struct rf_2a4m1_sme *s, uint16_t *out, size_t cap)
{
	size_t i, n = s->ba_rel_n;
	if (!out)
		return 0;
	if (n > cap)
		n = cap;
	for (i = 0; i < n; i++)
		out[i] = s->ba_rel_sn[i];
	return n;
}

void rf_2a4m1_sme_ba_rx_flush_tid(struct rf_2a4m1_sme *s, uint8_t tid)
{
	s->ba_rel_n = 0;
	if (tid >= RF_2A4M1_BA_RX_TID_MAX || !s->ba_rx[tid].valid)
		return;
	rf_2a4m1_ba_reorder_flush(&s->ba_rx[tid].reorder);
	s->ba_rx[tid].stall = 0;
}

void rf_2a4m1_sme_ba_rx_flush(struct rf_2a4m1_sme *s)
{
	uint8_t t;
	for (t = 0; t < RF_2A4M1_BA_RX_TID_MAX; t++)
		rf_2a4m1_sme_ba_rx_flush_tid(s, t);
}

uint16_t rf_2a4m1_sme_ba_rx_pending_tid(const struct rf_2a4m1_sme *s, uint8_t tid)
{
	if (tid >= RF_2A4M1_BA_RX_TID_MAX || !s->ba_rx[tid].valid)
		return 0;
	return rf_2a4m1_ba_reorder_pending(&s->ba_rx[tid].reorder);
}

uint16_t rf_2a4m1_sme_ba_rx_pending(const struct rf_2a4m1_sme *s)
{
	uint16_t n = 0; uint8_t t;
	for (t = 0; t < RF_2A4M1_BA_RX_TID_MAX; t++)
		n = (uint16_t)(n + rf_2a4m1_sme_ba_rx_pending_tid(s, t));
	return n;
}

uint16_t rf_2a4m1_sme_ba_rx_release_hole(struct rf_2a4m1_sme *s, uint8_t tid)
{
	s->ba_rel_n = 0;
	if (tid >= RF_2A4M1_BA_RX_TID_MAX || !s->ba_rx[tid].valid)
		return 0;
	if (rf_2a4m1_ba_reorder_pending(&s->ba_rx[tid].reorder) == 0)
		return 0;             /* nothing held: no hole to release */
	rf_2a4m1_ba_reorder_release_hole(&s->ba_rx[tid].reorder);
	s->ba_rx[tid].stall = 0;
	return s->ba_rel_n;
}

void rf_2a4m1_sme_bip_mmie_shape(const struct rf_2a4m1_pmf_igtk *k, size_t *mmie_len, uint8_t *mmie_body)
{
	if (k && (k->suite == RF_2A4M1_PMF_BIP_GMAC128 || k->suite == RF_2A4M1_PMF_BIP_GMAC256 ||
	          k->suite == RF_2A4M1_PMF_BIP_CMAC256)) {
		*mmie_len  = RF_2A4M1_BIP_GMAC_MMIE_LEN;
		*mmie_body = RF_2A4M1_BIP_GMAC_MMIE_BODY;
	} else {
		*mmie_len  = RF_2A4M1_BIP_MMIE_LEN;
		*mmie_body = RF_2A4M1_BIP_MMIE_BODY;
	}
}

void rf_2a4m1_rx_robust_mgmt(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len)
{
	uint16_t fc = (uint16_t)(frame[0] | ((uint16_t)frame[1] << 8));
	const uint8_t *body = frame + RF_2A4M1_BIP_MGMT_HDR_LEN;
	size_t body_len = len - RF_2A4M1_BIP_MGMT_HDR_LEN;
	uint8_t plain[128];
	bool unicast_ok = false;
	rf_2a4m1_mac_addr a1;
	if (!rf_2a4m1_pmf_is_robust_mgmt(fc, body, body_len))
		return;                                     /* not a robust mgmt frame -- policy N/A */
	/* An individually addressed one is protected with CCMP under the TK, not with an MME: this is
	 * how an MFP peer ends the association. Ours alone; another station's is not decryptable. */
	memcpy(a1.a, frame + 4, RF_2A4M1_ETH_ALEN);
	if (s->mfp_active && s->ptk_installed && (frame[1] & 0x40) && rf_2a4m1_mac_eq(&a1, &s->self)) {
		int bl = rf_2a4m1_sme_mgmt_unwrap(s, frame, len, plain, sizeof plain);

		if (bl < 0)
			return;
		body = plain;
		body_len = (size_t)bl;
		unicast_ok = true;
	}
	/* Protected iff the frame ends in a well-formed MME for the active BIP suite (18 B for
	 * BIP-CMAC-128; 26 B for BIP-GMAC-128/256 and BIP-CMAC-256). */
	size_t mmie_len;
	uint8_t mmie_body;
	rf_2a4m1_sme_bip_mmie_shape(&s->igtk, &mmie_len, &mmie_body);
	bool protectd = !unicast_ok && body_len >= mmie_len &&
	                frame[len - mmie_len]     == RF_2A4M1_BIP_MMIE_EID &&
	                frame[len - mmie_len + 1] == mmie_body;
	/* mfp_active is set from the association frames on, the keys come with the 4-way. In between the
	 * peer has no key to protect a Deauth with either, so an unprotected one still counts. */
	if (s->mfp_active && s->ptk_installed && !protectd && !unicast_ok) {
		/* the tested drop policy: an unprotected robust mgmt frame under an active MFP SA is dropped. */
		if (!rf_2a4m1_pmf_rx_unprotected_ok(fc, body, body_len, s->mfp_active)) {
			s->mgmt_unprot_dropped++;
			return;                                 /* never acted on */
		}
	}
	if (protectd) {
		/* verify the MME MIC + IPN replay under the installed IGTK; a forgery / replay is dropped. */
		int bs = s->igtk.installed ? rf_2a4m1_pmf_group_verify(&s->igtk, frame, len) : RF_2A4M1_BIP_ERR_MALFORMED;

		if (bs != RF_2A4M1_BIP_OK) {
			s->mgmt_prot_badmic++;
			if (bs == RF_2A4M1_BIP_ERR_REPLAY)
				s->bip_replay++;
			else if (bs == RF_2A4M1_BIP_ERR_MIC)
				s->bip_mic++;
			else
				s->bip_malformed++;
			return;
		}
		s->bip_ok++;
	}
	protectd = protectd || unicast_ok;
	/* honored: a Deauth / Disassoc that survived the policy tears the association down. */
	uint8_t subtype = (uint8_t)((fc >> 4) & 0xf);
	if (subtype == RF_2A4M1_PMF_STYPE_DEAUTH || subtype == RF_2A4M1_PMF_STYPE_DISASSOC) {
		/* Source binding (addr2 = TA, offset 10). */
		rf_2a4m1_mac_addr ta;
		memcpy(ta.a, frame + 10, RF_2A4M1_ETH_ALEN);
		if (!rf_2a4m1_sme_bytes_zero(s->peer.a, RF_2A4M1_ETH_ALEN) && !rf_2a4m1_mac_eq(&ta, &s->peer))
			return;
		/* Destination binding (addr1 = RA, offset 4) for unprotected Deauth/Disassoc. */
		if (!protectd) {
			rf_2a4m1_mac_addr ra;
			memcpy(ra.a, frame + 4, RF_2A4M1_ETH_ALEN);
			if (!rf_2a4m1_mac_eq(&ra, &s->self))
				return;
		}
		/* Ignore stray Deauth/Disassoc while STA is still connecting (state < SME_ASSOCED). */
		if (s->role == RF_2A4M1_SME_ROLE_STA && s->state < RF_2A4M1_SME_ASSOCED)
			return;
		s->mgmt_prot_honored++;
		/* LINK-LOSS record . */
		s->link_lost_seq++;
		s->link_lost_subtype = subtype;
		s->link_lost_protected = protectd ? 1u : 0u;
		s->link_lost_reason = body_len >= 2 && (unicast_ok || !(frame[1] & 0x40)) ?
			(uint16_t)(body[0] | ((uint16_t)body[1] << 8)) : 0u;
		s->connected = false;
		s->state = RF_2A4M1_SME_INIT;
		rf_2a4m1_sme_cancel_timers(s);
		rf_2a4m1_sme_rekey_abort(s);       /* drop any in-flight rekey staging on teardown */
		rf_2a4m1_sme_group_keys_wipe(s);   /* R11.2r/C2: AFTER pmf_group_verify() above */
		rf_2a4m1_sme_data_keys_wipe(s);    /* R11.2r/C2: wipe PTK/GTK/ft_ptk + clear ptk_installed */
	}
}

static void rf_2a4m1_sa_query_tx(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len)
{
	if (body_len > RF_2A4M1_PMF_SA_QUERY_LEN)
		return;
	rf_2a4m1_sme_tx_action_dot11(s, body, body_len);
}

__attribute__((warn_unused_result))
static bool rf_2a4m1_sa_query_gen_tid(struct rf_2a4m1_sme *s, uint16_t *tid)
{
	uint8_t r[2];
	if (!rf_2a4m1_sme_gen_material(s, r, sizeof r, s->nonce_salt ^ 0x5a91u))
		return false;
	uint16_t t = (uint16_t)(((uint16_t)r[0] << 8) | r[1]);
	*tid = t ? t : 1;
	return true;
}

void rf_2a4m1_pmf_ap_on_spurious_reassoc(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src)
{
	if (s->role != RF_2A4M1_SME_ROLE_AP || !s->mfp_active || s->state != RF_2A4M1_SME_CONNECTED)
		return;
	if (!rf_2a4m1_sme_bytes_eq(src->a, s->peer.a, RF_2A4M1_ETH_ALEN))
		return;
	/* 1. (Re)Assoc-Resp status 30 (comeback) + Association Comeback Time (1000 TUs). */
	uint8_t resp[2 + 8];
	resp[0] = (uint8_t)(RF_2A4M1_PMF_STATUS_COMEBACK & 0xff);
	resp[1] = (uint8_t)(RF_2A4M1_PMF_STATUS_COMEBACK >> 8);
	size_t cb = rf_2a4m1_pmf_comeback_ie_build(&resp[2], sizeof resp - 2, /*comeback_tu=*/1000);
	if (cb) {
		rf_2a4m1_sme_tx_reassoc_comeback(s, resp, 2 + cb);
		s->sa_query_comebacks++;
	}
	/* 2. Start SA Query to genuine STA (skipped if no entropy; status-30 above stands). */
	uint8_t q[RF_2A4M1_PMF_SA_QUERY_LEN];
	uint16_t tid;
	if (!rf_2a4m1_sa_query_gen_tid(s, &tid))
		return;
	size_t qn = rf_2a4m1_pmf_sa_query_start(&s->sa_query, q, sizeof q, tid);
	if (qn)
		rf_2a4m1_sa_query_tx(s, q, qn);
}

void rf_2a4m1_sa_query_sta_respond(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len)
{
	uint8_t r[RF_2A4M1_PMF_SA_QUERY_LEN];
	size_t rn = rf_2a4m1_pmf_sa_query_respond(body, body_len, r, sizeof r);
	if (rn)
		rf_2a4m1_sa_query_tx(s, r, rn);
}

void rf_2a4m1_sme_set_pmf(struct rf_2a4m1_sme *s, enum rf_2a4m1_pmf_mode mode) { s->rf_2a4m1_pmf_mode = (uint8_t)mode; }

static rf_2a4m1_s8021x_status rf_2a4m1_tx_protected_group_mgmt(struct rf_2a4m1_sme *s, uint8_t subtype, uint16_t reason)
{
	if (s->state != RF_2A4M1_SME_CONNECTED || !s->mfp_active || !s->igtk.installed)
		return RF_2A4M1_S8021X_ERR_STATE;
	static const rf_2a4m1_mac_addr rf_2a4m1_bcast = {{0xff,0xff,0xff,0xff,0xff,0xff}};
	uint8_t body[2] = { (uint8_t)reason, (uint8_t)(reason >> 8) };
	uint8_t f[RF_2A4M1_BIP_MGMT_HDR_LEN + 2 + RF_2A4M1_BIP_GMAC_MMIE_LEN];
	size_t n = rf_2a4m1_pmf_build_protected_mgmt(&s->igtk, f, sizeof f, subtype,
	                                    &rf_2a4m1_bcast, &s->self, &s->peer, body, sizeof body, 0);
	if (n == 0)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_sme_tx_raw(s, f, n);
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_tx_protected_deauth(struct rf_2a4m1_sme *s, uint16_t reason)
{ return rf_2a4m1_tx_protected_group_mgmt(s, RF_2A4M1_PMF_STYPE_DEAUTH, reason); }

rf_2a4m1_s8021x_status rf_2a4m1_sme_tx_protected_disassoc(struct rf_2a4m1_sme *s, uint16_t reason)
{ return rf_2a4m1_tx_protected_group_mgmt(s, RF_2A4M1_PMF_STYPE_DISASSOC, reason); }

void rf_2a4m1_sme_set_beacon_protection(struct rf_2a4m1_sme *s, bool on) { s->beacon_prot_enabled = on; }

void rf_2a4m1_sme_set_transition_disable(struct rf_2a4m1_sme *s, uint8_t bitmap)
{ s->td_advertise = true; s->td_advert_bitmap = bitmap; }

void rf_2a4m1_sme_set_ocv(struct rf_2a4m1_sme *s, bool on, uint8_t op_class, uint8_t prim_chan, uint8_t seg1_freq)
{
	s->ocv_enabled = on;
	s->ocv_auto = false;
	s->oci_local.op_class  = op_class;
	s->oci_local.prim_chan = prim_chan;
	s->oci_local.seg1_freq = seg1_freq;
}

void rf_2a4m1_sme_rx_mgmt(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len)
{
	if (len < RF_2A4M1_BIP_MGMT_HDR_LEN)
		return;
	rf_2a4m1_rx_robust_mgmt(s, frame, len);
}

void rf_2a4m1_sme_rx_spurious_reassoc(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src)
{
	if (src) {
		rf_2a4m1_pmf_ap_on_spurious_reassoc(s, src);
		rf_2a4m1_sme_notify_timers(s);
	}
}

void rf_2a4m1_sme_sa_query_tick(struct rf_2a4m1_sme *s)
{
	if (s->role != RF_2A4M1_SME_ROLE_AP || !s->mfp_active)
		return;
	uint8_t q[RF_2A4M1_PMF_SA_QUERY_LEN];
	size_t qn = rf_2a4m1_pmf_sa_query_tick(&s->sa_query, q, sizeof q);
	if (qn)
		rf_2a4m1_sa_query_tx(s, q, qn);
}

static bool rf_2a4m1_pmksa_ct_eq(const uint8_t *a, const uint8_t *b, size_t n)
{
	uint8_t diff = 0;

	for (size_t i = 0; i < n; i++)
		diff |= (uint8_t)(a[i] ^ b[i]);
	return diff == 0;
}

static bool rf_2a4m1_pmksa_entry_expired(const struct rf_2a4m1_pmksa_entry *e, uint64_t now_ms)
{
	return e->expires_ms != 0 && now_ms >= e->expires_ms;
}

static void rf_2a4m1_pmksa_entry_wipe(struct rf_2a4m1_pmksa_entry *e)
{
	rf_2a4m1_crypto_wipe(e, sizeof(*e));
}

void rf_2a4m1_pmksa_init(struct rf_2a4m1_pmksa_cache *c)
{
	if (!c)
		return;
	rf_2a4m1_crypto_wipe(c, sizeof(*c));
}

void rf_2a4m1_pmksa_flush(struct rf_2a4m1_pmksa_cache *c)
{
	if (!c)
		return;
	for (size_t i = 0; i < PMKSA_CACHE_MAX; i++)
		rf_2a4m1_pmksa_entry_wipe(&c->entries[i]);
}

size_t rf_2a4m1_pmksa_expire(struct rf_2a4m1_pmksa_cache *c, uint64_t now_ms)
{
	size_t n = 0;

	if (!c)
		return 0;
	for (size_t i = 0; i < PMKSA_CACHE_MAX; i++) {
		if (c->entries[i].used && rf_2a4m1_pmksa_entry_expired(&c->entries[i], now_ms)) {
			rf_2a4m1_pmksa_entry_wipe(&c->entries[i]);
			c->expirations++;
			n++;
		}
	}
	return n;
}

int rf_2a4m1_pmksa_add(struct rf_2a4m1_pmksa_cache *c,
	      const uint8_t bssid[6], const uint8_t pmkid[PMKSA_PMKID_LEN],
	      const uint8_t *pmk, size_t pmk_len, uint8_t akm,
	      uint64_t now_ms, uint64_t lifetime_ms)
{
	int slot = -1;

	if (!c || !bssid || !pmkid || !pmk || pmk_len == 0 ||
	    pmk_len > PMKSA_PMK_MAX_LEN)
		return -1;

	rf_2a4m1_pmksa_expire(c, now_ms);

	/* Update existing (bssid, pmkid) entry in place. */
	for (size_t i = 0; i < PMKSA_CACHE_MAX; i++) {
		struct rf_2a4m1_pmksa_entry *e = &c->entries[i];

		if (e->used &&
		    rf_2a4m1_pmksa_ct_eq(e->bssid, bssid, PMKSA_BSSID_LEN) &&
		    rf_2a4m1_pmksa_ct_eq(e->pmkid, pmkid, PMKSA_PMKID_LEN)) {
			slot = (int)i;
			break;
		}
	}

	/* Otherwise take the first free slot. */
	if (slot < 0) {
		for (size_t i = 0; i < PMKSA_CACHE_MAX; i++) {
			if (!c->entries[i].used) {
				slot = (int)i;
				break;
			}
		}
	}

	/* Cache full: evict least-recently-used slot. */
	if (slot < 0) {
		size_t victim = 0;
		for (size_t i = 1; i < PMKSA_CACHE_MAX; i++) {
			if (c->entries[i].last_used_ms < c->entries[victim].last_used_ms)
				victim = i;
		}
		rf_2a4m1_pmksa_entry_wipe(&c->entries[victim]);
		c->evictions++;
		slot = (int)victim;
	} else {
		rf_2a4m1_pmksa_entry_wipe(&c->entries[slot]);
	}

	{
		struct rf_2a4m1_pmksa_entry *e = &c->entries[slot];

		e->used = true;
		memcpy(e->bssid, bssid, PMKSA_BSSID_LEN);
		memcpy(e->pmkid, pmkid, PMKSA_PMKID_LEN);
		memcpy(e->pmk, pmk, pmk_len);
		e->pmk_len = (uint8_t)pmk_len;
		e->akm = akm;
		e->created_ms = now_ms;
		e->last_used_ms = now_ms;
		e->expires_ms = lifetime_ms ? (now_ms + lifetime_ms) : 0;
	}
	return 0;
}

const struct rf_2a4m1_pmksa_entry *rf_2a4m1_pmksa_lookup_bssid(struct rf_2a4m1_pmksa_cache *c,
					     const uint8_t bssid[6],
					     uint64_t now_ms)
{
	struct rf_2a4m1_pmksa_entry *best = NULL;

	if (!c || !bssid)
		return NULL;
	for (size_t i = 0; i < PMKSA_CACHE_MAX; i++) {
		struct rf_2a4m1_pmksa_entry *e = &c->entries[i];

		if (!e->used)
			continue;
		if (rf_2a4m1_pmksa_entry_expired(e, now_ms)) {
			rf_2a4m1_pmksa_entry_wipe(e);
			c->expirations++;
			continue;
		}
		if (rf_2a4m1_pmksa_ct_eq(e->bssid, bssid, PMKSA_BSSID_LEN)) {
			if (!best || e->created_ms >= best->created_ms)
				best = e;
		}
	}
	if (best)
		best->last_used_ms = now_ms;
	return best;
}

const struct rf_2a4m1_pmksa_entry *rf_2a4m1_pmksa_lookup_pmkid(struct rf_2a4m1_pmksa_cache *c,
					     const uint8_t bssid[6],
					     const uint8_t pmkid[PMKSA_PMKID_LEN],
					     uint64_t now_ms)
{
	if (!c || !bssid || !pmkid)
		return NULL;
	for (size_t i = 0; i < PMKSA_CACHE_MAX; i++) {
		struct rf_2a4m1_pmksa_entry *e = &c->entries[i];

		if (!e->used)
			continue;
		if (rf_2a4m1_pmksa_entry_expired(e, now_ms)) {
			rf_2a4m1_pmksa_entry_wipe(e);
			c->expirations++;
			continue;
		}
		if (rf_2a4m1_pmksa_ct_eq(e->bssid, bssid, PMKSA_BSSID_LEN) &&
		    rf_2a4m1_pmksa_ct_eq(e->pmkid, pmkid, PMKSA_PMKID_LEN)) {
			e->last_used_ms = now_ms;
			return e;
		}
	}
	return NULL;
}

bool rf_2a4m1_pmksa_del(struct rf_2a4m1_pmksa_cache *c, const uint8_t bssid[6],
	       const uint8_t *pmkid)
{
	bool removed = false;

	if (!c || !bssid)
		return false;
	for (size_t i = 0; i < PMKSA_CACHE_MAX; i++) {
		struct rf_2a4m1_pmksa_entry *e = &c->entries[i];

		if (!e->used)
			continue;
		if (!rf_2a4m1_pmksa_ct_eq(e->bssid, bssid, PMKSA_BSSID_LEN))
			continue;
		if (pmkid && !rf_2a4m1_pmksa_ct_eq(e->pmkid, pmkid, PMKSA_PMKID_LEN))
			continue;
		rf_2a4m1_pmksa_entry_wipe(e);
		removed = true;
	}
	return removed;
}

bool rf_2a4m1_qos_scan_ies(const uint8_t *ies, size_t len,
                  bool *saw_wmm_info, struct rf_2a4m1_edca_param *edca_out, bool *saw_edca)
{
	*saw_wmm_info = false;
	*saw_edca = false;
	const uint8_t *p = ies;
	size_t rem = len;
	while (rem >= 2) {
		uint8_t eid = p[0], elen = p[1];
		if ((size_t)2 + elen > rem)
			break;
		const uint8_t *body = p + 2;
		if (eid == RF_2A4M1_WLAN_EID_VENDOR_SPECIFIC) {
			uint8_t qi;
			if (elen == RF_2A4M1_WMM_INFO_BODY_LEN && rf_2a4m1_wmm_info_parse(body, elen, &qi))
				*saw_wmm_info = true;
			else if (elen == RF_2A4M1_WMM_PARAM_BODY_LEN && rf_2a4m1_wmm_param_parse(body, elen, edca_out))
				*saw_edca = true;
		} else if (eid == RF_2A4M1_WLAN_EID_EDCA_PARAM_SET) {
			if (rf_2a4m1_edca_param_parse(body, elen, edca_out))
				*saw_edca = true;
		}
		p += (size_t)2 + elen;
		rem -= (size_t)2 + elen;
	}
	return *saw_wmm_info || *saw_edca;
}

void rf_2a4m1_qos_apply_lmac(struct rf_2a4m1_sme *s)
{
	struct rf_2a4m1_lmac_cfg cfg;
	memset(&cfg, 0, sizeof cfg);
	rf_2a4m1_edca_fill_lmac_defaults(cfg.ac);
	rf_2a4m1_edca_apply_to_lmac(&s->edca, cfg.ac);
	cfg.sifs_us = 10;
	cfg.slot_us = 9;
	cfg.auto_resp = true;
	rf_2a4m1_hal_set_lower_mac(s->rf_2a4m1_hal, &cfg);
}

void rf_2a4m1_addts_ap_on_req(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	uint8_t dialog; struct rf_2a4m1_tspec req;
	if (!rf_2a4m1_addts_req_parse(body, len, &dialog, &req))
		return;
	enum rf_2a4m1_qos_admit_result r = rf_2a4m1_qos_admission_admit_tspec(&s->admission, &req);
	uint16_t status;
	if (r == RF_2A4M1_QOS_ADMIT_OK) {
		status = RF_2A4M1_SME_ADDTS_STATUS_ADMITTED;
		s->addts_grants++;
	} else {
		status = RF_2A4M1_SME_ADDTS_STATUS_REFUSED;
		req.medium_time = 0;
		s->addts_denials++;
	}
	uint8_t buf[5 + 2 + RF_2A4M1_TSPEC_BODY_LEN];
	size_t n = rf_2a4m1_addts_rsp_build(buf, sizeof buf, dialog, status, &req);
	if (n == 0)
		return;
	rf_2a4m1_sme_tx_qos_frame(s, RF_2A4M1_SME_QOS_ADDTS_RSP, buf, n);
}

void rf_2a4m1_addts_sta_on_resp(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	uint16_t status; struct rf_2a4m1_tspec granted;
	if (!rf_2a4m1_addts_rsp_parse(body, len, NULL, &status, &granted))
		return;
	s->addts_resp_received = true;
	s->addts_last_status = status;
	if (status == RF_2A4M1_SME_ADDTS_STATUS_ADMITTED)
		rf_2a4m1_qos_admission_admit_tspec(&s->admission, &granted);
}

void rf_2a4m1_addts_on_delts(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	struct rf_2a4m1_ts_info ts;
	if (!rf_2a4m1_delts_parse(body, len, &ts, NULL))
		return;
	rf_2a4m1_qos_admission_release_ts(&s->admission, &ts);
}

void rf_2a4m1_sme_set_qos_advertise(struct rf_2a4m1_sme *s, bool on) { s->qos_advertise = on; }

void rf_2a4m1_sme_set_edca_advert(struct rf_2a4m1_sme *s, const struct rf_2a4m1_edca_param *p)
{
	if (!p)
		return;
	s->edca_advert = *p;
	s->edca_advert_set = true;
}

static uint8_t rf_2a4m1_addts_ac_up(uint8_t ac)
{
	return (ac == RF_2A4M1_QOS_AC_VO) ? (uint8_t)6 : (uint8_t)5;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_addts_request(struct rf_2a4m1_sme *s, uint8_t tsid, uint8_t ac,
                                uint8_t direction, uint16_t medium_time)
{
	if (s->role != RF_2A4M1_SME_ROLE_STA || s->state != RF_2A4M1_SME_CONNECTED || !s->qos_enabled)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (tsid > 0x0f || (ac != RF_2A4M1_QOS_AC_VI && ac != RF_2A4M1_QOS_AC_VO))
		return RF_2A4M1_S8021X_ERR_INVAL;
	struct rf_2a4m1_tspec t;
	memset(&t, 0, sizeof t);
	t.ts.traffic_type  = true;
	t.ts.tsid          = tsid;
	t.ts.direction     = (uint8_t)(direction & 0x03);
	t.ts.access_policy = 1;
	t.ts.user_priority = rf_2a4m1_addts_ac_up(ac);
	t.medium_time      = medium_time;
	s->addts_resp_received = false;
	s->addts_last_status   = 0;
	uint8_t buf[3 + 2 + RF_2A4M1_TSPEC_BODY_LEN];
	size_t n = rf_2a4m1_addts_req_build(buf, sizeof buf, ++s->addts_dialog, &t);
	if (n == 0)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_sme_tx_qos_frame(s, RF_2A4M1_SME_QOS_ADDTS_REQ, buf, n);
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_delts(struct rf_2a4m1_sme *s, uint8_t tsid)
{
	if (s->role != RF_2A4M1_SME_ROLE_STA || s->state != RF_2A4M1_SME_CONNECTED)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (tsid > 0x0f)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_qos_admission_release(&s->admission, tsid);
	struct rf_2a4m1_ts_info ts;
	memset(&ts, 0, sizeof ts);
	ts.tsid = tsid;
	uint8_t buf[7];
	size_t n = rf_2a4m1_delts_build(buf, sizeof buf, &ts, 0 /* reason */);
	if (n == 0)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_sme_tx_qos_frame(s, RF_2A4M1_SME_QOS_DELTS, buf, n);
	return RF_2A4M1_S8021X_OK;
}

void rf_2a4m1_sme_set_admission_limit(struct rf_2a4m1_sme *s, uint8_t ac, uint32_t limit)
{
	rf_2a4m1_qos_admission_set_limit(&s->admission, ac, limit);
}

static const uint8_t rf_2a4m1_tdls_snap_hdr[RF_2A4M1_TDLS_SNAP_LEN] = {
	0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00, 0x89, 0x0D
};

static bool rf_2a4m1_tdls_mac_eq(const rf_2a4m1_mac_addr *a, const rf_2a4m1_mac_addr *b)
{
	return rf_2a4m1_sme_bytes_eq(a->a, b->a, RF_2A4M1_ETH_ALEN);
}

__attribute__((warn_unused_result))
static bool rf_2a4m1_tdls_gen_nonce32(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_TDLS_NONCE_LEN], uint64_t salt)
{
	return rf_2a4m1_sme_gen_material(s, out, RF_2A4M1_TDLS_NONCE_LEN, salt);
}

static void rf_2a4m1_tdls_encap_tx(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len)
{
	if (!s || s->state != RF_2A4M1_SME_CONNECTED || body_len == 0 || body_len > RF_2A4M1_TDLS_BODY_MAX)
		return;
	uint8_t payload[RF_2A4M1_TDLS_SNAP_LEN + RF_2A4M1_TDLS_BODY_MAX];
	memcpy(payload, rf_2a4m1_tdls_snap_hdr, RF_2A4M1_TDLS_SNAP_LEN);
	memcpy(payload + RF_2A4M1_TDLS_SNAP_LEN, body, body_len);
	rf_2a4m1_sme_tx_protected_data(s, payload, RF_2A4M1_TDLS_SNAP_LEN + body_len);
	rf_2a4m1_crypto_wipe(payload, sizeof payload);
}

static bool rf_2a4m1_tdls_is_encap(const uint8_t *payload, size_t plen)
{
	return plen >= RF_2A4M1_TDLS_SNAP_LEN + 1 &&
	       rf_2a4m1_sme_bytes_eq(payload, rf_2a4m1_tdls_snap_hdr, RF_2A4M1_TDLS_SNAP_LEN) &&
	       payload[RF_2A4M1_TDLS_SNAP_LEN] == RF_2A4M1_TDLS_PAYLOAD_TYPE;
}

static bool rf_2a4m1_tdls_body_lid(const uint8_t *body, size_t len, struct rf_2a4m1_tdls_link_id *out)
{
	if (len < 3)
		return false;
	switch (body[2]) {
	case RF_2A4M1_TDLS_ACT_SETUP_REQ: {
		struct rf_2a4m1_tdls_setup_req r;
		if (!rf_2a4m1_tdls_setup_req_parse(body, len, &r)) return false;
		*out = r.lid; return true;
	}
	case RF_2A4M1_TDLS_ACT_SETUP_RESP: {
		struct rf_2a4m1_tdls_setup_resp r;
		if (!rf_2a4m1_tdls_setup_resp_parse(body, len, &r)) return false;
		*out = r.lid; return true;
	}
	case RF_2A4M1_TDLS_ACT_SETUP_CONFIRM: {
		struct rf_2a4m1_tdls_setup_confirm r;
		if (!rf_2a4m1_tdls_setup_confirm_parse(body, len, &r)) return false;
		*out = r.lid; return true;
	}
	case RF_2A4M1_TDLS_ACT_TEARDOWN: {
		struct rf_2a4m1_tdls_teardown t;
		if (!rf_2a4m1_tdls_teardown_parse(body, len, &t)) return false;
		*out = t.lid; return true;
	}
	default:
		return false;
	}
}

static bool rf_2a4m1_tdls_relay_src_ok(const struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src,
                              const uint8_t *body, size_t len)
{
	struct rf_2a4m1_tdls_link_id lid;
	if (!rf_2a4m1_tdls_body_lid(body, len, &lid))
		return false;
	if (!rf_2a4m1_tdls_mac_eq(&lid.bssid, &s->self))
		return false;
	return rf_2a4m1_tdls_mac_eq(src, &lid.init_addr) || rf_2a4m1_tdls_mac_eq(src, &lid.resp_addr);
}

static void rf_2a4m1_tdls_reset(struct rf_2a4m1_sme *s)
{
	if (!s || !s->tdls)
		return;
	rf_2a4m1_crypto_wipe(&s->tdls->peer, sizeof s->tdls->peer);
	s->tdls->active = false;
}

static void rf_2a4m1_tdls_sta_deliver(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len)
{
	if (!s || !s->tdls || body_len < 3)
		return;
	struct rf_2a4m1_sme_tdls *td = s->tdls;
	uint8_t action = body[2];
	uint8_t out[RF_2A4M1_TDLS_BODY_MAX];
	switch (action) {
	case RF_2A4M1_TDLS_ACT_SETUP_REQ: {
		struct rf_2a4m1_tdls_setup_req req;
		if (!rf_2a4m1_tdls_setup_req_parse(body, body_len, &req))
			return;
		if (!rf_2a4m1_tdls_mac_eq(&req.lid.resp_addr, &s->self) || !rf_2a4m1_tdls_mac_eq(&req.lid.bssid, &s->peer))
			return;
		uint8_t anonce[RF_2A4M1_TDLS_NONCE_LEN];
		if (!rf_2a4m1_tdls_gen_nonce32(s, anonce, s->nonce_salt ^ 0x7d15u))
			return;
		if (!td->active || td->peer.state == RF_2A4M1_TDLS_IDLE || td->peer.state == RF_2A4M1_TDLS_TEARDOWN) {
			rf_2a4m1_tdls_peer_init(&td->peer, &s->self, &req.lid.init_addr, &s->peer, /*is_initiator=*/false,
			               req.dialog_token, req.key_lifetime);
			if (rf_2a4m1_sme_tk_len(s) == RF_2A4M1_SME_TK256_LEN)
				rf_2a4m1_tdls_peer_set_tpk_len(&td->peer, RF_2A4M1_TDLS_TPK256_LEN);
			td->active = true;
		}
		size_t n = rf_2a4m1_tdls_on_setup_req(&td->peer, body, body_len, anonce, out, sizeof out);
		rf_2a4m1_crypto_wipe(anonce, sizeof anonce);
		if (n) { td->rx++; rf_2a4m1_tdls_encap_tx(s, out, n); }
		break;
	}
	case RF_2A4M1_TDLS_ACT_SETUP_RESP: {
		size_t n = rf_2a4m1_tdls_on_setup_resp(&td->peer, body, body_len, out, sizeof out);
		if (n) { td->rx++; rf_2a4m1_tdls_encap_tx(s, out, n); }
		break;
	}
	case RF_2A4M1_TDLS_ACT_SETUP_CONFIRM:
		if (rf_2a4m1_tdls_on_setup_confirm(&td->peer, body, body_len))
			td->rx++;
		break;
	case RF_2A4M1_TDLS_ACT_TEARDOWN:
		if (rf_2a4m1_tdls_on_teardown(&td->peer, body, body_len)) { td->rx++; rf_2a4m1_tdls_reset(s); }
		break;
	default:
		break;
	}
	rf_2a4m1_crypto_wipe(out, sizeof out);
}

bool rf_2a4m1_sme_tdls_rx_data(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src_mac,
                      const uint8_t *payload, size_t plen)
{
	if (!rf_2a4m1_tdls_is_encap(payload, plen))
		return false;
	if (!s || !s->tdls)
		return true;
	const uint8_t *tbody = payload + RF_2A4M1_TDLS_SNAP_LEN;
	size_t tlen = plen - RF_2A4M1_TDLS_SNAP_LEN;
	if (s->role == RF_2A4M1_SME_ROLE_AP) {
		if (s->tdls->relay && rf_2a4m1_tdls_relay_src_ok(s, src_mac, tbody, tlen)) {
			rf_2a4m1_tdls_encap_tx(s->tdls->relay, tbody, tlen);
			s->tdls->relayed++;
		} else {
			s->tdls->relay_refused++;
		}
	} else {
		rf_2a4m1_tdls_sta_deliver(s, tbody, tlen);
	}
	return true;
}

static void rf_2a4m1_zero_bytes(void *dst, size_t n)
{
	uint8_t *p = (uint8_t *)dst;
	size_t i;
	for (i = 0u; i < n; i++)
		p[i] = 0u;
}

static void rf_2a4m1_on_phase_timeout(void *ctx, uint32_t id, uint64_t now_ms)
{
	struct rf_2a4m1_sme_timers *st = (struct rf_2a4m1_sme_timers *)ctx;

	(void)now_ms;
	if (!st || !st->rf_2a4m1_sme)
		return;

	switch (id) {
	case RF_2A4M1_SME_TMR_AUTH:
		if (st->rf_2a4m1_sme->state == RF_2A4M1_SME_SCANNING) {
			st->rf_2a4m1_sme->state = RF_2A4M1_SME_FAILED;
			st->timeout_auth++;
			st->last_state = (uint8_t)RF_2A4M1_SME_FAILED;
		}
		break;
	case RF_2A4M1_SME_TMR_ASSOC:
		if (st->rf_2a4m1_sme->state == RF_2A4M1_SME_AUTHED) {
			st->rf_2a4m1_sme->state = RF_2A4M1_SME_FAILED;
			st->timeout_assoc++;
			st->last_state = (uint8_t)RF_2A4M1_SME_FAILED;
		}
		break;
	case RF_2A4M1_SME_TMR_4WAY:
		if (st->rf_2a4m1_sme->state == RF_2A4M1_SME_ASSOCED || st->rf_2a4m1_sme->state == RF_2A4M1_SME_4WAY) {
			st->rf_2a4m1_sme->state = RF_2A4M1_SME_FAILED;
			st->timeout_4way++;
			st->last_state = (uint8_t)RF_2A4M1_SME_FAILED;
		}
		break;
	default:
		break;
	}
}

static void rf_2a4m1_on_assoc_retx(void *ctx, uint32_t id, uint64_t now_ms)
{
	struct rf_2a4m1_sme_timers *st = (struct rf_2a4m1_sme_timers *)ctx;

	(void)id;
	if (!st || !st->rf_2a4m1_sme || st->rf_2a4m1_sme->state != RF_2A4M1_SME_AUTHED || !st->rf_2a4m1_sme->assoc_resend_fn ||
	    st->assoc_sent >= st->cfg.assoc_tries)
		return;
	st->rf_2a4m1_sme->assoc_resend_fn(st->rf_2a4m1_sme);
	st->assoc_sent++;
	st->assoc_retx++;
	(void)rf_2a4m1_core_timer_arm_in(&st->table, RF_2A4M1_SME_TMR_ASSOC_RETX, now_ms, st->cfg.assoc_retx_ms,
				rf_2a4m1_on_assoc_retx, st);
}

static void rf_2a4m1_on_sa_query_timeout(void *ctx, uint32_t id, uint64_t now_ms)
{
	struct rf_2a4m1_sme_timers *st = (struct rf_2a4m1_sme_timers *)ctx;

	(void)id;
	if (!st || !st->rf_2a4m1_sme)
		return;
	if (st->rf_2a4m1_sme->sa_query.state != RF_2A4M1_PMF_SA_QUERY_PENDING)
		return;
	st->sa_query_ticks++;
	if (st->sa_query_tick_cb)
		st->sa_query_tick_cb(st->rf_2a4m1_sme);
	if (st->rf_2a4m1_sme->sa_query.state == RF_2A4M1_PMF_SA_QUERY_PENDING) {
		(void)rf_2a4m1_core_timer_arm_in(&st->table, RF_2A4M1_SME_TMR_SA_QUERY, now_ms,
					st->cfg.sa_query_ms, rf_2a4m1_on_sa_query_timeout, st);
	}
}

void rf_2a4m1_sme_timers_init(struct rf_2a4m1_sme_timers *st, struct rf_2a4m1_sme *s,
		     sme_sa_query_tick_fn sa_query_tick_cb)
{
	if (!st)
		return;
	rf_2a4m1_zero_bytes(st, sizeof *st);
	st->rf_2a4m1_sme              = s;
	st->sa_query_tick_cb = sa_query_tick_cb;
	st->cfg.auth_ms        = 2000u;
	st->cfg.assoc_ms       = 2000u;
	st->cfg.assoc_retx_ms  = 200u;
	st->cfg.assoc_tries    = 3u;
	st->cfg.fourway_ms     = 5000u;
	st->cfg.sa_query_ms    = 201u;
	st->cfg.dtim_period_ms = 102u;
	st->last_state         = s ? s->state : (uint8_t)RF_2A4M1_SME_INIT;
	rf_2a4m1_core_timer_table_init(&st->table);
	if (s) {
		s->timers           = st;
		s->timers_sync_fn   = rf_2a4m1_sme_timers_sync;
		s->timers_cancel_fn = rf_2a4m1_sme_timers_cancel_all;
	}
}

void rf_2a4m1_sme_timers_cancel_all(struct rf_2a4m1_sme_timers *st)
{
	if (!st)
		return;
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_AUTH);
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_ASSOC);
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_ASSOC_RETX);
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_4WAY);
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_SA_QUERY);
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_BA_REORDER);
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_TWT_WAKE);
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_TWT_SP_END);
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_PS_LISTEN);
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_WNM_SLEEP);
	st->ps_doze_active = false;
	st->ps_period_ms   = 0u;
	st->assoc_sent     = 0u;
	st->last_state     = st->rf_2a4m1_sme ? st->rf_2a4m1_sme->state : (uint8_t)RF_2A4M1_SME_INIT;
}

void rf_2a4m1_sme_timers_cancel_ps_doze(struct rf_2a4m1_sme_timers *st)
{
	if (!st)
		return;
	st->ps_doze_active = false;
	st->ps_period_ms   = 0u;
	(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_PS_LISTEN);
}

static void rf_2a4m1_on_wnm_sleep_wake(void *ctx, uint32_t id, uint64_t now_ms)
{
	struct rf_2a4m1_sme_timers *st = (struct rf_2a4m1_sme_timers *)ctx;
	(void)id;
	(void)now_ms;
	if (!st || !st->rf_2a4m1_sme || !st->rf_2a4m1_sme->wnm || st->rf_2a4m1_sme->wnm->sta.state != RF_2A4M1_WNM_SLEEP_SLEEPING)
		return;
	st->wnm_sleep_wakes++;
	if (st->wnm_wake_cb)
		st->wnm_wake_cb(st->rf_2a4m1_sme);
}

static void rf_2a4m1_on_ba_reorder_timeout(void *ctx, uint32_t id, uint64_t now_ms)
{
	struct rf_2a4m1_sme_timers *st = (struct rf_2a4m1_sme_timers *)ctx;
	uint32_t tid;
	(void)id;
	if (!st || !st->rf_2a4m1_sme)
		return;
	for (tid = 0u; tid < RF_2A4M1_BA_RX_TID_MAX; tid++) {
		if (!st->rf_2a4m1_sme->ba_rx[tid].valid)
			continue;
		st->ba_reorder_releases += rf_2a4m1_ba_reorder_poll(&st->rf_2a4m1_sme->ba_rx[tid].reorder, now_ms);
	}
	rf_2a4m1_arm_ba_reorder_earliest(st);
}

static void rf_2a4m1_arm_ba_reorder_earliest(struct rf_2a4m1_sme_timers *st)
{
	uint64_t earliest = 0u;
	int have = 0;
	uint32_t tid;

	if (!st || !st->rf_2a4m1_sme)
		return;
	for (tid = 0u; tid < RF_2A4M1_BA_RX_TID_MAX; tid++) {
		uint64_t dl = 0u;
		if (!st->rf_2a4m1_sme->ba_rx[tid].valid)
			continue;
		if (rf_2a4m1_ba_reorder_next_deadline_ms(&st->rf_2a4m1_sme->ba_rx[tid].reorder, &dl)) {
			if (!have || dl < earliest) {
				earliest = dl;
				have = 1;
			}
		}
	}
	if (have)
		(void)rf_2a4m1_core_timer_arm(&st->table, RF_2A4M1_SME_TMR_BA_REORDER, earliest,
				     rf_2a4m1_on_ba_reorder_timeout, st);
	else
		(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_BA_REORDER);
}

void rf_2a4m1_sme_timers_sync(struct rf_2a4m1_sme_timers *st, uint64_t now_ms)
{
	uint8_t cur;

	if (!st || !st->rf_2a4m1_sme)
		return;
	/* One clock: the core arms the next phase from this value between two syncs. */
	st->rf_2a4m1_sme->now_ms = now_ms;
	cur = st->rf_2a4m1_sme->state;

	if (cur != st->last_state) {
		(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_AUTH);
		(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_ASSOC);
		(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_ASSOC_RETX);
		(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_4WAY);
		switch (cur) {
		case RF_2A4M1_SME_SCANNING:
			(void)rf_2a4m1_core_timer_arm_in(&st->table, RF_2A4M1_SME_TMR_AUTH, now_ms,
						st->cfg.auth_ms, rf_2a4m1_on_phase_timeout, st);
			break;
		case RF_2A4M1_SME_AUTHED:
			(void)rf_2a4m1_core_timer_arm_in(&st->table, RF_2A4M1_SME_TMR_ASSOC, now_ms,
						st->cfg.assoc_ms, rf_2a4m1_on_phase_timeout, st);
			st->assoc_sent = 1u;
			if (st->rf_2a4m1_sme->assoc_resend_fn)
				(void)rf_2a4m1_core_timer_arm_in(&st->table, RF_2A4M1_SME_TMR_ASSOC_RETX, now_ms,
							st->cfg.assoc_retx_ms, rf_2a4m1_on_assoc_retx, st);
			break;
		case RF_2A4M1_SME_ASSOCED:
		case RF_2A4M1_SME_4WAY:
			(void)rf_2a4m1_core_timer_arm_in(&st->table, RF_2A4M1_SME_TMR_4WAY, now_ms,
						st->cfg.fourway_ms, rf_2a4m1_on_phase_timeout, st);
			break;
		default:
			break;
		}
		st->last_state = cur;
	}

	if (st->rf_2a4m1_sme->sa_query.state == RF_2A4M1_PMF_SA_QUERY_PENDING) {
		if (!rf_2a4m1_core_timer_pending(&st->table, RF_2A4M1_SME_TMR_SA_QUERY)) {
			(void)rf_2a4m1_core_timer_arm_in(&st->table, RF_2A4M1_SME_TMR_SA_QUERY, now_ms,
						st->cfg.sa_query_ms, rf_2a4m1_on_sa_query_timeout, st);
		}
	} else {
		(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_SA_QUERY);
	}

	rf_2a4m1_arm_ba_reorder_earliest(st);


	if (st->ps_doze_active && st->rf_2a4m1_sme->state != RF_2A4M1_SME_CONNECTED)
		rf_2a4m1_sme_timers_cancel_ps_doze(st);

	if (st->rf_2a4m1_sme->wnm && st->rf_2a4m1_sme->wnm->sta.state == RF_2A4M1_WNM_SLEEP_SLEEPING &&
	    st->rf_2a4m1_sme->wnm->sta.interval > 0u) {
		if (!rf_2a4m1_core_timer_pending(&st->table, RF_2A4M1_SME_TMR_WNM_SLEEP)) {
			uint64_t dtim_ms = st->cfg.dtim_period_ms ? st->cfg.dtim_period_ms : 102u;
			uint64_t delay_ms = (uint64_t)st->rf_2a4m1_sme->wnm->sta.interval * dtim_ms;
			uint64_t next_dl = now_ms + delay_ms;
			if (next_dl < now_ms)
				next_dl = ~(uint64_t)0u;
			(void)rf_2a4m1_core_timer_arm(&st->table, RF_2A4M1_SME_TMR_WNM_SLEEP, next_dl,
					     rf_2a4m1_on_wnm_sleep_wake, st);
		}
	} else {
		(void)rf_2a4m1_core_timer_cancel(&st->table, RF_2A4M1_SME_TMR_WNM_SLEEP);
	}
}

uint32_t rf_2a4m1_sme_timers_tick(struct rf_2a4m1_sme_timers *st, uint64_t now_ms)
{
	if (!st)
		return 0u;
	if (st->rf_2a4m1_sme)
		st->rf_2a4m1_sme->now_ms = now_ms;
	return rf_2a4m1_core_timers_run(&st->table, now_ms);
}

int rf_2a4m1_sme_timers_next_ms(const struct rf_2a4m1_sme_timers *st, uint64_t *out_deadline_ms)
{
	if (!st)
		return 0;
	return rf_2a4m1_core_timers_next_ms(&st->table, out_deadline_ms);
}

void rf_2a4m1_sme_wnm_sta_wipe(struct rf_2a4m1_sme *s)
{
	if (s && s->wnm)
		rf_2a4m1_wnm_sleep_sta_wipe(&s->wnm->sta);
}

void rf_2a4m1_sme_wnm_wipe_all(struct rf_2a4m1_sme *s)
{
	if (s && s->wnm) {
		rf_2a4m1_wnm_sleep_sta_wipe(&s->wnm->sta);
		rf_2a4m1_wnm_sleep_ap_wipe(&s->wnm->ap);
	}
}

size_t rf_2a4m1_sme_owe_dh_ie_build(uint8_t *out, size_t cap, const uint8_t pub_xy[RF_2A4M1_P256_POINT_LEN])
{
	if (cap < 5 + RF_2A4M1_P256_COORD_LEN)
		return 0;
	out[0] = RF_2A4M1_WLAN_EID_EXTENSION;
	out[1] = (uint8_t)(1 + 2 + RF_2A4M1_P256_COORD_LEN);
	out[2] = RF_2A4M1_WLAN_EID_EXT_OWE_DH_PARAM;
	out[3] = (uint8_t)(RF_2A4M1_SAE_GROUP_19 & 0xff);
	out[4] = (uint8_t)(RF_2A4M1_SAE_GROUP_19 >> 8);
	memcpy(out + 5, pub_xy, RF_2A4M1_P256_COORD_LEN); /* X only on the wire */
	return 5 + RF_2A4M1_P256_COORD_LEN;
}

static bool rf_2a4m1_sme_owe_dh_find(const uint8_t *ies, size_t len, uint16_t *group,
                            const uint8_t **pub_x, uint8_t *pub_x_len)
{
	size_t o = 0;
	while (o + 2 <= len) {
		uint8_t id = ies[o], ln = ies[o + 1];
		if ((size_t)o + 2 + ln > len)
			break;
		if (id == RF_2A4M1_WLAN_EID_EXTENSION && ln >= 1 + 2 + RF_2A4M1_P256_COORD_LEN &&
		    ies[o + 2] == RF_2A4M1_WLAN_EID_EXT_OWE_DH_PARAM) {
			*group = (uint16_t)(ies[o + 3] | ((uint16_t)ies[o + 4] << 8));
			*pub_x = &ies[o + 5];
			*pub_x_len = (uint8_t)(ln - 3);
			return true;
		}
		o += (size_t)2 + ln;
	}
	return false;
}

bool rf_2a4m1_sme_owe_on_assoc_resp(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t ies_len)
{
	uint16_t grp = 0;
	const uint8_t *ap_x = NULL;
	uint8_t ap_x_len = 0, ap_pub[RF_2A4M1_P256_POINT_LEN], pmkid[16];

	if (!s->owe_kp_ok)
		return false;
	if (!rf_2a4m1_sme_owe_dh_find(ies, ies_len, &grp, &ap_x, &ap_x_len))
		return false;
	s->owe_dh_rx++;
	if (grp != RF_2A4M1_SAE_GROUP_19 || ap_x_len != RF_2A4M1_P256_COORD_LEN)
		return false;
	if (!rf_2a4m1_p256_point_from_x(ap_x, ap_pub))
		return false;
	if (!rf_2a4m1_owe_derive(s->owe_priv, s->owe_pub, ap_pub, true, s->pmk, pmkid))
		return false;
	rf_2a4m1_crypto_wipe(s->owe_priv, sizeof s->owe_priv);
	s->owe_kp_ok = false;
	s->owe_ok = true;
	return true;
}

static void rf_2a4m1_sme_sae_retx_arm(struct rf_2a4m1_sme *s)
{
	s->sae_retx_armed = true;
	s->sae_retx_try = 0;
}

static void rf_2a4m1_sme_sae_retx_disarm(struct rf_2a4m1_sme *s)
{
	s->sae_retx_armed = false;
	s->sae_retx_try = 0;
}

bool rf_2a4m1_sme_sae_tx_commit(struct rf_2a4m1_sme *s)
{
	uint8_t pt[RF_2A4M1_P256_POINT_LEN];
	uint8_t f[256];
	size_t n;
	bool committed;

	if (s->sae_phase >= 1 && s->sae_commit_len) {
		rf_2a4m1_sme_tx_raw(s, s->sae_commit_buf, s->sae_commit_len);
		s->sae_commit_tx++;
		return true;
	}
	if (!s->sae_pw_len || !s->ssid_len)
		return false;
	{
		enum rf_2a4m1_sae_pwe_method m;
		bool h2e;
		uint8_t pwe[RF_2A4M1_P256_POINT_LEN];

		m = rf_2a4m1_sae_pwe_method_for_peer_ex(s->sae_rsnxe_len ? s->sae_rsnxe : NULL,
		                               s->sae_rsnxe_len, true);

		if (s->sae_h2e_mode == 1)
			m = RF_2A4M1_SAE_PWE_H2E;
		else if (s->sae_h2e_mode == 2)
			m = RF_2A4M1_SAE_PWE_HNP;
		h2e = (m != RF_2A4M1_SAE_PWE_HNP);
		if (h2e) {
			if (!rf_2a4m1_sae_derive_pt_h2e(pt, s->ssid, s->ssid_len, s->sae_pw,
			                       s->sae_pw_len, NULL, 0))
				return false;
			committed = rf_2a4m1_sae_commit(&s->rf_2a4m1_sae, pt, &s->self, &s->peer);
			rf_2a4m1_crypto_wipe(pt, sizeof pt);
			if (!committed)
				return false;
		} else {
			if (!rf_2a4m1_sae_derive_pwe_hnp(pwe, s->sae_pw, s->sae_pw_len, NULL, 0,
			                        &s->self, &s->peer) ||
			    !rf_2a4m1_sae_commit_pwe(&s->rf_2a4m1_sae, pwe)) {
				rf_2a4m1_crypto_wipe(pwe, sizeof pwe);
				return false;
			}
			committed = true;
			rf_2a4m1_crypto_wipe(pwe, sizeof pwe);
		}
		s->dbg_my_commit_status = h2e ? (uint8_t)RF_2A4M1_WLAN_STATUS_SAE_HASH_TO_ELEMENT : 0;
	}
	n = rf_2a4m1_mgmt_build_auth_sae_commit(f, sizeof f, &s->peer, &s->self, rf_2a4m1_sme_next_seq(s),
	                               s->dbg_my_commit_status ? RF_2A4M1_WLAN_STATUS_SAE_HASH_TO_ELEMENT : 0,
	                               RF_2A4M1_SAE_GROUP_19,
	                               s->rf_2a4m1_sae.commit_scalar, RF_2A4M1_SAE_KEY_LEN,
	                               s->rf_2a4m1_sae.commit_element, RF_2A4M1_P256_POINT_LEN);
	if (!n)
		return false;
	if (n <= sizeof s->sae_commit_buf) {
		memcpy(s->sae_commit_buf, f, n);
		s->sae_commit_len = n;
	} else {
		s->sae_commit_len = 0;
	}
	s->sae_ac_sent = 0;
	s->sae_ac_token_len = 0;
	rf_2a4m1_sme_tx_raw(s, f, n);
	rf_2a4m1_sme_sae_retx_arm(s);
	if (s->sae_phase < 1)
		s->sae_phase = 1;
	s->sae_commit_tx++;
	return true;
}

static bool rf_2a4m1_sme_sae_send_ac_commit(struct rf_2a4m1_sme *s, const uint8_t *token)
{
	uint8_t f[256];
	size_t n;
	uint16_t st = (uint16_t)s->dbg_my_commit_status;
	bool h2e = (st == RF_2A4M1_WLAN_STATUS_SAE_HASH_TO_ELEMENT);

	if (s->dbg_ac_resend >= RF_2A4M1_SME_SAE_AC_ANSWER_MAX) {
		s->dbg_ac_resend_dup++;
		return true;
	}
	if (!s->sae_commit_len) {
		s->dbg_ac_build_fail++;
		return false;
	}
	n = rf_2a4m1_mgmt_build_auth_sae_commit_ac(f, sizeof f, &s->peer, &s->self, rf_2a4m1_sme_next_seq(s),
	                                  st, RF_2A4M1_SAE_GROUP_19,
	                                  s->rf_2a4m1_sae.commit_scalar, RF_2A4M1_SAE_KEY_LEN,
	                                  s->rf_2a4m1_sae.commit_element, RF_2A4M1_P256_POINT_LEN,
	                                  token, RF_2A4M1_SAE_AC_TOKEN_LEN, h2e);
	if (!n) {
		s->dbg_ac_build_fail++;
		return false;
	}
	memcpy(s->sae_ac_token, token, RF_2A4M1_SAE_AC_TOKEN_LEN);
	s->sae_ac_token_len = RF_2A4M1_SAE_AC_TOKEN_LEN;
	memcpy(s->sae_commit_buf, f, n);
	s->sae_commit_len = n;
	rf_2a4m1_sme_tx_raw(s, f, n);
	rf_2a4m1_sme_sae_retx_arm(s);
	s->sae_ac_sent = 1;
	s->dbg_ac_resend++;
	s->sae_commit_tx++;
	return true;
}

static size_t rf_2a4m1_sme_sae_confirm_build(struct rf_2a4m1_sme *s, uint16_t sc, uint8_t *f, size_t cap)
{
	uint8_t confirm[RF_2A4M1_SAE_KEY_LEN];
	size_t n;

	rf_2a4m1_sae_confirm(&s->rf_2a4m1_sae, sc, confirm);
	n = rf_2a4m1_mgmt_build_auth_sae_confirm(f, cap, &s->peer, &s->self, rf_2a4m1_sme_next_seq(s),
	                                sc, confirm, RF_2A4M1_SAE_KEY_LEN);
	rf_2a4m1_crypto_wipe(confirm, sizeof confirm);
	return n;
}

static bool rf_2a4m1_sme_sae_tx_confirm_sc(struct rf_2a4m1_sme *s, uint16_t sc)
{
	uint8_t f[128];
	size_t n;

	n = rf_2a4m1_sme_sae_confirm_build(s, sc, f, sizeof f);
	if (!n)
		return false;
	rf_2a4m1_sme_tx_raw(s, f, n);
	s->sae_confirm_sc = sc;
	s->sae_phase = 2;
	s->sae_confirm_tx++;
	rf_2a4m1_sme_sae_retx_arm(s);
	return true;
}

static bool rf_2a4m1_sme_sae_tx_confirm(struct rf_2a4m1_sme *s)
{
	return rf_2a4m1_sme_sae_tx_confirm_sc(s,
	                             (uint16_t)(s->sae_confirm_sc ? s->sae_confirm_sc + 1 : 1));
}

static void rf_2a4m1_sme_sae_enter_authed(struct rf_2a4m1_sme *s)
{
	memcpy(s->pmk, s->rf_2a4m1_sae.pmk, RF_2A4M1_SME_PMK_LEN);
	rf_2a4m1_sae_wipe(&s->rf_2a4m1_sae);
	s->sae_ok = true;
	s->sae_phase = 3;
	s->sae_confirm_rx++;
	rf_2a4m1_sme_sae_retx_disarm(s);
	rf_2a4m1_sme_tx_assoc_req(s);
	s->state = RF_2A4M1_SME_AUTHED;
	rf_2a4m1_sme_notify_timers(s);
}

void rf_2a4m1_sme_sae_rx_auth(struct rf_2a4m1_sme *s, const struct rf_2a4m1_mgmt_hdr *h)
{
	uint16_t algo = 0, txn = 0, status = 0;

	if (s->role != RF_2A4M1_SME_ROLE_STA || s->state != RF_2A4M1_SME_SCANNING)
		return;
	if (rf_2a4m1_sme_bytes_zero(s->peer.a, RF_2A4M1_ETH_ALEN) || !rf_2a4m1_sme_bytes_eq(h->addr2.a, s->peer.a, RF_2A4M1_ETH_ALEN))
		return;
	if (!rf_2a4m1_mgmt_parse_auth(h->body, h->body_len, &algo, &txn, &status))
		return;
	if (algo != RF_2A4M1_WLAN_AUTH_SAE)
		return;
	if (status != RF_2A4M1_WLAN_STATUS_ANTI_CLOGGING_TOKEN)
		s->dbg_ap_commit_status = (txn == 1) ? (uint8_t)status : s->dbg_ap_commit_status;
	if (txn == 1 && status == RF_2A4M1_WLAN_STATUS_ANTI_CLOGGING_TOKEN) {
		const uint8_t *tok = NULL;
		uint8_t tlen = 0;
		uint16_t g = 0;
		bool h2e = (s->dbg_my_commit_status == RF_2A4M1_WLAN_STATUS_SAE_HASH_TO_ELEMENT);

		s->dbg_ac_token_rx++;
		if (!rf_2a4m1_mgmt_parse_sae_token_req(h->body, h->body_len, &g, &tok, &tlen, h2e) &&
		    !rf_2a4m1_mgmt_parse_sae_token_req(h->body, h->body_len, &g, &tok, &tlen, !h2e)) {
			s->dbg_ac_token_missing++;
			return;
		}
		if (g != RF_2A4M1_SAE_GROUP_19 || tlen != RF_2A4M1_SAE_AC_TOKEN_LEN) {
			s->dbg_ac_token_missing++;
			return;
		}
		if (!rf_2a4m1_sme_sae_send_ac_commit(s, tok)) {
			s->dbg_fail_reason = 13;
			s->state = RF_2A4M1_SME_FAILED;
			rf_2a4m1_sme_notify_timers(s);
		}
		return;
	}
	if (txn == 1 && (s->sae_phase == 1 || s->sae_phase == 2)) {
		uint16_t group = 0;
		const uint8_t *pscalar = NULL, *pelement = NULL;
		if (status != RF_2A4M1_WLAN_STATUS_SUCCESS &&
		    status != RF_2A4M1_WLAN_STATUS_SAE_HASH_TO_ELEMENT)
			return;
		if (!rf_2a4m1_mgmt_parse_auth_sae_commit(h->body, h->body_len, &group,
		                                &pscalar, &pelement))
			return;
		s->sae_commit_rx++;
		if (s->sae_phase == 2 && s->rf_2a4m1_sae.have_keys &&
		    rf_2a4m1_crypto_ct_eq(pscalar, s->rf_2a4m1_sae.peer_scalar, RF_2A4M1_SAE_KEY_LEN) &&
		    rf_2a4m1_crypto_ct_eq(pelement, s->rf_2a4m1_sae.peer_element, RF_2A4M1_P256_POINT_LEN)) {
			if (!rf_2a4m1_sme_sae_tx_confirm(s)) {
				s->state = RF_2A4M1_SME_FAILED;
				rf_2a4m1_sme_notify_timers(s);
			}
			return;
		}
		if (group != RF_2A4M1_SAE_GROUP_19 ||
		    !rf_2a4m1_sae_process_commit(&s->rf_2a4m1_sae, pscalar, pelement)) {
			s->dbg_commit_reject = (unsigned)s->rf_2a4m1_sae.commit_reject;
			rf_2a4m1_sae_wipe(&s->rf_2a4m1_sae);
			s->dbg_fail_reason = 2;
			s->state = RF_2A4M1_SME_FAILED;
			rf_2a4m1_sme_notify_timers(s);
			return;
		}
		if (!rf_2a4m1_sme_sae_tx_confirm(s)) {
			s->state = RF_2A4M1_SME_FAILED;
			rf_2a4m1_sme_notify_timers(s);
		}
		return;
	}
	if (txn == 2 && s->sae_phase == 2) {
		uint16_t peer_sc = 0;
		const uint8_t *pconfirm = NULL;
		if (status != RF_2A4M1_WLAN_STATUS_SUCCESS) {
			s->dbg_sae_c2_status++;
			s->dbg_sae_c2_rstatus = (uint16_t)status;
			return;
		}
		if (!rf_2a4m1_mgmt_parse_auth_sae_confirm(h->body, h->body_len, &peer_sc,
		                                 &pconfirm) ||
		    !rf_2a4m1_sae_verify_confirm(&s->rf_2a4m1_sae, peer_sc, pconfirm)) {
			s->dbg_sae_c2_reject++;
			s->dbg_sae_c2_blen = h->body_len;
			rf_2a4m1_sae_wipe(&s->rf_2a4m1_sae);
			s->dbg_fail_reason = 4;
			s->state = RF_2A4M1_SME_FAILED;
			rf_2a4m1_sme_notify_timers(s);
			return;
		}
		rf_2a4m1_sme_sae_enter_authed(s);
	}
}

uint32_t rf_2a4m1_sme_sae_retx_interval_ms(void)
{
	return RF_2A4M1_SME_SAE_RETX_INTERVAL_MS;
}

uint32_t rf_2a4m1_sme_sae_retx_max(void)
{
	return RF_2A4M1_SME_SAE_RETX_MAX;
}

bool rf_2a4m1_sme_sae_retx_pending(const struct rf_2a4m1_sme *s)
{
	return s->role == RF_2A4M1_SME_ROLE_STA && s->state == RF_2A4M1_SME_SCANNING &&
	       s->sae_retx_armed && (s->sae_phase == 1 || s->sae_phase == 2);
}

bool rf_2a4m1_sme_sae_retx_tick(struct rf_2a4m1_sme *s)
{
	uint8_t attempt;

	if (!rf_2a4m1_sme_sae_retx_pending(s))
		return false;

	if (s->sae_retx_try >= RF_2A4M1_SME_SAE_RETX_MAX) {
		s->sae_retx_giveup++;
		rf_2a4m1_sme_sae_retx_disarm(s);
		rf_2a4m1_sae_wipe(&s->rf_2a4m1_sae);
		s->dbg_fail_reason = 14;
		s->state = RF_2A4M1_SME_FAILED;
		rf_2a4m1_sme_notify_timers(s);
		return false;
	}

	attempt = s->sae_retx_try;
	s->sae_retx_try++;
	if (s->sae_phase == 1) {
		if (!s->sae_commit_len) {
			s->sae_retx_giveup++;
			rf_2a4m1_sme_sae_retx_disarm(s);
			rf_2a4m1_sae_wipe(&s->rf_2a4m1_sae);
			s->dbg_fail_reason = 15;
			s->state = RF_2A4M1_SME_FAILED;
			rf_2a4m1_sme_notify_timers(s);
			return false;
		}
		rf_2a4m1_sme_tx_raw(s, s->sae_commit_buf, s->sae_commit_len);
		s->sae_retx_commit++;
		s->sae_commit_tx++;
		return true;
	}

	if (!rf_2a4m1_sme_sae_tx_confirm_sc(s, (uint16_t)(s->sae_confirm_sc + 1))) {
		s->dbg_fail_reason = 5;
		s->state = RF_2A4M1_SME_FAILED;
		rf_2a4m1_sme_notify_timers(s);
		return false;
	}
	s->sae_retx_try = (uint8_t)(attempt + 1);
	s->sae_retx_confirm++;
	return true;
}

