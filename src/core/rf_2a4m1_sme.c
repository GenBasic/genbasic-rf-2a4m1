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
#define RF_2A4M1_SME_RX_VIEW_MAX (RF_2A4M1_SME_PFX_LEN + 300)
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
#define RF_2A4M1_IGTK_KDE_LEN 30
#define RF_2A4M1_EAPOL_SNAP_LEN 8
#define RF_2A4M1_DOT11_DATA_HDR_LEN 24
#define RF_2A4M1_DOT11_FC0_DATA     0x08
#define RF_2A4M1_DOT11_FC1_TODS     0x01
#define RF_2A4M1_DOT11_FC1_FROMDS   0x02
#define RF_2A4M1_TDLS_SNAP_LEN  8
#define RF_2A4M1_TDLS_BODY_MAX  160
#define RF_2A4M1_FT_MDE_LEN 5
#define RF_2A4M1_SME_ADDTS_STATUS_ADMITTED 0
#define RF_2A4M1_SME_ADDTS_STATUS_REFUSED  37
#define RF_2A4M1_SME_SAE_AC_ANSWER_MAX 4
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

/* file-local forward declarations */
__attribute__((warn_unused_result))
static bool rf_2a4m1_ft_gen_nonce32(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_FT_NONCE_LEN], uint64_t salt);
__attribute__((warn_unused_result))
static bool rf_2a4m1_sa_query_gen_tid(struct rf_2a4m1_sme *s, uint16_t *tid);
__attribute__((warn_unused_result))
static bool rf_2a4m1_sme_gen_material(struct rf_2a4m1_sme *s, uint8_t *dst, size_t n, uint64_t salt);
__attribute__((warn_unused_result))
static bool rf_2a4m1_tdls_gen_nonce32(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_TDLS_NONCE_LEN], uint64_t salt);
static bool rf_2a4m1_beacon_bip_ok(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len);
static bool rf_2a4m1_bytes_eq(const uint8_t *a, const uint8_t *b, size_t n);
static bool rf_2a4m1_bytes_lt(const uint8_t *a, const uint8_t *b, size_t n);
static bool rf_2a4m1_eapol_mic_ok(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len);
static bool rf_2a4m1_eapol_mic_ok_ptk(struct rf_2a4m1_sme *s, const uint8_t *ptk, const uint8_t *pdu, size_t pdu_len);
static bool rf_2a4m1_ft_locate(const uint8_t *body, size_t len, uint16_t *mdid,
                      const uint8_t **mde, size_t *mde_len,
                      const uint8_t **fte, size_t *fte_len,
                      const uint8_t **trailing, size_t *trailing_len);
static bool rf_2a4m1_gtk_kde_find(const uint8_t *kd, size_t len, uint8_t gtk[RF_2A4M1_SME_GTK_LEN]);
static bool rf_2a4m1_gtk_kde_parse(const uint8_t *in, size_t len, uint8_t gtk[RF_2A4M1_SME_GTK_LEN]);
static bool rf_2a4m1_ies_has_eid(const uint8_t *ies, size_t len, uint8_t eid);
static bool rf_2a4m1_igtk_kde_find(const uint8_t *kd, size_t len, uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                          uint16_t *key_id, uint64_t *ipn);
static bool rf_2a4m1_mac_is_zero(const rf_2a4m1_mac_addr *m);
static bool rf_2a4m1_qos_scan_ies(const uint8_t *ies, size_t len,
                         bool *saw_wmm_info, struct rf_2a4m1_edca_param *edca_out, bool *saw_edca);
static bool rf_2a4m1_rsn_bytes_equal(const uint8_t *a, const uint8_t *b, size_t n);
static bool rf_2a4m1_rsn_kde_find(const uint8_t *kd, size_t len, const uint8_t **body, size_t *blen);
static bool rf_2a4m1_rx_dot11_data(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len);
static bool rf_2a4m1_sme_akm_wpa3(const struct rf_2a4m1_sme *s);
static bool rf_2a4m1_sme_entropy_gate(struct rf_2a4m1_sme *s);
static bool rf_2a4m1_sme_owe_dh_find(const uint8_t *ies, size_t len, uint16_t *group,
                            const uint8_t **pub_x, uint8_t *pub_x_len);
static bool rf_2a4m1_sme_owe_on_assoc_resp(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t ies_len);
static bool rf_2a4m1_sme_sae_send_ac_commit(struct rf_2a4m1_sme *s, const uint8_t *token);
static bool rf_2a4m1_sme_sae_tx_commit(struct rf_2a4m1_sme *s);
static bool rf_2a4m1_sme_sae_tx_confirm(struct rf_2a4m1_sme *s);
static bool rf_2a4m1_sme_sae_tx_confirm_sc(struct rf_2a4m1_sme *s, uint16_t sc);
static bool rf_2a4m1_sme_src_is_known_peer(const struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src);
static bool rf_2a4m1_sme_type_allows_foreign_src(uint8_t type);
static bool rf_2a4m1_tdls_body_lid(const uint8_t *body, size_t len, struct rf_2a4m1_tdls_link_id *out);
static bool rf_2a4m1_tdls_is_encap(const uint8_t *payload, size_t plen);
static bool rf_2a4m1_tdls_relay_src_ok(const struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src,
                              const uint8_t *body, size_t len);
static rf_2a4m1_s8021x_status rf_2a4m1_tx_protected_group_mgmt(struct rf_2a4m1_sme *s, uint8_t subtype, uint16_t reason);
static size_t rf_2a4m1_ft_build_mde_fte(struct rf_2a4m1_sme *s, uint8_t *buf, size_t cap, bool set_a, bool set_s,
                               const rf_2a4m1_mac_addr *r1kh, size_t *fte_off, size_t *mde_len);
static size_t rf_2a4m1_ft_build_reassoc_req_extra(struct rf_2a4m1_sme *s, uint8_t *out, size_t cap);
static size_t rf_2a4m1_ft_ds_target_process(struct rf_2a4m1_sme *t, const rf_2a4m1_mac_addr *sta, const rf_2a4m1_mac_addr *target,
                                   const uint8_t snonce[RF_2A4M1_FT_NONCE_LEN],
                                   const uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN],
                                   const uint8_t pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN],
                                   uint8_t *resp_out, size_t resp_cap);
static size_t rf_2a4m1_gencap_build_caps(struct rf_2a4m1_sme *s, uint8_t *ie, size_t cap, size_t n);
static size_t rf_2a4m1_gencap_build_opers(struct rf_2a4m1_sme *s, uint8_t *ie, size_t cap, size_t n);
static size_t rf_2a4m1_gtk_kde_build(uint8_t out[RF_2A4M1_GTK_KDE_LEN], const uint8_t *gtk, uint8_t keyid);
static size_t rf_2a4m1_igtk_kde_build(uint8_t out[RF_2A4M1_IGTK_KDE_LEN], const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                             uint16_t key_id, uint64_t ipn);
static size_t rf_2a4m1_put_data_hdr(struct rf_2a4m1_sme *s, uint8_t *f, uint16_t seq_ctrl);
static size_t rf_2a4m1_rsn_kde_build(uint8_t *out, size_t cap, const uint8_t *rsne, size_t rsne_len);
static size_t rf_2a4m1_sme_ap_append_rsnxe(struct rf_2a4m1_sme *s, uint8_t *f, size_t cap, size_t n);
static size_t rf_2a4m1_sme_owe_dh_ie_build(uint8_t *out, size_t cap, const uint8_t pub_xy[RF_2A4M1_P256_POINT_LEN]);
static size_t rf_2a4m1_sme_sae_confirm_build(struct rf_2a4m1_sme *s, uint16_t sc, uint8_t *f, size_t cap);
static uint16_t rf_2a4m1_pmf_negotiate_ies(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t len);
static uint16_t rf_2a4m1_sme_cap_info(void);
static uint16_t rf_2a4m1_sme_ki_m2(const struct rf_2a4m1_sme *s);
static uint16_t rf_2a4m1_sme_ki_m4(const struct rf_2a4m1_sme *s);
static uint16_t rf_2a4m1_sme_next_seq(struct rf_2a4m1_sme *s);
static uint16_t rf_2a4m1_sme_rsn_caps(const struct rf_2a4m1_sme *s);
static uint64_t rf_2a4m1_get_pn48(const uint8_t *p);
static uint8_t rf_2a4m1_addts_ac_up(uint8_t ac);
static uint8_t rf_2a4m1_sme_oci_op_class(uint8_t chan);
static uint8_t rf_2a4m1_sme_rsn_akm(const struct rf_2a4m1_sme *s);
static void rf_2a4m1_addts_ap_on_req(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_addts_on_delts(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_addts_sta_on_resp(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_ba_on_addba_req(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_ba_on_delba(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_ba_recip_deliver(void *ctx, uint16_t sn);
static void rf_2a4m1_eapol_compute_mic_ptk(struct rf_2a4m1_sme *s, const uint8_t *ptk, uint8_t mic[RF_2A4M1_SME_MIC_LEN],
                                  const uint8_t *pdu, size_t pdu_len);
static void rf_2a4m1_eapol_set_mic_ptk(struct rf_2a4m1_sme *s, const uint8_t *ptk, uint8_t *pdu, size_t pdu_len);
static void rf_2a4m1_ft_ap_on_auth1(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src, const uint8_t *body, size_t len);
static void rf_2a4m1_ft_ap_on_ds_request(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_ft_ap_on_reassoc(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_ft_fill_fte(struct rf_2a4m1_sme *s, struct rf_2a4m1_ft_fte *f, bool set_anonce, bool set_snonce,
                        const rf_2a4m1_mac_addr *r1kh);
static void rf_2a4m1_ft_sta_on_auth2(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_ft_sta_on_ds_response(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_ft_sta_on_reassoc(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_ft_tx(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *payload, size_t plen);
static void rf_2a4m1_ft_tx_auth1(struct rf_2a4m1_sme *s);
static void rf_2a4m1_ft_tx_auth2(struct rf_2a4m1_sme *s);
static void rf_2a4m1_ft_tx_ds_request(struct rf_2a4m1_sme *s);
static void rf_2a4m1_ft_tx_reassoc(struct rf_2a4m1_sme *s, uint8_t type, uint8_t seq, const rf_2a4m1_mac_addr *r1kh,
                          const uint8_t *extra, size_t extra_len);
static void rf_2a4m1_gencap_default_ht_cap(struct rf_2a4m1_ht_cap *c);
static void rf_2a4m1_gencap_default_ht_oper(struct rf_2a4m1_ht_oper *o);
static void rf_2a4m1_gencap_scan_ies(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t len, bool sta);
static void rf_2a4m1_pmf_ap_on_spurious_reassoc(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src);
static void rf_2a4m1_put_pn48(uint8_t *o, uint64_t pn)          /* big-endian, PN[0] = MSB */;
static void rf_2a4m1_qos_apply_lmac(struct rf_2a4m1_sme *s);
static void rf_2a4m1_rsne_capture(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
static void rf_2a4m1_rx_bss_announce(struct rf_2a4m1_sme *s, const struct rf_2a4m1_mgmt_hdr *h);
static void rf_2a4m1_rx_data(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len);
static void rf_2a4m1_rx_dot11_mgmt(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len, const struct rf_2a4m1_mgmt_hdr *h);
static void rf_2a4m1_rx_qos_data(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len);
static void rf_2a4m1_rx_robust_mgmt(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len);
static void rf_2a4m1_sa_query_sta_respond(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len);
static void rf_2a4m1_sa_query_tx(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *body, size_t body_len);
static void rf_2a4m1_sme_data_keys_wipe(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_demux(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *in, size_t len);
static void rf_2a4m1_sme_derive_ptk(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_derive_ptk_into(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_SME_PTK_LEN]);
static void rf_2a4m1_sme_fill_tx_params(struct rf_2a4m1_tx_params *tp, uint8_t ac, uint8_t tid);
static void rf_2a4m1_sme_group_keys_wipe(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_hal_rx(struct rf_2a4m1_hal *h, const struct rf_2a4m1_rxinfo *rx, void *ctx);
static void rf_2a4m1_sme_install_data_key(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_rekey_abort(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_sae_enter_authed(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_sae_retx_arm(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_sae_retx_disarm(struct rf_2a4m1_sme *s);
static void rf_2a4m1_sme_sae_rx_auth(struct rf_2a4m1_sme *s, const struct rf_2a4m1_mgmt_hdr *h);
static void rf_2a4m1_sta_on_m1(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len);
static void rf_2a4m1_sta_tx_m2(struct rf_2a4m1_sme *s, const uint8_t *m2_ptk, uint64_t replay);
static void rf_2a4m1_tdls_encap_tx(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len);
static void rf_2a4m1_tdls_reset(struct rf_2a4m1_sme *s);
static void rf_2a4m1_tdls_sta_deliver(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len);
static void rf_2a4m1_tx_action_dot11(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len);
static void rf_2a4m1_tx_assoc_req(struct rf_2a4m1_sme *s);
static void rf_2a4m1_tx_assoc_resp(struct rf_2a4m1_sme *s);
static void rf_2a4m1_tx_eapol(struct rf_2a4m1_sme *s, uint16_t key_info, uint16_t key_len, uint64_t replay,
                     const uint8_t *nonce, const uint8_t *key_data,
                     uint16_t key_data_len);
static void rf_2a4m1_tx_eapol_ptk(struct rf_2a4m1_sme *s, const uint8_t *mic_ptk, uint16_t key_info,
                         uint16_t key_len, uint64_t replay, const uint8_t *nonce,
                         const uint8_t *key_data, uint16_t key_data_len);
static void rf_2a4m1_tx_mgmt(struct rf_2a4m1_sme *s, uint8_t type);
static void rf_2a4m1_tx_mgmt_ie(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *ie, size_t ie_len);
static void rf_2a4m1_tx_mgmt_to(struct rf_2a4m1_sme *s, uint8_t type, const rf_2a4m1_mac_addr *da,
                       const uint8_t *ie, size_t ie_len);
static void rf_2a4m1_tx_raw(struct rf_2a4m1_sme *s, uint8_t *f, size_t len);
static void rf_2a4m1_tx_raw_ac(struct rf_2a4m1_sme *s, uint8_t *f, size_t len, uint8_t ac, uint8_t tid);

static uint16_t rf_2a4m1_sme_cap_info(void)
{
	return (uint16_t)(RF_2A4M1_WLAN_CAPABILITY_ESS | RF_2A4M1_WLAN_CAPABILITY_SHORT_PREAMBLE |
	                  RF_2A4M1_WLAN_CAPABILITY_PRIVACY);
}

static uint16_t rf_2a4m1_sme_next_seq(struct rf_2a4m1_sme *s)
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

static void rf_2a4m1_sme_install_data_key(struct rf_2a4m1_sme *s)
{
	const uint8_t *tk = &s->ptk[RF_2A4M1_SME_TK_OFF];
	if (s->data_key_valid && rf_2a4m1_bytes_eq(s->installed_tk, tk, RF_2A4M1_SME_TK_LEN))
		return;                          /* same TK re-installed → keep the RX replay state */
	rf_2a4m1_pn_replay_reset(&s->data_rx_replay);
	s->data_tx_pn = 0;
	memcpy(s->installed_tk, tk, RF_2A4M1_SME_TK_LEN);
	s->data_key_valid = true;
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
		memcpy(&out[RF_2A4M1_EO_NONCE], nonce, RF_2A4M1_SME_NONCE_LEN);  /* full 32-octet Key Nonce */
	/* Key IV / RSC / Reserved / MIC stay zero (MIC filled later via sme_crypto) */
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
	/* Accept EAPOL v1 (legacy) and v2 (802.1X-2004) — SoftMAC does not filter
	 * version and hostapd has shipped both; only the type/descriptor are load-bearing. */
	if ((in[RF_2A4M1_EO_VERSION] != 1 && in[RF_2A4M1_EO_VERSION] != RF_2A4M1_EAPOL_VERSION) ||
	    in[RF_2A4M1_EO_PKTTYPE] != RF_2A4M1_EAPOL_TYPE_KEY)
		return false;
	if (in[RF_2A4M1_EO_DESCTYPE] != RF_2A4M1_EAPOL_DESC_RSN)
		return false;
	uint16_t kdl = rf_2a4m1_get_be16(&in[RF_2A4M1_EO_KEYDATALEN]);
	if ((size_t)RF_2A4M1_EAPOL_FIXED_LEN + kdl > len)   /* declared Key Data must fit */
		return false;
	if (key_info)
		*key_info = rf_2a4m1_get_be16(&in[RF_2A4M1_EO_KEYINFO]);
	if (replay)
		*replay = rf_2a4m1_get_be64(&in[RF_2A4M1_EO_REPLAY]);
	if (nonce)
		memcpy(nonce, &in[RF_2A4M1_EO_NONCE], RF_2A4M1_SME_NONCE_LEN);
	if (key_data) {
		if (kdl > key_data_cap)   /* KDE larger than the caller's buffer — reject, don't truncate (F1) */
			return false;
		if (kdl)
			memcpy(key_data, &in[RF_2A4M1_EO_KEYDATA], kdl);
	}
	if (key_data_len)             /* only the fits-in-buffer length is ever reported */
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
	memcpy(tmp, pdu, pdu_len);
	memset(&tmp[RF_2A4M1_EO_MIC], 0, RF_2A4M1_EAPOL_MIC_LEN);
	rf_2a4m1_eapol_compute_mic_ptk(s, ptk, mic, tmp, pdu_len);
	return rf_2a4m1_bytes_eq(mic, &pdu[RF_2A4M1_EO_MIC], RF_2A4M1_SME_MIC_LEN);
}

static bool rf_2a4m1_eapol_mic_ok(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len)
{
	return rf_2a4m1_eapol_mic_ok_ptk(s, s->ptk, pdu, pdu_len);
}

static bool rf_2a4m1_bytes_lt(const uint8_t *a, const uint8_t *b, size_t n)
{
	size_t i;
	for (i = 0; i < n; i++) {
		if (a[i] < b[i]) return true;
		if (a[i] > b[i]) return false;
	}
	return false;
}

static void rf_2a4m1_sme_derive_ptk_into(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_SME_PTK_LEN])
{
	if (s->akm == RF_2A4M1_SME_AKM_SAE || s->akm == RF_2A4M1_SME_AKM_OWE) {
		uint8_t ctx[2 * RF_2A4M1_ETH_ALEN + 2 * RF_2A4M1_SME_NONCE_LEN];
		const uint8_t *lo = s->self.a, *hi = s->peer.a;
		const uint8_t *nlo = s->anonce, *nhi = s->snonce;
		if (rf_2a4m1_bytes_lt(s->peer.a, s->self.a, RF_2A4M1_ETH_ALEN)) {
			lo = s->peer.a; hi = s->self.a;
		}
		if (rf_2a4m1_bytes_lt(s->snonce, s->anonce, RF_2A4M1_SME_NONCE_LEN)) {
			nlo = s->snonce; nhi = s->anonce;
		}
		memcpy(ctx, lo, RF_2A4M1_ETH_ALEN);
		memcpy(ctx + RF_2A4M1_ETH_ALEN, hi, RF_2A4M1_ETH_ALEN);
		memcpy(ctx + 2 * RF_2A4M1_ETH_ALEN, nlo, RF_2A4M1_SME_NONCE_LEN);
		memcpy(ctx + 2 * RF_2A4M1_ETH_ALEN + RF_2A4M1_SME_NONCE_LEN, nhi, RF_2A4M1_SME_NONCE_LEN);
		rf_2a4m1_ieee80211_kdf_length(s->pmk, RF_2A4M1_SME_PMK_LEN, "Pairwise key expansion", 22,
		                     ctx, sizeof ctx, out, 384);
		return;
	}
	s->crypto->kdf(out, s->pmk, s->anonce, s->snonce, &s->self, &s->peer);
}

static void rf_2a4m1_sme_derive_ptk(struct rf_2a4m1_sme *s) { rf_2a4m1_sme_derive_ptk_into(s, s->ptk); }

static void rf_2a4m1_sme_rekey_abort(struct rf_2a4m1_sme *s)
{
	rf_2a4m1_crypto_wipe(s->rekey_ptk, sizeof s->rekey_ptk);
	s->rekey_replay = 0;
	s->rekey_pending = false;
}

static void rf_2a4m1_sme_group_keys_wipe(struct rf_2a4m1_sme *s)
{
	rf_2a4m1_pmf_igtk_wipe(&s->igtk);
	rf_2a4m1_pmf_igtk_wipe(&s->bigtk);
	rf_2a4m1_wnm_sleep_sta_wipe(&s->wnm_sta);
	rf_2a4m1_wnm_sleep_ap_wipe(&s->wnm_ap);
	(void)s;
}

static void rf_2a4m1_sme_data_keys_wipe(struct rf_2a4m1_sme *s)
{
	rf_2a4m1_crypto_wipe(s->ptk, sizeof s->ptk);
	rf_2a4m1_crypto_wipe(s->gtk, sizeof s->gtk);
	s->ptk_installed = false;
	s->gtk_installed = false;
	rf_2a4m1_crypto_wipe(s->ft_ptk, sizeof s->ft_ptk);
	rf_2a4m1_crypto_wipe(s->ft_ptk_name, sizeof s->ft_ptk_name);
	s->ft_reassoc_armed = false;
}

static bool rf_2a4m1_sme_akm_wpa3(const struct rf_2a4m1_sme *s)
{
	return s->akm == RF_2A4M1_SME_AKM_SAE || s->akm == RF_2A4M1_SME_AKM_OWE;
}

static uint16_t rf_2a4m1_sme_ki_m2(const struct rf_2a4m1_sme *s)
{
	return rf_2a4m1_sme_akm_wpa3(s) ? RF_2A4M1_SME_KI_M2_WPA3 : RF_2A4M1_SME_KI_M2;
}

static uint16_t rf_2a4m1_sme_ki_m4(const struct rf_2a4m1_sme *s)
{
	return rf_2a4m1_sme_akm_wpa3(s) ? RF_2A4M1_SME_KI_M4_WPA3 : RF_2A4M1_SME_KI_M4;
}

static uint8_t rf_2a4m1_sme_rsn_akm(const struct rf_2a4m1_sme *s)
{
	if (s->akm == RF_2A4M1_SME_AKM_SAE) return RF_2A4M1_PMF_AKM_SAE;
	if (s->akm == RF_2A4M1_SME_AKM_OWE) return RF_2A4M1_PMF_AKM_OWE;
	(void)s; return RF_2A4M1_PMF_AKM_PSK;
}

static uint16_t rf_2a4m1_sme_rsn_caps(const struct rf_2a4m1_sme *s)
{
	uint16_t caps = rf_2a4m1_pmf_mode_caps((enum rf_2a4m1_pmf_mode)s->rf_2a4m1_pmf_mode);

	if (s->ocv_enabled)
		caps |= RF_2A4M1_PMF_RSN_CAP_OCVC;
	return caps;
}

static const uint8_t rf_2a4m1_rsnxe_h2e[] = { 0xf4, 0x01, 0x20 };

static size_t rf_2a4m1_sme_owe_dh_ie_build(uint8_t *out, size_t cap, const uint8_t pub_xy[RF_2A4M1_P256_POINT_LEN])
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

static bool rf_2a4m1_sme_owe_on_assoc_resp(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t ies_len)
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

__attribute__((warn_unused_result))
static bool rf_2a4m1_sme_gen_material(struct rf_2a4m1_sme *s, uint8_t *dst, size_t n, uint64_t salt)
{
	(void)s; (void)salt;
	return rf_2a4m1_crypto_random_bytes(dst, n);
}

static size_t rf_2a4m1_gtk_kde_build(uint8_t out[RF_2A4M1_GTK_KDE_LEN], const uint8_t *gtk, uint8_t keyid)
{
	out[0] = 0xdd;
	out[1] = 22;                 /* length after this field: OUI(3)+dt(1)+keyinfo(2)+GTK(16) */
	out[2] = 0x00; out[3] = 0x0f; out[4] = 0xac;
	out[5] = 0x01;               /* KDE data type = GTK */
	out[6] = (uint8_t)(keyid & 0x03);   /* KeyID (bits 0-1); Tx (bit 2) = 0 */
	out[7] = 0x00;               /* reserved */
	memcpy(&out[8], gtk, RF_2A4M1_SME_GTK_LEN);
	return RF_2A4M1_GTK_KDE_LEN;
}

static bool rf_2a4m1_gtk_kde_parse(const uint8_t *in, size_t len, uint8_t gtk[RF_2A4M1_SME_GTK_LEN])
{
	/* OUI(3)+dt(1)+keyinfo(2)+GTK(16) => in[1] == 22. Reject rather than truncate a KDE whose
	 * key exceeds CCMP-128's 16-byte GTK (e.g. a 32-byte GCMP/CCMP-256 GTK) — only 128-bit is
	 * negotiated today, so a longer key means a wrong install, not a silent 16-byte copy. */
	if (len < RF_2A4M1_GTK_KDE_LEN || in[0] != 0xdd || in[1] != 22)
		return false;
	if (in[2] != 0x00 || in[3] != 0x0f || in[4] != 0xac || in[5] != 0x01)
		return false;
	memcpy(gtk, &in[8], RF_2A4M1_SME_GTK_LEN);
	return true;
}

static bool rf_2a4m1_gtk_kde_find(const uint8_t *kd, size_t len, uint8_t gtk[RF_2A4M1_SME_GTK_LEN])
{
	size_t off = 0;
	while (off + 2 <= len) {
		uint8_t t = kd[off], l = kd[off + 1];
		size_t klen = (size_t)2 + l;
		if (t == 0x00)
			break;                          /* pad / end */
		if (off + klen > len)
			break;
		if (t == 0xdd && rf_2a4m1_gtk_kde_parse(kd + off, klen, gtk))
			return true;
		off += klen;
	}
	return false;
}

static size_t rf_2a4m1_rsn_kde_build(uint8_t *out, size_t cap, const uint8_t *rsne, size_t rsne_len)
{
	size_t body, tot;

	if (!rsne || rsne_len < 2 || rsne[0] != RF_2A4M1_PMF_EID_RSN)
		return 0;
	body = rsne_len - 2;                       /* the RSNE without its id+len */
	tot = (size_t)2 + 3 + 1 + body;
	if (body == 0 || tot > cap || tot > RF_2A4M1_SME_KDE_MAX)
		return 0;
	out[0] = 0xdd;
	out[1] = (uint8_t)(3 + 1 + body);
	out[2] = 0x00; out[3] = 0x0f; out[4] = 0xac;
	out[5] = RF_2A4M1_PMF_EID_RSN;                      /* the RSN datatype, EID 48 */
	memcpy(out + 6, rsne + 2, body);
	return tot;
}

static bool rf_2a4m1_rsn_bytes_equal(const uint8_t *a, const uint8_t *b, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++)
		if (a[i] != b[i])
			return false;
	return true;
}

static void rf_2a4m1_rsne_capture(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	size_t n = len < sizeof s->dbg_m3_kde ? len : sizeof s->dbg_m3_kde;
	size_t i;

	s->dbg_m3_kde_len = (uint8_t)(len > 255 ? 255 : len);
	for (i = 0; i < n; i++)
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

static size_t rf_2a4m1_igtk_kde_build(uint8_t out[RF_2A4M1_IGTK_KDE_LEN], const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                             uint16_t key_id, uint64_t ipn)
{
	out[0] = 0xdd;
	out[1] = 28;                 /* OUI(3)+dt(1)+KeyID(2)+IPN(6)+IGTK(16) */
	out[2] = 0x00; out[3] = 0x0f; out[4] = 0xac;
	out[5] = 0x09;               /* KDE data type = IGTK */
	out[6] = (uint8_t)key_id; out[7] = (uint8_t)(key_id >> 8);   /* KeyID, little-endian */
	for (int i = 0; i < 6; i++)
		out[8 + i] = (uint8_t)(ipn >> (8 * i));                 /* IPN (6 octets, LE) */
	memcpy(&out[14], igtk, RF_2A4M1_BIP_IGTK_LEN);
	return RF_2A4M1_IGTK_KDE_LEN;
}

static bool rf_2a4m1_igtk_kde_find(const uint8_t *kd, size_t len, uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                          uint16_t *key_id, uint64_t *ipn)
{
	size_t off = 0;
	while (off + 2 <= len) {
		uint8_t t = kd[off], l = kd[off + 1];
		size_t klen = (size_t)2 + l;
		if (t == 0x00)
			break;                          /* pad / end */
		if (off + klen > len)
			break;
		/* IGTK KDE: dd len 00-0f-ac-09 KeyID(2)|IPN(6)|IGTK(16) → l == 28. */
		if (t == 0xdd && l == 28 &&
		    kd[off + 2] == 0x00 && kd[off + 3] == 0x0f &&
		    kd[off + 4] == 0xac && kd[off + 5] == 0x09) {
			if (key_id)
				*key_id = (uint16_t)(kd[off + 6] | ((uint16_t)kd[off + 7] << 8));
			uint64_t p = 0;
			for (int i = 0; i < 6; i++)
				p |= (uint64_t)kd[off + 8 + i] << (8 * i);
			if (ipn)
				*ipn = p;
			memcpy(igtk, &kd[off + 14], RF_2A4M1_BIP_IGTK_LEN);
			return true;
		}
		off += klen;
	}
	return false;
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

static void rf_2a4m1_tx_raw(struct rf_2a4m1_sme *s, uint8_t *f, size_t len)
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
	size_t n = 0;

	if (ie_len > 240)
		return;
	switch (type) {
	case RF_2A4M1_F_PROBE_REQ:
		/* A scan: DA and BSSID are both the target (a directed probe) or both broadcast (the
		 * wildcard probe every AP answers) when no BSSID was requested. */
		n = rf_2a4m1_mgmt_build_probe_req(f, sizeof f, da, &s->self, da, sc,
		                         s->ssid, s->ssid_len, rf_2a4m1_supp_rates_11g, sizeof rf_2a4m1_supp_rates_11g);
		break;
	case RF_2A4M1_F_PROBE_RESP:
		n = rf_2a4m1_mgmt_build_probe_resp(f, sizeof f, da, &s->self, sc, /*timestamp=*/0,
		                          /*beacon_int=*/100, rf_2a4m1_sme_cap_info(), s->ssid, s->ssid_len,
		                          s->channel, rf_2a4m1_supp_rates_11g, sizeof rf_2a4m1_supp_rates_11g, NULL, 0);
		n = rf_2a4m1_sme_ap_append_rsnxe(s, f, sizeof f, n);
		break;
	case RF_2A4M1_F_BEACON:
		n = rf_2a4m1_mgmt_build_beacon(f, sizeof f, &s->self, sc, /*timestamp=*/0, /*beacon_int=*/100,
		                      rf_2a4m1_sme_cap_info(), s->ssid, s->ssid_len, s->channel,
		                      rf_2a4m1_supp_rates_11g, sizeof rf_2a4m1_supp_rates_11g, NULL, 0);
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
		n = rf_2a4m1_mgmt_build_assoc_req(f, sizeof f, da, &s->self, sc, rf_2a4m1_sme_cap_info(),
		                         RF_2A4M1_SME_LISTEN_INTERVAL, s->ssid, s->ssid_len,
		                         rf_2a4m1_supp_rates_11g, sizeof rf_2a4m1_supp_rates_11g,
		                         /*rsn=*/NULL, 0, ie, (uint8_t)ie_len);
		break;
	case RF_2A4M1_F_ASSOC_RESP:
		n = rf_2a4m1_mgmt_build_assoc_resp(f, sizeof f, da, &s->self, sc, rf_2a4m1_sme_cap_info(),
		                          RF_2A4M1_WLAN_STATUS_SUCCESS, RF_2A4M1_SME_AP_AID,
		                          rf_2a4m1_supp_rates_11g, sizeof rf_2a4m1_supp_rates_11g, ie, (uint8_t)ie_len);
		break;
	default:
		return;
	}
	if (n)
		rf_2a4m1_tx_raw(s, f, n);
}

static void rf_2a4m1_tx_mgmt_ie(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *ie, size_t ie_len)
{
	rf_2a4m1_tx_mgmt_to(s, type, &s->peer, ie, ie_len);
}

static void rf_2a4m1_tx_mgmt(struct rf_2a4m1_sme *s, uint8_t type) { rf_2a4m1_tx_mgmt_ie(s, type, NULL, 0); }

static bool rf_2a4m1_qos_scan_ies(const uint8_t *ies, size_t len,
                         bool *saw_wmm_info, struct rf_2a4m1_edca_param *edca_out, bool *saw_edca)
{
	*saw_wmm_info = false;
	*saw_edca = false;
	const uint8_t *p = ies;
	size_t rem = len;
	while (rem >= 2) {
		uint8_t eid = p[0], elen = p[1];
		if ((size_t)2 + elen > rem)
			break;                                  /* declared length overruns -> stop */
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

static void rf_2a4m1_qos_apply_lmac(struct rf_2a4m1_sme *s)
{
	struct rf_2a4m1_lmac_cfg cfg;
	memset(&cfg, 0, sizeof cfg);
	rf_2a4m1_edca_fill_lmac_defaults(cfg.ac);          /* 802.11 default EDCA (BK,BE,VI,VO) */
	rf_2a4m1_edca_apply_to_lmac(&s->edca, cfg.ac);     /* overlay the AP's advertised parameters */
	cfg.sifs_us = 10;
	cfg.slot_us = 9;
	cfg.auto_resp = true;
	rf_2a4m1_hal_set_lower_mac(s->rf_2a4m1_hal, &cfg);
}

static void rf_2a4m1_gencap_default_ht_cap(struct rf_2a4m1_ht_cap *c)
{
	memset(c, 0, sizeof *c);
	c->cap_info = HT_CAP_SUP_WIDTH_20_40 | HT_CAP_SGI_20 | HT_CAP_SGI_40;
	c->mcs_set[0] = 0xff;                 /* MCS 0-7 (one spatial stream) */
}

static void rf_2a4m1_gencap_default_ht_oper(struct rf_2a4m1_ht_oper *o)
{
	memset(o, 0, sizeof *o);
	o->primary_chan = 1;
	o->basic_mcs_set[0] = 0xff;
}

static void rf_2a4m1_gencap_scan_ies(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t len, bool sta)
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

static size_t rf_2a4m1_gencap_build_caps(struct rf_2a4m1_sme *s, uint8_t *ie, size_t cap, size_t n)
{
	if (s->ht_advertise) {
		struct rf_2a4m1_ht_cap c; rf_2a4m1_gencap_default_ht_cap(&c);
		n += rf_2a4m1_ht_cap_build(&ie[n], cap - n, &c);
	}
	return n;
}

static size_t rf_2a4m1_gencap_build_opers(struct rf_2a4m1_sme *s, uint8_t *ie, size_t cap, size_t n)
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

static void rf_2a4m1_tx_assoc_req(struct rf_2a4m1_sme *s)
{
	uint8_t ie[240];   
	size_t n = 0;
	/* Always emit RSNE first (SoftMAC / hostapd order: RSN before WMM).
	 * AKM = PSK or SAE; caps follow local pmf_mode (SAE forces REQUIRED). */
	n += rf_2a4m1_pmf_rsne_build(&ie[n], sizeof ie - n,
	                    rf_2a4m1_sme_rsn_caps(s),
	                    rf_2a4m1_sme_rsn_akm(s));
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
	if (s->rf_2a4m1_pmf_mode != RF_2A4M1_PMF_MODE_DISABLED)
		n += rf_2a4m1_pmf_rsne_build(&ie[n], sizeof ie - n,
		                    rf_2a4m1_pmf_mode_caps((enum rf_2a4m1_pmf_mode)s->rf_2a4m1_pmf_mode), RF_2A4M1_PMF_AKM_PSK);
	n = rf_2a4m1_gencap_build_opers(s, ie, sizeof ie, n);   
	if (n)
		rf_2a4m1_tx_mgmt_ie(s, RF_2A4M1_F_ASSOC_RESP, ie, n);
	else
		rf_2a4m1_tx_mgmt(s, RF_2A4M1_F_ASSOC_RESP);
}

static void rf_2a4m1_tx_action_dot11(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len)
{
	uint8_t hdr[24], out[256];
	uint16_t sc = rf_2a4m1_sme_next_seq(s);
	size_t n;

	if (!body || body_len == 0 || body_len > 200)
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
		n = rf_2a4m1_ccmp_encrypt(out, sizeof out, hdr, 24, body, body_len,
		                 &s->ptk[RF_2A4M1_SME_TK_OFF], 0, ++s->mgmt_tx_pn);
		if (!n)
			return;
		rf_2a4m1_tx_raw(s, out, n);
		return;
	}
	if (24 + body_len > sizeof out)
		return;
	memcpy(out, hdr, 24);
	memcpy(out + 24, body, body_len);
	rf_2a4m1_tx_raw(s, out, 24 + body_len);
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
			uint16_t caps = 0; bool gm = false;
			if (rf_2a4m1_pmf_rsne_parse(p, (size_t)2 + elen, &caps, &gm)) {
				s->pmf_peer_caps = caps;
				s->dbg_pmf_rsne++;
				s->dbg_pmf_caps = caps;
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

					if (rf_2a4m1_pmf_caps_ocvc(caps) && rf_2a4m1_pmf_oci_freq_mhz(oc, s->channel, &f_mhz)) {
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

static void rf_2a4m1_rx_robust_mgmt(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len)
{
	uint16_t fc = (uint16_t)(frame[0] | ((uint16_t)frame[1] << 8));
	const uint8_t *body = frame + RF_2A4M1_BIP_MGMT_HDR_LEN;
	size_t body_len = len - RF_2A4M1_BIP_MGMT_HDR_LEN;
	if (!rf_2a4m1_pmf_is_robust_mgmt(fc, body, body_len))
		return;                                     /* not a robust mgmt frame — policy N/A */
	/* Protected iff the frame ends in a well-formed MME (EID 76, Len 16) — the BIP group-mgmt MIC. */
	bool protectd = body_len >= RF_2A4M1_BIP_MMIE_LEN &&
	                frame[len - RF_2A4M1_BIP_MMIE_LEN]     == RF_2A4M1_BIP_MMIE_EID &&
	                frame[len - RF_2A4M1_BIP_MMIE_LEN + 1] == RF_2A4M1_BIP_MMIE_BODY;
	if (s->mfp_active && !protectd) {
		/* the tested drop policy: an unprotected robust mgmt frame under an active MFP SA is dropped. */
		if (!rf_2a4m1_pmf_rx_unprotected_ok(fc, body, body_len, s->mfp_active)) {
			s->mgmt_unprot_dropped++;
			return;                                 /* never acted on */
		}
	}
	if (protectd) {
		/* verify the MME MIC + IPN replay under the installed IGTK; a forgery / replay is dropped.
		 * Refused frames are counted BY REASON as well as in the aggregate: MIC-fail versus
		 * replay-versus-malformed is the difference between "a jammer" and "someone who holds the
		 * IGTK", and the aggregate mgmt_prot_badmic stays exactly what it was for every existing
		 * consumer of it. */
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
	/* honored: a Deauth / Disassoc that survived the policy tears the association down. */
	uint8_t subtype = (uint8_t)((fc >> 4) & 0xf);
	if (subtype == RF_2A4M1_PMF_STYPE_DEAUTH || subtype == RF_2A4M1_PMF_STYPE_DISASSOC) {
		/* Source binding. This path does NOT go through sme_demux — sme_rx_mgmt calls us
		 * directly — so the central source gate there does not cover it, and the check belongs
		 * HERE, in the callee that both call sites reach.
		 *
		 * Without an active MFP SA a Deauth cannot be AUTHENTICATED; honoring an unprotected one
		 * is the documented legacy behaviour and is not what this changes. But "cannot be
		 * authenticated" is not "accept from anyone" — the frame must still CLAIM to come from
		 * the AP we are associated to. A Deauth whose transmitter is not our peer is not a
		 * teardown of OUR association; it is another cell's frame, or an attacker who did not
		 * even trouble to spoof the address. addr2 is the transmitter, at offset 10 (FC 2, Dur 2,
		 * A1 6), well inside the BIP_MGMT_HDR_LEN==24 both callers guarantee. */
		rf_2a4m1_mac_addr ta;
		memcpy(ta.a, frame + 10, RF_2A4M1_ETH_ALEN);
		if (!rf_2a4m1_mac_is_zero(&s->peer) && !rf_2a4m1_mac_eq(&ta, &s->peer))
			return;
		/* Destination binding (addr1 = RA, offset 4, same 24-octet header). The addr2
		 * gate proves the frame CLAIMS our AP as transmitter; it says nothing about who
		 * the frame is FOR. A Deauth/Disassoc that actually terminates OUR association is
		 * individually addressed to us — RA == our own MAC. Two RAs must NOT tear this
		 * association down:
		 *   - a group/broadcast RA (ff:ff:… or any multicast): the classic broadcast-Deauth
		 *     flood. An attacker only needs the public BSSID in addr2 to pass the gate above,
		 *     so without this the addr2 fix leaves the broadcast DoS wide open (audit W3).
		 *   - an RA that is a DIFFERENT individual STA: the frame is another STA's teardown
		 *     that happens to transit our air; not ours to honor.
		 * EXCEPTION — a BIP-protected group frame (protectd) already verified its MME under
		 * our IGTK above, so it is AUTHENTICATED as from the AP; a spec-valid group-addressed
		 * protected Deauth (RA = group) is legitimately ours to honor and only the AP holds
		 * the IGTK to forge it. The RA==self requirement therefore applies to the
		 * unauthenticated (unprotected) path only. */
		if (!protectd) {
			rf_2a4m1_mac_addr ra;
			memcpy(ra.a, frame + 4, RF_2A4M1_ETH_ALEN);
			if (!rf_2a4m1_mac_eq(&ra, &s->self))
				return;
		}
		/* A STA acts on a Deauth/Disassoc only once it actually HAS an
		 * association to tear down. While still discovering / authenticating
		 * (state < SME_ASSOCED) the frame is a stray -- another cell's
		 * broadcast Disassoc, or one aimed at a different STA on the same
		 * channel -- and honoring it resets the connecting STA all the way to
		 * SME_INIT, after which the SCANNING->authenticate step (gated on the
		 * SME state) ignores every subsequent probe-response and the
		 * association silently stalls. This is the intermittent connect
		 * failure: a single stray Disassoc landing in the ~10 s connect
		 * window aborts an otherwise-good association (auth is never sent).
		 * An associated STA (>= SME_ASSOCED) still tears down normally. */
		if (s->role == RF_2A4M1_SME_ROLE_STA && s->state < RF_2A4M1_SME_ASSOCED)
			return;
		s->mgmt_prot_honored++;
		/* The LINK-LOSS record . This is the ONLY site that tears an
		 * association down on a PEER's request, and until now it left no trace
		 * of the event or its cause: a host driver that owns its own association
		 * reporting could not tell userspace the link was gone. Record the
		 * monotonic edge plus what the peer actually said — the 802.11 reason
		 * code is the first two body octets of both subtypes (and stays the
		 * first two under BIP, whose MME is appended, not prepended). */
		s->link_lost_seq++;
		s->link_lost_subtype = subtype;
		s->link_lost_protected = protectd ? 1u : 0u;
		s->link_lost_reason = body_len >= 2 ?
			(uint16_t)(body[0] | ((uint16_t)body[1] << 8)) : 0u;
		s->connected = false;
		s->state = RF_2A4M1_SME_INIT;
		rf_2a4m1_sme_rekey_abort(s);   /* drop any in-flight rekey staging on teardown */
		rf_2a4m1_sme_group_keys_wipe(s);   /* R11.2r/C2: the IGTK/BIGTK + WNM-Sleep keys go with it.
		                           * AFTER the pmf_group_verify() above, never before. */
		rf_2a4m1_sme_data_keys_wipe(s);    /* R11.2r/C2: and so do the PTK/GTK/ft_ptk. This site never
		                           * cleared ptk_installed either, so a peer-initiated teardown
		                           * left the RX path believing a live PTK was installed. */
	}
}

static void rf_2a4m1_sa_query_tx(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *body, size_t body_len)
{
	(void)type; /* type was the internal F_* tag; on-air carries category 8 in the body */
	if (body_len > RF_2A4M1_PMF_SA_QUERY_LEN)
		return;
	rf_2a4m1_tx_action_dot11(s, body, body_len);
}

__attribute__((warn_unused_result))
static bool rf_2a4m1_sa_query_gen_tid(struct rf_2a4m1_sme *s, uint16_t *tid)
{
	uint8_t r[2];
	if (!rf_2a4m1_sme_gen_material(s, r, sizeof r, s->nonce_salt ^ 0x5a91u))
		return false;
	uint16_t t = (uint16_t)(((uint16_t)r[0] << 8) | r[1]);
	*tid = t ? t : 1;      /* the wire id must be non-zero; 1 here is a CSPRNG draw, not a counter */
	return true;
}

static void rf_2a4m1_pmf_ap_on_spurious_reassoc(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src)
{
	if (s->role != RF_2A4M1_SME_ROLE_AP || !s->mfp_active || s->state != RF_2A4M1_SME_CONNECTED)
		return;                                     /* only a live MFP association is defended */
	if (!rf_2a4m1_bytes_eq(src->a, s->peer.a, RF_2A4M1_ETH_ALEN))
		return;                                     /* a (Re)Assoc-Req for a different STA — not our SA */
	/* 1. (Re)Assoc-Resp status 30 (comeback) + an Association Comeback Time (1000 TUs). Do NOT tear
	 *    the SA down (s->connected / s->state are left untouched). */
	uint8_t resp[2 + 8];
	rf_2a4m1_put_le16(&resp[0], RF_2A4M1_PMF_STATUS_COMEBACK);
	size_t cb = rf_2a4m1_pmf_comeback_ie_build(&resp[2], sizeof resp - 2, /*comeback_tu=*/1000);
	if (cb) {
		uint8_t f[RF_2A4M1_SME_PFX_LEN + sizeof resp];
		f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(RF_2A4M1_F_REASSOC_RESP);
		memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
		memcpy(&f[RF_2A4M1_SME_PFX_LEN], resp, 2 + cb);
		rf_2a4m1_tx_raw(s, f, RF_2A4M1_SME_PFX_LEN + 2 + cb);
		s->sa_query_comebacks++;
	}
	/* 2. start the SA Query to the genuine STA (the first Request; retransmits on sme_sa_query_tick).
	 *    No entropy -> no Query. The status-30 answer above already stands and the SA is
	 *    untouched, so this is a skipped liveness probe, not a torn-down association. */
	uint8_t q[RF_2A4M1_PMF_SA_QUERY_LEN];
	uint16_t tid;
	if (!rf_2a4m1_sa_query_gen_tid(s, &tid))
		return;
	size_t qn = rf_2a4m1_pmf_sa_query_start(&s->sa_query, q, sizeof q, tid);
	if (qn)
		rf_2a4m1_sa_query_tx(s, RF_2A4M1_F_SA_QUERY_REQ, q, qn);
}

static void rf_2a4m1_sa_query_sta_respond(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len)
{
	uint8_t r[RF_2A4M1_PMF_SA_QUERY_LEN];
	size_t rn = rf_2a4m1_pmf_sa_query_respond(body, body_len, r, sizeof r);
	if (rn)
		rf_2a4m1_sa_query_tx(s, RF_2A4M1_F_SA_QUERY_RESP, r, rn);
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

static size_t rf_2a4m1_put_data_hdr(struct rf_2a4m1_sme *s, uint8_t *f, uint16_t seq_ctrl)
{
	bool ap = (s->role == RF_2A4M1_SME_ROLE_AP);
	f[0] = RF_2A4M1_DOT11_FC0_DATA;
	f[1] = ap ? RF_2A4M1_DOT11_FC1_FROMDS : RF_2A4M1_DOT11_FC1_TODS;
	f[2] = 0; f[3] = 0;                                     /* Duration — the HW fills it */
	memcpy(f + 4,  s->peer.a, RF_2A4M1_ETH_ALEN);                    /* addr1 = RA (BSSID / the STA) */
	memcpy(f + 10, s->self.a, RF_2A4M1_ETH_ALEN);                    /* addr2 = TA (us)              */
	memcpy(f + 16, ap ? s->self.a : s->peer.a, RF_2A4M1_ETH_ALEN);   /* addr3 = SA (AP) / DA (the AP) */
	rf_2a4m1_put_le16(f + 22, seq_ctrl);
	return RF_2A4M1_DOT11_DATA_HDR_LEN;
}

static void rf_2a4m1_tx_eapol_ptk(struct rf_2a4m1_sme *s, const uint8_t *mic_ptk, uint16_t key_info,
                         uint16_t key_len, uint64_t replay, const uint8_t *nonce,
                         const uint8_t *key_data, uint16_t key_data_len)
{
	uint8_t f[RF_2A4M1_SME_FRAME_MAX];
	size_t o = rf_2a4m1_put_data_hdr(s, f, rf_2a4m1_sme_next_seq(s));
	memcpy(f + o, rf_2a4m1_llc_snap_eapol, RF_2A4M1_EAPOL_SNAP_LEN);
	o += RF_2A4M1_EAPOL_SNAP_LEN;
	uint8_t *pdu = &f[o];
	size_t pdu_len = rf_2a4m1_sme_eapol_key_encode(pdu, sizeof(f) - o, key_info,
	                                       key_len, replay, nonce, key_data, key_data_len);
	if (pdu_len == 0)
		return;
	if (key_info & RF_2A4M1_SME_KI_MIC)
		rf_2a4m1_eapol_set_mic_ptk(s, mic_ptk, pdu, pdu_len);
	rf_2a4m1_tx_raw(s, f, o + pdu_len);
}

static void rf_2a4m1_tx_eapol(struct rf_2a4m1_sme *s, uint16_t key_info, uint16_t key_len, uint64_t replay,
                     const uint8_t *nonce, const uint8_t *key_data,
                     uint16_t key_data_len)
{
	rf_2a4m1_tx_eapol_ptk(s, s->ptk, key_info, key_len, replay, nonce, key_data, key_data_len);
}

static const uint8_t rf_2a4m1_tdls_snap_hdr[RF_2A4M1_TDLS_SNAP_LEN] = { 0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00, 0x89, 0x0D };

__attribute__((warn_unused_result))
static bool rf_2a4m1_tdls_gen_nonce32(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_TDLS_NONCE_LEN], uint64_t salt)
{
	return rf_2a4m1_sme_gen_material(s, out, RF_2A4M1_TDLS_NONCE_LEN, salt);
}

static void rf_2a4m1_tdls_encap_tx(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len)
{
	if (s->state != RF_2A4M1_SME_CONNECTED || body_len == 0 || body_len > RF_2A4M1_TDLS_BODY_MAX)
		return;
	uint8_t f[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN + RF_2A4M1_TDLS_SNAP_LEN + RF_2A4M1_TDLS_BODY_MAX + RF_2A4M1_SME_MIC_LEN];
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(RF_2A4M1_F_DATA);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_put_pn48(&f[RF_2A4M1_SME_PFX_LEN], ++s->data_tx_pn);                /* fresh per-frame 48-bit PN */
	memcpy(&f[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN], rf_2a4m1_tdls_snap_hdr, RF_2A4M1_TDLS_SNAP_LEN);
	memcpy(&f[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN + RF_2A4M1_TDLS_SNAP_LEN], body, body_len);
	size_t blen = RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN + RF_2A4M1_TDLS_SNAP_LEN + body_len;
	/* encrypt-then-MAC: the payload is enciphered first, so the MIC below covers CIPHERTEXT. */
	s->crypto->data_crypt(&f[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN], RF_2A4M1_TDLS_SNAP_LEN + body_len,
	                      &s->ptk[RF_2A4M1_SME_TK_OFF], &s->self, s->data_tx_pn);
	s->crypto->mic(&f[blen], &s->ptk[RF_2A4M1_SME_TK_OFF], f, blen);    /* MIC over [pfx][PN][SNAP][ct] */
	rf_2a4m1_tx_raw(s, f, blen + RF_2A4M1_SME_MIC_LEN);
}

static bool rf_2a4m1_tdls_is_encap(const uint8_t *payload, size_t plen)
{
	return plen >= RF_2A4M1_TDLS_SNAP_LEN + 1 &&
	       rf_2a4m1_bytes_eq(payload, rf_2a4m1_tdls_snap_hdr, RF_2A4M1_TDLS_SNAP_LEN) &&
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
		return false;                       /* unparseable / unknown action — do not relay */
	if (!rf_2a4m1_mac_eq(&lid.bssid, &s->self))
		return false;                       /* not a link on this BSS */
	return rf_2a4m1_mac_eq(src, &lid.init_addr) || rf_2a4m1_mac_eq(src, &lid.resp_addr);
}

static void rf_2a4m1_tdls_reset(struct rf_2a4m1_sme *s)
{
	rf_2a4m1_crypto_wipe(&s->tdls, sizeof s->tdls);   /* wipes the TPK + returns state to TDLS_IDLE (0) */
	s->tdls_active = false;
}

static void rf_2a4m1_tdls_sta_deliver(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len)
{
	if (body_len < 3)
		return;
	uint8_t action = body[2];
	uint8_t out[RF_2A4M1_TDLS_BODY_MAX];
	switch (action) {
	case RF_2A4M1_TDLS_ACT_SETUP_REQ: {
		/* Responder: learn the initiator from the Setup Request's Link Identifier, (re)init the
		 * peer-link as the responder ONLY when idle (a Setup-Req mid-session is a duplicate/out-of-
		 * order and is rejected by the FSM with no re-init), derive the TPK, and tunnel the Response. */
		struct rf_2a4m1_tdls_setup_req req;
		if (!rf_2a4m1_tdls_setup_req_parse(body, body_len, &req))
			return;
		if (!rf_2a4m1_mac_eq(&req.lid.resp_addr, &s->self) || !rf_2a4m1_mac_eq(&req.lid.bssid, &s->peer))
			return;                                   /* not addressed to us as responder on our BSS */
		/* Draw the nonce BEFORE claiming the session: tdls_active gates teardown handling, so
		 * setting it and then aborting leaves the flag reading "ready" for a session that never
		 * existed. */
		uint8_t anonce[RF_2A4M1_TDLS_NONCE_LEN];
		if (!rf_2a4m1_tdls_gen_nonce32(s, anonce, s->nonce_salt ^ 0x7d15u))
			return;   /* no entropy -> no TDLS ANonce: refuse the setup */
		if (!s->tdls_active || s->tdls.state == RF_2A4M1_TDLS_IDLE || s->tdls.state == RF_2A4M1_TDLS_TEARDOWN) {
			rf_2a4m1_tdls_peer_init(&s->tdls, &s->self, &req.lid.init_addr, &s->peer, /*is_initiator=*/false,
			               req.dialog_token, req.key_lifetime);
			s->tdls_active = true;
		}
		size_t n = rf_2a4m1_tdls_on_setup_req(&s->tdls, body, body_len, anonce, out, sizeof out);
		rf_2a4m1_crypto_wipe(anonce, sizeof anonce);
		if (n) { s->tdls_rx++; rf_2a4m1_tdls_encap_tx(s, out, n); }
		break;
	}
	case RF_2A4M1_TDLS_ACT_SETUP_RESP: {
		/* Initiator: process the Response, derive+verify the TPK, tunnel the Confirm (a MIC failure
		 * rejects with NO state advance, inside tdls_on_setup_resp). */
		size_t n = rf_2a4m1_tdls_on_setup_resp(&s->tdls, body, body_len, out, sizeof out);
		if (n) { s->tdls_rx++; rf_2a4m1_tdls_encap_tx(s, out, n); }
		break;
	}
	case RF_2A4M1_TDLS_ACT_SETUP_CONFIRM:
		/* Responder: verify the Confirm MIC (SETUP -> ESTABLISHED); a bad MIC does not advance. */
		if (rf_2a4m1_tdls_on_setup_confirm(&s->tdls, body, body_len))
			s->tdls_rx++;
		break;
	case RF_2A4M1_TDLS_ACT_TEARDOWN:
		/* Either end: a valid teardown tears the direct link down; reset the FSM to IDLE. */
		if (rf_2a4m1_tdls_on_teardown(&s->tdls, body, body_len)) { s->tdls_rx++; rf_2a4m1_tdls_reset(s); }
		break;
	default:
		break;
	}
	rf_2a4m1_crypto_wipe(out, sizeof out);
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
	uint8_t ptbuf[RF_2A4M1_TDLS_SNAP_LEN + RF_2A4M1_TDLS_BODY_MAX];
	if (plen > sizeof ptbuf)
		return;
	rf_2a4m1_mac_addr src_mac;
	memcpy(src_mac.a, &in[RF_2A4M1_SME_PFX_ADDR], RF_2A4M1_ETH_ALEN);
	memcpy(ptbuf, &in[RF_2A4M1_SME_PFX_LEN + RF_2A4M1_SME_DATA_PN_LEN], plen);
	s->crypto->data_crypt(ptbuf, plen, &s->ptk[RF_2A4M1_SME_TK_OFF], &src_mac, pn);
	const uint8_t *payload = ptbuf;
	/* A TDLS AP-encapsulated Data frame: de-encapsulate + route. An AP RELAYS the inner TDLS action
	 * frame onto the sibling STA's link (re-encapsulated under that STA's TK); a STA feeds it to the
	 * peer-link FSM. A non-TDLS Data frame falls through to the ordinary app-data delivery below. */
	if (rf_2a4m1_tdls_is_encap(payload, plen)) {
		const uint8_t *tbody = payload + RF_2A4M1_TDLS_SNAP_LEN;
		size_t tlen = plen - RF_2A4M1_TDLS_SNAP_LEN;
		if (s->role == RF_2A4M1_SME_ROLE_AP) {
			if (s->tdls_relay && rf_2a4m1_tdls_relay_src_ok(s, &src_mac, tbody, tlen)) {
				rf_2a4m1_tdls_encap_tx(s->tdls_relay, tbody, tlen);
				s->tdls_relayed++;
			} else {
				s->tdls_relay_refused++;
			}
		} else {
			rf_2a4m1_tdls_sta_deliver(s, tbody, tlen);
		}
		return;
	}
	if (plen > RF_2A4M1_SME_DATA_MAX)
		return;
	memcpy(s->rf_2a4m1_rx_data, payload, plen);
	s->rx_data_len = (uint16_t)plen;
	s->data_rx++;
}

static void rf_2a4m1_ft_fill_fte(struct rf_2a4m1_sme *s, struct rf_2a4m1_ft_fte *f, bool set_anonce, bool set_snonce,
                        const rf_2a4m1_mac_addr *r1kh)
{
	memset(f, 0, sizeof *f);
	f->element_count = 3;                       /* MIC Control: # of protected IEs (RSNE+MDE+FTE) */
	if (set_anonce)
		memcpy(f->anonce, s->ft_anonce, RF_2A4M1_FT_NONCE_LEN);
	if (set_snonce)
		memcpy(f->snonce, s->ft_snonce, RF_2A4M1_FT_NONCE_LEN);
	if (r1kh) { f->r1kh_id = *r1kh; f->has_r1kh = true; }
	if (s->ft_r0kh_len) {
		memcpy(f->r0kh_id, s->ft_r0kh_id, s->ft_r0kh_len);
		f->r0kh_len = s->ft_r0kh_len;
		f->has_r0kh = true;
	}
}

__attribute__((warn_unused_result))
static bool rf_2a4m1_ft_gen_nonce32(struct rf_2a4m1_sme *s, uint8_t out[RF_2A4M1_FT_NONCE_LEN], uint64_t salt)
{
	return rf_2a4m1_sme_gen_material(s, out, RF_2A4M1_FT_NONCE_LEN, salt);
}

static void rf_2a4m1_ft_tx(struct rf_2a4m1_sme *s, uint8_t type, const uint8_t *payload, size_t plen)
{
	uint8_t f[RF_2A4M1_SME_PFX_LEN + 300];   /* headroom for MDE+FTE+name + OCI + RIC + wrapped-GTK */
	if (plen > sizeof f - RF_2A4M1_SME_PFX_LEN)
		return;
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(type);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	memcpy(&f[RF_2A4M1_SME_PFX_LEN], payload, plen);
	rf_2a4m1_tx_raw(s, f, RF_2A4M1_SME_PFX_LEN + plen);
}

static bool rf_2a4m1_ft_locate(const uint8_t *body, size_t len, uint16_t *mdid,
                      const uint8_t **mde, size_t *mde_len,
                      const uint8_t **fte, size_t *fte_len,
                      const uint8_t **trailing, size_t *trailing_len)
{
	uint8_t pol;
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
	size_t n = rf_2a4m1_ft_mde_build(buf, cap, s->ft_mdid, RF_2A4M1_FT_MDE_CAP_FT_OVER_DS);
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
	if (s->ric_request_on) {
		size_t r = rf_2a4m1_ric_request_build(&out[n], cap - n, /*rdie_id=*/1, &s->ric_req, 1);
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
	memcpy(&buf[n], s->ft_pmk_r0_name, RF_2A4M1_FT_KEY_NAME_LEN);
	n += RF_2A4M1_FT_KEY_NAME_LEN;
	rf_2a4m1_ft_tx(s, RF_2A4M1_F_FT_AUTH1, buf, n);
}

static void rf_2a4m1_ft_tx_auth2(struct rf_2a4m1_sme *s)
{
	uint8_t buf[220];
	size_t fte_off = 0, mde_len = 0;
	size_t n = rf_2a4m1_ft_build_mde_fte(s, buf, sizeof buf, true, true, &s->self, &fte_off, &mde_len);
	if (n == 0)
		return;
	rf_2a4m1_ft_tx(s, RF_2A4M1_F_FT_AUTH2, buf, n);
}

static void rf_2a4m1_ft_tx_reassoc(struct rf_2a4m1_sme *s, uint8_t type, uint8_t seq, const rf_2a4m1_mac_addr *r1kh,
                          const uint8_t *extra, size_t extra_len)
{
	uint8_t buf[300];
	size_t fte_off = 0, mde_len = 0;
	size_t n = rf_2a4m1_ft_build_mde_fte(s, buf, sizeof buf, true, true, r1kh, &fte_off, &mde_len);
	if (n == 0)
		return;
	size_t fte_len = n - fte_off;
	if (n + RF_2A4M1_FT_KEY_NAME_LEN + extra_len > sizeof buf)
		return;
	/* the STA is the S1KH; the AP address is the R1KH (target on the STA, self on the AP). */
	const rf_2a4m1_mac_addr *sta = (s->role == RF_2A4M1_SME_ROLE_STA) ? &s->self : &s->peer;
	uint8_t mic[RF_2A4M1_FT_FTE_MIC_LEN];
	/* the FTE MIC MUST also cover the trailing protected elements (the OCI on the Req, the
	 * KEK-wrapped GTK on the Resp) so an on-path attacker cannot rewrite them (OCV integrity). */
	if (!rf_2a4m1_ft_fte_mic(&s->ft_ptk[RF_2A4M1_SME_KCK_OFF], sta, r1kh, seq, NULL, 0, &buf[0], mde_len,
	                &buf[fte_off], fte_len, s->ft_pmk_r1_name, extra, extra_len, mic))
		return;                          /* refused -> `mic` is unwritten; emit nothing */
	memcpy(&buf[fte_off + 4], mic, RF_2A4M1_FT_FTE_MIC_LEN);   /* FTE MIC field: EID(0)Len(1)Ctl(2,3)MIC(4..) */
	memcpy(&buf[n], s->ft_pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN);
	n += RF_2A4M1_FT_KEY_NAME_LEN;
	if (extra_len) {
		memcpy(&buf[n], extra, extra_len);
		n += extra_len;
	}
	rf_2a4m1_ft_tx(s, type, buf, n);
}

static void rf_2a4m1_ft_ap_on_auth1(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src, const uint8_t *body, size_t len)
{
	uint16_t mdid; const uint8_t *mde, *fte, *tr; size_t mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(body, len, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft_mdid || trl < RF_2A4M1_FT_KEY_NAME_LEN)
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	/* Stage on the stack; commit only after PMKR0Name verifies. */
	uint8_t snonce[RF_2A4M1_FT_NONCE_LEN];
	uint8_t pmk_r0[RF_2A4M1_FT_PMK_R0_LEN], pmk_r0_name[RF_2A4M1_FT_KEY_NAME_LEN];
	uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN], pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN];
	uint8_t anonce[RF_2A4M1_FT_NONCE_LEN], ptk[RF_2A4M1_FT_PTK_LEN], ptk_name[RF_2A4M1_FT_KEY_NAME_LEN];
	memcpy(snonce, f.snonce, RF_2A4M1_FT_NONCE_LEN);
	uint8_t mdid_le[2] = { (uint8_t)s->ft_mdid, (uint8_t)(s->ft_mdid >> 8) };
	if (!rf_2a4m1_ft_derive_pmk_r0(s->pmk, RF_2A4M1_SME_PMK_LEN, s->ft_ssid, s->ft_ssid_len, mdid_le,
	                      s->ft_r0kh_id, s->ft_r0kh_len, src,
	                      pmk_r0, pmk_r0_name))
		return;
	if (!rf_2a4m1_bytes_eq(pmk_r0_name, tr, RF_2A4M1_FT_KEY_NAME_LEN)) {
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
	if (!rf_2a4m1_ft_derive_ptk(pmk_r1, pmk_r1_name, snonce, anonce, &s->self, src, ptk, ptk_name)) {
		rf_2a4m1_crypto_wipe(pmk_r0, sizeof pmk_r0);
		rf_2a4m1_crypto_wipe(pmk_r0_name, sizeof pmk_r0_name);
		rf_2a4m1_crypto_wipe(pmk_r1, sizeof pmk_r1);
		return;
	}
	/* Commit: peer + R0/R1 staged keys + nonces. Live ptk is installed only after Reassoc MIC. */
	s->peer = *src;
	memcpy(s->ft_snonce, snonce, RF_2A4M1_FT_NONCE_LEN);
	memcpy(s->ft_anonce, anonce, RF_2A4M1_FT_NONCE_LEN);
	memcpy(s->ft_pmk_r0, pmk_r0, RF_2A4M1_FT_PMK_R0_LEN);
	memcpy(s->ft_pmk_r0_name, pmk_r0_name, RF_2A4M1_FT_KEY_NAME_LEN);
	memcpy(s->ft_pmk_r1, pmk_r1, RF_2A4M1_FT_PMK_R1_LEN);
	memcpy(s->ft_pmk_r1_name, pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN);
	memcpy(s->ft_ptk, ptk, RF_2A4M1_FT_PTK_LEN);
	memcpy(s->ft_ptk_name, ptk_name, RF_2A4M1_FT_KEY_NAME_LEN);
	s->ft_r0_valid = true;
	s->ft_reassoc_armed = true;   /* a real FT Auth-1 staged ft_ptk — reassoc may now install it */
	rf_2a4m1_crypto_wipe(pmk_r0, sizeof pmk_r0);
	rf_2a4m1_crypto_wipe(pmk_r0_name, sizeof pmk_r0_name);
	rf_2a4m1_crypto_wipe(pmk_r1, sizeof pmk_r1);
	rf_2a4m1_crypto_wipe(ptk, sizeof ptk);
	rf_2a4m1_ft_tx_auth2(s);
}

static void rf_2a4m1_ft_ap_on_reassoc(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	uint16_t mdid; const uint8_t *mde, *fte, *tr; size_t mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(body, len, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft_mdid || trl < RF_2A4M1_FT_KEY_NAME_LEN)
		return;
	/* a reassoc is only valid after a real FT Auth-1 staged ft_ptk for this transition. Without
	 * this guard a forged reassoc would verify its FTE-MIC against the zero-init ft_ptk (zero KCK) and
	 * install an attacker-known all-zero PTK. The flag cannot be set without passing FT Auth-1. */
	if (!s->ft_reassoc_armed)
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	if (!rf_2a4m1_bytes_eq(tr, s->ft_pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN))
		return;                                       /* wrong PMKR1Name — reject */
	uint8_t mic[RF_2A4M1_FT_FTE_MIC_LEN];
	/* verify over MDE||FTE||PMKR1Name||(trailing OCI) — the trailing OCI is now MIC-covered, so a
	 * rewritten OCI (OCV bypass) fails the MIC here before OCV even runs. */
	/* a refusal leaves `mic` unwritten -- treat it as a MIC failure, never compare it */
	if (!rf_2a4m1_ft_fte_mic(&s->ft_ptk[RF_2A4M1_SME_KCK_OFF], &s->peer, &s->self, 5, NULL, 0, mde, mdel, fte, ftel,
	                s->ft_pmk_r1_name, tr + RF_2A4M1_FT_KEY_NAME_LEN, trl - RF_2A4M1_FT_KEY_NAME_LEN, mic) ||
	    !rf_2a4m1_bytes_eq(mic, f.mic, RF_2A4M1_FT_FTE_MIC_LEN)) { s->bad_mic++; return; }   /* FTE MIC fail */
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
	memcpy(s->ptk, s->ft_ptk, RF_2A4M1_SME_PTK_LEN);
	/* ft_tx_reassoc still MICs from the staging buffer, so it stays live until the Resp is sent. */
	/* RIC (resource reservation): if the STA's Reassoc-Req carried a RIC-Request (an RDE, EID 57 —
	 * possibly after the OCI element) in the protected trailing, grant/deny each resource and answer
	 * with a RIC-Response inside the Reassoc-Resp. Scan the trailing-after-name for the RDE. */
	uint8_t ric_resp[128]; size_t ric_resp_len = 0;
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
						st[i] = s->ric_ap_deny ? RF_2A4M1_RIC_STATUS_DENIED : RF_2A4M1_RIC_STATUS_SUCCESS;
						if (s->ric_ap_deny) s->ric_ap_denials++; else s->ric_ap_grants++;
					}
					ric_resp_len = rf_2a4m1_ric_response_build(ric_resp, sizeof ric_resp, rq.rdie_id,
					                                  rq.rf_2a4m1_tspec, st, rq.count);
				}
				break;
			}
			pos += (size_t)2 + elen;
		}
	}

	/* install keys WITHOUT a 4-way: generate + wrap the GTK, send the Reassoc-Resp. */
	if (!rf_2a4m1_sme_gen_material(s, s->gtk, RF_2A4M1_SME_GTK_LEN, s->nonce_salt + 21))
		return;   /* no entropy -> no GTK: refuse rather than ship a derivable one */
	uint8_t kde[RF_2A4M1_SME_KDE_MAX];
	size_t kl = rf_2a4m1_gtk_kde_build(kde, s->gtk, 1);
	uint8_t wrapped[RF_2A4M1_SME_KDE_MAX];
	size_t wl = s->crypto->key_wrap(wrapped, sizeof wrapped, &s->ptk[RF_2A4M1_SME_KEK_OFF], kde, kl);
	rf_2a4m1_crypto_wipe(kde, sizeof kde);
	if (wl == 0)
		return;
	/* the Reassoc-Resp trailing after the PMKR1Name = [RIC-Response (if any)][KEK-wrapped GTK] —
	 * both inside the FTE-MIC scope. The STA knows whether a RIC-Response leads (it sent the
	 * RIC-Request), so the wrapped-GTK "rest" is located unambiguously. */
	uint8_t respextra[RF_2A4M1_SME_KDE_MAX + 160];
	size_t re = 0;
	if (ric_resp_len) { memcpy(&respextra[re], ric_resp, ric_resp_len); re += ric_resp_len; }
	memcpy(&respextra[re], wrapped, wl); re += wl;
	rf_2a4m1_ft_tx_reassoc(s, RF_2A4M1_F_FT_REASSOC_RESP, 6, &s->self, respextra, re);
	rf_2a4m1_crypto_wipe(wrapped, sizeof wrapped);
	s->ptk_installed = s->gtk_installed = true;
	rf_2a4m1_sme_install_data_key(s);                          /* KRACK: keep RX PN state on a same-TK reinstall */
	s->connected = true;
	s->ft_completed = true;
	s->ft_reassocs++;
	s->state = RF_2A4M1_SME_CONNECTED;
}

static void rf_2a4m1_ft_sta_on_auth2(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	uint16_t mdid; const uint8_t *mde, *fte, *tr; size_t mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(body, len, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft_mdid)
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	if (!rf_2a4m1_bytes_eq(f.snonce, s->ft_snonce, RF_2A4M1_FT_NONCE_LEN))
		return;                                       /* the AP must echo our SNonce */
	memcpy(s->ft_anonce, f.anonce, RF_2A4M1_FT_NONCE_LEN);
	if (!rf_2a4m1_ft_derive_pmk_r1(s->ft_pmk_r0, s->ft_pmk_r0_name, &s->ft_target, &s->self,
	                      s->ft_pmk_r1, s->ft_pmk_r1_name))
		return;
	if (!rf_2a4m1_ft_derive_ptk(s->ft_pmk_r1, s->ft_pmk_r1_name, s->ft_snonce, s->ft_anonce,
	                   &s->ft_target, &s->self, s->ft_ptk, s->ft_ptk_name))
		return;
	s->ft_reassoc_armed = true;   /* a real FT Auth-2 staged ft_ptk — reassoc-resp may install it */
	/* Carry the OCI element (OCV) + a RIC-Request (resource reservation) in the FT Reassoc-Req
	 * — both inside the FTE-MIC scope. */
	uint8_t extra[220];
	size_t extra_len = rf_2a4m1_ft_build_reassoc_req_extra(s, extra, sizeof extra);
	rf_2a4m1_ft_tx_reassoc(s, RF_2A4M1_F_FT_REASSOC_REQ, 5, &s->ft_target, extra_len ? extra : NULL, extra_len);
}

static void rf_2a4m1_ft_sta_on_reassoc(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	uint16_t mdid; const uint8_t *mde, *fte, *tr; size_t mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(body, len, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft_mdid || trl < RF_2A4M1_FT_KEY_NAME_LEN)
		return;
	/* only accept a Reassoc-Resp after a real FT Auth-2 (or FT-over-DS resp) staged ft_ptk —
	 * else a rogue AP's forged resp would MIC-verify against the zero-init ft_ptk and install a
	 * zero PTK on this STA. Cannot be armed without passing the crypto-gated FT Auth. */
	if (!s->ft_reassoc_armed)
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	uint8_t mic[RF_2A4M1_FT_FTE_MIC_LEN];
	/* verify over MDE||FTE||PMKR1Name||(trailing KEK-wrapped GTK) — the trailing bytes are now
	 * MIC-covered, so tampering the delivered GTK is caught here too. */
	/* a refusal leaves `mic` unwritten -- treat it as a MIC failure, never compare it */
	if (!rf_2a4m1_ft_fte_mic(&s->ft_ptk[RF_2A4M1_SME_KCK_OFF], &s->self, &s->ft_target, 6, NULL, 0, mde, mdel, fte, ftel,
	                s->ft_pmk_r1_name, tr + RF_2A4M1_FT_KEY_NAME_LEN, trl - RF_2A4M1_FT_KEY_NAME_LEN, mic) ||
	    !rf_2a4m1_bytes_eq(mic, f.mic, RF_2A4M1_FT_FTE_MIC_LEN)) { s->bad_mic++; return; }
	/* the trailing after the PMKR1Name = [RIC-Response (iff we sent a RIC-Request)][KEK-wrapped GTK].
	 * Consume the RIC-Response first (it is self-delimiting), then the wrapped GTK is the rest. */
	const uint8_t *region = tr + RF_2A4M1_FT_KEY_NAME_LEN;
	size_t region_len = trl - RF_2A4M1_FT_KEY_NAME_LEN;
	size_t ric_consumed = 0;
	if (s->ric_request_on) {
		struct rf_2a4m1_ric_response rr;
		if (rf_2a4m1_ric_response_parse(region, region_len, &rr, &ric_consumed) && rr.count >= 1) {
			s->ric_resp_received = true;
			s->ric_status  = rr.status[0];
			s->ric_granted = rr.granted[0];
			if (rr.granted[0])
				s->ric_granted_tspec = rr.rf_2a4m1_tspec[0];
		} else {
			ric_consumed = 0;
		}
	}
	const uint8_t *wrapped = region + ric_consumed;
	size_t wlen = region_len - ric_consumed;
	uint8_t kde[RF_2A4M1_SME_KDE_MAX];
	size_t kl = s->crypto->key_unwrap(kde, sizeof kde, &s->ft_ptk[RF_2A4M1_SME_KEK_OFF], wrapped, wlen);
	if (kl == 0) { s->bad_mic++; return; }
	uint8_t gtk[RF_2A4M1_SME_GTK_LEN];
	bool gtk_ok = rf_2a4m1_gtk_kde_parse(kde, kl, gtk);
	rf_2a4m1_crypto_wipe(kde, sizeof kde);
	if (!gtk_ok) { rf_2a4m1_crypto_wipe(gtk, sizeof gtk); return; }
	memcpy(s->gtk, gtk, RF_2A4M1_SME_GTK_LEN);
	rf_2a4m1_crypto_wipe(gtk, sizeof gtk);
	/* the FTE MIC above verified under the staged PTK, so the target has proven it holds PMK-R1:
	 * NOW the roam's key becomes the live one. Before this point a failed or forged roam left the
	 * current association's TK untouched. */
	memcpy(s->ptk, s->ft_ptk, RF_2A4M1_SME_PTK_LEN);
	/* ft_ptk is deliberately NOT wiped HERE: a retransmitted Reassoc frame must still re-verify
	 * under the same staged key, and it holds the value now live in `ptk` anyway. That is a
	 * statement about this INSTALL site only — the two teardown sites do wipe it, together with
	 * `ft_reassoc_armed`, via sme_data_keys_wipe() (R11.2r/C2); the roam does not pass through
	 * either of them (sme_ft_roam requires SME_CONNECTED and never tears the association down). */
	s->peer = s->ft_target;                           /* switch to the new AP */
	s->ptk_installed = s->gtk_installed = true;
	rf_2a4m1_sme_install_data_key(s);                          /* KRACK: keep RX PN state on a same-TK reinstall */
	s->connected = true;
	s->ft_completed = true;
	s->ft_reassocs++;
	s->state = RF_2A4M1_SME_CONNECTED;
}

static size_t rf_2a4m1_ft_ds_target_process(struct rf_2a4m1_sme *t, const rf_2a4m1_mac_addr *sta, const rf_2a4m1_mac_addr *target,
                                   const uint8_t snonce[RF_2A4M1_FT_NONCE_LEN],
                                   const uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN],
                                   const uint8_t pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN],
                                   uint8_t *resp_out, size_t resp_cap)
{
	if (!t->ft_enabled || !rf_2a4m1_bytes_eq(target->a, t->self.a, RF_2A4M1_ETH_ALEN))
		return 0;                                     /* the request must target THIS AP */
	t->peer = *sta;                                       /* learn the STA (S1KH) */
	memcpy(t->ft_snonce, snonce, RF_2A4M1_FT_NONCE_LEN);
	memcpy(t->ft_pmk_r1, pmk_r1, RF_2A4M1_FT_PMK_R1_LEN);          /* PMK-R1 PUSHED over the DS — not rederived */
	memcpy(t->ft_pmk_r1_name, pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN);
	if (!rf_2a4m1_ft_gen_nonce32(t, t->ft_anonce, t->nonce_salt + 12))
		return 0;   /* no entropy -> no FT ANonce */
	if (!rf_2a4m1_ft_derive_ptk(t->ft_pmk_r1, t->ft_pmk_r1_name, t->ft_snonce, t->ft_anonce,
	                   &t->self, &t->peer, t->ft_ptk, t->ft_ptk_name))
		return 0;
	t->ft_reassoc_armed = true;   /* target AP staged ft_ptk over DS — its reassoc handler may install it */
	/* build the FT Response: MDE + FTE(ANonce, SNonce, R1KH=self, R0KH) + PMKR1Name. */
	uint8_t elems[220];
	size_t fte_off = 0, mde_len = 0;
	size_t n = rf_2a4m1_ft_build_mde_fte(t, elems, sizeof elems, true, true, &t->self, &fte_off, &mde_len);
	if (n == 0 || n + RF_2A4M1_FT_KEY_NAME_LEN > sizeof elems)
		return 0;
	memcpy(&elems[n], t->ft_pmk_r1_name, RF_2A4M1_FT_KEY_NAME_LEN);
	n += RF_2A4M1_FT_KEY_NAME_LEN;
	return rf_2a4m1_ft_action_resp_build(resp_out, resp_cap, sta, &t->self, /*status=*/0, elems, n);
}

static void rf_2a4m1_ft_ap_on_ds_request(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	struct rf_2a4m1_ft_action_req req;
	if (!rf_2a4m1_ft_action_req_parse(body, len, &req))
		return;
	uint16_t mdid; const uint8_t *mde, *fte, *tr; size_t mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(req.elems, req.elems_len, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft_mdid || trl < RF_2A4M1_FT_KEY_NAME_LEN || !s->ft_r0_valid || !s->ft_ds_target)
		return;
	/* Body STA-Address must be the associated peer (S1KH); refuse free-form S1KH. */
	if (rf_2a4m1_mac_is_zero(&s->peer) || !rf_2a4m1_mac_eq(&req.sta_addr, &s->peer))
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	if (!rf_2a4m1_bytes_eq(tr, s->ft_pmk_r0_name, RF_2A4M1_FT_KEY_NAME_LEN))
		return;                                       /* wrong PMKR0Name (wrong MD/key) — do not relay */
	/* R0KH derives PMK-R1 for the target R1KH-ID (= req.target_addr) + S1KH (= peer). */
	uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN], pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN];
	if (!rf_2a4m1_ft_derive_pmk_r1(s->ft_pmk_r0, s->ft_pmk_r0_name, &req.target_addr, &s->peer,
	                      pmk_r1, pmk_r1_name)) {
		rf_2a4m1_crypto_wipe(pmk_r1, sizeof pmk_r1);
		return;
	}
	uint8_t resp[260];
	size_t rlen = rf_2a4m1_ft_ds_target_process(s->ft_ds_target, &s->peer, &req.target_addr, f.snonce,
	                                   pmk_r1, pmk_r1_name, resp, sizeof resp);
	rf_2a4m1_crypto_wipe(pmk_r1, sizeof pmk_r1);
	if (rlen == 0)
		return;
	rf_2a4m1_ft_tx(s, RF_2A4M1_F_FT_DS_RESP, resp, rlen);               /* forward the FT Response to the STA over the air */
}

static void rf_2a4m1_ft_tx_ds_request(struct rf_2a4m1_sme *s)
{
	uint8_t elems[220];
	size_t fte_off = 0, mde_len = 0;
	size_t n = rf_2a4m1_ft_build_mde_fte(s, elems, sizeof elems, false, true, NULL, &fte_off, &mde_len);
	if (n == 0 || n + RF_2A4M1_FT_KEY_NAME_LEN > sizeof elems)
		return;
	memcpy(&elems[n], s->ft_pmk_r0_name, RF_2A4M1_FT_KEY_NAME_LEN);
	n += RF_2A4M1_FT_KEY_NAME_LEN;
	uint8_t f[RF_2A4M1_SME_PFX_LEN + 280];
	size_t body = rf_2a4m1_ft_action_req_build(&f[RF_2A4M1_SME_PFX_LEN], sizeof f - RF_2A4M1_SME_PFX_LEN,
	                                  &s->self, &s->ft_target, elems, n);
	if (body == 0)
		return;
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(RF_2A4M1_F_FT_DS_REQ);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	rf_2a4m1_tx_raw(s, f, RF_2A4M1_SME_PFX_LEN + body);                 /* to the current AP (peer) over the air */
}

static void rf_2a4m1_ft_sta_on_ds_response(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	struct rf_2a4m1_ft_action_resp resp;
	if (!rf_2a4m1_ft_action_resp_parse(body, len, &resp) || resp.status != 0)
		return;
	uint16_t mdid; const uint8_t *mde, *fte, *tr; size_t mdel, ftel, trl;
	if (!rf_2a4m1_ft_locate(resp.elems, resp.elems_len, &mdid, &mde, &mdel, &fte, &ftel, &tr, &trl))
		return;
	if (mdid != s->ft_mdid)
		return;
	struct rf_2a4m1_ft_fte f;
	if (!rf_2a4m1_ft_fte_parse(fte, ftel, &f))
		return;
	if (!rf_2a4m1_bytes_eq(f.snonce, s->ft_snonce, RF_2A4M1_FT_NONCE_LEN))
		return;                                       /* the target must echo our SNonce */
	memcpy(s->ft_anonce, f.anonce, RF_2A4M1_FT_NONCE_LEN);
	if (!rf_2a4m1_ft_derive_pmk_r1(s->ft_pmk_r0, s->ft_pmk_r0_name, &s->ft_target, &s->self,
	                      s->ft_pmk_r1, s->ft_pmk_r1_name))
		return;
	if (!rf_2a4m1_ft_derive_ptk(s->ft_pmk_r1, s->ft_pmk_r1_name, s->ft_snonce, s->ft_anonce,
	                   &s->ft_target, &s->self, s->ft_ptk, s->ft_ptk_name))
		return;
	s->ft_reassoc_armed = true;   /* FT-over-DS staged ft_ptk — the target's reassoc-resp may install it */
	/* reuse the over-air FT Reassociation at the target (OCI + RIC ride the same extra). */
	uint8_t extra[220];
	size_t extra_len = rf_2a4m1_ft_build_reassoc_req_extra(s, extra, sizeof extra);
	rf_2a4m1_ft_tx_reassoc(s, RF_2A4M1_F_FT_REASSOC_REQ, 5, &s->ft_target, extra_len ? extra : NULL, extra_len);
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

	/* an ADDBA Request that arrives while a recipient agreement is ALREADY LIVE must
	 * NOT be handled by blindly re-running ba_reorder_init(): that drags WinStart to the SSN
	 * the request declares, and a request replayed (or a second TID's request) after the
	 * window has advanced REWINDS it — manufacturing a hole at an SN that will never arrive
	 * apart (TID 7, TID 6, TID 0, all dialog token 1) and MAC-retransmits some of them, and
	 * the single shared window was re-pointed at each one's sequence space in turn.
	 *
	 * Mainline splits the same three cases explicitly, and this mirrors it:
	 *   - same TID, SAME dialog token  -> a RETRANSMISSION / no-op update. mac80211 answers
	 *     again and leaves the session alone (net/mac80211/agg-rx.c:308-330, "updated AddBA
	 *     Req"); the frame usually never even reaches it, because the RX duplicate filter
	 *     drops a retry with a seen sequence-control first.
	 *   - same TID, DIFFERENT dialog token -> a genuine RE-NEGOTIATION. mac80211 stops the
	 *     existing Rx BA session (agg-rx.c:336 __ieee80211_stop_rx_ba_session) and installs a
	 *     fresh one at the newly parsed SSN (agg-rx.c:392-393). So do we — falling through.
	 *   - a DIFFERENT TID -> an INDEPENDENT session. mac80211 holds one per TID
	 *     (sta->ampdu_mlme.tid_rx[tid]); this core holds exactly ONE reorder window
	 *     , so it can only serve the LATEST TID the originator asked for: it ADOPTS
	 *     the new TID, re-pointing the window at that request's sequence space. Falling
	 *     through does exactly that.
	 *
	 * second TID whenever the live window was no longer idle, to avoid discarding a working
	 * half of the trade for a real AP: this one opens TID 7 -> TID 6 -> TID 0 inside ~120 ms,
	 * TID 7 arrives FIRST, takes the one window and moves 25 frames (so the window is not
	 * idle), and every later TID-0 Request — the TID that carries ALL the data — was then
	 * answered REQUEST_DECLINED. Downlink aggregation collapsed to 1.11-1.17 MPDU/PPDU and
	 * bulk DL to 4.49-5.29 Mbit/s, against 4.24-5.90 and 17.1-17.9 Mbit/s for the same core
	 * with the decline removed; the AP re-asked 60-89 times per run instead of 3-6. Adopting
	 * the latest request is also what an originator asking for a NEW TID means: it is about to
	 * aggregate there, and refusing leaves that traffic unreorderable. Serving only the latest
	 * TID is the single-window limitation itself (a per-TID table is the real fix); the
	 * part of  that was genuinely right, and is KEPT above, is the dialog-token dedup. */
	if (s->ba_recipient && s->ba_rx_reorder_on) {
		if (s->ba_recip_tid == tid) {
			if (dt == s->ba_recip_dt) {
				/* Retransmission: answer again (the originator plainly did not
				 * hear our first Response) and leave the window ALONE. */
				s->ba_addba_dup++;
				n = rf_2a4m1_ba_build_addba_rsp(rsp, sizeof rsp, dt, 0 /* success */,
				                       tid, amsdu, immediate,
				                       s->ba_recip_bufsize, timeout);
				if (n == 0)
					return;
				rf_2a4m1_tx_action_dot11(s, rsp, n);
				s->ba_tx_rsp++;
				return;
			}
			s->ba_addba_reneg++;   /* new dialog token: restart on the new SSN */
		} else {
			s->ba_addba_adopt++;   /* a different TID re-points the one window */
		}
	}

	n = rf_2a4m1_ba_build_addba_rsp(rsp, sizeof rsp, dt, 0 /* success */,
	                       tid, amsdu, immediate, bufsz, timeout);
	if (n == 0)
		return;
	s->ba_recipient     = true;
	s->ba_recip_tid     = tid;
	s->ba_recip_dt      = dt;
	s->ba_recip_bufsize = bufsz;
	s->ba_recip_ssn     = ssn;
	/* WinStart = the ORIGINATOR's SSN. Never 0-by-default. */
	rf_2a4m1_ba_reorder_init(&s->ba_rx_reorder, ssn, bufsz, rf_2a4m1_ba_recip_deliver, s);
	s->ba_rx_reorder_on = true;
	s->ba_rx_stall      = 0;
	rf_2a4m1_tx_action_dot11(s, rsp, n);   /* real 802.11 Action ADDBA Response */
	s->ba_tx_rsp++;
}

static void rf_2a4m1_ba_on_delba(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	uint8_t tid; bool initiator; uint16_t reason;
	if (!rf_2a4m1_ba_parse_delba(body, len, &tid, &initiator, &reason))
		return;
	s->ba_delba_rx++;
	if (s->ba_recipient && s->ba_recip_tid == tid) {
		s->ba_rel_n = 0;
		if (s->ba_rx_reorder_on)
			rf_2a4m1_ba_reorder_flush(&s->ba_rx_reorder);   /* release what is held, in order */
		s->ba_rx_reorder_on = false;
		s->ba_recipient     = false;
	}
	if (s->ba.state != RF_2A4M1_BA_IDLE && s->ba.tid == tid)
		s->ba.state = RF_2A4M1_BA_IDLE;                     /* our originator agreement is gone */
}

static void rf_2a4m1_addts_ap_on_req(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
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
		req.medium_time = 0;              /* refused: the granted TSPEC carries zero medium time */
		s->addts_denials++;
	}
	uint8_t f[RF_2A4M1_SME_PFX_LEN + 5 + 2 + RF_2A4M1_TSPEC_BODY_LEN];
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(RF_2A4M1_F_ADDTS_RSP);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	size_t n = rf_2a4m1_addts_rsp_build(&f[RF_2A4M1_SME_PFX_LEN], sizeof f - RF_2A4M1_SME_PFX_LEN, dialog, status, &req);
	if (n == 0)
		return;
	rf_2a4m1_tx_raw(s, f, RF_2A4M1_SME_PFX_LEN + n);
}

static void rf_2a4m1_addts_sta_on_resp(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	uint16_t status; struct rf_2a4m1_tspec granted;
	if (!rf_2a4m1_addts_rsp_parse(body, len, NULL, &status, &granted))
		return;
	s->addts_resp_received = true;
	s->addts_last_status = status;
	if (status == RF_2A4M1_SME_ADDTS_STATUS_ADMITTED)
		rf_2a4m1_qos_admission_admit_tspec(&s->admission, &granted);   /* record the admitted medium time */
}

static void rf_2a4m1_addts_on_delts(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len)
{
	struct rf_2a4m1_ts_info ts;
	if (!rf_2a4m1_delts_parse(body, len, &ts, NULL))
		return;
	rf_2a4m1_qos_admission_release_ts(&s->admission, &ts);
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

void rf_2a4m1_sme_set_ssid(struct rf_2a4m1_sme *s, const uint8_t *ssid, uint8_t len)
{
	if (len > RF_2A4M1_MGMT_SSID_MAX)
		return;
	if (len && ssid)
		memcpy(s->ssid, ssid, len);
	s->ssid_len = len;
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

static bool rf_2a4m1_sme_entropy_gate(struct rf_2a4m1_sme *s)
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
	rf_2a4m1_sme_rx((struct rf_2a4m1_sme *)ctx, rx->data, rx->len);
}

void rf_2a4m1_sme_bind_hal(struct rf_2a4m1_sme *s, struct rf_2a4m1_hal *rf_2a4m1_hal)
{
	s->rf_2a4m1_hal = rf_2a4m1_hal;
	struct rf_2a4m1_hal_cfg cfg = { 0 };
	cfg.addr = s->self;
	cfg.opmode = (s->role == RF_2A4M1_SME_ROLE_AP) ? RF_2A4M1_HAL_OPMODE_AP : RF_2A4M1_HAL_OPMODE_STA;
	cfg.rx_cb = rf_2a4m1_sme_hal_rx;
	cfg.rx_ctx = s;
	rf_2a4m1_hal_start(rf_2a4m1_hal, &cfg);              /* registers sme_hal_rx as the HAL's RX callback */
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
	s->state = RF_2A4M1_SME_SCANNING;
	/* A BSSID requested through sme_set_peer() gets a DIRECTED probe; with none requested we
	 * scan with the wildcard (broadcast) probe every AP answers. Either way a Beacon from the
	 * BSS is now an equally good way to leave SCANNING (rx_bss_announce). */
	rf_2a4m1_tx_mgmt_to(s, RF_2A4M1_F_PROBE_REQ, rf_2a4m1_mac_is_zero(&s->peer) ? &rf_2a4m1_bcast : &s->peer, NULL, 0);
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

static bool rf_2a4m1_sme_sae_tx_commit(struct rf_2a4m1_sme *s)
{
	uint8_t pt[RF_2A4M1_P256_POINT_LEN];
	uint8_t f[256];
	size_t n;
	bool committed;

	/* A RETRANSMISSION replays the Commit we already put on the air -- same scalar, same
	 * element -- and never re-derives one. Re-deriving (the old behaviour, reached from
	 * rx_bss_announce() on every beacon/probe-response heard while SCANNING) replaced the
	 * scalar and element the AP is answering, so the Commit and Confirm it sent back were
	 * computed against a point that is no longer ours: measured as sae_process_commit()
	 * refusing the AP's Commit (dbg_fail_reason=2), with announces=84, commit=28/28 and
	 * confirm_rx=0 while hostapd had answered both of ours.
	 */
	if (s->sae_phase >= 1 && s->sae_commit_len) {
		rf_2a4m1_tx_raw(s, s->sae_commit_buf, s->sae_commit_len);
		s->sae_commit_tx++;
		return true;
	}
	if (!s->sae_pw_len || !s->ssid_len)
		return false;
	/* C17 round 2. Two things were hardcoded here, and they are the SAME decision: the
	 * password-element METHOD (always sae_derive_pt_h2e) and the Commit's status field
	 * (always WLAN_STATUS_SAE_HASH_TO_ELEMENT). That decision belongs to the AP. 126 IS
	 * SAE_HASH_TO_ELEMENT -- the H2E indication, which carries NO token; ANTI_CLOGGING is 76,
	 * and that is the status carrying the 32-byte token (the earlier ladder line in the
	 * audit conflated the two and is corrected in the audit doc). An AP configured
	 * `hostapd sae_pwe=0` advertises no RSNXE H2E bit and derives its element by
	 * hunting-and-pecking; against it we still claimed 126 and still derived by H2E, so the
	 * two sides used different password elements and the AP's answer came back refused.
	 * The method now follows the AP's RSNXE through the core's own chooser -- the rule the
	 * sae_commit_pwe under sae_pwe_method_for_peer()) -- with sae_h2e_mode as the override
	 * (1 = force H2E, 2 = force H&P, 0 = follow the AP).
	 */
	{
		enum rf_2a4m1_sae_pwe_method m;
		bool h2e;
		uint8_t pwe[RF_2A4M1_P256_POINT_LEN];

		/* Operator ruling 2026-11-02, and it is §12.4.4.2: a STA uses H2E ONLY when the AP's
		 * RSNXE carries the SAE-H2E bit; an ABSENT RSNXE means hunt-and-peck. Silence is an
		 * ANSWER here, not a missing input -- sae_pwe_method_for_peer_ex() with allow_hnp=true
		 * (sae_derive_pwe_hnp + sae_commit_pwe when the advertised bit is not set). The
		 * previous reading of silence as H2E was defended by an 84/102 suite result; the
		 * operator called that a FIXTURE bug -- the suite's synthetic AP derived H2E while
		 * advertising no RSNXE -- and the fixture now advertises it, with an H&P fixture AP
		 * beside it (tests/test_wpa3_connect.c).
		 */
		m = rf_2a4m1_sae_pwe_method_for_peer_ex(s->sae_rsnxe_len ? s->sae_rsnxe : NULL,
		                               s->sae_rsnxe_len, true);

		if (s->sae_h2e_mode == 1)
			m = RF_2A4M1_SAE_PWE_H2E;
		else if (s->sae_h2e_mode == 2)
			m = RF_2A4M1_SAE_PWE_HNP;
		h2e = (m != RF_2A4M1_SAE_PWE_HNP);   /* REFUSE is a policy for an AP, not for us mid-exchange */
		if (h2e) {
			if (!rf_2a4m1_sae_derive_pt_h2e(pt, s->ssid, s->ssid_len, s->sae_pw,
			                     s->sae_pw_len, NULL, 0))
				return false;
			/* rand/mask are drawn INSIDE sae_commit from the core entropy authority (C1), which
			 * also owns the invalid-scalar retry budget and the wipe. `pt` is the password-derived
			 * SAE PT and is ALWAYS populated by the line above, so it is wiped on both legs. */
			committed = rf_2a4m1_sae_commit(&s->rf_2a4m1_sae, pt, &s->self, &s->peer);
			rf_2a4m1_crypto_wipe(pt, sizeof pt);
			if (!committed)
				return false;   /* no entropy (or no valid scalar) -> no SAE commit */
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
		memcpy(s->sae_commit_buf, f, n);   /* what a retransmission replays, verbatim */
		s->sae_commit_len = n;
	} else {
		s->sae_commit_len = 0;             /* does not fit: no replay leg, derive is the only one */
	}
	/* A brand-new Commit has not answered any anti-clogging request yet, so it earns one
	 * answer; the replay leg at the top of this function deliberately does NOT clear this, so
	 * that replaying after we already sent the token-bearing Commit cannot take the token back. */
	s->sae_ac_sent = 0;
	s->sae_ac_token_len = 0;
	rf_2a4m1_tx_raw(s, f, n);
	rf_2a4m1_sme_sae_retx_arm(s);   /* C22: this Commit is now the frame awaiting the AP's answer */
	/* sae_phase records how far WE have got (1 = Commit on the air, 2 = Confirm on the
	 * air), and sme_sae_rx_auth() accepts the peer's Confirm only at phase 2. A Commit
	 * RETRANSMISSION therefore must not walk the machine backwards: it used to write
	 * phase=1 unconditionally, so when the AP's Confirm finally arrived after a retry it
	 * was dropped by that gate and the two sides retransmitted at each other forever.
	 * Measured on air with a real hostapd SAE AP: commit=28/28 confirm=28/0, phase
	 * oscillating 1<->2, sae_ok never set, no association. A fresh attempt clears the
	 * phase to 0 first (sme_sae_enter / connect teardown), so forward-only is safe.
	 */
	if (s->sae_phase < 1)
		s->sae_phase = 1;
	s->sae_commit_tx++;
	return true;
}

static bool rf_2a4m1_sme_sae_send_ac_commit(struct rf_2a4m1_sme *s, const uint8_t *token)
{
	uint8_t f[256];
	size_t n;
	uint16_t st = (uint16_t)s->dbg_my_commit_status;   /* 0 (H&P) or 126 (H2E): our own method */
	bool h2e = (st == RF_2A4M1_WLAN_STATUS_SAE_HASH_TO_ELEMENT);

	if (s->dbg_ac_resend >= RF_2A4M1_SME_SAE_AC_ANSWER_MAX) {   /* bounded, but never silent about it */
		s->dbg_ac_resend_dup++;
		return true;
	}
	if (!s->sae_commit_len) {             /* never derived, or it would not fit: nothing to carry */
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
	/* This IS the Commit now: the replay leg must not fall back to the tokenless frame, or
	 * the AP would watch us take the token back on the next retransmission. */
	memcpy(s->sae_commit_buf, f, n);
	s->sae_commit_len = n;
	rf_2a4m1_tx_raw(s, f, n);
	rf_2a4m1_sme_sae_retx_arm(s);   /* C22: the token-bearing Commit is now the outstanding frame */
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
	rf_2a4m1_tx_raw(s, f, n);
	s->sae_confirm_sc = sc;
	s->sae_phase = 2;
	s->sae_confirm_tx++;
	rf_2a4m1_sme_sae_retx_arm(s);   /* C22: this Confirm is now the frame awaiting the AP's answer */
	return true;
}

static bool rf_2a4m1_sme_sae_tx_confirm(struct rf_2a4m1_sme *s)
{
	/* The FIRST Confirm of an attempt carries Send-Confirm 1, unchanged from before C22 -- the
	 * peer verifies whatever value arrives, so only a RESEND advances the field. This is also
	 * the leg that answers a DUPLICATE peer Commit once our Confirm is away (the C16 path),
	 * which is a resend and therefore moves the field too. */
	return rf_2a4m1_sme_sae_tx_confirm_sc(s,
	                             (uint16_t)(s->sae_confirm_sc ? s->sae_confirm_sc + 1 : 1));
}

static void rf_2a4m1_sme_sae_enter_authed(struct rf_2a4m1_sme *s)
{
	memcpy(s->pmk, s->rf_2a4m1_sae.pmk, RF_2A4M1_SME_PMK_LEN);
	rf_2a4m1_sae_wipe(&s->rf_2a4m1_sae);            /* the session is spent the moment the PMK is copied out */
	s->sae_ok = true;
	s->sae_phase = 3;
	s->sae_confirm_rx++;
	rf_2a4m1_sme_sae_retx_disarm(s);        /* C22: answered -- nothing left to time */
	rf_2a4m1_tx_assoc_req(s);
	s->state = RF_2A4M1_SME_AUTHED;
}

static void rf_2a4m1_sme_sae_rx_auth(struct rf_2a4m1_sme *s, const struct rf_2a4m1_mgmt_hdr *h)
{
	uint16_t algo = 0, txn = 0, status = 0;

	if (s->role != RF_2A4M1_SME_ROLE_STA || s->state != RF_2A4M1_SME_SCANNING)
		return;
	/* Only the BSSID we are actually running SAE against may drive this exchange. This
	 * mirrors the BSSID gate in rx_bss_announce(): without it ANY device in radio range
	 * can inject a Commit that either fails the exchange outright (-> SME_FAILED) or
	 * advances sae_phase so the genuine AP's Commit is then dropped by the phase gate --
	 * an unauthenticated, pre-association kill switch on every WPA3 connect. Unlike a scan
	 * response there is no wildcard case here: by sae_phase 1 we have already sent a Commit
	 * to a chosen peer, so an unset peer is itself a reason to drop the frame. */
	if (rf_2a4m1_mac_is_zero(&s->peer) || !rf_2a4m1_bytes_eq(h->addr2.a, s->peer.a, RF_2A4M1_ETH_ALEN))
		return;
	if (!rf_2a4m1_mgmt_parse_auth(h->body, h->body_len, &algo, &txn, &status))
		return;
	if (algo != RF_2A4M1_WLAN_AUTH_SAE)
		return;
	/* What the AP actually used: its Commit's status is 0 (hunt-and-peck) or 126 (H2E), and
	 * its Confirm's status is what our txn==2 gate then judges. Neither was ever recorded.
	 *
	 * A status-76 frame is txn==1 too, and it is NOT the AP's Commit — it is the anti-clogging
	 * REQUEST (hostapd auth_build_token_req, src/ap/ieee802_11.c:807-822). Recording it would
	 * print `pwe my=0 ap=76` in the `connect: sae`/`sae ok` rows, which is a false claim about
	 * the AP's PWE method; boot c19b printed exactly that. The field is print-only
	 * (driver/rf-2a4m1/src/cfg80211.c), so this costs nothing on the data path — but a
	 * breadcrumb that lies about the method is the reason the C17 PWE defect took a round.
	 */
	if (status != RF_2A4M1_WLAN_STATUS_ANTI_CLOGGING_TOKEN)
		s->dbg_ap_commit_status = (txn == 1) ? (uint8_t)status : s->dbg_ap_commit_status;
	/* C19 (§12.4.6.3): the AP wants proof of work before it will run Dragonfly with us. Its
	 * request is group + token only, so it is handled here and NEVER reaches the Commit branch
	 * below, which would read the token as a scalar. Before this branch existed the frame fell
	 * through the `status != 0 && status != 126` gate with no counter at all, which is why an
	 * AP with sae_anti_clogging_threshold=0 looked identical to an AP that never answered.
	 */
	if (txn == 1 && status == RF_2A4M1_WLAN_STATUS_ANTI_CLOGGING_TOKEN) {
		const uint8_t *tok = NULL;
		uint8_t tlen = 0;
		uint16_t g = 0;
		/* Which carrying the AP used is decided by OUR Commit's status — hostapd keys it on
		 * exactly that (ieee802_11.c:1502 `h2e = (status == 126 || status == 127)`). The
		 * second call is one fallback, not a search: if our read of the method is stale (an
		 * AP restart, say), the other carrying is still worth trying before declaring the
		 * request unusable, and giving up here is a connect that stalls with nothing printed.
		 */
		bool h2e = (s->dbg_my_commit_status == RF_2A4M1_WLAN_STATUS_SAE_HASH_TO_ELEMENT);

		s->dbg_ac_token_rx++;
		if (!rf_2a4m1_mgmt_parse_sae_token_req(h->body, h->body_len, &g, &tok, &tlen, h2e) &&
		    !rf_2a4m1_mgmt_parse_sae_token_req(h->body, h->body_len, &g, &tok, &tlen, !h2e)) {
			s->dbg_ac_token_missing++;
			return;                  /* nothing to send back: answering without a token is the loop */
		}
		if (g != RF_2A4M1_SAE_GROUP_19 || tlen != RF_2A4M1_SAE_AC_TOKEN_LEN) {
			s->dbg_ac_token_missing++;
			return;
		}
		if (!rf_2a4m1_sme_sae_send_ac_commit(s, tok)) {
			s->dbg_fail_reason = 13;   /* C19: no Commit available to carry the token */
			s->state = RF_2A4M1_SME_FAILED;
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
		/* Our Confirm is already on the air (phase 2) and this is the same Commit we
		 * already processed: answer it, do not re-derive from it. */
		if (s->sae_phase == 2 && s->rf_2a4m1_sae.have_keys &&
		    rf_2a4m1_crypto_ct_eq(pscalar, s->rf_2a4m1_sae.peer_scalar, RF_2A4M1_SAE_KEY_LEN) &&
		    rf_2a4m1_crypto_ct_eq(pelement, s->rf_2a4m1_sae.peer_element, RF_2A4M1_P256_POINT_LEN)) {
			if (!rf_2a4m1_sme_sae_tx_confirm(s))
				s->state = RF_2A4M1_SME_FAILED;
			return;
		}
		if (group != RF_2A4M1_SAE_GROUP_19 ||
		    !rf_2a4m1_sae_process_commit(&s->rf_2a4m1_sae, pscalar, pelement)) {
			rf_2a4m1_sae_wipe(&s->rf_2a4m1_sae);    /* aborted: the PWE and our rand must not outlive it */
			s->dbg_fail_reason = 2;   /* C17: sae_process_commit refused the peer Commit */
			s->dbg_commit_reject = (unsigned)s->rf_2a4m1_sae.commit_reject;
			s->state = RF_2A4M1_SME_FAILED;
			return;
		}
		if (!rf_2a4m1_sme_sae_tx_confirm(s))
			s->state = RF_2A4M1_SME_FAILED;
		return;
	}
	if (txn == 2 && s->sae_phase == 2) {
		uint16_t peer_sc = 0;
		const uint8_t *pconfirm = NULL;
		/* Both of these returns were SILENT, which is why the on-air failure showed
		 * confirm_rx=0 with crej=0, fail=0 and auth_drop=0 -- nothing in the machine could
		 * tell "the AP's Confirm never came" from "it came and we refused it here". The
		 * Confirm is also the fragile length: a valid body is exactly 40 bytes
		 * (algo+txn+status+send-confirm+confirm), and our own RX path carries a known
		 * 2-byte FCS-strip ambiguity (usb.c: payload_len - mpdu_len = 2), so a 38-byte body
		 * -- a frame that is complete but counted two bytes short -- is indistinguishable
		 * from an absent frame without these two counters.
		 */
		if (status != RF_2A4M1_WLAN_STATUS_SUCCESS) {
			s->dbg_sae_c2_status++;
			s->dbg_sae_c2_rstatus = (uint16_t)status;   /* the value, not just the count */
			return;
		}
		if (!rf_2a4m1_mgmt_parse_auth_sae_confirm(h->body, h->body_len, &peer_sc,
		                                 &pconfirm) ||
		    !rf_2a4m1_sae_verify_confirm(&s->rf_2a4m1_sae, peer_sc, pconfirm)) {
			s->dbg_sae_c2_reject++;
			s->dbg_sae_c2_blen = h->body_len;   /* the length that was refused */
			rf_2a4m1_sae_wipe(&s->rf_2a4m1_sae);    /* aborted: same, on the confirm-mismatch path */
			s->dbg_fail_reason = 4;   /* C17: sae_verify_confirm refused the AP's Confirm */
			s->state = RF_2A4M1_SME_FAILED;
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
		return false;                     /* answered, abandoned, or never armed */

	if (s->sae_retx_try >= RF_2A4M1_SME_SAE_RETX_MAX) {
		/* The AP has not answered this frame after SME_SAE_RETX_MAX re-sends. Ending the
		 * ATTEMPT is the honest outcome: an SME that keeps a dead exchange alive looks like a
		 * slow connect to cfg80211 and like a hang to whoever is reading the console, and the
		 * counter beside dbg_fail_reason=14 is what tells them apart afterwards. */
		s->sae_retx_giveup++;
		rf_2a4m1_sme_sae_retx_disarm(s);
		rf_2a4m1_sae_wipe(&s->rf_2a4m1_sae);              /* aborted: the PWE and our rand must not outlive it */
		s->dbg_fail_reason = 14;        /* C22: this phase's retransmit budget is spent */
		s->state = RF_2A4M1_SME_FAILED;
		return false;
	}

	attempt = s->sae_retx_try;
	s->sae_retx_try++;
	if (s->sae_phase == 1) {
		if (!s->sae_commit_len) {
			/* Nothing was ever storable (the built Commit would not fit the buffer). The
			 * only other leg is to derive a NEW Commit, and that is the C17 failure rather
			 * than a fallback, so this attempt ends here instead of confusing the AP. */
			s->sae_retx_giveup++;
			rf_2a4m1_sme_sae_retx_disarm(s);
			rf_2a4m1_sae_wipe(&s->rf_2a4m1_sae);
			s->dbg_fail_reason = 15;  /* C22: no stored Commit to retransmit */
			s->state = RF_2A4M1_SME_FAILED;
			return false;
		}
		rf_2a4m1_tx_raw(s, s->sae_commit_buf, s->sae_commit_len);
		/* Why replaying the SAME Sequence Control is safe here, and the one place that
		 * decision is recorded. hostapd 2.10 does have a duplicate-Authentication guard --
		 * "Drop repeated authentication frame seq_ctrl=0x%x" (src/ap/ieee802_11.c:3755-
		 * 3762) -- but it is gated on `(fc & WLAN_FC_RETRY)` first, and nothing in this
		 * stack ever sets FC.Retry (no FCTL_RETRY in src/core/frame/mgmt.c nor the driver's
		 * mgmt path), so a re-ask reads to the AP as a frame rather than as a repeat. If
		 * anyone starts setting Retry on retransmitted management frames -- which is what
		 * 802.11 asks of the MAC layer -- hostapd will begin eating exactly these
		 * retransmissions, and the symptom will be an SAE exchange that stalls only against
		 * hostapd APs. */
		s->sae_retx_commit++;
		s->sae_commit_tx++;
		return true;
	}

	/* phase 2: the Confirm, rebuilt with the next Send-Confirm. Sending it goes through the
	 * ordinary TX path, which ARMS the watchdog -- and arming resets the per-phase budget, so
	 * the count this tick just earned is restored after the send. Without that the budget
	 * would never be reachable and a deaf AP would be re-asked forever. */
	if (!rf_2a4m1_sme_sae_tx_confirm_sc(s, (uint16_t)(s->sae_confirm_sc + 1))) {
		s->dbg_fail_reason = 5;         /* C17 code: our own Confirm could not be transmitted */
		s->state = RF_2A4M1_SME_FAILED;
		return false;
	}
	s->sae_retx_try = (uint8_t)(attempt + 1);   /* the send re-armed, which zeroes the budget */
	s->sae_retx_confirm++;
	return true;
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
	/* The MME trails the frame: EID 76 with the 16-octet body (KeyID 2 + IPN 6 + MIC 8).
	 * Its ABSENCE is its own counter — an unprotected Beacon from a protected AP is a different
	 * event from a protected one whose MIC does not verify, and the two need different fixes. */
	if (len < RF_2A4M1_BIP_MGMT_HDR_LEN + RF_2A4M1_BIP_MMIE_LEN ||
	    frame[len - RF_2A4M1_BIP_MMIE_LEN] != RF_2A4M1_BIP_MMIE_EID ||
	    frame[len - RF_2A4M1_BIP_MMIE_LEN + 1] != RF_2A4M1_BIP_MMIE_BODY) {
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
			if (eid == RF_2A4M1_PMF_EID_RSN && elen >= 2 &&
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
		uint8_t plain[128];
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
		 * derive it from a successful CCMP decrypt, as src/core/pmf/robust.c does. */
		if (s->mfp_active && s->ptk_installed && (in[1] & 0x40)) {
			int bl;
			if (len <= 24 + 8 + 8) {
				/* Claims protection but is too short to hold CCMP header + MIC, so it
				 * cannot be a valid protected MPDU. Drop it here rather than letting it
				 * reach the demux as cleartext. */
				s->mgmt_prot_badmic++;
				return;
			}
			/* Host-sim has no FCS; SoftMAC live RX often appends APP_FCS.
			 * Try full frame first, then len-4 (FCS strip) if MIC fails. */
			bl = rf_2a4m1_ccmp_decrypt(in, len, 24, &s->ptk[RF_2A4M1_SME_TK_OFF],
			                  plain, sizeof plain, NULL);
			if (bl < 0 && len >= 28)
				bl = rf_2a4m1_ccmp_decrypt(in, len - 4, 24, &s->ptk[RF_2A4M1_SME_TK_OFF],
				                  plain, sizeof plain, NULL);
			if (bl < 0) {
				s->mgmt_prot_badmic++;
				return;
			}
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
		if (!type)
			return; /* unknown Action category — ignore */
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
				 * the peer gate in sme_sae_rx_auth() / rx_bss_announce(). */
				if (!rf_2a4m1_mac_is_zero(&s->peer) && rf_2a4m1_bytes_eq(h->addr2.a, s->peer.a, RF_2A4M1_ETH_ALEN)) {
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
			 * we are actually associating with may drive us into SME_FAILED. */
			if (!rf_2a4m1_mac_is_zero(&s->peer) && rf_2a4m1_bytes_eq(h->addr2.a, s->peer.a, RF_2A4M1_ETH_ALEN)) {
				s->dbg_fail_reason = 7;   /* C17: the AP refused the association */
				s->state = RF_2A4M1_SME_FAILED;   /* the AP refused the association */
			}
			return;
		}
		s->aid = aid;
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
	/* Key Type bit — Group Key Handshake must not classify as 4-way M3/M4. */
	if (!pairwise) {
		if (mic && ack)      type = RF_2A4M1_F_G1;   /* Group message 1 (AP→STA) */
		else if (mic && !ack) type = RF_2A4M1_F_G2;  /* Group message 2 (STA→AP) */
		else                  return true;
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

static void rf_2a4m1_sta_tx_m2(struct rf_2a4m1_sme *s, const uint8_t *m2_ptk, uint64_t replay)
{
	uint8_t m2buf[96];
	uint16_t m2kl = 0;

	m2kl = (uint16_t)rf_2a4m1_pmf_rsne_build(m2buf, sizeof m2buf,
	                                rf_2a4m1_sme_rsn_caps(s),
	                                rf_2a4m1_sme_rsn_akm(s));
	/* hostapd: RSNXE in M2 Key Data must match Assoc-Req (WPA3-SAE H2E). */
	if (s->akm == RF_2A4M1_SME_AKM_SAE &&
	    (size_t)m2kl + sizeof rf_2a4m1_rsnxe_h2e <= sizeof m2buf) {
		memcpy(m2buf + m2kl, rf_2a4m1_rsnxe_h2e, sizeof rf_2a4m1_rsnxe_h2e);
		m2kl = (uint16_t)(m2kl + sizeof rf_2a4m1_rsnxe_h2e);
	}
	if (s->ocv_enabled && s->mfp_active &&
	    (size_t)m2kl + 9u <= sizeof m2buf)
		m2kl = (uint16_t)(m2kl + rf_2a4m1_pmf_oci_kde_build(
			m2buf + m2kl, sizeof m2buf - m2kl, &s->oci_local));
	rf_2a4m1_tx_eapol_ptk(s, m2_ptk, rf_2a4m1_sme_ki_m2(s), 0, replay, s->snonce,
	             m2kl ? m2buf : NULL, m2kl);
	s->eapol_m2_tx++;
}

static void rf_2a4m1_sta_on_m1(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len)
{
	uint16_t rx_ki = 0, rx_kdl = 0;
	uint64_t rx_replay = 0;
	uint8_t  rx_nonce[RF_2A4M1_SME_NONCE_LEN];
	uint8_t  rx_kd[RF_2A4M1_SME_KDE_MAX];

	if (!rf_2a4m1_sme_eapol_key_decode(pdu, pdu_len, &rx_ki, &rx_replay, rx_nonce,
	                          rx_kd, sizeof rx_kd, &rx_kdl))
		return;
	/* An M1 carries no MIC — the protocol cannot authenticate it, and recovery rests on M3's MIC,
	 * which an attacker cannot forge without the PMK. But the replay counter must still advance:
	 * accepting a non-increasing one lets a replay of the GENUINE M1 reset `s->replay` mid-4-way,
	 * which resets the outer layer of the KRACK defence and leaves sme_install_data_key's TK
	 * comparison load-bearing alone. The FIRST M1 (SME_ASSOCED) has nothing to compare against and
	 * legitimately establishes the baseline; only a SECOND one, already in SME_4WAY, must increase. */
	/* PTK rekey M1 arrives in SME_CONNECTED; same non-decreasing replay rule as mid-4-way. */
	if ((s->state == RF_2A4M1_SME_4WAY || s->state == RF_2A4M1_SME_CONNECTED) && rx_replay <= s->replay) {
		/* ---- M1 RETRANSMISSION (mid-4-way) ------------------------------------
		 * The paragraph above is right that a non-increasing counter must never
		 * MUTATE state — but "do not mutate" is not "do not answer". An
		 * authenticator that did not get our M2 re-sends M1, and the 802.11 MAC
		 * re-sends the same MPDU when our ACK is lost; BOTH arrive with the
		 * counter unchanged. Dropping them outright left the AP waiting for an M2
		 * that would never come again, which ends in the same reason-15 timeout
		 * as the ignored M3 retry below — and it silently contradicted this
		 * function's own contract ("SoftMAC ... re-answers M1 retransmits during
		 * the 4-way (hostapd retries M1 if M2 is lost / not ACKed)"), which the
		 * replay gate had made unreachable.
		 *
		 * The answer re-sends M2 under the SNonce and PTK ALREADY derived for
		 * this ANonce — the retransmit case this function's own comment describes
		 * — and touches nothing: not s->replay, not the SNonce, not the PTK. So
		 * the KRACK property the gate protects is untouched; only the silence is
		 * removed. Gated on the ANonce matching, so this is provably the same M1
		 * and not a fresh handshake arriving with a stale counter. */
		if (s->role == RF_2A4M1_SME_ROLE_STA && s->state == RF_2A4M1_SME_4WAY &&
		    rx_replay == s->replay &&
		    rf_2a4m1_bytes_eq(rx_nonce, s->anonce, RF_2A4M1_SME_NONCE_LEN)) {
			rf_2a4m1_sta_tx_m2(s, s->ptk, rx_replay);
			s->eapol_m1_retx++;
			return;
		}
		s->eapol_replay_drop++;
		return;
	}
	s->eapol_m1_rx++;
	/* an M1 arriving while CONNECTED is a PTK REKEY. It carries no MIC and is not PMF-
	 * protected, so it must NOT mutate any live state (s->ptk / s->replay / s->state) — only a
	 * MIC-valid M3 may. Stage the new PTK into s->rekey_ptk and MIC M2 under it; the live
	 * connection keeps running on the current TK until (and unless) M3 confirms the rekey. */
	bool rekey = (s->state == RF_2A4M1_SME_CONNECTED);
	memcpy(s->anonce, rx_nonce, RF_2A4M1_SME_NONCE_LEN);
	/* Fresh SNonce for a new 4-way (initial or rekey); mid-4-way retransmit reuses SNonce.
	 * s->anonce/s->snonce are post-connect scratch feeding the derive — safe to set on a rekey. */
	if ((s->state == RF_2A4M1_SME_ASSOCED || s->state == RF_2A4M1_SME_CONNECTED) &&
	    !rf_2a4m1_sme_gen_material(s, s->snonce, RF_2A4M1_SME_NONCE_LEN, s->nonce_salt))
		return;   /* no entropy -> no SNonce: do not answer M1 */
	const uint8_t *m2_ptk;
	if (rekey) {
		rf_2a4m1_sme_derive_ptk_into(s, s->rekey_ptk);   /* stage — do NOT touch s->ptk */
		m2_ptk = s->rekey_ptk;
	} else {
		s->replay = rx_replay;                  /* initial 4-way commits the replay baseline */
		rf_2a4m1_sme_derive_ptk_into(s, s->ptk);
		m2_ptk = s->ptk;
	}
	rf_2a4m1_sta_tx_m2(s, m2_ptk, rx_replay);
	if (rekey) {
		s->rekey_replay = rx_replay;   /* parked; committed to s->replay only at a MIC-valid M3 */
		s->rekey_pending = true;
	} else {
		s->state = RF_2A4M1_SME_4WAY;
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
		return;
	}
	if (rf_2a4m1_rx_dot11_data(s, in, len))
		return;
	if (len < RF_2A4M1_SME_PFX_LEN || !RF_2A4M1_SME_INT_IS(in[RF_2A4M1_SME_PFX_TYPE]))
		return;                            /* neither real 802.11 nor one of ours */
	rf_2a4m1_sme_demux(s, RF_2A4M1_SME_INT_TYPE(in[RF_2A4M1_SME_PFX_TYPE]), in, len);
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
	if (!rf_2a4m1_mac_is_zero(&s->ft_target) && rf_2a4m1_mac_eq(src, &s->ft_target))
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
	    && type != RF_2A4M1_F_M1 && type != RF_2A4M1_F_G1   /* PTK rekey M1 + Group Key HS G1 */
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
				s->state = RF_2A4M1_SME_FAILED;
				break;
			}
			
			rf_2a4m1_gencap_scan_ies(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN, /*sta=*/false);
			rf_2a4m1_tx_assoc_resp(s);
			/* start the 4-way: generate ANonce, send M1 (ACK, no MIC) */
			if (!rf_2a4m1_sme_gen_material(s, s->anonce, RF_2A4M1_SME_NONCE_LEN, s->nonce_salt))
				break;   /* no entropy -> no ANonce: do not start the 4-way */
			s->replay++;
			rf_2a4m1_tx_eapol(s, RF_2A4M1_SME_KI_M1, RF_2A4M1_SME_KEY_LEN_CCMP, s->replay,
			         s->anonce, NULL, 0);
			s->state = RF_2A4M1_SME_4WAY;
			break;
		case RF_2A4M1_F_M2:
			if (s->state != RF_2A4M1_SME_4WAY || rx_replay != s->replay)  /* gate state + replay */
				break;
			if (!eapol_ok)
				break;
			memcpy(s->snonce, rx_nonce, RF_2A4M1_SME_NONCE_LEN);
			rf_2a4m1_sme_derive_ptk(s);
			if (!rf_2a4m1_eapol_mic_ok(s, pdu, pdu_len)) { s->bad_mic++; break; }  /* wrong PMK / tamper */
			/* OCV : the STA's OCI (M2 Key Data) must match our operating channel, else
			 * reject the handshake (the multi-channel MITM defence) — do not send M3. */
			if (s->ocv_enabled && s->mfp_active) {
				struct rf_2a4m1_pmf_oci sta_oci;
				if (!rf_2a4m1_pmf_oci_kde_find(rx_kd, rx_kdl, &sta_oci) ||
				    !rf_2a4m1_pmf_ocv_verify(&sta_oci, &s->oci_local)) {
					s->ocv_fail++;
					break;
				}
			}
			/* M3: carry the GTK (+ the IGTK when MFP is active) as KEK-wrapped RSN KDEs + MIC;
			 * install nothing yet. */
			if (!rf_2a4m1_sme_gen_material(s, s->gtk, RF_2A4M1_SME_GTK_LEN, s->nonce_salt + 1))
				break;   /* no entropy -> no GTK: do not send M3 */
			uint8_t kde[RF_2A4M1_SME_KDE_MAX];
			size_t klen = 0;
			/* The authenticated RSN copy FIRST, the way hostapd sends it (gtk_kde_find's
			 * comment documents receiving it in exactly this order). It is the AP's announced
			 * RSNE by default; sme_ap_set_m3_rsne() lets a fixture put a DIFFERENT one here,
			 * which is the attack the STA's §12.7.6.4 check exists to catch.
			 */
			{
				/* The authenticated copy in M3 is the AP's CHOICE, not an obligation:
				 * hostapd 2.10 with SAE + ieee80211w=2 sends the GTK KDE and nothing
				 * else. So the KDE goes in only when the caller armed one explicitly
				 * with sme_ap_set_m3_rsne(); keying it off the announced element instead
				 * (as the first cut did) makes every AP-role handshake differ from a real
				 * AP -- and the AP-role test then verifies the station against a shape no
				 * shipping AP produces.
				 */
				const uint8_t *r = s->ap_m3_rsne;
				size_t rl = s->ap_m3_rsne_len;
				size_t n = rf_2a4m1_rsn_kde_build(kde, sizeof kde - 8, r, rl);
				if (n)
					klen = n;
			}
			klen += rf_2a4m1_gtk_kde_build(&kde[klen], s->gtk, 1);   /* GTK KDE after the RSN KDE */
			if (s->mfp_active) {
				/* generate + install the IGTK, append its KDE; then the WPA3-R3 KDEs ;
				 * finally pad the Key Data to an 8-octet multiple (AES Key Wrap = 64-bit blocks). */
				uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN];
				if (!rf_2a4m1_sme_gen_material(s, igtk, RF_2A4M1_BIP_IGTK_LEN, s->nonce_salt + 3))
					break;   /* no entropy -> no IGTK */
				rf_2a4m1_pmf_igtk_install(&s->igtk, igtk, 4, 0);
				klen += rf_2a4m1_igtk_kde_build(&kde[klen], igtk, 4, 0);
				rf_2a4m1_crypto_wipe(igtk, sizeof igtk);
				/* Beacon Protection : the BIGTK — the beacon analog of the IGTK, KeyID 6. */
				if (s->beacon_prot_enabled) {
					uint8_t bigtk[RF_2A4M1_BIP_IGTK_LEN];
					if (!rf_2a4m1_sme_gen_material(s, bigtk, RF_2A4M1_BIP_IGTK_LEN, s->nonce_salt + 5))
						break;   /* no entropy -> no BIGTK */
					rf_2a4m1_pmf_igtk_install(&s->bigtk, bigtk, 6, 0);
					klen += rf_2a4m1_pmf_bigtk_kde_build(&kde[klen], sizeof kde - klen, bigtk, 6, 0);
					rf_2a4m1_crypto_wipe(bigtk, sizeof bigtk);
				}
				/* OCV : our operating channel, validated by the STA against its own. */
				if (s->ocv_enabled)
					klen += rf_2a4m1_pmf_oci_kde_build(&kde[klen], sizeof kde - klen, &s->oci_local);
				/* Transition Disable : the disabled-modes bitmap the STA must honor. */
				if (s->td_advertise)
					klen += rf_2a4m1_pmf_td_kde_build(&kde[klen], sizeof kde - klen, s->td_advert_bitmap);
				if (klen % 8) {
					kde[klen++] = 0xdd;            /* pad: a 0xdd marker then zero fill */
					while (klen % 8)
						kde[klen++] = 0x00;
				}
			}
			/* AES Key Wrap needs an 8-octet multiple. The padding above was inside the MFP
			 * branch, which was fine while the Key Data was GTK(+IGTK...) only -- all
			 * multiples of 8. The RSN KDE's length is whatever the AP's element is, so the
			 * normalization has to apply to the whole Key Data, MFP or not: without it an
			 * AP that advertises an RSNE silently fails key_wrap and never sends M3.
			 */
			if (klen % 8) {
				if (klen + 8 > sizeof kde)
					break;
				kde[klen++] = 0xdd;
				while (klen % 8)
					kde[klen++] = 0x00;
			}
			uint8_t wrapped[RF_2A4M1_SME_KDE_MAX];
			size_t wl = s->crypto->key_wrap(wrapped, sizeof wrapped,
			                                &s->ptk[RF_2A4M1_SME_KEK_OFF], kde, klen);
			rf_2a4m1_crypto_wipe(kde, sizeof kde);           /* plaintext KDEs consumed */
			if (wl == 0)
				break;
			s->replay++;
			rf_2a4m1_tx_eapol(s, RF_2A4M1_SME_KI_M3, RF_2A4M1_SME_KEY_LEN_CCMP, s->replay,
			         s->anonce, wrapped, (uint16_t)wl);
			rf_2a4m1_crypto_wipe(wrapped, sizeof wrapped);   /* wrapped GTK consumed */
			break;
		case RF_2A4M1_F_M4:
			if (s->state != RF_2A4M1_SME_4WAY || rx_replay != s->replay)  /* gate state + replay */
				break;
			if (!eapol_ok || !rf_2a4m1_eapol_mic_ok(s, pdu, pdu_len)) { s->bad_mic++; break; }
			s->ptk_installed = s->gtk_installed = true;
			rf_2a4m1_sme_install_data_key(s);             /* KRACK: keep RX PN state on a same-TK reinstall */
			s->connected = true;
			s->state = RF_2A4M1_SME_CONNECTED;
			if (s->ft_enabled) rf_2a4m1_sme_ft_establish(s);   /* establish PMK-R0 for this MD  */
			break;
		case RF_2A4M1_F_DATA:
			rf_2a4m1_rx_data(s, in, len);                 /* TK-protected data plane */
			break;
		case RF_2A4M1_F_QOS_DATA:
			rf_2a4m1_rx_qos_data(s, in, len);             /* QoS-Data plane (QoS Control + TID/AC) */
			break;
		case RF_2A4M1_F_FT_AUTH1:                         /* FT-over-air: STA→AP Authentication seq 1 */
			if (s->ft_enabled)
				rf_2a4m1_ft_ap_on_auth1(s, &src, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			break;
		case RF_2A4M1_F_FT_REASSOC_REQ:                   /* FT Reassociation Req → install keys, no 4-way */
			if (s->ft_enabled)
				rf_2a4m1_ft_ap_on_reassoc(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
			break;
		case RF_2A4M1_F_FT_DS_REQ:                        /* FT-over-DS: STA→current-AP FT Request Action */
			if (s->ft_enabled)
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
		if (s->state == RF_2A4M1_SME_SCANNING) {          /* AP discovered: learn it, then authenticate */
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
		 * re-assoc). SoftMAC sends one Assoc-Req per open-auth success. */
		/* a WPA3-SAE STA authenticates via SAE (algo 3) frames, NEVER via open-system auth —
		 * but it sits in SME_SCANNING throughout the Dragonfly exchange, so without this gate an
		 * injected open-auth success (spoofed BSSID, no crypto) would fire Assoc-Req + advance to
		 * SME_AUTHED, ABANDONING the in-progress SAE — a pre-association DoS on every WPA3 connect.
		 * OWE uses open-system auth and is unaffected. */
		if (s->akm == RF_2A4M1_SME_AKM_SAE)
			break;
		if (s->state != RF_2A4M1_SME_SCANNING && s->state != RF_2A4M1_SME_INIT)
			break;
		rf_2a4m1_tx_assoc_req(s);                         /* advertise WMM/QoS + per-gen Capabilities  */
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
				s->dbg_assoc_resp_no_rsne++;
				if (s->akm == RF_2A4M1_SME_AKM_OWE || s->pmf_peer_caps == 0) {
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
		/* SoftMAC accepts M1 while ASSOCED and re-answers M1 retransmits during
		 * the 4-way (hostapd retries M1 if M2 is lost / not ACKed). An M1 that
		 * arrives before ASSOCED is stashed (hostapd fires it with Assoc-Resp).
		 * also accept M1 while CONNECTED — PTK rekey (new 4-way). */
		if (!eapol_ok)
			break;
		if (s->state != RF_2A4M1_SME_ASSOCED && s->state != RF_2A4M1_SME_4WAY && s->state != RF_2A4M1_SME_CONNECTED) {
			if (s->role == RF_2A4M1_SME_ROLE_STA && pdu_len <= sizeof s->early_m1) {
				memcpy(s->early_m1, pdu, pdu_len);
				s->early_m1_len = (uint16_t)pdu_len;
				s->early_m1_valid = true;
				s->eapol_m1_early++;
			}
			break;
		}
		if (!(rx_ki & RF_2A4M1_SME_KI_PAIRWISE))
			break;   /* group frames are F_G1 */
		rf_2a4m1_sta_on_m1(s, pdu, pdu_len);
		break;
	case RF_2A4M1_F_M3: {
		/* M3 confirms the 4-way: the initial one (SME_4WAY), or a PTK REKEY  — an M3 that
		 * arrives while CONNECTED with a rekey staged (s->rekey_pending). The rekey M3 is the
		 * FIRST authenticated frame of the rekey: its MIC + Key-Data unwrap key off the STAGED
		 * s->rekey_ptk, and only once it verifies is the staged PTK promoted into the live s->ptk.
		 * Any failure aborts the rekey and leaves the live connection (ptk/replay/TK) untouched. */
		bool rekey = (s->state == RF_2A4M1_SME_CONNECTED && s->rekey_pending);
		const uint8_t *m3_ptk = rekey ? s->rekey_ptk : s->ptk;

		/* ---- M4 RETRANSMISSION (the authenticator's M3 retry) ----------------
		 * The 4-way is finished for the SUPPLICANT the instant it sends M4 — but
		 * for the AUTHENTICATOR only when it RECEIVES that M4, and M4 is a single
		 * unacknowledged 802.11 frame. If it is lost, hostapd/any authenticator
		 * RETRANSMITS M3 (IEEE 802.11 dot11RSNAConfigPairwiseUpdateCount, default
		 * 4 tries over ~2 s), and the supplicant MUST answer each one with a fresh
		 * M4. A supplicant that ignores the retry is one whose peer never opens
		 * its 802.1X controlled port and then deauthenticates it at its own
		 * timeout with reason 15 (4-Way Handshake Timeout) — while the supplicant
		 * itself believes the handshake completed and its keys are installed.
		 *
		 * The state gate below (`M3 only during the 4-way`) made every retry a
		 * silent drop, and the replay gate under it would have dropped a
		 * same-counter retry even if the state gate had not. Both are correct for
		 * the CONFIRMING M3; neither is correct for a RETRY.
		 *
		 * KRACK: this path deliberately does NOT re-install anything. It does not
		 * unwrap the Key Data, does not touch the GTK/IGTK, and does not call
		 * sme_install_data_key — so the TK, the TX PN and the per-TID RX replay
		 * counters are untouched by definition, which is the precise property
		 * key-reinstallation attacks need and do not get. It only re-sends the
		 * MIC'd M4 the AP is waiting for.
		 *
		 * The gate is deliberately narrow: STA role, CONNECTED, no rekey staged,
		 * a MIC that verifies under the LIVE PTK, a replay counter that does not
		 * go backwards, and the SAME ANonce this PTK was derived from — so a
		 * fresh 4-way (which always opens with M1 and a new ANonce, and takes the
		 * rekey path) can never be mistaken for a retry. */
		if (s->role == RF_2A4M1_SME_ROLE_STA && s->state == RF_2A4M1_SME_CONNECTED && !rekey &&
		    eapol_ok && rf_2a4m1_bytes_eq(rx_nonce, s->anonce, RF_2A4M1_SME_NONCE_LEN)) {
			if (rx_replay < s->replay)
				break;                                   /* stale retry */
			if (!rf_2a4m1_eapol_mic_ok(s, pdu, pdu_len)) { s->bad_mic++; break; }
			s->replay = rx_replay;                           /* echo what it sent */
			rf_2a4m1_tx_eapol(s, rf_2a4m1_sme_ki_m4(s), 0, s->replay, NULL, NULL, 0);
			s->eapol_m4_tx++;
			s->eapol_m3_retx++;
			break;
		}
		if ((s->state != RF_2A4M1_SME_4WAY && !rekey) || !eapol_ok)   /* M3 only during the 4-way */
			break;
		if (rx_replay <= s->replay) { break; }               /* replay / stale */
		if (!rf_2a4m1_eapol_mic_ok_ptk(s, m3_ptk, pdu, pdu_len)) { s->bad_mic++; if (rekey) rf_2a4m1_sme_rekey_abort(s); break; }
		s->eapol_m3_rx++;
		/* unwrap the KEK-encrypted Key Data, then parse the RSN GTK KDE */
		uint8_t kde[RF_2A4M1_SME_KDE_MAX];
		size_t kl = s->crypto->key_unwrap(kde, sizeof kde, &m3_ptk[RF_2A4M1_SME_KEK_OFF],
		                                  rx_kd, rx_kdl);
		if (kl == 0) { s->bad_mic++; if (rekey) rf_2a4m1_sme_rekey_abort(s); break; }  /* unwrap integrity fail */
		uint8_t gtk[RF_2A4M1_SME_GTK_LEN];
		bool gtk_ok = rf_2a4m1_gtk_kde_find(kde, kl, gtk);           /* walk KDEs (RSN may precede GTK) */
		bool ocv_reject = false;
		/* §12.7.6.4 -- the floor under deciding MFP from the announced RSNE (C17). The
		 * Beacon / Probe-Response RSNE is NOT authenticated: it is what the (Re)Assoc-Resp MFP
		 * gate now reads when the frame carries no RSNE (which a hostapd SAE/PSK AP never
		 * sends), so a station that trusts it needs the KEK-wrapped copy in M3 to agree with
		 * it, or an attacker that edited the beacon in flight gets a PMF-required association
		 * the AP never advertised. Decided here, BEFORE any key is installed -- the same
		 * decide-then-install order the OCV check above had to be moved to for the identical
		 * reason. No authenticated copy is a refusal, not a pass.
		 */
		bool rsne_reject = false;
		if (s->mfp_active && s->ann_rsne_len >= 4) {
			const uint8_t *m3b = NULL;
			size_t m3bl = 0;
			if (!rf_2a4m1_rsn_kde_find(kde, kl, &m3b, &m3bl)) {
				s->dbg_m3_rsne_absent++;
				s->dbg_m3_kde_len = 0;
				s->dbg_ann_rsne_len = s->ann_rsne_len;
				rf_2a4m1_rsne_capture(s, NULL, 0);
				/* ABSENT IS NOT A REFUSAL BY DEFAULT. Measured 2026-11-03 against this rig's
				 * own hostapd 2.10 (SAE, ieee80211w=2, sae_pwe=0 -- a correct real WPA3-PMF
				 * AP): `connect: m3rsne: mismatch=0 absent=1 m3len=0 annlen=22 m3=[]`, and
				 * refusing it stalled the station at `m3_rx=1 m4_tx=0 ptk=0 gtk=0`. hostapd
				 * puts the GTK KDE in M3 and no RSN KDE for a non-FT association;
				 * 802.11 12.7.6.4 defines the comparison on the RSNE the AP DOES send, and
				 * wpa_supplicant likewise acts only on a KDE that is present. So absence is
				 * counted, not fatal -- the counter is what lets an arm see that no
				 * authenticated copy was ever offered -- and a deployment that wants the
				 * strict reading turns it into a refusal with m3_rsne_required.
				 */
				rsne_reject = s->m3_rsne_required;
			} else if (m3bl != (size_t)s->ann_rsne_len - 2 ||
				   !rf_2a4m1_rsn_bytes_equal(m3b, s->ann_rsne + 2, m3bl)) {
				s->dbg_m3_rsne_mismatch++;
				s->dbg_m3_rsne_mismatch_len = (uint16_t)m3bl;
				s->dbg_ann_rsne_len = s->ann_rsne_len;
				/* The refusal has to be auditable from the console: which two byte strings
				 * disagreed, not just that they did. Measured 2026-11-03, where a real
				 * hostapd SAE AP was refused (m3_rx=1, m4_tx=0, ptk=0, gtk=0) and the
				 * counters alone could not say whether the difference was the group
				 * management cipher field, the capability word, or my own capture.
				 */
				rf_2a4m1_rsne_capture(s, m3b, m3bl);
				rsne_reject = true;
			}
		}
		if (rsne_reject) {
			s->dbg_fail_reason = 12;  /* C17: M3's RSN KDE is not the announced RSNE */
			s->state = RF_2A4M1_SME_FAILED;
			if (rekey)
				rf_2a4m1_sme_rekey_abort(s);
			rf_2a4m1_crypto_wipe(kde, sizeof kde);
			rf_2a4m1_crypto_wipe(gtk, sizeof gtk);
			break;                  /* no IGTK install, no PTK promotion, no M4 */
		}
		/* When MFP is active, install the IGTK + the WPA3-R3 keys/policy from the M3 Key Data. */
		if (gtk_ok && s->mfp_active) {
			/* OCV  FIRST: the AP's OCI must match our operating channel — else REJECT
			 * (MITM). This used to run AFTER the installs below, so an M3 that OCV then
			 * rejected still left the group management keys LIVE — the verdict gated sending
			 * M4 but not the key state it was supposed to protect. Decide, then install. */
			if (s->ocv_enabled) {
				struct rf_2a4m1_pmf_oci ap_oci;

				/* Absent and mismatched are counted apart: an AP that negotiated OCV
				 * and then sends no OCI at all is a different fault (and a different
				 * hostapd configuration error) from one whose OCI names another channel,
				 * and both are refused. */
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
			if (!ocv_reject) {
				uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN]; uint16_t kid = 4; uint64_t ipn = 0;
				if (rf_2a4m1_igtk_kde_find(kde, kl, igtk, &kid, &ipn))
					rf_2a4m1_pmf_igtk_install(&s->igtk, igtk, kid, ipn);
				rf_2a4m1_crypto_wipe(igtk, sizeof igtk);
				/* Beacon Protection : install the BIGTK from its KDE (KeyID 6/7).
				 * NOT gated on beacon_prot_enabled the way the first cut was: a station
				 * does not choose whether the AP protects its Beacons, the AP does, and
				 * hostapd puts the KDE in M3 whenever it does. Reading the local policy
				 * here instead meant the shipped driver — which never calls
				 * sme_set_beacon_protection() — threw away the key a protecting AP had
				 * just handed it, so beacon protection could not exist on silicon however
				 * the AP was configured. The KDE's presence is the AP's decision; this is
				 * the receiver, and a receiver does not veto what it was offered.
				 * beacon_prot_enabled stays what it always was: the AP-role decision about
				 * whether to GENERATE a BIGTK and protect the Beacons it sends. */
				{
					uint8_t bigtk[RF_2A4M1_BIP_IGTK_LEN]; uint16_t bkid = 6; uint64_t bipn = 0;
					if (rf_2a4m1_pmf_bigtk_kde_find(kde, kl, bigtk, &bkid, &bipn)) {
						rf_2a4m1_pmf_igtk_install(&s->bigtk, bigtk, bkid, bipn);
						s->bigtk_installed++;
					}
					rf_2a4m1_crypto_wipe(bigtk, sizeof bigtk);
				}
			}
			/* Transition Disable : record + honor the advertised bitmap. */
			uint8_t tdbm;
			if (rf_2a4m1_pmf_td_kde_find(kde, kl, &tdbm)) {
				s->td_bitmap = tdbm;
				s->td_received = true;
			}
		}
		rf_2a4m1_crypto_wipe(kde, sizeof kde);                        /* plaintext KDE consumed */
		if (!gtk_ok) { rf_2a4m1_crypto_wipe(gtk, sizeof gtk); if (rekey) rf_2a4m1_sme_rekey_abort(s); break; }
		if (ocv_reject) { rf_2a4m1_crypto_wipe(gtk, sizeof gtk); if (rekey) rf_2a4m1_sme_rekey_abort(s); break; }   /* OCV mismatch → drop M3, no M4 */
		/* COMMIT : the M3 MIC verified under the staged PTK — promote it to the live PTK
		 * ATOMICALLY, before anything below reads s->ptk (the M4 MIC, sme_install_data_key).
		 * This is the ONLY point a rekey mutates live key/replay state. */
		if (rekey) {
			memcpy(s->ptk, s->rekey_ptk, RF_2A4M1_SME_PTK_LEN);
			rf_2a4m1_crypto_wipe(s->rekey_ptk, sizeof s->rekey_ptk);
			s->rekey_replay = 0;
			s->rekey_pending = false;
		}
		s->replay = rx_replay;
		memcpy(s->gtk, gtk, RF_2A4M1_SME_GTK_LEN);
		rf_2a4m1_crypto_wipe(gtk, sizeof gtk);                        /* local GTK copy consumed */
		s->ptk_installed = s->gtk_installed = true;
		rf_2a4m1_sme_install_data_key(s);                             /* KRACK: keep RX PN state on a same-TK reinstall */
		/* M4: MIC + Secure, echo the replay counter, no key length/data */
		rf_2a4m1_tx_eapol(s, rf_2a4m1_sme_ki_m4(s), 0, s->replay, NULL, NULL, 0);
		s->eapol_m4_tx++;
		s->connected = true;
		s->state = RF_2A4M1_SME_CONNECTED;
		if (s->ft_enabled) rf_2a4m1_sme_ft_establish(s);   /* establish PMK-R0 for this MD  */
		break;
	}
	case RF_2A4M1_F_G1:
		/* Group Key Handshake message 1 (Key Type = Group). Install a new GTK
		 * without touching the PTK; answer with G2. Only once CONNECTED. */
		if (s->state != RF_2A4M1_SME_CONNECTED || !eapol_ok)
			break;
		if ((rx_ki & RF_2A4M1_SME_KI_PAIRWISE) != 0)
			break;
		if (rx_replay <= s->replay) { break; }
		if (!rf_2a4m1_eapol_mic_ok(s, pdu, pdu_len)) { s->bad_mic++; break; }
		{
			uint8_t gkde[RF_2A4M1_SME_KDE_MAX];
			size_t gkl = s->crypto->key_unwrap(gkde, sizeof gkde, &s->ptk[RF_2A4M1_SME_KEK_OFF],
			                                   rx_kd, rx_kdl);
			if (gkl == 0) { s->bad_mic++; break; }
			uint8_t ggtk[RF_2A4M1_SME_GTK_LEN];
			bool gok = rf_2a4m1_gtk_kde_find(gkde, gkl, ggtk);
			rf_2a4m1_crypto_wipe(gkde, sizeof gkde);
			if (!gok) { rf_2a4m1_crypto_wipe(ggtk, sizeof ggtk); break; }
			s->replay = rx_replay;
			memcpy(s->gtk, ggtk, RF_2A4M1_SME_GTK_LEN);
			rf_2a4m1_crypto_wipe(ggtk, sizeof ggtk);
			s->gtk_installed = true;
			{
				uint16_t g2ki = rf_2a4m1_sme_akm_wpa3(s)
					? (uint16_t)(RF_2A4M1_SME_KI_VER_AKM | RF_2A4M1_SME_KI_MIC | RF_2A4M1_SME_KI_SECURE)
					: (uint16_t)(RF_2A4M1_SME_KI_VER_AES | RF_2A4M1_SME_KI_MIC | RF_2A4M1_SME_KI_SECURE);
				rf_2a4m1_tx_eapol(s, g2ki, 0, s->replay, NULL, NULL, 0);
			}
			s->eapol_g1_rx++;
			s->eapol_g2_tx++;
		}
		break;
	case RF_2A4M1_F_DATA:
		rf_2a4m1_rx_data(s, in, len);                     /* TK-protected data plane */
		break;
	case RF_2A4M1_F_QOS_DATA:
		rf_2a4m1_rx_qos_data(s, in, len);                 /* QoS-Data plane (QoS Control + TID/AC) */
		break;
	case RF_2A4M1_F_FT_AUTH2:                             /* FT-over-air: AP→STA Authentication seq 2 */
		if (s->ft_enabled && s->ft_r0_valid)
			rf_2a4m1_ft_sta_on_auth2(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
		break;
	case RF_2A4M1_F_FT_REASSOC_RESP:                      /* FT Reassociation Resp → install keys, no 4-way */
		if (s->ft_enabled && s->ft_r0_valid)
			rf_2a4m1_ft_sta_on_reassoc(s, &in[RF_2A4M1_SME_PFX_LEN], len - RF_2A4M1_SME_PFX_LEN);
		break;
	case RF_2A4M1_F_FT_DS_RESP:                          /* FT-over-DS: current-AP→STA FT Response Action */
		if (s->ft_enabled && s->ft_r0_valid)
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
	rf_2a4m1_tx_raw(s, f, body + RF_2A4M1_SME_MIC_LEN);
	return RF_2A4M1_S8021X_OK;
}

void rf_2a4m1_sme_set_qos_advertise(struct rf_2a4m1_sme *s, bool on) { s->qos_advertise = on; }

void rf_2a4m1_sme_set_edca_advert(struct rf_2a4m1_sme *s, const struct rf_2a4m1_edca_param *p)
{
	if (!p)
		return;
	s->edca_advert = *p;
	s->edca_advert_set = true;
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

static uint8_t rf_2a4m1_addts_ac_up(uint8_t ac)
{
	return (ac == RF_2A4M1_QOS_AC_VO) ? (uint8_t)6 : (uint8_t)5;   /* VO or VI (the ACM-marked ACs) */
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_addts_request(struct rf_2a4m1_sme *s, uint8_t tsid, uint8_t ac,
                                uint8_t direction, uint16_t medium_time)
{
	if (s->role != RF_2A4M1_SME_ROLE_STA || s->state != RF_2A4M1_SME_CONNECTED || !s->qos_enabled)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (tsid > 0x0f || (ac != RF_2A4M1_QOS_AC_VI && ac != RF_2A4M1_QOS_AC_VO))
		return RF_2A4M1_S8021X_ERR_INVAL;   /* admission control applies only to the ACM-marked VI/VO ACs */
	struct rf_2a4m1_tspec t;
	memset(&t, 0, sizeof t);
	t.ts.traffic_type  = true;                       /* aperiodic — typical for a VI/VO stream */
	t.ts.tsid          = tsid;
	t.ts.direction     = (uint8_t)(direction & 0x03);
	t.ts.access_policy = 1;                          /* EDCA / contention-based admission */
	t.ts.user_priority = rf_2a4m1_addts_ac_up(ac);
	t.medium_time      = medium_time;                /* the airtime the accumulator accounts */
	s->addts_resp_received = false;
	s->addts_last_status   = 0;
	uint8_t f[RF_2A4M1_SME_PFX_LEN + 3 + 2 + RF_2A4M1_TSPEC_BODY_LEN];
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(RF_2A4M1_F_ADDTS_REQ);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	size_t n = rf_2a4m1_addts_req_build(&f[RF_2A4M1_SME_PFX_LEN], sizeof f - RF_2A4M1_SME_PFX_LEN, ++s->addts_dialog, &t);
	if (n == 0)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_tx_raw(s, f, RF_2A4M1_SME_PFX_LEN + n);
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_delts(struct rf_2a4m1_sme *s, uint8_t tsid)
{
	if (s->role != RF_2A4M1_SME_ROLE_STA || s->state != RF_2A4M1_SME_CONNECTED)
		return RF_2A4M1_S8021X_ERR_STATE;
	if (tsid > 0x0f)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_qos_admission_release(&s->admission, tsid);      /* free our own accumulated medium time first */
	struct rf_2a4m1_ts_info ts;
	memset(&ts, 0, sizeof ts);
	ts.tsid = tsid;
	uint8_t f[RF_2A4M1_SME_PFX_LEN + 7];
	f[RF_2A4M1_SME_PFX_TYPE] = RF_2A4M1_SME_INT_ENC(RF_2A4M1_F_DELTS);
	memcpy(&f[RF_2A4M1_SME_PFX_ADDR], s->self.a, RF_2A4M1_ETH_ALEN);
	size_t n = rf_2a4m1_delts_build(&f[RF_2A4M1_SME_PFX_LEN], sizeof f - RF_2A4M1_SME_PFX_LEN, &ts, 0 /* reason */);
	if (n == 0)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_tx_raw(s, f, RF_2A4M1_SME_PFX_LEN + n);
	return RF_2A4M1_S8021X_OK;
}

void rf_2a4m1_sme_set_admission_limit(struct rf_2a4m1_sme *s, uint8_t ac, uint32_t limit)
{
	rf_2a4m1_qos_admission_set_limit(&s->admission, ac, limit);
}

void rf_2a4m1_sme_set_pmf(struct rf_2a4m1_sme *s, enum rf_2a4m1_pmf_mode mode) { s->rf_2a4m1_pmf_mode = (uint8_t)mode; }

static rf_2a4m1_s8021x_status rf_2a4m1_tx_protected_group_mgmt(struct rf_2a4m1_sme *s, uint8_t subtype, uint16_t reason)
{
	if (s->state != RF_2A4M1_SME_CONNECTED || !s->mfp_active || !s->igtk.installed)
		return RF_2A4M1_S8021X_ERR_STATE;
	static const rf_2a4m1_mac_addr rf_2a4m1_bcast = {{0xff,0xff,0xff,0xff,0xff,0xff}};
	uint8_t body[2] = { (uint8_t)reason, (uint8_t)(reason >> 8) };   /* reason code, LE */
	uint8_t f[RF_2A4M1_BIP_MGMT_HDR_LEN + 2 + RF_2A4M1_BIP_MMIE_LEN];
	size_t n = rf_2a4m1_pmf_build_protected_mgmt(&s->igtk, f, sizeof f, subtype,
	                                    &rf_2a4m1_bcast, &s->self, &s->peer, body, sizeof body, 0);
	if (n == 0)
		return RF_2A4M1_S8021X_ERR_INVAL;
	rf_2a4m1_tx_raw(s, f, n);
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
	/* An explicit call pins OCV: the announce handler's auto rule reads ocv_auto to know
	 * whether it owns the bit or a caller does, and without clearing it here a caller that
	 * armed OCV by hand would find the next Beacon turning it back off against an AP that
	 * advertises no OCVC. Last writer wins, and the writer that was told beats the one that
	 * inferred. */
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
	if (src)
		rf_2a4m1_pmf_ap_on_spurious_reassoc(s, src);
}

void rf_2a4m1_sme_sa_query_tick(struct rf_2a4m1_sme *s)
{
	if (s->role != RF_2A4M1_SME_ROLE_AP || !s->mfp_active)
		return;
	uint8_t q[RF_2A4M1_PMF_SA_QUERY_LEN];
	size_t qn = rf_2a4m1_pmf_sa_query_tick(&s->sa_query, q, sizeof q);
	if (qn)
		rf_2a4m1_sa_query_tx(s, RF_2A4M1_F_SA_QUERY_REQ, q, qn);
}

void rf_2a4m1_sme_set_ft(struct rf_2a4m1_sme *s, uint16_t mdid, const uint8_t *ssid, size_t ssid_len,
                const uint8_t *r0kh_id, size_t r0kh_len)
{
	s->ft_enabled = true;
	s->ft_mdid = mdid;
	if (ssid_len > sizeof s->ft_ssid) ssid_len = sizeof s->ft_ssid;
	if (ssid && ssid_len) memcpy(s->ft_ssid, ssid, ssid_len);
	s->ft_ssid_len = (uint8_t)ssid_len;
	if (r0kh_len > sizeof s->ft_r0kh_id) r0kh_len = sizeof s->ft_r0kh_id;
	if (r0kh_id && r0kh_len) memcpy(s->ft_r0kh_id, r0kh_id, r0kh_len);
	s->ft_r0kh_len = (uint8_t)r0kh_len;
}

void rf_2a4m1_sme_ft_establish(struct rf_2a4m1_sme *s)
{
	if (!s->ft_enabled)
		return;
	/* S0KH-ID = the STA MAC: self on the STA, the associated peer on the AP. */
	const rf_2a4m1_mac_addr *s0kh = (s->role == RF_2A4M1_SME_ROLE_STA) ? &s->self : &s->peer;
	uint8_t mdid_le[2] = { (uint8_t)s->ft_mdid, (uint8_t)(s->ft_mdid >> 8) };
	if (rf_2a4m1_ft_derive_pmk_r0(s->pmk, RF_2A4M1_SME_PMK_LEN, s->ft_ssid, s->ft_ssid_len, mdid_le,
	                     s->ft_r0kh_id, s->ft_r0kh_len, s0kh,
	                     s->ft_pmk_r0, s->ft_pmk_r0_name))
		s->ft_r0_valid = true;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_ft_roam(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *target)
{
	if (s->role != RF_2A4M1_SME_ROLE_STA || !s->ft_enabled || !s->ft_r0_valid ||
	    s->state != RF_2A4M1_SME_CONNECTED || !target)
		return RF_2A4M1_S8021X_ERR_STATE;
	s->ft_target = *target;
	s->ft_completed = false;
	s->ric_resp_received = false;
	s->ric_granted = false;
	if (!rf_2a4m1_ft_gen_nonce32(s, s->ft_snonce, s->nonce_salt + 30))
		return RF_2A4M1_S8021X_ERR_INVAL;   /* no entropy -> no FT SNonce */
	rf_2a4m1_ft_tx_auth1(s);
	return RF_2A4M1_S8021X_OK;
}

rf_2a4m1_s8021x_status rf_2a4m1_sme_ft_roam_over_ds(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *target)
{
	if (s->role != RF_2A4M1_SME_ROLE_STA || !s->ft_enabled || !s->ft_r0_valid ||
	    s->state != RF_2A4M1_SME_CONNECTED || !target)
		return RF_2A4M1_S8021X_ERR_STATE;
	s->ft_target = *target;
	s->ft_completed = false;
	s->ric_resp_received = false;
	s->ric_granted = false;
	if (!rf_2a4m1_ft_gen_nonce32(s, s->ft_snonce, s->nonce_salt + 40))   /* fresh SNonce (distinct from over-air) */
		return RF_2A4M1_S8021X_ERR_INVAL;   /* no entropy -> no FT SNonce */
	rf_2a4m1_ft_tx_ds_request(s);                                   /* FT Request → the current AP over the air */
	return RF_2A4M1_S8021X_OK;
}

void rf_2a4m1_sme_set_ric_request(struct rf_2a4m1_sme *s, const struct rf_2a4m1_tspec *t)
{
	if (t) { s->ric_req = *t; s->ric_request_on = true; }
}

void rf_2a4m1_sme_set_ric_deny(struct rf_2a4m1_sme *s, bool deny) { s->ric_ap_deny = deny; }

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
	rf_2a4m1_tx_action_dot11(s, body, n);   /* real 802.11 Action ADDBA Request */
	s->ba_tx_req++;
	return RF_2A4M1_S8021X_OK;
}

