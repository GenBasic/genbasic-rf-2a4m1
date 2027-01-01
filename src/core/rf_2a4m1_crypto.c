// SPDX-License-Identifier: GPL-2.0
//
// rf-2a4m1 -- GPL Wi-Fi driver for MediaTek MT7601U USB silicon.
// WPA2/WPA3 crypto primitives (SHA/AES/CMAC/HKDF, P-256 ECDH/ECDSA, SAE/OWE, BIP)
//
// Copyright (c) GenBasic.
// Licensed under the GNU General Public License, version 2.
//
// This file is machine-generated. Do not hand-edit.


#include "rf_2a4m1_core.h"

/* file-scope constants + helper types */
#define RF_2A4M1_BIP_MAX_BODY 2304
#define RF_2A4M1_BIP_AAD_LEN  20
#define RF_2A4M1_CCM_NONCE_LEN 13
#define RF_2A4M1_CCM_M          8
#define RF_2A4M1_CCM_L          2
#define RF_2A4M1_CCM_AAD_MAX 30
#define RF_2A4M1_CR_ENTROPY_LEN 32
#define RF_2A4M1_CR_NONCE_LEN   16
struct rf_2a4m1_cr_lock {
#ifdef __KERNEL__
	spinlock_t l;
#else
	volatile unsigned char l;
#endif
};
typedef uint32_t rf_2a4m1_fe[8];
struct rf_2a4m1_jac { rf_2a4m1_fe X, Y, Z; };
struct rf_2a4m1_aff { rf_2a4m1_fe x, y; };
#define RF_2A4M1_GCMP_AAD_MAX 30
struct rf_2a4m1_ghash_lanes {
	uint64_t b0, b1, b2, b3, b4;
};
struct rf_2a4m1_ghash_key {
	uint64_t h0, h1;
#ifdef __SIZEOF_INT128__
	struct rf_2a4m1_ghash_lanes l0, l1, l01;
#endif
};
struct rf_2a4m1_gcm_cipher {
	int nr;                                         
	union {
		struct rf_2a4m1_aes128_ctx c128;
		struct rf_2a4m1_aes256_ctx c256;
	} rf_2a4m1_u;
};
#define RF_2A4M1_SAE_HNP_MIN_ITER 40
#define RF_2A4M1_SAE_COMMIT_TRIES 16
#define RF_2A4M1_SHA1_W(i) (w[(i) & 15] = rf_2a4m1_rol32(w[((i) + 13) & 15] ^ w[((i) + 8) & 15] ^ \
                                       w[((i) + 2) & 15] ^ w[(i) & 15], 1))
#define RF_2A4M1_SHA1_R0(v, w0, x, y, z, i) do { \
	(z) += (((w0) & ((x) ^ (y))) ^ (y)) + w[(i)] + 0x5A827999u + rf_2a4m1_rol32((v), 5); \
	(w0) = rf_2a4m1_rol32((w0), 30); \
} while (0)
#define RF_2A4M1_SHA1_R1(v, w0, x, y, z, i) do { \
	(z) += (((w0) & ((x) ^ (y))) ^ (y)) + RF_2A4M1_SHA1_W(i) + 0x5A827999u + rf_2a4m1_rol32((v), 5); \
	(w0) = rf_2a4m1_rol32((w0), 30); \
} while (0)
#define RF_2A4M1_SHA1_R2(v, w0, x, y, z, i) do { \
	(z) += ((w0) ^ (x) ^ (y)) + RF_2A4M1_SHA1_W(i) + 0x6ED9EBA1u + rf_2a4m1_rol32((v), 5); \
	(w0) = rf_2a4m1_rol32((w0), 30); \
} while (0)
#define RF_2A4M1_SHA1_R3(v, w0, x, y, z, i) do { \
	(z) += ((((w0) | (x)) & (y)) | ((w0) & (x))) + RF_2A4M1_SHA1_W(i) + 0x8F1BBCDCu + rf_2a4m1_rol32((v), 5); \
	(w0) = rf_2a4m1_rol32((w0), 30); \
} while (0)
#define RF_2A4M1_SHA1_R4(v, w0, x, y, z, i) do { \
	(z) += ((w0) ^ (x) ^ (y)) + RF_2A4M1_SHA1_W(i) + 0xCA62C1D6u + rf_2a4m1_rol32((v), 5); \
	(w0) = rf_2a4m1_rol32((w0), 30); \
} while (0)
#define RF_2A4M1_SHA256_S0(x) (rf_2a4m1_ror32((x), 2) ^ rf_2a4m1_ror32((x), 13) ^ rf_2a4m1_ror32((x), 22))
#define RF_2A4M1_SHA256_S1(x) (rf_2a4m1_ror32((x), 6) ^ rf_2a4m1_ror32((x), 11) ^ rf_2a4m1_ror32((x), 25))
#define RF_2A4M1_SHA256_CH(x, y, z)  (((x) & (y)) ^ ((~(x)) & (z)))
#define RF_2A4M1_SHA256_MAJ(x, y, z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
#define RF_2A4M1_SHA256_SIG0(x) (rf_2a4m1_ror32((x), 7) ^ rf_2a4m1_ror32((x), 18) ^ ((x) >> 3))
#define RF_2A4M1_SHA256_SIG1(x) (rf_2a4m1_ror32((x), 17) ^ rf_2a4m1_ror32((x), 19) ^ ((x) >> 10))
#define RF_2A4M1_SHA256_STEP(a, b, cc, d, e, f, g, h, kv, wv) do { \
	uint32_t _t1 = (h) + RF_2A4M1_SHA256_S1(e) + RF_2A4M1_SHA256_CH(e, f, g) + (kv) + (wv); \
	uint32_t _t2 = RF_2A4M1_SHA256_S0(a) + RF_2A4M1_SHA256_MAJ(a, b, cc); \
	(d) += _t1; \
	(h) = _t1 + _t2; \
} while (0)
#define RF_2A4M1_SHA256_EXP(i) \
	(w[(i)] += RF_2A4M1_SHA256_SIG0(w[((i) + 1) & 15]) + w[((i) + 9) & 15] + \
	           RF_2A4M1_SHA256_SIG1(w[((i) + 14) & 15]))

/* file-local forward declarations */
__attribute__((__noinline__))
static void rf_2a4m1_jac_add_aff(struct rf_2a4m1_jac *out, const struct rf_2a4m1_jac *a, const struct rf_2a4m1_aff *b);
__attribute__((__noinline__))
static void rf_2a4m1_jac_precompute_aff8(struct rf_2a4m1_aff tbl[8], const struct rf_2a4m1_jac *P);
static bool rf_2a4m1_block_cipher_df(const uint8_t *input, size_t input_len,
                            uint8_t *out, size_t out_len);
static bool rf_2a4m1_build_seed(bool use_df, uint8_t seed[CTR_DRBG_SEEDLEN],
                       const uint8_t *a, size_t a_len,
                       const uint8_t *b, size_t b_len,
                       const uint8_t *c, size_t c_len);
static bool rf_2a4m1_draw_seed(uint8_t entropy[RF_2A4M1_CR_ENTROPY_LEN], uint8_t nonce[RF_2A4M1_CR_NONCE_LEN]);
static bool rf_2a4m1_ensure_ready(void);
static bool rf_2a4m1_jac_is_inf(const struct rf_2a4m1_jac *p);
static bool rf_2a4m1_jac_to_affine(rf_2a4m1_fe x, rf_2a4m1_fe y, const struct rf_2a4m1_jac *p);
static bool rf_2a4m1_load_point(struct rf_2a4m1_jac *P, const uint8_t pt[64]);
static bool rf_2a4m1_point_on_curve(const rf_2a4m1_fe xm, const rf_2a4m1_fe ym);
static bool rf_2a4m1_reseed_now(void);
static bool rf_2a4m1_scalar_in_range(const uint8_t k[32]);
static bool rf_2a4m1_store_point(uint8_t out[64], const struct rf_2a4m1_jac *P);
static inline bool rf_2a4m1_ccmp_fc_has_a4(const uint8_t *hdr);
static inline bool rf_2a4m1_ccmp_fc_is_qos_data(const uint8_t *hdr);
static inline bool rf_2a4m1_fc_has_a4(const uint8_t *hdr);
static inline bool rf_2a4m1_fc_is_qos_data(const uint8_t *hdr);
static inline uint32_t rf_2a4m1_bs_subword(uint32_t w);
static inline uint64_t rf_2a4m1_bs_load_le64(const uint8_t p[8]);
static inline uint64_t rf_2a4m1_bs_transpose8x8(uint64_t x);
static inline uint64_t rf_2a4m1_gcmp_be64(const uint8_t p[8]);
static inline uint64_t rf_2a4m1_gcmp_rev64(uint64_t x);
static inline void rf_2a4m1_bs16_gf16_inv(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3,
				 uint32_t *r0, uint32_t *r1, uint32_t *r2, uint32_t *r3);
static inline void rf_2a4m1_bs16_gf16_mul(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3,
				 uint32_t b0, uint32_t b1, uint32_t b2, uint32_t b3,
				 uint32_t *r0, uint32_t *r1, uint32_t *r2, uint32_t *r3);
static inline void rf_2a4m1_bs16_gf4_mul(uint32_t a0, uint32_t a1,
				uint32_t b0, uint32_t b1,
				uint32_t *r0, uint32_t *r1);
static inline void rf_2a4m1_bs16_inv_mix_columns(uint32_t b[8]);
static inline void rf_2a4m1_bs16_inv_shift_rows(uint32_t b[8]);
static inline void rf_2a4m1_bs16_inv_sub_bytes(uint32_t b[8]);
static inline void rf_2a4m1_bs16_map_to_tower(const uint32_t x[8], uint32_t t[8]);
static inline void rf_2a4m1_bs16_mix_columns(uint32_t b[8]);
static inline void rf_2a4m1_bs16_pack(const uint8_t s[16], uint16_t b[8]);
static inline void rf_2a4m1_bs16_pack_rk(const uint32_t rk[4], uint16_t kb[8]);
static inline void rf_2a4m1_bs16_shift_rows(uint32_t b[8]);
static inline void rf_2a4m1_bs16_sub_bytes(uint32_t b[8]);
static inline void rf_2a4m1_bs16_tower_inv(const uint32_t t[8], uint32_t y[8]);
static inline void rf_2a4m1_bs16_unpack(const uint16_t b[8], uint8_t s[16]);
static inline void rf_2a4m1_bs64_gf16_inv(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3,
				 uint64_t *r0, uint64_t *r1, uint64_t *r2, uint64_t *r3);
static inline void rf_2a4m1_bs64_gf16_mul(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3,
				 uint64_t b0, uint64_t b1, uint64_t b2, uint64_t b3,
				 uint64_t *r0, uint64_t *r1, uint64_t *r2, uint64_t *r3);
static inline void rf_2a4m1_bs64_gf4_mul(uint64_t a0, uint64_t a1,
				uint64_t b0, uint64_t b1,
				uint64_t *r0, uint64_t *r1);
static inline void rf_2a4m1_bs64_map_to_tower(const uint64_t x[8], uint64_t t[8]);
static inline void rf_2a4m1_bs64_mix_columns(uint64_t b[8]);
static inline void rf_2a4m1_bs64_pack(const uint8_t in[64], uint64_t b[8]);
static inline void rf_2a4m1_bs64_shift_rows(uint64_t b[8]);
static inline void rf_2a4m1_bs64_sub_bytes(uint64_t b[8]);
static inline void rf_2a4m1_bs64_tower_inv(const uint64_t t[8], uint64_t y[8]);
static inline void rf_2a4m1_bs64_unpack(const uint64_t b[8], uint8_t out[64]);
static inline void rf_2a4m1_bs_store_le64(uint8_t p[8], uint64_t v);
static inline void rf_2a4m1_gcmp_clmul64_key(uint64_t a, uint64_t b,
				    const struct rf_2a4m1_ghash_lanes *bl,
				    uint64_t *r_lo, uint64_t *r_hi);
static inline void rf_2a4m1_gcmp_put_be64(uint8_t p[8], uint64_t v);
static inline void rf_2a4m1_ghash_key_init(struct rf_2a4m1_ghash_key *hk, uint64_t h0, uint64_t h1);
static inline void rf_2a4m1_ghash_lanes_init(struct rf_2a4m1_ghash_lanes *l, uint64_t b);
static int rf_2a4m1_bip_gmac_verify_impl(const uint8_t *frame, size_t frame_len,
                                const uint8_t *igtk, bool aes256,
                                uint64_t *replay_ctr, uint16_t *key_id_out);
static int rf_2a4m1_fe_sgn0(const rf_2a4m1_fe a);
static int rf_2a4m1_gcm_decrypt_core(const struct rf_2a4m1_gcm_cipher *bc, const uint8_t iv[12],
                            const uint8_t *aad, size_t aad_len,
                            const uint8_t *ct, size_t ct_len,
                            const uint8_t tag[16], uint8_t *pt);
static int rf_2a4m1_gcmp_decap(const uint8_t *in, size_t in_len, size_t hdr_len,
                      const uint8_t *tk, size_t tk_len, uint8_t *out, size_t out_cap,
                      uint64_t *pn_out, struct rf_2a4m1_gcmp_replay *rp);
static int rf_2a4m1_gcmp_decap_rx(const uint8_t *in, size_t in_len, size_t hdr_len,
                         const uint8_t *tk, size_t tk_len, uint8_t *out, size_t out_cap,
                         uint64_t *pn_out, struct rf_2a4m1_pn_replay *rp);
static int rf_2a4m1_mac_lt(const rf_2a4m1_mac_addr *x, const rf_2a4m1_mac_addr *y);
static int rf_2a4m1_nonce_lt(const uint8_t *x, const uint8_t *y);
static int rf_2a4m1_u256_cmp(const uint32_t a[8], const uint32_t b[8]);
static size_t rf_2a4m1_bip_gmac_protect_impl(uint8_t *out, size_t out_cap,
                                    const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                    const uint8_t *igtk, bool aes256,
                                    const uint8_t ipn[RF_2A4M1_BIP_IPN_LEN], uint16_t key_id);
static size_t rf_2a4m1_build_aad_nonce(const uint8_t *hdr, size_t hdr_len, uint64_t pn,
                              uint8_t aad[RF_2A4M1_CCM_AAD_MAX], uint8_t nonce[RF_2A4M1_CCM_NONCE_LEN]);
static size_t rf_2a4m1_gcmp_build_aad_nonce(const uint8_t *hdr, size_t hdr_len, uint64_t pn,
                                   uint8_t aad[RF_2A4M1_GCMP_AAD_MAX], uint8_t nonce[12]);
static size_t rf_2a4m1_gcmp_encap(uint8_t *out, size_t out_cap,
                         const uint8_t *hdr, size_t hdr_len,
                         const uint8_t *payload, size_t payload_len,
                         const uint8_t *tk, size_t tk_len, uint8_t key_id, uint64_t pn);
static size_t rf_2a4m1_real_key_unwrap(uint8_t *out, size_t out_cap, const uint8_t *kek,
                              const uint8_t *in, size_t in_len);
static size_t rf_2a4m1_real_key_wrap(uint8_t *out, size_t out_cap, const uint8_t *kek,
                            const uint8_t *in, size_t in_len);
static uint32_t rf_2a4m1_fe_eq(const rf_2a4m1_fe a, const rf_2a4m1_fe b);
static uint32_t rf_2a4m1_fe_is_zero(const rf_2a4m1_fe a);
static uint32_t rf_2a4m1_rol32(uint32_t v, unsigned n);
static uint32_t rf_2a4m1_ror32(uint32_t x, unsigned n);
static uint32_t rf_2a4m1_u256_sub_borrow(uint32_t r[8], const uint32_t a[8], const uint32_t b[8]);
static unsigned long rf_2a4m1_cr_lock(void);
static void rf_2a4m1_aes256_ccm(const uint8_t rf_2a4m1_key[32], const uint8_t nonce[RF_2A4M1_CCM_NONCE_LEN],
                       const uint8_t *adata, size_t adata_len,
                       uint8_t *mdata, size_t mdata_len, bool encrypt,
                       uint8_t mic[RF_2A4M1_CCMP256_MIC_LEN]);
static void rf_2a4m1_aes_ccm(const uint8_t rf_2a4m1_key[16], const uint8_t nonce[RF_2A4M1_CCM_NONCE_LEN],
                    const uint8_t *adata, size_t adata_len,
                    uint8_t *mdata, size_t mdata_len, bool encrypt,
                    uint8_t mic[RF_2A4M1_CCM_M]);
static void rf_2a4m1_aes_decrypt_rounds(const uint16_t (*rk_bs)[8], int nr,
                               const uint8_t in[16], uint8_t out[16]);
static void rf_2a4m1_aes_encrypt_4blocks_bs64(const uint16_t (*rk_bs)[8], int nr,
				     const uint8_t in[64], uint8_t out[64]);
static void rf_2a4m1_aes_encrypt_rounds(const uint16_t (*rk_bs)[8], int nr,
                               const uint8_t in[16], uint8_t out[16]);
static void rf_2a4m1_aff_cmov(struct rf_2a4m1_aff *r, const struct rf_2a4m1_aff *a, uint32_t flag);
static void rf_2a4m1_bcc(const struct rf_2a4m1_aes128_ctx *k, const uint8_t iv[CTR_DRBG_BLOCKLEN],
                const uint8_t *s, size_t s_len, uint8_t out[CTR_DRBG_BLOCKLEN]);
static void rf_2a4m1_be_to_fe(rf_2a4m1_fe r, const uint8_t b[32]);
static void rf_2a4m1_bip_aad(const uint8_t *hdr, uint8_t aad[RF_2A4M1_BIP_AAD_LEN]);
static void rf_2a4m1_bip_cmac256_compute_mic(const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                    const uint8_t *mmie, const uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN],
                                    uint8_t mic[RF_2A4M1_BIP_GMAC_MIC_LEN]);
static void rf_2a4m1_bip_compute_mic(const uint8_t *hdr, const uint8_t *body, size_t body_len,
                            const uint8_t *mmie, const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                            uint8_t mic[RF_2A4M1_BIP_MIC_LEN]);
static void rf_2a4m1_bip_gmac_compute_mic(const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                 const uint8_t *mmie, const uint8_t *igtk, bool aes256,
                                 uint8_t mic[RF_2A4M1_BIP_GMAC_MIC_LEN]);
static void rf_2a4m1_cr_unlock(unsigned long flags);
static void rf_2a4m1_ctr_drbg_update(struct rf_2a4m1_ctr_drbg *d, const uint8_t provided[CTR_DRBG_SEEDLEN]);
static void rf_2a4m1_ctr_drbg_update_ctx(struct rf_2a4m1_ctr_drbg *d, const struct rf_2a4m1_aes128_ctx *a,
                                const uint8_t provided[CTR_DRBG_SEEDLEN]);
static void rf_2a4m1_fe_add(rf_2a4m1_fe r, const rf_2a4m1_fe a, const rf_2a4m1_fe b);
static void rf_2a4m1_fe_cmov(rf_2a4m1_fe r, const rf_2a4m1_fe a, uint32_t flag);
static void rf_2a4m1_fe_cond_sub_mod(uint32_t r[8], const uint32_t t[8], uint32_t extra_carry,
                            const uint32_t mod[8]);
static void rf_2a4m1_fe_from_mont(rf_2a4m1_fe r, const rf_2a4m1_fe a);
static void rf_2a4m1_fe_inv(rf_2a4m1_fe r, const rf_2a4m1_fe a);
static void rf_2a4m1_fe_mul(rf_2a4m1_fe r, const rf_2a4m1_fe a, const rf_2a4m1_fe b);
static void rf_2a4m1_fe_reduce_once(rf_2a4m1_fe r, const rf_2a4m1_fe a);
static void rf_2a4m1_fe_set(rf_2a4m1_fe r, const uint32_t a[8]);
static void rf_2a4m1_fe_sqr(rf_2a4m1_fe r, const rf_2a4m1_fe a);
static void rf_2a4m1_fe_sqr_n(rf_2a4m1_fe r, const rf_2a4m1_fe a, int n);
static void rf_2a4m1_fe_sqrt(rf_2a4m1_fe r, const rf_2a4m1_fe a);
static void rf_2a4m1_fe_sub(rf_2a4m1_fe r, const rf_2a4m1_fe a, const rf_2a4m1_fe b);
static void rf_2a4m1_fe_to_be(uint8_t b[32], const rf_2a4m1_fe a);
static void rf_2a4m1_fe_to_mont(rf_2a4m1_fe r, const rf_2a4m1_fe a);
static void rf_2a4m1_fe_zero(rf_2a4m1_fe r);
static void rf_2a4m1_gcm_cipher_enc(const struct rf_2a4m1_gcm_cipher *bc,
                           const uint8_t in[16], uint8_t out[16]);
static void rf_2a4m1_gcm_cipher_enc4(const struct rf_2a4m1_gcm_cipher *bc,
                            const uint8_t in[64], uint8_t out[64]);
static void rf_2a4m1_gcm_cipher_init(struct rf_2a4m1_gcm_cipher *bc, const uint8_t *rf_2a4m1_key, size_t key_len);
static void rf_2a4m1_gcm_encrypt_core(const struct rf_2a4m1_gcm_cipher *bc, const uint8_t iv[12],
                             const uint8_t *aad, size_t aad_len,
                             const uint8_t *pt, size_t pt_len,
                             uint8_t *ct, uint8_t tag[16]);
static void rf_2a4m1_gcm_gctr(const struct rf_2a4m1_gcm_cipher *bc, const uint8_t icb[16],
                     const uint8_t *in, uint8_t *out, size_t len);
static void rf_2a4m1_gcm_ghash(const uint8_t h[16],
                      const uint8_t *aad, size_t aad_len,
                      const uint8_t *ct, size_t ct_len, uint8_t out[16]);
static void rf_2a4m1_gcm_j0(const uint8_t iv[12], uint8_t j0[16]);
static void rf_2a4m1_ghash_blocks(uint64_t *y0, uint64_t *y1, const struct rf_2a4m1_ghash_key *hk,
                         const uint8_t *data, size_t len);
static void rf_2a4m1_ghash_mul(uint64_t *y0, uint64_t *y1, const struct rf_2a4m1_ghash_key *hk);
static void rf_2a4m1_inc32(uint8_t ctr[16]);
static void rf_2a4m1_inc_v(uint8_t v[CTR_DRBG_BLOCKLEN]);
static void rf_2a4m1_jac_add(struct rf_2a4m1_jac *out, const struct rf_2a4m1_jac *a, const struct rf_2a4m1_jac *b);
static void rf_2a4m1_jac_cmov(struct rf_2a4m1_jac *r, const struct rf_2a4m1_jac *a, uint32_t flag);
static void rf_2a4m1_jac_double(struct rf_2a4m1_jac *out, const struct rf_2a4m1_jac *p);
static void rf_2a4m1_jac_mul(struct rf_2a4m1_jac *R, const uint8_t k[32], const struct rf_2a4m1_jac *P);
static void rf_2a4m1_jac_set_inf(struct rf_2a4m1_jac *p);
static void rf_2a4m1_lshift1(const uint8_t *in, uint8_t *out);
static void rf_2a4m1_real_data_crypt(uint8_t *buf, size_t len, const uint8_t *tk,
                            const rf_2a4m1_mac_addr *src, uint64_t pn);
static void rf_2a4m1_real_kdf(uint8_t ptk[RF_2A4M1_SME_PTK_LEN], const uint8_t *pmk,
                     const uint8_t anonce[RF_2A4M1_SME_NONCE_LEN], const uint8_t snonce[RF_2A4M1_SME_NONCE_LEN],
                     const rf_2a4m1_mac_addr *a, const rf_2a4m1_mac_addr *b);
static void rf_2a4m1_real_mic(uint8_t out[RF_2A4M1_SME_MIC_LEN], const uint8_t *kck,
                     const uint8_t *frame, size_t len);
static void rf_2a4m1_sae_cn(const uint8_t kck[RF_2A4M1_SAE_KEY_LEN], uint16_t send_confirm,
                   const uint8_t *sc1, const uint8_t *el1,
                   const uint8_t *sc2, const uint8_t *el2, uint8_t out[RF_2A4M1_SAE_KEY_LEN]);
static void rf_2a4m1_sha1_block(struct rf_2a4m1_sha1_ctx *c, const uint8_t *p);
static void rf_2a4m1_sha1_compress_20(uint32_t h[5], const uint32_t msg5[5], uint32_t w[16]);
static void rf_2a4m1_sha1_compress_words(uint32_t h[5], uint32_t w[16]);
static void rf_2a4m1_sha1_hmac_precompute(const uint8_t *rf_2a4m1_key, size_t key_len,
                                 uint32_t ipad_h[5], uint32_t opad_h[5]);
static void rf_2a4m1_sha1_sw_final(struct rf_2a4m1_sha1_ctx *c, uint8_t out[RF_2A4M1_SHA1_DIGEST_LEN]);
static void rf_2a4m1_sha1_sw_init(struct rf_2a4m1_sha1_ctx *c);
static void rf_2a4m1_sha1_sw_update(struct rf_2a4m1_sha1_ctx *c, const uint8_t *data, size_t len);
static void rf_2a4m1_sha256_block(struct rf_2a4m1_sha256_ctx *c, const uint8_t *p);
static void rf_2a4m1_sha256_hmac_precompute(const uint8_t *rf_2a4m1_key, size_t key_len,
                                   uint32_t ipad_h[8], uint32_t opad_h[8]);
static void rf_2a4m1_sha256_sw_final(struct rf_2a4m1_sha256_ctx *c, uint8_t out[RF_2A4M1_SHA256_DIGEST_LEN]);
static void rf_2a4m1_sha256_sw_init(struct rf_2a4m1_sha256_ctx *c);
static void rf_2a4m1_sha256_sw_update(struct rf_2a4m1_sha256_ctx *c, const uint8_t *data, size_t len);

static inline uint64_t rf_2a4m1_bs_transpose8x8(uint64_t x)
{
	uint64_t t;

	t = (x ^ (x >> 7)) & 0x00aa00aa00aa00aaULL;
	x = x ^ t ^ (t << 7);
	t = (x ^ (x >> 14)) & 0x0000cccc0000ccccULL;
	x = x ^ t ^ (t << 14);
	t = (x ^ (x >> 28)) & 0x00000000f0f0f0f0ULL;
	x = x ^ t ^ (t << 28);
	return x;
}

static inline uint64_t rf_2a4m1_bs_load_le64(const uint8_t p[8])
{
	return (uint64_t)p[0] | ((uint64_t)p[1] << 8) |
	       ((uint64_t)p[2] << 16) | ((uint64_t)p[3] << 24) |
	       ((uint64_t)p[4] << 32) | ((uint64_t)p[5] << 40) |
	       ((uint64_t)p[6] << 48) | ((uint64_t)p[7] << 56);
}

static inline void rf_2a4m1_bs_store_le64(uint8_t p[8], uint64_t v)
{
	p[0] = (uint8_t)(v);
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
	p[4] = (uint8_t)(v >> 32);
	p[5] = (uint8_t)(v >> 40);
	p[6] = (uint8_t)(v >> 48);
	p[7] = (uint8_t)(v >> 56);
}

static inline void rf_2a4m1_bs16_pack(const uint8_t s[16], uint16_t b[8])
{
	uint64_t w0 = rf_2a4m1_bs_transpose8x8(rf_2a4m1_bs_load_le64(s));
	uint64_t w1 = rf_2a4m1_bs_transpose8x8(rf_2a4m1_bs_load_le64(s + 8));

	for (int k = 0; k < 8; k++)
		b[k] = (uint16_t)(((w0 >> (8 * k)) & 0xffu) |
				  (((w1 >> (8 * k)) & 0xffu) << 8));
}

static inline void rf_2a4m1_bs16_unpack(const uint16_t b[8], uint8_t s[16])
{
	uint64_t w0 = 0, w1 = 0;

	for (int k = 0; k < 8; k++) {
		w0 |= ((uint64_t)(b[k] & 0xffu)) << (8 * k);
		w1 |= ((uint64_t)((b[k] >> 8) & 0xffu)) << (8 * k);
	}
	rf_2a4m1_bs_store_le64(s, rf_2a4m1_bs_transpose8x8(w0));
	rf_2a4m1_bs_store_le64(s + 8, rf_2a4m1_bs_transpose8x8(w1));
}

static inline void rf_2a4m1_bs64_pack(const uint8_t in[64], uint64_t b[8])
{
	for (int k = 0; k < 8; k++)
		b[k] = 0;
	for (int g = 0; g < 8; g++) {
		uint64_t w = rf_2a4m1_bs_transpose8x8(rf_2a4m1_bs_load_le64(in + 8 * g));
		for (int k = 0; k < 8; k++)
			b[k] |= ((w >> (8 * k)) & 0xffULL) << (8 * g);
	}
}

static inline void rf_2a4m1_bs64_unpack(const uint64_t b[8], uint8_t out[64])
{
	for (int g = 0; g < 8; g++) {
		uint64_t w = 0;
		for (int k = 0; k < 8; k++)
			w |= ((b[k] >> (8 * g)) & 0xffULL) << (8 * k);
		rf_2a4m1_bs_store_le64(out + 8 * g, rf_2a4m1_bs_transpose8x8(w));
	}
}

static inline void rf_2a4m1_bs64_gf4_mul(uint64_t a0, uint64_t a1,
				uint64_t b0, uint64_t b1,
				uint64_t *r0, uint64_t *r1)
{
	uint64_t p0 = a0 & b0;
	uint64_t p1 = a1 & b1;
	uint64_t p2 = (a0 ^ a1) & (b0 ^ b1);

	*r0 = p1 ^ p0;
	*r1 = p2 ^ p0;
}

static inline void rf_2a4m1_bs64_gf16_mul(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3,
				 uint64_t b0, uint64_t b1, uint64_t b2, uint64_t b3,
				 uint64_t *r0, uint64_t *r1, uint64_t *r2, uint64_t *r3)
{
	uint64_t p00, p01, p10, p11, p20, p21;

	rf_2a4m1_bs64_gf4_mul(a0, a1, b0, b1, &p00, &p01);
	rf_2a4m1_bs64_gf4_mul(a2, a3, b2, b3, &p10, &p11);
	rf_2a4m1_bs64_gf4_mul(a0 ^ a2, a1 ^ a3, b0 ^ b2, b1 ^ b3, &p20, &p21);
	/* gf4_mul_phi(p10, p11) = (p11, p10 ^ p11) */
	*r0 = p00 ^ p11;
	*r1 = p01 ^ p10 ^ p11;
	*r2 = p20 ^ p00;
	*r3 = p21 ^ p01;
}

static inline void rf_2a4m1_bs64_gf16_inv(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3,
				 uint64_t *r0, uint64_t *r1, uint64_t *r2, uint64_t *r3)
{
	uint64_t m0, m1, n0, n1, ni0, ni1;

	/* Norm N = phi * sq(a_hi) ^ mul(a_hi, a_lo) ^ sq(a_lo) in GF(2^2). */
	rf_2a4m1_bs64_gf4_mul(a2, a3, a0, a1, &m0, &m1);
	n0 = a3 ^ m0 ^ a0 ^ a1;
	n1 = a2 ^ m1 ^ a1;
	/* In GF(2^2), inv(n) = sq(n) = (n0 ^ n1, n1). */
	ni0 = n0 ^ n1;
	ni1 = n1;
	rf_2a4m1_bs64_gf4_mul(a0 ^ a2, a1 ^ a3, ni0, ni1, r0, r1);
	rf_2a4m1_bs64_gf4_mul(a2, a3, ni0, ni1, r2, r3);
}

static inline void rf_2a4m1_bs64_tower_inv(const uint64_t t[8], uint64_t y[8])
{
	uint64_t s0, s1, s2, s3;
	uint64_t m0, m1, m2, m3;
	uint64_t ni0, ni1, ni2, ni3;

	/* s = sq(a_hi) * lam (lam = 8 = y*z): 3 XORs */
	s0 = t[6];
	s1 = t[6] ^ t[7];
	s2 = t[5] ^ s1;
	s3 = t[4] ^ t[7];
	/* m = a_lo * (a_lo ^ a_hi) */
	rf_2a4m1_bs64_gf16_mul(t[0], t[1], t[2], t[3],
		      t[0] ^ t[4], t[1] ^ t[5], t[2] ^ t[6], t[3] ^ t[7],
		      &m0, &m1, &m2, &m3);
	rf_2a4m1_bs64_gf16_inv(s0 ^ m0, s1 ^ m1, s2 ^ m2, s3 ^ m3,
		      &ni0, &ni1, &ni2, &ni3);
	rf_2a4m1_bs64_gf16_mul(t[0] ^ t[4], t[1] ^ t[5], t[2] ^ t[6], t[3] ^ t[7],
		      ni0, ni1, ni2, ni3, &y[0], &y[1], &y[2], &y[3]);
	rf_2a4m1_bs64_gf16_mul(t[4], t[5], t[6], t[7],
		      ni0, ni1, ni2, ni3, &y[4], &y[5], &y[6], &y[7]);
}

static inline void rf_2a4m1_bs64_map_to_tower(const uint64_t x[8], uint64_t t[8])
{
	uint64_t x167 = x[1] ^ x[6] ^ x[7];
	uint64_t x1456 = x[1] ^ x[4] ^ x[5] ^ x[6];

	t[0] = x[0] ^ x[2];
	t[1] = x167;
	t[2] = x[2] ^ x[5];
	t[3] = x167 ^ x[3];
	t[4] = x[1] ^ x[5] ^ x[7];
	t[5] = x1456;
	t[6] = x1456 ^ x[2] ^ x[3];
	t[7] = x[5] ^ x[7];
}

static inline void rf_2a4m1_bs64_sub_bytes(uint64_t b[8])
{
	uint64_t t[8], y[8];
	uint64_t y0245;

	rf_2a4m1_bs64_map_to_tower(b, t);
	rf_2a4m1_bs64_tower_inv(t, y);
	y0245 = y[0] ^ y[2] ^ y[4] ^ y[5];
	b[0] = y0245 ^ ~0ULL;
	b[1] = y[0] ^ y[1] ^ y[2] ^ ~0ULL;
	b[2] = y[0] ^ y[1];
	b[3] = y0245 ^ y[6];
	b[4] = y[0] ^ y[3] ^ y[4] ^ y[5];
	b[5] = y[2] ^ y[3] ^ y[4] ^ y[5] ^ ~0ULL;
	b[6] = y[4] ^ y[6] ^ y[7] ^ ~0ULL;
	b[7] = y[2] ^ y[4] ^ y[6];
}

static inline void rf_2a4m1_bs16_gf4_mul(uint32_t a0, uint32_t a1,
				uint32_t b0, uint32_t b1,
				uint32_t *r0, uint32_t *r1)
{
	uint32_t p0 = a0 & b0;
	uint32_t p1 = a1 & b1;
	uint32_t p2 = (a0 ^ a1) & (b0 ^ b1);

	*r0 = p1 ^ p0;
	*r1 = p2 ^ p0;
}

static inline void rf_2a4m1_bs16_gf16_mul(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3,
				 uint32_t b0, uint32_t b1, uint32_t b2, uint32_t b3,
				 uint32_t *r0, uint32_t *r1, uint32_t *r2, uint32_t *r3)
{
	uint32_t p00, p01, p10, p11, p20, p21;

	rf_2a4m1_bs16_gf4_mul(a0, a1, b0, b1, &p00, &p01);
	rf_2a4m1_bs16_gf4_mul(a2, a3, b2, b3, &p10, &p11);
	rf_2a4m1_bs16_gf4_mul(a0 ^ a2, a1 ^ a3, b0 ^ b2, b1 ^ b3, &p20, &p21);
	*r0 = p00 ^ p11;
	*r1 = p01 ^ p10 ^ p11;
	*r2 = p20 ^ p00;
	*r3 = p21 ^ p01;
}

static inline void rf_2a4m1_bs16_gf16_inv(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3,
				 uint32_t *r0, uint32_t *r1, uint32_t *r2, uint32_t *r3)
{
	uint32_t m0, m1, n0, n1, ni0, ni1;

	rf_2a4m1_bs16_gf4_mul(a2, a3, a0, a1, &m0, &m1);
	n0 = a3 ^ m0 ^ a0 ^ a1;
	n1 = a2 ^ m1 ^ a1;
	ni0 = n0 ^ n1;
	ni1 = n1;
	rf_2a4m1_bs16_gf4_mul(a0 ^ a2, a1 ^ a3, ni0, ni1, r0, r1);
	rf_2a4m1_bs16_gf4_mul(a2, a3, ni0, ni1, r2, r3);
}

static inline void rf_2a4m1_bs16_tower_inv(const uint32_t t[8], uint32_t y[8])
{
	uint32_t s0, s1, s2, s3;
	uint32_t m0, m1, m2, m3;
	uint32_t ni0, ni1, ni2, ni3;

	s0 = t[6];
	s1 = t[6] ^ t[7];
	s2 = t[5] ^ s1;
	s3 = t[4] ^ t[7];
	rf_2a4m1_bs16_gf16_mul(t[0], t[1], t[2], t[3],
		      t[0] ^ t[4], t[1] ^ t[5], t[2] ^ t[6], t[3] ^ t[7],
		      &m0, &m1, &m2, &m3);
	rf_2a4m1_bs16_gf16_inv(s0 ^ m0, s1 ^ m1, s2 ^ m2, s3 ^ m3,
		      &ni0, &ni1, &ni2, &ni3);
	rf_2a4m1_bs16_gf16_mul(t[0] ^ t[4], t[1] ^ t[5], t[2] ^ t[6], t[3] ^ t[7],
		      ni0, ni1, ni2, ni3, &y[0], &y[1], &y[2], &y[3]);
	rf_2a4m1_bs16_gf16_mul(t[4], t[5], t[6], t[7],
		      ni0, ni1, ni2, ni3, &y[4], &y[5], &y[6], &y[7]);
}

static inline void rf_2a4m1_bs16_map_to_tower(const uint32_t x[8], uint32_t t[8])
{
	uint32_t x167 = x[1] ^ x[6] ^ x[7];
	uint32_t x1456 = x[1] ^ x[4] ^ x[5] ^ x[6];

	t[0] = x[0] ^ x[2];
	t[1] = x167;
	t[2] = x[2] ^ x[5];
	t[3] = x167 ^ x[3];
	t[4] = x[1] ^ x[5] ^ x[7];
	t[5] = x1456;
	t[6] = x1456 ^ x[2] ^ x[3];
	t[7] = x[5] ^ x[7];
}

static inline void rf_2a4m1_bs16_sub_bytes(uint32_t b[8])
{
	uint32_t t[8], y[8];
	uint32_t y0245;

	rf_2a4m1_bs16_map_to_tower(b, t);
	rf_2a4m1_bs16_tower_inv(t, y);
	y0245 = y[0] ^ y[2] ^ y[4] ^ y[5];
	b[0] = y0245 ^ ~0u;
	b[1] = y[0] ^ y[1] ^ y[2] ^ ~0u;
	b[2] = y[0] ^ y[1];
	b[3] = y0245 ^ y[6];
	b[4] = y[0] ^ y[3] ^ y[4] ^ y[5];
	b[5] = y[2] ^ y[3] ^ y[4] ^ y[5] ^ ~0u;
	b[6] = y[4] ^ y[6] ^ y[7] ^ ~0u;
	b[7] = y[2] ^ y[4] ^ y[6];
}

static inline void rf_2a4m1_bs16_inv_sub_bytes(uint32_t b[8])
{
	uint32_t a[8], t[8], y[8];
	uint32_t y13, y1356, y12356;

	a[0] = b[7] ^ b[5] ^ b[2] ^ ~0u;
	a[1] = b[0] ^ b[6] ^ b[3];
	a[2] = b[1] ^ b[7] ^ b[4] ^ ~0u;
	a[3] = b[2] ^ b[0] ^ b[5];
	a[4] = b[3] ^ b[1] ^ b[6];
	a[5] = b[4] ^ b[2] ^ b[7];
	a[6] = b[5] ^ b[3] ^ b[0];
	a[7] = b[6] ^ b[4] ^ b[1];
	rf_2a4m1_bs16_map_to_tower(a, t);
	rf_2a4m1_bs16_tower_inv(t, y);
	y13 = y[1] ^ y[3];
	y1356 = y13 ^ y[5] ^ y[6];
	y12356 = y1356 ^ y[2];
	b[0] = y[0] ^ y1356;
	b[1] = y[4] ^ y[7];
	b[2] = y1356;
	b[3] = y13;
	b[4] = y[1] ^ y[5] ^ y[7];
	b[5] = y12356;
	b[6] = y[2] ^ y[3] ^ y[4] ^ y[5] ^ y[6];
	b[7] = y12356 ^ y[7];
}

static inline uint32_t rf_2a4m1_bs_subword(uint32_t w)
{
	uint64_t tw = rf_2a4m1_bs_transpose8x8((uint64_t)w);
	uint32_t b[8];
	uint64_t out = 0;

	for (int k = 0; k < 8; k++)
		b[k] = (uint32_t)((tw >> (8 * k)) & 0x0fu);
	rf_2a4m1_bs16_sub_bytes(b);
	for (int k = 0; k < 8; k++)
		out |= (uint64_t)(b[k] & 0x0fu) << (8 * k);
	return (uint32_t)rf_2a4m1_bs_transpose8x8(out);
}

static inline void rf_2a4m1_bs16_pack_rk(const uint32_t rk[4], uint16_t kb[8])
{
	uint8_t kbytes[16];

	for (int c = 0; c < 4; c++) {
		kbytes[4 * c + 0] = (uint8_t)(rk[c] >> 24);
		kbytes[4 * c + 1] = (uint8_t)(rk[c] >> 16);
		kbytes[4 * c + 2] = (uint8_t)(rk[c] >> 8);
		kbytes[4 * c + 3] = (uint8_t)(rk[c]);
	}
	rf_2a4m1_bs16_pack(kbytes, kb);
}

static inline void rf_2a4m1_bs64_shift_rows(uint64_t b[8])
{
	for (int k = 0; k < 8; k++) {
		uint64_t x = b[k];
		b[k] = (x & 0x1111111111111111ULL) |
		       ((x & 0x2220222022202220ULL) >> 4) |
		       ((x & 0x0002000200020002ULL) << 12) |
		       ((x & 0x4400440044004400ULL) >> 8) |
		       ((x & 0x0044004400440044ULL) << 8) |
		       ((x & 0x0888088808880888ULL) << 4) |
		       ((x & 0x8000800080008000ULL) >> 12);
	}
}

static inline void rf_2a4m1_bs64_mix_columns(uint64_t b[8])
{
	uint64_t r1[8], r2[8], r3[8], d[8];

	for (int k = 0; k < 8; k++) {
		uint64_t x = b[k];
		r1[k] = ((x & 0xeeeeeeeeeeeeeeeeULL) >> 1) | ((x & 0x1111111111111111ULL) << 3);
		r2[k] = ((x & 0xccccccccccccccccULL) >> 2) | ((x & 0x3333333333333333ULL) << 2);
		r3[k] = ((x & 0x7777777777777777ULL) << 1) | ((x & 0x8888888888888888ULL) >> 3);
		d[k]  = x ^ r1[k];
	}
	b[0] = d[7] ^ r1[0] ^ r2[0] ^ r3[0];
	b[1] = d[0] ^ d[7] ^ r1[1] ^ r2[1] ^ r3[1];
	b[2] = d[1] ^ r1[2] ^ r2[2] ^ r3[2];
	b[3] = d[2] ^ d[7] ^ r1[3] ^ r2[3] ^ r3[3];
	b[4] = d[3] ^ d[7] ^ r1[4] ^ r2[4] ^ r3[4];
	b[5] = d[4] ^ r1[5] ^ r2[5] ^ r3[5];
	b[6] = d[5] ^ r1[6] ^ r2[6] ^ r3[6];
	b[7] = d[6] ^ r1[7] ^ r2[7] ^ r3[7];
}

static inline void rf_2a4m1_bs16_shift_rows(uint32_t b[8])
{
	for (int k = 0; k < 8; k++) {
		uint32_t x = b[k];
		b[k] = (x & 0x1111u) |
		       ((x & 0x2220u) >> 4) | ((x & 0x0002u) << 12) |
		       ((x & 0x4400u) >> 8) | ((x & 0x0044u) << 8) |
		       ((x & 0x0888u) << 4) | ((x & 0x8000u) >> 12);
	}
}

static inline void rf_2a4m1_bs16_mix_columns(uint32_t b[8])
{
	uint32_t r1[8], r2[8], r3[8], d[8];

	for (int k = 0; k < 8; k++) {
		uint32_t x = b[k];
		r1[k] = ((x & 0xeeeeu) >> 1) | ((x & 0x1111u) << 3);
		r2[k] = ((x & 0xccccu) >> 2) | ((x & 0x3333u) << 2);
		r3[k] = ((x & 0x7777u) << 1) | ((x & 0x8888u) >> 3);
		d[k]  = x ^ r1[k];
	}
	b[0] = d[7] ^ r1[0] ^ r2[0] ^ r3[0];
	b[1] = d[0] ^ d[7] ^ r1[1] ^ r2[1] ^ r3[1];
	b[2] = d[1] ^ r1[2] ^ r2[2] ^ r3[2];
	b[3] = d[2] ^ d[7] ^ r1[3] ^ r2[3] ^ r3[3];
	b[4] = d[3] ^ d[7] ^ r1[4] ^ r2[4] ^ r3[4];
	b[5] = d[4] ^ r1[5] ^ r2[5] ^ r3[5];
	b[6] = d[5] ^ r1[6] ^ r2[6] ^ r3[6];
	b[7] = d[6] ^ r1[7] ^ r2[7] ^ r3[7];
}

static inline void rf_2a4m1_bs16_inv_shift_rows(uint32_t b[8])
{
	for (int k = 0; k < 8; k++) {
		uint32_t x = b[k];
		b[k] = (x & 0x1111u) |
		       ((x & 0x0222u) << 4) | ((x & 0x2000u) >> 12) |
		       ((x & 0x4400u) >> 8) | ((x & 0x0044u) << 8) |
		       ((x & 0x8880u) >> 4) | ((x & 0x0008u) << 12);
	}
}

static inline void rf_2a4m1_bs16_inv_mix_columns(uint32_t b[8])
{
	uint32_t rf_2a4m1_u[8];

	for (int k = 0; k < 8; k++) {
		uint32_t x = b[k];
		uint32_t r2 = ((x & 0xccccu) >> 2) | ((x & 0x3333u) << 2);
		rf_2a4m1_u[k] = x ^ r2;
	}
	b[0] ^= rf_2a4m1_u[6];
	b[1] ^= rf_2a4m1_u[7] ^ rf_2a4m1_u[6];
	b[2] ^= rf_2a4m1_u[0] ^ rf_2a4m1_u[7];
	b[3] ^= rf_2a4m1_u[1] ^ rf_2a4m1_u[6];
	b[4] ^= rf_2a4m1_u[2] ^ rf_2a4m1_u[7] ^ rf_2a4m1_u[6];
	b[5] ^= rf_2a4m1_u[3] ^ rf_2a4m1_u[7];
	b[6] ^= rf_2a4m1_u[4];
	b[7] ^= rf_2a4m1_u[5];
	rf_2a4m1_bs16_mix_columns(b);
}

static void rf_2a4m1_aes_encrypt_4blocks_bs64(const uint16_t (*rk_bs)[8], int nr,
				     const uint8_t in[64], uint8_t out[64])
{
	uint64_t b[8];

	rf_2a4m1_bs64_pack(in, b);
	for (int k = 0; k < 8; k++)
		b[k] ^= (uint64_t)rk_bs[0][k] * 0x0001000100010001ULL;
	for (int round = 1; round <= nr; round++) {
		rf_2a4m1_bs64_sub_bytes(b);
		rf_2a4m1_bs64_shift_rows(b);
		if (round != nr)
			rf_2a4m1_bs64_mix_columns(b);
		for (int k = 0; k < 8; k++)
			b[k] ^= (uint64_t)rk_bs[round][k] * 0x0001000100010001ULL;
	}
	rf_2a4m1_bs64_unpack(b, out);
	rf_2a4m1_crypto_wipe(b, sizeof b);
}

static const uint8_t RF_2A4M1_RCON[10] = {
	0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x1b,0x36
};

void rf_2a4m1_aes128_init(struct rf_2a4m1_aes128_ctx *c, const uint8_t rf_2a4m1_key[RF_2A4M1_AES128_KEY_LEN])
{
	for (int i = 0; i < 4; i++)
		c->rk[i] = ((uint32_t)rf_2a4m1_key[4 * i] << 24) | ((uint32_t)rf_2a4m1_key[4 * i + 1] << 16) |
		           ((uint32_t)rf_2a4m1_key[4 * i + 2] << 8) | (uint32_t)rf_2a4m1_key[4 * i + 3];
	for (int i = 4; i < 44; i++) {
		uint32_t t = c->rk[i - 1];
		if (i % 4 == 0) {
			t = (t << 8) | (t >> 24);          /* RotWord */
			t = rf_2a4m1_bs_subword(t);                 /* SubWord */
			t ^= (uint32_t)RF_2A4M1_RCON[i / 4 - 1] << 24;
		}
		c->rk[i] = c->rk[i - 4] ^ t;
	}
	for (int r = 0; r <= 10; r++)
		rf_2a4m1_bs16_pack_rk(&c->rk[4 * r], c->rk_bs[r]);
}

static void rf_2a4m1_aes_encrypt_rounds(const uint16_t (*rk_bs)[8], int nr,
                               const uint8_t in[16], uint8_t out[16])
{
	uint16_t b16[8];
	uint32_t b[8];

	rf_2a4m1_bs16_pack(in, b16);
	for (int k = 0; k < 8; k++)
		b[k] = (uint32_t)(b16[k] ^ rk_bs[0][k]);
	for (int round = 1; round <= nr; round++) {
		rf_2a4m1_bs16_sub_bytes(b);
		rf_2a4m1_bs16_shift_rows(b);
		if (round != nr)
			rf_2a4m1_bs16_mix_columns(b);
		for (int k = 0; k < 8; k++)
			b[k] ^= (uint32_t)rk_bs[round][k];
	}
	for (int k = 0; k < 8; k++)
		b16[k] = (uint16_t)b[k];
	rf_2a4m1_bs16_unpack(b16, out);
	rf_2a4m1_crypto_wipe(b, sizeof b);
	rf_2a4m1_crypto_wipe(b16, sizeof b16);
}

static void rf_2a4m1_aes_decrypt_rounds(const uint16_t (*rk_bs)[8], int nr,
                               const uint8_t in[16], uint8_t out[16])
{
	uint16_t b16[8];
	uint32_t b[8];

	rf_2a4m1_bs16_pack(in, b16);
	for (int k = 0; k < 8; k++)
		b[k] = (uint32_t)(b16[k] ^ rk_bs[nr][k]);
	for (int round = nr - 1; round >= 0; round--) {
		rf_2a4m1_bs16_inv_shift_rows(b);
		rf_2a4m1_bs16_inv_sub_bytes(b);
		for (int k = 0; k < 8; k++)
			b[k] ^= (uint32_t)rk_bs[round][k];
		if (round != 0)
			rf_2a4m1_bs16_inv_mix_columns(b);
	}
	for (int k = 0; k < 8; k++)
		b16[k] = (uint16_t)b[k];
	rf_2a4m1_bs16_unpack(b16, out);
	rf_2a4m1_crypto_wipe(b, sizeof b);
	rf_2a4m1_crypto_wipe(b16, sizeof b16);
}

void rf_2a4m1_aes128_encrypt_block_soft(const struct rf_2a4m1_aes128_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN])
{
	rf_2a4m1_aes_encrypt_rounds(c->rk_bs, 10, in, out);
}

void rf_2a4m1_aes128_decrypt_block_soft(const struct rf_2a4m1_aes128_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN])
{
	rf_2a4m1_aes_decrypt_rounds(c->rk_bs, 10, in, out);
}

void rf_2a4m1_aes256_init(struct rf_2a4m1_aes256_ctx *c, const uint8_t rf_2a4m1_key[RF_2A4M1_AES256_KEY_LEN])
{
	for (int i = 0; i < 8; i++)
		c->rk[i] = ((uint32_t)rf_2a4m1_key[4 * i] << 24) | ((uint32_t)rf_2a4m1_key[4 * i + 1] << 16) |
		           ((uint32_t)rf_2a4m1_key[4 * i + 2] << 8) | (uint32_t)rf_2a4m1_key[4 * i + 3];
	for (int i = 8; i < 60; i++) {
		uint32_t t = c->rk[i - 1];
		if (i % 8 == 0) {
			t = (t << 8) | (t >> 24);          /* RotWord */
			t = rf_2a4m1_bs_subword(t);                 /* SubWord */
			t ^= (uint32_t)RF_2A4M1_RCON[i / 8 - 1] << 24;
		} else if (i % 8 == 4) {
			t = rf_2a4m1_bs_subword(t);                 /* extra SubWord (Nk=8, no RotWord/RCON) */
		}
		c->rk[i] = c->rk[i - 8] ^ t;
	}
	for (int r = 0; r <= 14; r++)
		rf_2a4m1_bs16_pack_rk(&c->rk[4 * r], c->rk_bs[r]);
}

void rf_2a4m1_aes256_encrypt_block_soft(const struct rf_2a4m1_aes256_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN])
{
	rf_2a4m1_aes_encrypt_rounds(c->rk_bs, 14, in, out);
}

void rf_2a4m1_aes128_encrypt_block(const struct rf_2a4m1_aes128_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN])
{
	rf_2a4m1_aes128_encrypt_block_soft(c, in, out);
}

void rf_2a4m1_aes128_encrypt_4blocks(const struct rf_2a4m1_aes128_ctx *c,
                            const uint8_t in[4 * RF_2A4M1_AES_BLOCK_LEN],
                            uint8_t out[4 * RF_2A4M1_AES_BLOCK_LEN])
{
	rf_2a4m1_aes_encrypt_4blocks_bs64(c->rk_bs, 10, in, out);
}

void rf_2a4m1_aes128_decrypt_block(const struct rf_2a4m1_aes128_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN])
{
	rf_2a4m1_aes128_decrypt_block_soft(c, in, out);
}

void rf_2a4m1_aes256_encrypt_block(const struct rf_2a4m1_aes256_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN])
{
	rf_2a4m1_aes256_encrypt_block_soft(c, in, out);
}

void rf_2a4m1_aes256_encrypt_4blocks(const struct rf_2a4m1_aes256_ctx *c,
                            const uint8_t in[4 * RF_2A4M1_AES_BLOCK_LEN],
                            uint8_t out[4 * RF_2A4M1_AES_BLOCK_LEN])
{
	rf_2a4m1_aes_encrypt_4blocks_bs64(c->rk_bs, 14, in, out);
}

static void rf_2a4m1_lshift1(const uint8_t *in, uint8_t *out)
{
	uint8_t carry = 0;
	for (int i = 15; i >= 0; i--) {
		uint8_t v = in[i];
		out[i] = (uint8_t)((v << 1) | carry);
		carry = (v >> 7) & 1;
	}
}

void rf_2a4m1_aes128_cmac(const uint8_t rf_2a4m1_key[RF_2A4M1_AES128_KEY_LEN],
                 const uint8_t *msg, size_t msg_len, uint8_t mac[RF_2A4M1_AES_BLOCK_LEN])
{
	rf_2a4m1_aes128_cmac_vec(rf_2a4m1_key, &msg, &msg_len, 1, mac);
}

void rf_2a4m1_aes128_cmac_vec(const uint8_t rf_2a4m1_key[RF_2A4M1_AES128_KEY_LEN], const uint8_t *const seg[],
                     const size_t seg_len[], size_t nseg, uint8_t mac[RF_2A4M1_AES_BLOCK_LEN])
{
	struct rf_2a4m1_aes128_ctx c;
	uint8_t l[16], k1[16], k2[16], x[16];
	size_t fill = 0, left = 0;
	rf_2a4m1_aes128_init(&c, rf_2a4m1_key);

	memset(x, 0, 16);
	rf_2a4m1_aes128_encrypt_block(&c, x, l);           /* L = AES_K(0^128) */
	rf_2a4m1_lshift1(l, k1);
	k1[15] ^= (uint8_t)(0x87u & (uint8_t)(0u - (uint8_t)(l[0] >> 7)));
	rf_2a4m1_lshift1(k1, k2);
	k2[15] ^= (uint8_t)(0x87u & (uint8_t)(0u - (uint8_t)(k1[0] >> 7)));

	for (size_t s = 0; s < nseg; s++)
		left += seg_len[s];

	/* x is the running block, xored in place. The last block (full or not) is held back: it
	 * takes a subkey first. */
	memset(x, 0, 16);
	for (size_t s = 0; s < nseg; s++) {
		size_t i = 0;
		const uint8_t *p = seg[s];
		size_t slen = seg_len[s];
		while (i < slen) {
			if (fill == 0 && slen - i >= 16 && left > 16) {
				for (int j = 0; j < 16; j++)
					x[j] ^= p[i + (size_t)j];
				rf_2a4m1_aes128_encrypt_block(&c, x, x);
				i += 16;
				left -= 16;
			} else {
				x[fill++] ^= p[i++];
				left--;
				if (fill == 16 && left) {
					rf_2a4m1_aes128_encrypt_block(&c, x, x);
					fill = 0;
				}
			}
		}
	}
	if (fill < 16)
		x[fill] ^= 0x80;
	for (int j = 0; j < 16; j++)
		x[j] ^= fill == 16 ? k1[j] : k2[j];
	rf_2a4m1_aes128_encrypt_block(&c, x, mac);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
	rf_2a4m1_crypto_wipe(x, sizeof x);
	rf_2a4m1_crypto_wipe(l, sizeof l);
	rf_2a4m1_crypto_wipe(k1, sizeof k1);
	rf_2a4m1_crypto_wipe(k2, sizeof k2);
}

void rf_2a4m1_aes256_cmac_vec(const uint8_t rf_2a4m1_key[RF_2A4M1_AES256_KEY_LEN], const uint8_t *const seg[],
                     const size_t seg_len[], size_t nseg, uint8_t mac[RF_2A4M1_AES_BLOCK_LEN])
{
	struct rf_2a4m1_aes256_ctx c;
	uint8_t l[16], k1[16], k2[16], x[16];
	size_t fill = 0, left = 0;
	rf_2a4m1_aes256_init(&c, rf_2a4m1_key);

	memset(x, 0, 16);
	rf_2a4m1_aes256_encrypt_block(&c, x, l);
	rf_2a4m1_lshift1(l, k1);
	k1[15] ^= (uint8_t)(0x87u & (uint8_t)(0u - (uint8_t)(l[0] >> 7)));
	rf_2a4m1_lshift1(k1, k2);
	k2[15] ^= (uint8_t)(0x87u & (uint8_t)(0u - (uint8_t)(k1[0] >> 7)));

	for (size_t s = 0; s < nseg; s++)
		left += seg_len[s];

	memset(x, 0, 16);
	for (size_t s = 0; s < nseg; s++) {
		size_t i = 0;
		const uint8_t *p = seg[s];
		size_t slen = seg_len[s];
		while (i < slen) {
			if (fill == 0 && slen - i >= 16 && left > 16) {
				for (int j = 0; j < 16; j++)
					x[j] ^= p[i + (size_t)j];
				rf_2a4m1_aes256_encrypt_block(&c, x, x);
				i += 16;
				left -= 16;
			} else {
				x[fill++] ^= p[i++];
				left--;
				if (fill == 16 && left) {
					rf_2a4m1_aes256_encrypt_block(&c, x, x);
					fill = 0;
				}
			}
		}
	}
	if (fill < 16)
		x[fill] ^= 0x80;
	for (int j = 0; j < 16; j++)
		x[j] ^= fill == 16 ? k1[j] : k2[j];
	rf_2a4m1_aes256_encrypt_block(&c, x, mac);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
	rf_2a4m1_crypto_wipe(x, sizeof x);
	rf_2a4m1_crypto_wipe(l, sizeof l);
	rf_2a4m1_crypto_wipe(k1, sizeof k1);
	rf_2a4m1_crypto_wipe(k2, sizeof k2);
}

static const uint8_t RF_2A4M1_KW_IV[8] = { 0xA6,0xA6,0xA6,0xA6,0xA6,0xA6,0xA6,0xA6 };

size_t rf_2a4m1_aes_key_wrap(const uint8_t kek[RF_2A4M1_AES128_KEY_LEN],
                    const uint8_t *in, size_t in_len, uint8_t *out, size_t out_cap)
{
	if (in_len < 16 || (in_len % 8) != 0)
		return 0;
	if (out_cap < in_len + 8)
		return 0;
	size_t nblk = in_len / 8;              /* number of 64-bit key blocks */
	struct rf_2a4m1_aes128_ctx c;
	rf_2a4m1_aes128_init(&c, kek);

	uint8_t a[8], blk[16], enc[16];
	memcpy(a, RF_2A4M1_KW_IV, 8);
	memcpy(out + 8, in, in_len);           /* R[1..n] laid out after the 8-byte A */

	for (int j = 0; j <= 5; j++) {
		for (size_t i = 1; i <= nblk; i++) {
			memcpy(blk, a, 8);
			memcpy(blk + 8, out + 8 * i, 8);
			rf_2a4m1_aes128_encrypt_block(&c, blk, enc);
			uint64_t t = (uint64_t)nblk * (uint64_t)j + i;
			memcpy(a, enc, 8);
			for (int k = 0; k < 8; k++)
				a[7 - k] ^= (uint8_t)(t >> (8 * k));   /* A ^= t */
			memcpy(out + 8 * i, enc + 8, 8);           /* R[i] = MSB? -> low 8 */
		}
	}
	memcpy(out, a, 8);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
	rf_2a4m1_crypto_wipe(blk, sizeof blk);
	rf_2a4m1_crypto_wipe(enc, sizeof enc);
	return in_len + 8;
}

size_t rf_2a4m1_aes_key_unwrap(const uint8_t kek[RF_2A4M1_AES128_KEY_LEN],
                      const uint8_t *in, size_t in_len, uint8_t *out, size_t out_cap)
{
	if (in_len < 24 || (in_len % 8) != 0)
		return 0;
	size_t nblk = in_len / 8 - 1;
	if (out_cap < nblk * 8)
		return 0;
	struct rf_2a4m1_aes128_ctx c;
	rf_2a4m1_aes128_init(&c, kek);

	uint8_t a[8];
	memcpy(a, in, 8);
	memcpy(out, in + 8, nblk * 8);         /* R[1..n] */

	uint8_t blk[16], dec[16];
	for (int j = 5; j >= 0; j--) {
		for (size_t i = nblk; i >= 1; i--) {
			uint64_t t = (uint64_t)nblk * (uint64_t)j + i;
			memcpy(blk, a, 8);
			for (int k = 0; k < 8; k++)
				blk[7 - k] ^= (uint8_t)(t >> (8 * k));   /* A ^= t */
			memcpy(blk + 8, out + 8 * (i - 1), 8);
			rf_2a4m1_aes128_decrypt_block(&c, blk, dec);
			memcpy(a, dec, 8);
			memcpy(out + 8 * (i - 1), dec + 8, 8);
		}
	}
	rf_2a4m1_crypto_wipe(&c, sizeof c);
	rf_2a4m1_crypto_wipe(blk, sizeof blk);
	rf_2a4m1_crypto_wipe(dec, sizeof dec);          /* the last block is key material */
	if (!rf_2a4m1_crypto_ct_eq(a, RF_2A4M1_KW_IV, 8)) {
		rf_2a4m1_crypto_wipe(out, nblk * 8);
		return 0;                          /* integrity check failed */
	}
	return nblk * 8;
}

bool rf_2a4m1_crypto_ct_eq(const uint8_t *a, const uint8_t *b, size_t len)
{
	uint8_t diff = 0;
	for (size_t i = 0; i < len; i++)
		diff |= (uint8_t)(a[i] ^ b[i]);
	return diff == 0;
}

static void rf_2a4m1_bip_aad(const uint8_t *hdr, uint8_t aad[RF_2A4M1_BIP_AAD_LEN])
{
	aad[0] = hdr[0];                      /* FC[0] — version/type/subtype, unmasked */
	aad[1] = (uint8_t)(hdr[1] & 0xC7);    /* FC[1] — mask Retry/PwrMgt/MoreData (bits 11-13) */
	memcpy(&aad[2],  hdr + 4,  6);        /* A1 (header: FC(2) Dur(2) then A1) */
	memcpy(&aad[8],  hdr + 10, 6);        /* A2 */
	memcpy(&aad[14], hdr + 16, 6);        /* A3 */
}

static void rf_2a4m1_bip_compute_mic(const uint8_t *hdr, const uint8_t *body, size_t body_len,
                            const uint8_t *mmie, const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                            uint8_t mic[RF_2A4M1_BIP_MIC_LEN])
{
	static const uint8_t rf_2a4m1_zero[8];
	uint8_t aad[RF_2A4M1_BIP_AAD_LEN], full[RF_2A4M1_AES_BLOCK_LEN];
	size_t ts = 0;                                       /* leading octets taken as zero */

	if ((hdr[0] & 0xfc) == 0x80)                         /* Beacon: the Timestamp */
		ts = body_len < sizeof rf_2a4m1_zero ? body_len : sizeof rf_2a4m1_zero;
	rf_2a4m1_bip_aad(hdr, aad);

	const uint8_t *const seg[] = { aad, rf_2a4m1_zero, body + ts, mmie, rf_2a4m1_zero };
	const size_t len[] = { RF_2A4M1_BIP_AAD_LEN, ts, body_len - ts,
	                       2 + RF_2A4M1_BIP_KEYID_LEN + RF_2A4M1_BIP_IPN_LEN, RF_2A4M1_BIP_MIC_LEN };

	rf_2a4m1_aes128_cmac_vec(igtk, seg, len, 5, full);
	memcpy(mic, full, RF_2A4M1_BIP_MIC_LEN);                      /* BIP-CMAC-128: truncate to 64 bits */
	rf_2a4m1_crypto_wipe(full, sizeof full);
}

size_t rf_2a4m1_bip_mmie_protect(uint8_t *out, size_t out_cap,
                        const uint8_t *hdr, const uint8_t *body, size_t body_len,
                        const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                        const uint8_t ipn[RF_2A4M1_BIP_IPN_LEN], uint16_t key_id)
{
	size_t total = RF_2A4M1_BIP_MGMT_HDR_LEN + body_len + RF_2A4M1_BIP_MMIE_LEN;
	if (body_len > RF_2A4M1_BIP_MAX_BODY || total > out_cap)
		return 0;

	memcpy(out, hdr, RF_2A4M1_BIP_MGMT_HDR_LEN);
	memcpy(out + RF_2A4M1_BIP_MGMT_HDR_LEN, body, body_len);

	/* Build the MMIE with the MIC field zeroed, then fill the MIC. */
	uint8_t *mmie = out + RF_2A4M1_BIP_MGMT_HDR_LEN + body_len;
	mmie[0] = RF_2A4M1_BIP_MMIE_EID;
	mmie[1] = RF_2A4M1_BIP_MMIE_BODY;                              /* Length = 16 */
	mmie[2] = (uint8_t)(key_id & 0xff);                  /* KeyID, little-endian */
	mmie[3] = (uint8_t)(key_id >> 8);
	memcpy(&mmie[4], ipn, RF_2A4M1_BIP_IPN_LEN);                  /* IPN (6 octets, as supplied) */
	memset(&mmie[4 + RF_2A4M1_BIP_IPN_LEN], 0, RF_2A4M1_BIP_MIC_LEN);

	uint8_t mic[RF_2A4M1_BIP_MIC_LEN];
	rf_2a4m1_bip_compute_mic(out, body, body_len, mmie, igtk, mic);
	memcpy(&mmie[4 + RF_2A4M1_BIP_IPN_LEN], mic, RF_2A4M1_BIP_MIC_LEN);
	rf_2a4m1_crypto_wipe(mic, sizeof mic);
	return total;
}

int rf_2a4m1_bip_mmie_verify(const uint8_t *frame, size_t frame_len,
                    const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                    uint64_t *replay_ctr, uint16_t *key_id_out)
{
	if (frame_len < RF_2A4M1_BIP_MGMT_HDR_LEN + RF_2A4M1_BIP_MMIE_LEN)
		return RF_2A4M1_BIP_ERR_MALFORMED;
	size_t body_len = frame_len - RF_2A4M1_BIP_MGMT_HDR_LEN - RF_2A4M1_BIP_MMIE_LEN;
	if (body_len > RF_2A4M1_BIP_MAX_BODY)
		return RF_2A4M1_BIP_ERR_MALFORMED;

	const uint8_t *hdr  = frame;
	const uint8_t *body = frame + RF_2A4M1_BIP_MGMT_HDR_LEN;
	const uint8_t *mmie = frame + RF_2A4M1_BIP_MGMT_HDR_LEN + body_len;

	if (mmie[0] != RF_2A4M1_BIP_MMIE_EID || mmie[1] != RF_2A4M1_BIP_MMIE_BODY)
		return RF_2A4M1_BIP_ERR_MALFORMED;

	if (key_id_out)
		*key_id_out = (uint16_t)(mmie[2] | ((uint16_t)mmie[3] << 8));

	/* 1) Authenticity FIRST: recompute the MIC over AAD ‖ body ‖ MMIE(MIC=0), compare
	 *    constant-time. A forged/corrupted frame stops here (BIP_ERR_MIC) and never
	 *    touches the replay state. */
	uint8_t mic[RF_2A4M1_BIP_MIC_LEN];
	rf_2a4m1_bip_compute_mic(hdr, body, body_len, mmie, igtk, mic);
	bool ok = rf_2a4m1_crypto_ct_eq(mic, &mmie[4 + RF_2A4M1_BIP_IPN_LEN], RF_2A4M1_BIP_MIC_LEN);
	rf_2a4m1_crypto_wipe(mic, sizeof mic);
	if (!ok)
		return RF_2A4M1_BIP_ERR_MIC;

	/* 2) Replay: the IPN (48-bit little-endian, IPN[0] = LSB) must STRICTLY exceed the
	 *    stored per-IGTK counter; a genuine but replayed frame (valid MIC, old IPN)
	 *    is rejected here (BIP_ERR_REPLAY). On success, advance the counter. */
	const uint8_t *ipn = &mmie[4];
	uint64_t rx_ipn = 0;
	for (int i = RF_2A4M1_BIP_IPN_LEN - 1; i >= 0; i--)
		rx_ipn = (rx_ipn << 8) | ipn[i];
	if (replay_ctr) {
		if (rx_ipn <= *replay_ctr)
			return RF_2A4M1_BIP_ERR_REPLAY;
		*replay_ctr = rx_ipn;
	}
	return RF_2A4M1_BIP_OK;
}

static void rf_2a4m1_bip_cmac256_compute_mic(const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                    const uint8_t *mmie, const uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN],
                                    uint8_t mic[RF_2A4M1_BIP_GMAC_MIC_LEN])
{
	static const uint8_t rf_2a4m1_zero[16];
	uint8_t aad[RF_2A4M1_BIP_AAD_LEN];
	size_t ts = 0;

	if ((hdr[0] & 0xfc) == 0x80)
		ts = body_len < 8u ? body_len : 8u;
	rf_2a4m1_bip_aad(hdr, aad);

	const uint8_t *const seg[] = { aad, rf_2a4m1_zero, body + ts, mmie, rf_2a4m1_zero };
	const size_t len[] = { RF_2A4M1_BIP_AAD_LEN, ts, body_len - ts,
	                       2 + RF_2A4M1_BIP_KEYID_LEN + RF_2A4M1_BIP_IPN_LEN, RF_2A4M1_BIP_GMAC_MIC_LEN };

	rf_2a4m1_aes256_cmac_vec(igtk, seg, len, 5, mic);
}

size_t rf_2a4m1_bip_cmac256_mmie_protect(uint8_t *out, size_t out_cap,
                                const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                const uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN],
                                const uint8_t ipn[RF_2A4M1_BIP_IPN_LEN], uint16_t key_id)
{
	size_t total = RF_2A4M1_BIP_MGMT_HDR_LEN + body_len + RF_2A4M1_BIP_GMAC_MMIE_LEN;
	if (body_len > RF_2A4M1_BIP_MAX_BODY || total > out_cap)
		return 0;

	memcpy(out, hdr, RF_2A4M1_BIP_MGMT_HDR_LEN);
	memcpy(out + RF_2A4M1_BIP_MGMT_HDR_LEN, body, body_len);

	uint8_t *mmie = out + RF_2A4M1_BIP_MGMT_HDR_LEN + body_len;
	mmie[0] = RF_2A4M1_BIP_MMIE_EID;
	mmie[1] = RF_2A4M1_BIP_GMAC_MMIE_BODY; /* 24 */
	mmie[2] = (uint8_t)(key_id & 0xff);
	mmie[3] = (uint8_t)(key_id >> 8);
	memcpy(&mmie[4], ipn, RF_2A4M1_BIP_IPN_LEN);
	memset(&mmie[4 + RF_2A4M1_BIP_IPN_LEN], 0, RF_2A4M1_BIP_GMAC_MIC_LEN);

	uint8_t mic[RF_2A4M1_BIP_GMAC_MIC_LEN];
	rf_2a4m1_bip_cmac256_compute_mic(out, body, body_len, mmie, igtk, mic);
	memcpy(&mmie[4 + RF_2A4M1_BIP_IPN_LEN], mic, RF_2A4M1_BIP_GMAC_MIC_LEN);
	rf_2a4m1_crypto_wipe(mic, sizeof mic);
	return total;
}

int rf_2a4m1_bip_cmac256_mmie_verify(const uint8_t *frame, size_t frame_len,
                            const uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN],
                            uint64_t *replay_ctr, uint16_t *key_id_out)
{
	if (frame_len < RF_2A4M1_BIP_MGMT_HDR_LEN + RF_2A4M1_BIP_GMAC_MMIE_LEN)
		return RF_2A4M1_BIP_ERR_MALFORMED;
	size_t body_len = frame_len - RF_2A4M1_BIP_MGMT_HDR_LEN - RF_2A4M1_BIP_GMAC_MMIE_LEN;
	if (body_len > RF_2A4M1_BIP_MAX_BODY)
		return RF_2A4M1_BIP_ERR_MALFORMED;

	const uint8_t *hdr  = frame;
	const uint8_t *body = frame + RF_2A4M1_BIP_MGMT_HDR_LEN;
	const uint8_t *mmie = frame + RF_2A4M1_BIP_MGMT_HDR_LEN + body_len;

	if (mmie[0] != RF_2A4M1_BIP_MMIE_EID || mmie[1] != RF_2A4M1_BIP_GMAC_MMIE_BODY)
		return RF_2A4M1_BIP_ERR_MALFORMED;

	if (key_id_out)
		*key_id_out = (uint16_t)(mmie[2] | ((uint16_t)mmie[3] << 8));

	uint8_t mic[RF_2A4M1_BIP_GMAC_MIC_LEN];
	rf_2a4m1_bip_cmac256_compute_mic(hdr, body, body_len, mmie, igtk, mic);
	bool ok = rf_2a4m1_crypto_ct_eq(mic, &mmie[4 + RF_2A4M1_BIP_IPN_LEN], RF_2A4M1_BIP_GMAC_MIC_LEN);
	rf_2a4m1_crypto_wipe(mic, sizeof mic);
	if (!ok)
		return RF_2A4M1_BIP_ERR_MIC;

	const uint8_t *ipn = &mmie[4];
	uint64_t rx_ipn = 0;
	for (int i = RF_2A4M1_BIP_IPN_LEN - 1; i >= 0; i--)
		rx_ipn = (rx_ipn << 8) | ipn[i];
	if (replay_ctr) {
		if (rx_ipn <= *replay_ctr)
			return RF_2A4M1_BIP_ERR_REPLAY;
		*replay_ctr = rx_ipn;
	}
	return RF_2A4M1_BIP_OK;
}

static void rf_2a4m1_bip_gmac_compute_mic(const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                 const uint8_t *mmie, const uint8_t *igtk, bool aes256,
                                 uint8_t mic[RF_2A4M1_BIP_GMAC_MIC_LEN])
{
	static const uint8_t rf_2a4m1_zero[16];
	uint8_t aad[RF_2A4M1_BIP_AAD_LEN];
	size_t ts = 0;

	if ((hdr[0] & 0xfc) == 0x80) /* Beacon: Timestamp masked to 0 */
		ts = body_len < 8u ? body_len : 8u;
	rf_2a4m1_bip_aad(hdr, aad);

	/* In pieces: a copy of the frame would put over 2 KiB on the caller's stack. */
	const uint8_t *const seg[] = { aad, rf_2a4m1_zero, body + ts, mmie, rf_2a4m1_zero };
	const size_t len[] = { RF_2A4M1_BIP_AAD_LEN, ts, body_len - ts,
	                       2 + RF_2A4M1_BIP_KEYID_LEN + RF_2A4M1_BIP_IPN_LEN, RF_2A4M1_BIP_GMAC_MIC_LEN };

	/* Nonce = A2 (6 B) || IPN[5..0] (6 B, big-endian) per IEEE 802.11-2020 §12.5.4.4.3 */
	uint8_t nonce[12];
	memcpy(nonce, hdr + 10, 6);
	const uint8_t *ipn = mmie + 4;
	for (int i = 0; i < 6; i++)
		nonce[6 + i] = ipn[5 - i];

	rf_2a4m1_gcm_gmac_vec(igtk, aes256 ? 32 : 16, nonce, seg, len, 5, mic);
}

static size_t rf_2a4m1_bip_gmac_protect_impl(uint8_t *out, size_t out_cap,
                                    const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                    const uint8_t *igtk, bool aes256,
                                    const uint8_t ipn[RF_2A4M1_BIP_IPN_LEN], uint16_t key_id)
{
	size_t total = RF_2A4M1_BIP_MGMT_HDR_LEN + body_len + RF_2A4M1_BIP_GMAC_MMIE_LEN;
	if (body_len > RF_2A4M1_BIP_MAX_BODY || total > out_cap)
		return 0;

	memcpy(out, hdr, RF_2A4M1_BIP_MGMT_HDR_LEN);
	memcpy(out + RF_2A4M1_BIP_MGMT_HDR_LEN, body, body_len);

	uint8_t *mmie = out + RF_2A4M1_BIP_MGMT_HDR_LEN + body_len;
	mmie[0] = RF_2A4M1_BIP_MMIE_EID;
	mmie[1] = RF_2A4M1_BIP_GMAC_MMIE_BODY; /* 24 */
	mmie[2] = (uint8_t)(key_id & 0xff);
	mmie[3] = (uint8_t)(key_id >> 8);
	memcpy(&mmie[4], ipn, RF_2A4M1_BIP_IPN_LEN);
	memset(&mmie[4 + RF_2A4M1_BIP_IPN_LEN], 0, RF_2A4M1_BIP_GMAC_MIC_LEN);

	uint8_t mic[RF_2A4M1_BIP_GMAC_MIC_LEN];
	rf_2a4m1_bip_gmac_compute_mic(out, body, body_len, mmie, igtk, aes256, mic);
	memcpy(&mmie[4 + RF_2A4M1_BIP_IPN_LEN], mic, RF_2A4M1_BIP_GMAC_MIC_LEN);
	rf_2a4m1_crypto_wipe(mic, sizeof mic);
	return total;
}

static int rf_2a4m1_bip_gmac_verify_impl(const uint8_t *frame, size_t frame_len,
                                const uint8_t *igtk, bool aes256,
                                uint64_t *replay_ctr, uint16_t *key_id_out)
{
	if (frame_len < RF_2A4M1_BIP_MGMT_HDR_LEN + RF_2A4M1_BIP_GMAC_MMIE_LEN)
		return RF_2A4M1_BIP_ERR_MALFORMED;
	size_t body_len = frame_len - RF_2A4M1_BIP_MGMT_HDR_LEN - RF_2A4M1_BIP_GMAC_MMIE_LEN;
	if (body_len > RF_2A4M1_BIP_MAX_BODY)
		return RF_2A4M1_BIP_ERR_MALFORMED;

	const uint8_t *hdr  = frame;
	const uint8_t *body = frame + RF_2A4M1_BIP_MGMT_HDR_LEN;
	const uint8_t *mmie = frame + RF_2A4M1_BIP_MGMT_HDR_LEN + body_len;

	if (mmie[0] != RF_2A4M1_BIP_MMIE_EID || mmie[1] != RF_2A4M1_BIP_GMAC_MMIE_BODY)
		return RF_2A4M1_BIP_ERR_MALFORMED;

	if (key_id_out)
		*key_id_out = (uint16_t)(mmie[2] | ((uint16_t)mmie[3] << 8));

	uint8_t mic[RF_2A4M1_BIP_GMAC_MIC_LEN];
	rf_2a4m1_bip_gmac_compute_mic(hdr, body, body_len, mmie, igtk, aes256, mic);
	bool ok = rf_2a4m1_crypto_ct_eq(mic, &mmie[4 + RF_2A4M1_BIP_IPN_LEN], RF_2A4M1_BIP_GMAC_MIC_LEN);
	rf_2a4m1_crypto_wipe(mic, sizeof mic);
	if (!ok)
		return RF_2A4M1_BIP_ERR_MIC;

	const uint8_t *ipn = &mmie[4];
	uint64_t rx_ipn = 0;
	for (int i = RF_2A4M1_BIP_IPN_LEN - 1; i >= 0; i--)
		rx_ipn = (rx_ipn << 8) | ipn[i];
	if (replay_ctr) {
		if (rx_ipn <= *replay_ctr)
			return RF_2A4M1_BIP_ERR_REPLAY;
		*replay_ctr = rx_ipn;
	}
	return RF_2A4M1_BIP_OK;
}

size_t rf_2a4m1_bip_gmac128_mmie_protect(uint8_t *out, size_t out_cap,
                                const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                                const uint8_t ipn[RF_2A4M1_BIP_IPN_LEN], uint16_t key_id)
{
	return rf_2a4m1_bip_gmac_protect_impl(out, out_cap, hdr, body, body_len, igtk, false, ipn, key_id);
}

int rf_2a4m1_bip_gmac128_mmie_verify(const uint8_t *frame, size_t frame_len,
                            const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                            uint64_t *replay_ctr, uint16_t *key_id_out)
{
	return rf_2a4m1_bip_gmac_verify_impl(frame, frame_len, igtk, false, replay_ctr, key_id_out);
}

size_t rf_2a4m1_bip_gmac256_mmie_protect(uint8_t *out, size_t out_cap,
                                const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                const uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN],
                                const uint8_t ipn[RF_2A4M1_BIP_IPN_LEN], uint16_t key_id)
{
	return rf_2a4m1_bip_gmac_protect_impl(out, out_cap, hdr, body, body_len, igtk, true, ipn, key_id);
}

int rf_2a4m1_bip_gmac256_mmie_verify(const uint8_t *frame, size_t frame_len,
                            const uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN],
                            uint64_t *replay_ctr, uint16_t *key_id_out)
{
	return rf_2a4m1_bip_gmac_verify_impl(frame, frame_len, igtk, true, replay_ctr, key_id_out);
}

static void rf_2a4m1_aes_ccm(const uint8_t rf_2a4m1_key[16], const uint8_t nonce[RF_2A4M1_CCM_NONCE_LEN],
                    const uint8_t *adata, size_t adata_len,
                    uint8_t *mdata, size_t mdata_len, bool encrypt,
                    uint8_t mic[RF_2A4M1_CCM_M])
{
	struct rf_2a4m1_aes128_ctx c;
	uint8_t block[16], ctr[16], s0[16];
	uint8_t ctr4[64], ks4[64];
	const uint8_t nonce_len = RF_2A4M1_CCM_NONCE_LEN;
	const uint8_t L = RF_2A4M1_CCM_L;

	rf_2a4m1_aes128_init(&c, rf_2a4m1_key);

	/* Pack B0, A0, and (for decrypt) A1 together in one 4-block bitsliced AES call:
	 *   lane 0: B0 = flags ‖ nonce ‖ big-endian m-data length (M' = (8-2)/2 = 3)
	 *   lane 1: A0 = (L-1) ‖ nonce ‖ 0…0
	 *   lane 2: A1 = (L-1) ‖ nonce ‖ 0…1 (pre-computed first keystream block for decrypt) */
	memset(ctr4, 0, sizeof ctr4);
	ctr4[0] = (uint8_t)(((adata_len != 0) << 6) | (((RF_2A4M1_CCM_M - 2) >> 1) << 3) | (L - 1));
	memcpy(&ctr4[1], nonce, nonce_len);
	{
		size_t len = mdata_len;
		for (int i = 15; i > nonce_len; i--) {
			ctr4[i] = (uint8_t)(len & 0xff);
			len >>= 8;
		}
	}
	ctr[0] = (uint8_t)(L - 1);
	memcpy(&ctr[1], nonce, nonce_len);
	memset(&ctr[nonce_len + 1], 0, (size_t)(16 - nonce_len - 1));
	memcpy(&ctr4[16], ctr, 16);
	if (!encrypt && mdata_len > 0) {
		for (int j = 15; j > nonce_len; j--)
			if (++ctr[j]) break;
		memcpy(&ctr4[32], ctr, 16);
	}
	rf_2a4m1_aes128_encrypt_4blocks(&c, ctr4, ks4);
	memcpy(block, ks4, 16);                                /* X_1 = E(B0) */
	memcpy(s0, ks4 + 16, 16);                              /* S_0 = E(A0) */

	/* CBC-MAC over the a-data (2-octet length prefix + bytes, zero-padded per block). */
	uint8_t blen = 0;
	if (adata_len > 0) {
		block[blen++] ^= (uint8_t)(adata_len >> 8);
		block[blen++] ^= (uint8_t)(adata_len & 0xff);
		for (size_t i = 0; i < adata_len; i++) {
			if (blen == 16) { rf_2a4m1_aes128_encrypt_block(&c, block, block); blen = 0; }
			block[blen++] ^= adata[i];
		}
		if (blen != 0) { rf_2a4m1_aes128_encrypt_block(&c, block, block); blen = 0; }
	}

	/* Fused CBC-MAC + CTR pipeline: each 16-byte payload block runs the serial
	 * CBC-MAC encryption (lane 0) in parallel with the independent CTR keystream
	 * block (lane 1) in a single bitsliced AES call (4 calls per 64 B vs 5). */
	memset(ctr4 + 32, 0, 32);
	if (encrypt) {
		for (size_t i = 0; i < mdata_len; i += 16) {
			size_t n = (mdata_len - i < 16) ? (mdata_len - i) : 16;
			uint8_t *mp = mdata + i;

			for (size_t j = 0; j < n; j++)
				block[j] ^= mp[j];
			for (int j = 15; j > nonce_len; j--)
				if (++ctr[j]) break;
			memcpy(ctr4, block, 16);
			memcpy(ctr4 + 16, ctr, 16);
			rf_2a4m1_aes128_encrypt_4blocks(&c, ctr4, ks4);
			memcpy(block, ks4, 16);
			for (size_t j = 0; j < n; j++)
				mp[j] ^= ks4[16 + j];
		}
	} else if (mdata_len > 0) {
		uint8_t ks_cur[16];
		memcpy(ks_cur, ks4 + 32, 16);                  /* E(A1) from initial call */
		for (size_t i = 0; i < mdata_len; i += 16) {
			size_t n = (mdata_len - i < 16) ? (mdata_len - i) : 16;
			uint8_t *mp = mdata + i;

			for (size_t j = 0; j < n; j++) {
				uint8_t pbyte = (uint8_t)(mp[j] ^ ks_cur[j]);
				mp[j] = pbyte;
				block[j] ^= pbyte;
			}
			if (i + 16 < mdata_len) {
				for (int j = 15; j > nonce_len; j--)
					if (++ctr[j]) break;
				memcpy(ctr4, block, 16);
				memcpy(ctr4 + 16, ctr, 16);
				rf_2a4m1_aes128_encrypt_4blocks(&c, ctr4, ks4);
				memcpy(block, ks4, 16);
				memcpy(ks_cur, ks4 + 16, 16);
			} else {
				rf_2a4m1_aes128_encrypt_block(&c, block, block);
			}
		}
		rf_2a4m1_crypto_wipe(ks_cur, sizeof ks_cur);
	}

	/* tag = CBC-MAC ⊕ E(A_0). */
	for (uint8_t j = 0; j < RF_2A4M1_CCM_M; j++)
		mic[j] = (uint8_t)(block[j] ^ s0[j]);

	rf_2a4m1_crypto_wipe(block, sizeof block);
	rf_2a4m1_crypto_wipe(s0, sizeof s0);
	rf_2a4m1_crypto_wipe(ctr4, sizeof ctr4);
	rf_2a4m1_crypto_wipe(ks4, sizeof ks4);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
}

static inline bool rf_2a4m1_ccmp_fc_is_qos_data(const uint8_t *hdr)
{
	/* type == data (bits 2-3 = 10b) and subtype QoS bit (bit 3 of subtype = FC bit 7). */
	return ((hdr[0] & 0x0c) == 0x08) && (hdr[0] & 0x80);
}

static inline bool rf_2a4m1_ccmp_fc_has_a4(const uint8_t *hdr)
{
	return (hdr[1] & 0x03) == 0x03;                        /* ToDS && FromDS */
}

static size_t rf_2a4m1_build_aad_nonce(const uint8_t *hdr, size_t hdr_len, uint64_t pn,
                              uint8_t aad[RF_2A4M1_CCM_AAD_MAX], uint8_t nonce[RF_2A4M1_CCM_NONCE_LEN])
{
	const bool qos = rf_2a4m1_ccmp_fc_is_qos_data(hdr);
	const bool a4  = rf_2a4m1_ccmp_fc_has_a4(hdr);
	const bool mgmt = (hdr[0] & 0x0c) == 0x00;             /* FC type == Management (individual robust mgmt frame under PMF) */
	const uint8_t *a2 = hdr + 10;

	/* nonce: flags (priority = QoS TID else 0; §12.5.3.3.4 Nonce-Flags bit 4 = Management) ‖ A2 ‖ PN. */
	uint8_t prio = 0;
	if (qos) {
		const uint8_t *qc = hdr + (a4 ? 30 : 24);          /* QoS Control follows A4 (if any) */
		prio = (uint8_t)(qc[0] & 0x0f);
	}
	nonce[0] = (uint8_t)(prio | (mgmt ? 0x10 : 0));        /* §12.5.3.3.4: Management bit (0x10) set for mgmt, 0 for data */
	memcpy(&nonce[1], a2, 6);
	nonce[7]  = (uint8_t)(pn >> 40);
	nonce[8]  = (uint8_t)(pn >> 32);
	nonce[9]  = (uint8_t)(pn >> 24);
	nonce[10] = (uint8_t)(pn >> 16);
	nonce[11] = (uint8_t)(pn >> 8);
	nonce[12] = (uint8_t)(pn);

	/* AAD. */
	size_t o = 0;
	aad[o++] = mgmt ? hdr[0] : (uint8_t)(hdr[0] & 0x8f);   /* §12.5.3.3.3 FC[0]: subtype bits 4-6 masked for DATA only, KEPT for mgmt */
	/* FC[1]: mask Retry/PwrMgt/MoreData -- AND Order when the frame carries a QoS
	 * Control. §12.5.3.3.3 masks the Order bit for QoS data, which is what
	 * net/mac80211/wpa.c ccmp_gcmp_aad does (`mask_fc &= ~IEEE80211_FCTL_ORDER`
	 * inside the ieee80211_is_data_qos() arm, and nowhere else). Leaving it in made
	 * every QoS data frame the AP sent with Order=1 -- the A-MSDU / HT-Control path,
	 * i.e. the long ones -- fail its own MIC: the 165-case sweep against an
	 * independent AES-CCM mismatched 33/33 on both Order-carrying header variants
	 * and 0/33 on the three that never set it (audit
	 * Management and non-QoS data keep the bit: the spec masks Order only with a QC
	 * present, and mac80211 masks it in that arm alone. */
	{
		uint8_t fc1 = (uint8_t)(hdr[1] & 0xc7);
		if (qos)
			fc1 &= (uint8_t)~0x80;
		aad[o++] = fc1;
	}
	memcpy(&aad[o], hdr + 4, 6);  o += 6;                  /* A1 */
	memcpy(&aad[o], hdr + 10, 6); o += 6;                  /* A2 */
	memcpy(&aad[o], hdr + 16, 6); o += 6;                  /* A3 */
	aad[o++] = (uint8_t)(hdr[22] & 0x0f);                  /* SC: keep frag number, mask seq */
	aad[o++] = 0x00;
	if (a4) { memcpy(&aad[o], hdr + 24, 6); o += 6; }      /* A4 (only when ToDS&&FromDS) */
	if (qos) {
		const uint8_t *qc = hdr + (a4 ? 30 : 24);
		aad[o++] = (uint8_t)(qc[0] & 0x0f);               /* QoS: TID only */
		aad[o++] = 0x00;
	}
	(void)hdr_len;
	if (o > RF_2A4M1_CCM_AAD_MAX)
		return 0;                     /* unreachable while the static assert above holds */
	return o;
}

size_t rf_2a4m1_ccmp_encrypt(uint8_t *out, size_t out_cap,
                    const uint8_t *hdr, size_t hdr_len,
                    const uint8_t *payload, size_t payload_len,
                    const uint8_t tk[16], uint8_t key_id, uint64_t pn)
{
	size_t total = hdr_len + RF_2A4M1_CCMP_HDR_LEN + payload_len + RF_2A4M1_CCMP_MIC_LEN;
	if (total > out_cap || hdr_len < 24)
		return 0;

	/* copy the header, force the Protected bit (FC bit 14 = FC[1] bit 6). */
	memcpy(out, hdr, hdr_len);
	out[1] |= 0x40;

	/* CCMP header (8 octets): PN0 PN1 rsvd (ExtIV|KeyID) PN2 PN3 PN4 PN5. */
	uint8_t *ch = out + hdr_len;
	ch[0] = (uint8_t)(pn);
	ch[1] = (uint8_t)(pn >> 8);
	ch[2] = 0x00;
	ch[3] = (uint8_t)(0x20 | ((key_id & 0x3) << 6));       /* ExtIV=1 */
	ch[4] = (uint8_t)(pn >> 16);
	ch[5] = (uint8_t)(pn >> 24);
	ch[6] = (uint8_t)(pn >> 32);
	ch[7] = (uint8_t)(pn >> 40);

	/* the AAD/nonce come from the (protected) header. */
	uint8_t aad[RF_2A4M1_CCM_AAD_MAX], nonce[RF_2A4M1_CCM_NONCE_LEN];
	size_t aad_len = rf_2a4m1_build_aad_nonce(out, hdr_len, pn, aad, nonce);
	if (aad_len == 0)
		return 0;                     /* fail-closed: never emit a frame over a refused AAD */

	/* body = plaintext copied into place, then ciphered in-place; MIC appended. */
	uint8_t *body = out + hdr_len + RF_2A4M1_CCMP_HDR_LEN;
	memcpy(body, payload, payload_len);
	uint8_t mic[RF_2A4M1_CCM_M];
	rf_2a4m1_aes_ccm(tk, nonce, aad, aad_len, body, payload_len, true, mic);
	memcpy(body + payload_len, mic, RF_2A4M1_CCM_M);

	rf_2a4m1_crypto_wipe(aad, sizeof aad);
	rf_2a4m1_crypto_wipe(nonce, sizeof nonce);
	rf_2a4m1_crypto_wipe(mic, sizeof mic);
	return total;
}

int rf_2a4m1_ccmp_decrypt(const uint8_t *in, size_t in_len, size_t hdr_len,
                 const uint8_t tk[16], uint8_t *out, size_t out_cap, uint64_t *pn_out)
{
	if (hdr_len < 24 || in_len < hdr_len + RF_2A4M1_CCMP_HDR_LEN + RF_2A4M1_CCMP_MIC_LEN)
		return -1;
	const uint8_t *ch = in + hdr_len;
	if (!(ch[3] & 0x20))                                   /* ExtIV must be set for CCMP */
		return -1;

	uint64_t pn = (uint64_t)ch[0] | ((uint64_t)ch[1] << 8) |
	              ((uint64_t)ch[4] << 16) | ((uint64_t)ch[5] << 24) |
	              ((uint64_t)ch[6] << 32) | ((uint64_t)ch[7] << 40);
	if (pn_out) *pn_out = pn;

	size_t body_len = in_len - hdr_len - RF_2A4M1_CCMP_HDR_LEN - RF_2A4M1_CCMP_MIC_LEN;
	if (body_len > out_cap)
		return -1;

	uint8_t aad[RF_2A4M1_CCM_AAD_MAX], nonce[RF_2A4M1_CCM_NONCE_LEN];
	size_t aad_len = rf_2a4m1_build_aad_nonce(in, hdr_len, pn, aad, nonce);
	if (aad_len == 0)
		return -1;

	/* decipher the ciphertext body into `out`, recompute the tag, compare. */
	memcpy(out, in + hdr_len + RF_2A4M1_CCMP_HDR_LEN, body_len);
	uint8_t mic[RF_2A4M1_CCM_M];
	rf_2a4m1_aes_ccm(tk, nonce, aad, aad_len, out, body_len, false, mic);
	const uint8_t *rx_mic = in + hdr_len + RF_2A4M1_CCMP_HDR_LEN + body_len;
	bool ok = rf_2a4m1_crypto_ct_eq(mic, rx_mic, RF_2A4M1_CCM_M);

	rf_2a4m1_crypto_wipe(aad, sizeof aad);
	rf_2a4m1_crypto_wipe(nonce, sizeof nonce);
	rf_2a4m1_crypto_wipe(mic, sizeof mic);
	if (!ok) {
		rf_2a4m1_crypto_wipe(out, body_len);
		return -1;
	}
	return (int)body_len;
}

int rf_2a4m1_ccmp_decrypt_rx(const uint8_t *in, size_t in_len, size_t hdr_len,
                    const uint8_t tk[16], uint8_t *out, size_t out_cap,
                    uint64_t *pn_out, struct rf_2a4m1_pn_replay *rp)
{
	/* Crypto FIRST: ccmp_decrypt parses the CCMP header, verifies the AES-CCM MIC, and
	 * (on success) copies the plaintext body + reports the 48-bit PN. A malformed frame
	 * or a MIC failure returns < 0 here — BEFORE any replay state is consulted, so a
	 * forged frame can never masquerade as (or perturb) a replay (MIC-before-replay,
	 * matching bip_mmie_verify). */
	uint64_t pn = 0;
	int r = rf_2a4m1_ccmp_decrypt(in, in_len, hdr_len, tk, out, out_cap, &pn);
	if (pn_out)
		*pn_out = pn;
	if (r < 0)
		return RF_2A4M1_CCMP_RX_E_CRYPTO;            /* malformed / too short / MIC failure */

	/* MIC verified — now the per-TID replay check (§12.5.3.4.4). The frame's own QoS TID
	 * (or the shared non-QoS/mgmt slot) selects the counter; the PN must strictly exceed
	 * the highest so far accepted for it. A genuine but replayed / out-of-order-old frame
	 * (valid MIC, stale PN) is rejected HERE with a distinct code — never silently
	 * accepted. NULL rp = stateless verify (crypto only, no replay). */
	if (rp) {
		unsigned tid = rf_2a4m1_pn_replay_tid(in);
		if (!rf_2a4m1_pn_replay_ok(rp, tid, pn)) {
			rf_2a4m1_crypto_wipe(out, (size_t)r);
			return RF_2A4M1_CCMP_RX_E_REPLAY;
		}
		rf_2a4m1_pn_replay_commit(rp, tid, pn);
	}
	return r;                                  /* recovered body length */
}

static void rf_2a4m1_aes256_ccm(const uint8_t rf_2a4m1_key[32], const uint8_t nonce[RF_2A4M1_CCM_NONCE_LEN],
                       const uint8_t *adata, size_t adata_len,
                       uint8_t *mdata, size_t mdata_len, bool encrypt,
                       uint8_t mic[RF_2A4M1_CCMP256_MIC_LEN])
{
	struct rf_2a4m1_aes256_ctx c;
	uint8_t block[16], ctr[16], s0[16];
	uint8_t ctr4[64], ks4[64];
	const uint8_t nonce_len = RF_2A4M1_CCM_NONCE_LEN;
	const uint8_t L = RF_2A4M1_CCM_L;

	rf_2a4m1_aes256_init(&c, rf_2a4m1_key);

	/* Pack B0 (M' = (16 - 2) / 2 = 7), A0, and (for decrypt) A1 in one 4-block call. */
	memset(ctr4, 0, sizeof ctr4);
	ctr4[0] = (uint8_t)(((adata_len != 0) << 6) | (((RF_2A4M1_CCMP256_MIC_LEN - 2) >> 1) << 3) | (L - 1));
	memcpy(&ctr4[1], nonce, nonce_len);
	{
		size_t len = mdata_len;
		for (int i = 15; i > nonce_len; i--) {
			ctr4[i] = (uint8_t)(len & 0xff);
			len >>= 8;
		}
	}
	ctr[0] = (uint8_t)(L - 1);
	memcpy(&ctr[1], nonce, nonce_len);
	memset(&ctr[nonce_len + 1], 0, (size_t)(16 - nonce_len - 1));
	memcpy(&ctr4[16], ctr, 16);
	if (!encrypt && mdata_len > 0) {
		for (int j = 15; j > nonce_len; j--)
			if (++ctr[j]) break;
		memcpy(&ctr4[32], ctr, 16);
	}
	rf_2a4m1_aes256_encrypt_4blocks(&c, ctr4, ks4);
	memcpy(block, ks4, 16);
	memcpy(s0, ks4 + 16, 16);

	uint8_t blen = 0;
	if (adata_len > 0) {
		block[blen++] ^= (uint8_t)(adata_len >> 8);
		block[blen++] ^= (uint8_t)(adata_len & 0xff);
		for (size_t i = 0; i < adata_len; i++) {
			if (blen == 16) { rf_2a4m1_aes256_encrypt_block(&c, block, block); blen = 0; }
			block[blen++] ^= adata[i];
		}
		if (blen != 0) { rf_2a4m1_aes256_encrypt_block(&c, block, block); blen = 0; }
	}

	memset(ctr4 + 32, 0, 32);
	if (encrypt) {
		for (size_t i = 0; i < mdata_len; i += 16) {
			size_t n = (mdata_len - i < 16) ? (mdata_len - i) : 16;
			uint8_t *mp = mdata + i;

			for (size_t j = 0; j < n; j++)
				block[j] ^= mp[j];
			for (int j = 15; j > nonce_len; j--)
				if (++ctr[j]) break;
			memcpy(ctr4, block, 16);
			memcpy(ctr4 + 16, ctr, 16);
			rf_2a4m1_aes256_encrypt_4blocks(&c, ctr4, ks4);
			memcpy(block, ks4, 16);
			for (size_t j = 0; j < n; j++)
				mp[j] ^= ks4[16 + j];
		}
	} else if (mdata_len > 0) {
		uint8_t ks_cur[16];
		memcpy(ks_cur, ks4 + 32, 16);
		for (size_t i = 0; i < mdata_len; i += 16) {
			size_t n = (mdata_len - i < 16) ? (mdata_len - i) : 16;
			uint8_t *mp = mdata + i;

			for (size_t j = 0; j < n; j++) {
				uint8_t pbyte = (uint8_t)(mp[j] ^ ks_cur[j]);
				mp[j] = pbyte;
				block[j] ^= pbyte;
			}
			if (i + 16 < mdata_len) {
				for (int j = 15; j > nonce_len; j--)
					if (++ctr[j]) break;
				memcpy(ctr4, block, 16);
				memcpy(ctr4 + 16, ctr, 16);
				rf_2a4m1_aes256_encrypt_4blocks(&c, ctr4, ks4);
				memcpy(block, ks4, 16);
				memcpy(ks_cur, ks4 + 16, 16);
			} else {
				rf_2a4m1_aes256_encrypt_block(&c, block, block);
			}
		}
		rf_2a4m1_crypto_wipe(ks_cur, sizeof ks_cur);
	}

	for (uint8_t j = 0; j < RF_2A4M1_CCMP256_MIC_LEN; j++)
		mic[j] = (uint8_t)(block[j] ^ s0[j]);

	rf_2a4m1_crypto_wipe(block, sizeof block);
	rf_2a4m1_crypto_wipe(s0, sizeof s0);
	rf_2a4m1_crypto_wipe(ctr4, sizeof ctr4);
	rf_2a4m1_crypto_wipe(ks4, sizeof ks4);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
}

size_t rf_2a4m1_ccmp256_encrypt(uint8_t *out, size_t out_cap,
                       const uint8_t *hdr, size_t hdr_len,
                       const uint8_t *payload, size_t payload_len,
                       const uint8_t tk[32], uint8_t key_id, uint64_t pn)
{
	size_t total = hdr_len + RF_2A4M1_CCMP_HDR_LEN + payload_len + RF_2A4M1_CCMP256_MIC_LEN;
	if (total > out_cap || hdr_len < 24)
		return 0;

	memcpy(out, hdr, hdr_len);
	out[1] |= 0x40;

	uint8_t *ch = out + hdr_len;
	ch[0] = (uint8_t)(pn);
	ch[1] = (uint8_t)(pn >> 8);
	ch[2] = 0x00;
	ch[3] = (uint8_t)(0x20 | ((key_id & 0x3) << 6));
	ch[4] = (uint8_t)(pn >> 16);
	ch[5] = (uint8_t)(pn >> 24);
	ch[6] = (uint8_t)(pn >> 32);
	ch[7] = (uint8_t)(pn >> 40);

	uint8_t aad[RF_2A4M1_CCM_AAD_MAX], nonce[RF_2A4M1_CCM_NONCE_LEN];
	size_t aad_len = rf_2a4m1_build_aad_nonce(out, hdr_len, pn, aad, nonce);
	if (aad_len == 0)
		return 0;

	uint8_t *body = out + hdr_len + RF_2A4M1_CCMP_HDR_LEN;
	memcpy(body, payload, payload_len);
	uint8_t mic[RF_2A4M1_CCMP256_MIC_LEN];
	rf_2a4m1_aes256_ccm(tk, nonce, aad, aad_len, body, payload_len, true, mic);
	memcpy(body + payload_len, mic, RF_2A4M1_CCMP256_MIC_LEN);

	rf_2a4m1_crypto_wipe(aad, sizeof aad);
	rf_2a4m1_crypto_wipe(nonce, sizeof nonce);
	rf_2a4m1_crypto_wipe(mic, sizeof mic);
	return total;
}

int rf_2a4m1_ccmp256_decrypt(const uint8_t *in, size_t in_len, size_t hdr_len,
                    const uint8_t tk[32], uint8_t *out, size_t out_cap, uint64_t *pn_out)
{
	if (hdr_len < 24 || in_len < hdr_len + RF_2A4M1_CCMP_HDR_LEN + RF_2A4M1_CCMP256_MIC_LEN)
		return -1;
	const uint8_t *ch = in + hdr_len;
	if (!(ch[3] & 0x20))
		return -1;

	uint64_t pn = (uint64_t)ch[0] | ((uint64_t)ch[1] << 8) |
	              ((uint64_t)ch[4] << 16) | ((uint64_t)ch[5] << 24) |
	              ((uint64_t)ch[6] << 32) | ((uint64_t)ch[7] << 40);
	if (pn_out) *pn_out = pn;

	size_t body_len = in_len - hdr_len - RF_2A4M1_CCMP_HDR_LEN - RF_2A4M1_CCMP256_MIC_LEN;
	if (body_len > out_cap)
		return -1;

	uint8_t aad[RF_2A4M1_CCM_AAD_MAX], nonce[RF_2A4M1_CCM_NONCE_LEN];
	size_t aad_len = rf_2a4m1_build_aad_nonce(in, hdr_len, pn, aad, nonce);
	if (aad_len == 0)
		return -1;

	memcpy(out, in + hdr_len + RF_2A4M1_CCMP_HDR_LEN, body_len);
	uint8_t mic[RF_2A4M1_CCMP256_MIC_LEN];
	rf_2a4m1_aes256_ccm(tk, nonce, aad, aad_len, out, body_len, false, mic);
	const uint8_t *rx_mic = in + hdr_len + RF_2A4M1_CCMP_HDR_LEN + body_len;
	bool ok = rf_2a4m1_crypto_ct_eq(mic, rx_mic, RF_2A4M1_CCMP256_MIC_LEN);

	rf_2a4m1_crypto_wipe(aad, sizeof aad);
	rf_2a4m1_crypto_wipe(nonce, sizeof nonce);
	rf_2a4m1_crypto_wipe(mic, sizeof mic);
	if (!ok) {
		rf_2a4m1_crypto_wipe(out, body_len);
		return -1;
	}
	return (int)body_len;
}

__attribute__((weak))
size_t rf_2a4m1_crypto_platform_entropy(uint8_t *buf, size_t len)
{
	(void)buf;
	(void)len;
	return 0;   /* no entropy source configured — fail closed */
}

static struct rf_2a4m1_ctr_drbg rf_2a4m1_g_drbg;

static bool rf_2a4m1_g_ready;

static struct rf_2a4m1_cr_lock rf_2a4m1_g_drbg_lock = {
#ifdef __KERNEL__
	.l = __SPIN_LOCK_UNLOCKED(rf_2a4m1_g_drbg_lock.l)
#else
	.l = 0
#endif
};

static unsigned long rf_2a4m1_cr_lock(void)
{
	unsigned long flags = 0;
#ifdef __KERNEL__
	spin_lock_irqsave(&rf_2a4m1_g_drbg_lock.l, flags);
#elif defined(__STDC_HOSTED__) && __STDC_HOSTED__ && (defined(__GNUC__) || defined(__clang__))
	while (__atomic_test_and_set(&rf_2a4m1_g_drbg_lock.l, __ATOMIC_ACQUIRE)) {
	}
#else
	(void)rf_2a4m1_g_drbg_lock.l;   /* bare metal: one thread, nothing to lock */
#endif
	return flags;
}

static void rf_2a4m1_cr_unlock(unsigned long flags)
{
#ifdef __KERNEL__
	spin_unlock_irqrestore(&rf_2a4m1_g_drbg_lock.l, flags);
#elif defined(__STDC_HOSTED__) && __STDC_HOSTED__ && (defined(__GNUC__) || defined(__clang__))
	(void)flags;
	__atomic_clear(&rf_2a4m1_g_drbg_lock.l, __ATOMIC_RELEASE);
#else
	(void)flags;
#endif
}

static bool rf_2a4m1_draw_seed(uint8_t entropy[RF_2A4M1_CR_ENTROPY_LEN], uint8_t nonce[RF_2A4M1_CR_NONCE_LEN])
{
	uint8_t buf[RF_2A4M1_CR_ENTROPY_LEN + RF_2A4M1_CR_NONCE_LEN];
	size_t n;


	n = rf_2a4m1_crypto_platform_entropy(buf, sizeof buf);
	if (n < sizeof buf) {
		rf_2a4m1_crypto_wipe(buf, sizeof buf);
		return false;
	}
	memcpy(entropy, buf, RF_2A4M1_CR_ENTROPY_LEN);
	memcpy(nonce, buf + RF_2A4M1_CR_ENTROPY_LEN, RF_2A4M1_CR_NONCE_LEN);
	rf_2a4m1_crypto_wipe(buf, sizeof buf);
	return true;
}

static bool rf_2a4m1_ensure_ready(void)
{
	uint8_t entropy[RF_2A4M1_CR_ENTROPY_LEN], nonce[RF_2A4M1_CR_NONCE_LEN];
	bool ok;

	if (rf_2a4m1_g_ready)
		return true;
	if (!rf_2a4m1_draw_seed(entropy, nonce))
		return false;
	ok = rf_2a4m1_ctr_drbg_instantiate(&rf_2a4m1_g_drbg, true, entropy, sizeof entropy,
	                          nonce, sizeof nonce, NULL, 0);
	rf_2a4m1_crypto_wipe(entropy, sizeof entropy);
	rf_2a4m1_crypto_wipe(nonce, sizeof nonce);
	rf_2a4m1_g_ready = ok;
	return ok;
}

static bool rf_2a4m1_reseed_now(void)
{
	uint8_t entropy[RF_2A4M1_CR_ENTROPY_LEN], nonce[RF_2A4M1_CR_NONCE_LEN];
	bool ok;

	if (!rf_2a4m1_draw_seed(entropy, nonce))
		return false;
	/* Fold the fresh nonce in as additional input on reseed. */
	ok = rf_2a4m1_ctr_drbg_reseed(&rf_2a4m1_g_drbg, entropy, sizeof entropy, nonce, sizeof nonce);
	rf_2a4m1_crypto_wipe(entropy, sizeof entropy);
	rf_2a4m1_crypto_wipe(nonce, sizeof nonce);
	return ok;
}

bool rf_2a4m1_crypto_random_bytes(uint8_t *out, size_t len)
{
	unsigned long flags;
	int r;
	bool ok = false;

	flags = rf_2a4m1_cr_lock();
	if (!rf_2a4m1_ensure_ready()) {
		memset(out, 0, len);   /* fail closed — never predictable output */
		goto out_unlock;
	}

	r = rf_2a4m1_ctr_drbg_generate(&rf_2a4m1_g_drbg, out, len, NULL, 0);
	if (r == 0) {                    /* reseed interval exhausted */
		if (!rf_2a4m1_reseed_now()) {
			memset(out, 0, len);
			goto out_unlock;
		}
		r = rf_2a4m1_ctr_drbg_generate(&rf_2a4m1_g_drbg, out, len, NULL, 0);
	}
	if (r != 1) {
		memset(out, 0, len);
		goto out_unlock;
	}
	ok = true;
out_unlock:
	rf_2a4m1_cr_unlock(flags);
	return ok;
}

bool rf_2a4m1_crypto_entropy_ok(void)
{
	uint8_t probe[8];
	bool ok;

	/* The verdict IS a draw. Anything cheaper — reading g_ready, calling the seam
	 * directly, trusting a cached answer — would report on a path the caller is not
	 * going to take. crypto_random_bytes() zeroes `probe` on every failure leg, so a
	 * false return never leaves it holding anything either. */
	ok = rf_2a4m1_crypto_random_bytes(probe, sizeof probe);
	rf_2a4m1_crypto_wipe(probe, sizeof probe);
	return ok;
}

static void rf_2a4m1_inc_v(uint8_t v[CTR_DRBG_BLOCKLEN])
{
	for (int i = CTR_DRBG_BLOCKLEN - 1; i >= 0; i--)
		if (++v[i] != 0)
			break;
}

static void rf_2a4m1_ctr_drbg_update_ctx(struct rf_2a4m1_ctr_drbg *d, const struct rf_2a4m1_aes128_ctx *a,
                                const uint8_t provided[CTR_DRBG_SEEDLEN])
{
	uint8_t ctr4[64], ks4[64];

	memset(ctr4, 0, sizeof ctr4);
	rf_2a4m1_inc_v(d->v);
	memcpy(ctr4, d->v, CTR_DRBG_BLOCKLEN);
	rf_2a4m1_inc_v(d->v);
	memcpy(ctr4 + CTR_DRBG_BLOCKLEN, d->v, CTR_DRBG_BLOCKLEN);
	rf_2a4m1_aes128_encrypt_4blocks(a, ctr4, ks4);

	for (size_t i = 0; i < CTR_DRBG_SEEDLEN; i++)
		ks4[i] ^= provided[i];
	memcpy(d->rf_2a4m1_key, ks4, CTR_DRBG_KEYLEN);
	memcpy(d->v, ks4 + CTR_DRBG_KEYLEN, CTR_DRBG_BLOCKLEN);

	rf_2a4m1_crypto_wipe(ctr4, sizeof ctr4);
	rf_2a4m1_crypto_wipe(ks4, sizeof ks4);
}

static void rf_2a4m1_ctr_drbg_update(struct rf_2a4m1_ctr_drbg *d, const uint8_t provided[CTR_DRBG_SEEDLEN])
{
	struct rf_2a4m1_aes128_ctx a;

	rf_2a4m1_aes128_init(&a, d->rf_2a4m1_key);
	rf_2a4m1_ctr_drbg_update_ctx(d, &a, provided);
	rf_2a4m1_crypto_wipe(&a, sizeof a);
}

static void rf_2a4m1_bcc(const struct rf_2a4m1_aes128_ctx *k, const uint8_t iv[CTR_DRBG_BLOCKLEN],
                const uint8_t *s, size_t s_len, uint8_t out[CTR_DRBG_BLOCKLEN])
{
	uint8_t chain[CTR_DRBG_BLOCKLEN];
	uint8_t inb[CTR_DRBG_BLOCKLEN];

	for (int j = 0; j < CTR_DRBG_BLOCKLEN; j++)   /* first block = iv (chain is 0) */
		inb[j] = iv[j];
	rf_2a4m1_aes128_encrypt_block(k, inb, chain);
	for (size_t p = 0; p < s_len; p += CTR_DRBG_BLOCKLEN) {
		for (int j = 0; j < CTR_DRBG_BLOCKLEN; j++)
			inb[j] = (uint8_t)(chain[j] ^ s[p + j]);
		rf_2a4m1_aes128_encrypt_block(k, inb, chain);
	}
	memcpy(out, chain, CTR_DRBG_BLOCKLEN);
	rf_2a4m1_crypto_wipe(inb, sizeof inb);
	rf_2a4m1_crypto_wipe(chain, sizeof chain);
}

static bool rf_2a4m1_block_cipher_df(const uint8_t *input, size_t input_len,
                            uint8_t *out, size_t out_len)
{
	/* S = L(4 BE) ‖ N(4 BE) ‖ input ‖ 0x80 ‖ 0x00.. padded to a BLOCKLEN multiple. */
	uint8_t s[8 + CTR_DRBG_MAX_INPUT + 1 + CTR_DRBG_BLOCKLEN];
	size_t s_len = 0;
	uint8_t k_bytes[CTR_DRBG_KEYLEN];
	struct rf_2a4m1_aes128_ctx bcc_key, enc_key;
	uint8_t temp[CTR_DRBG_KEYLEN + CTR_DRBG_BLOCKLEN];
	size_t t_len = 0;
	uint32_t i, l = (uint32_t)input_len, n = (uint32_t)out_len;
	uint8_t x[CTR_DRBG_BLOCKLEN], xin[CTR_DRBG_BLOCKLEN];
	size_t off;

	if (out_len == 0 || out_len > CTR_DRBG_SEEDLEN)
		return false;
	if (input_len > CTR_DRBG_MAX_INPUT)
		return false;

	s[s_len++] = (uint8_t)(l >> 24); s[s_len++] = (uint8_t)(l >> 16);
	s[s_len++] = (uint8_t)(l >> 8);  s[s_len++] = (uint8_t)l;
	s[s_len++] = (uint8_t)(n >> 24); s[s_len++] = (uint8_t)(n >> 16);
	s[s_len++] = (uint8_t)(n >> 8);  s[s_len++] = (uint8_t)n;
	memcpy(s + s_len, input, input_len);
	s_len += input_len;
	s[s_len++] = 0x80;
	while (s_len % CTR_DRBG_BLOCKLEN)
		s[s_len++] = 0x00;

	/* BCC key = leftmost KEYLEN octets of 0x000102...1F. */
	for (i = 0; i < CTR_DRBG_KEYLEN; i++)
		k_bytes[i] = (uint8_t)i;
	rf_2a4m1_aes128_init(&bcc_key, k_bytes);

	/* temp = BCC(K, IV_i ‖ S) for i = 0,1,... until ≥ KEYLEN + BLOCKLEN. IV_i is
	 * the 4-octet BE counter i, zero-padded to a full block. */
	for (i = 0; t_len < CTR_DRBG_KEYLEN + CTR_DRBG_BLOCKLEN; i++) {
		uint8_t iv[CTR_DRBG_BLOCKLEN];
		uint8_t blk[CTR_DRBG_BLOCKLEN];
		memset(iv, 0, sizeof iv);
		iv[0] = (uint8_t)(i >> 24); iv[1] = (uint8_t)(i >> 16);
		iv[2] = (uint8_t)(i >> 8);  iv[3] = (uint8_t)i;
		rf_2a4m1_bcc(&bcc_key, iv, s, s_len, blk);
		memcpy(temp + t_len, blk, CTR_DRBG_BLOCKLEN);
		t_len += CTR_DRBG_BLOCKLEN;
		rf_2a4m1_crypto_wipe(blk, sizeof blk);
	}

	/* K = leftmost KEYLEN of temp; X = next BLOCKLEN; then X = AES(K,X) chained. */
	rf_2a4m1_aes128_init(&enc_key, temp);
	memcpy(x, temp + CTR_DRBG_KEYLEN, CTR_DRBG_BLOCKLEN);
	for (off = 0; off < out_len; off += CTR_DRBG_BLOCKLEN) {
		size_t c = out_len - off;
		if (c > CTR_DRBG_BLOCKLEN)
			c = CTR_DRBG_BLOCKLEN;
		rf_2a4m1_aes128_encrypt_block(&enc_key, x, xin);   /* xin = AES(K, X) */
		memcpy(out + off, xin, c);
		memcpy(x, xin, CTR_DRBG_BLOCKLEN);
	}

	rf_2a4m1_crypto_wipe(s, sizeof s);
	rf_2a4m1_crypto_wipe(k_bytes, sizeof k_bytes);
	rf_2a4m1_crypto_wipe(temp, sizeof temp);
	rf_2a4m1_crypto_wipe(x, sizeof x);
	rf_2a4m1_crypto_wipe(xin, sizeof xin);
	rf_2a4m1_crypto_wipe(&bcc_key, sizeof bcc_key);
	rf_2a4m1_crypto_wipe(&enc_key, sizeof enc_key);
	return true;
}

static bool rf_2a4m1_build_seed(bool use_df, uint8_t seed[CTR_DRBG_SEEDLEN],
                       const uint8_t *a, size_t a_len,
                       const uint8_t *b, size_t b_len,
                       const uint8_t *c, size_t c_len)
{
	if (use_df) {
		uint8_t in[CTR_DRBG_MAX_INPUT];
		size_t n = 0;
		if (a_len + b_len + c_len > sizeof in)
			return false;
		if (a_len) { memcpy(in + n, a, a_len); n += a_len; }
		if (b_len) { memcpy(in + n, b, b_len); n += b_len; }
		if (c_len) { memcpy(in + n, c, c_len); n += c_len; }
		if (!rf_2a4m1_block_cipher_df(in, n, seed, CTR_DRBG_SEEDLEN)) {
			rf_2a4m1_crypto_wipe(in, sizeof in);
			return false;
		}
		rf_2a4m1_crypto_wipe(in, sizeof in);
		return true;
	}
	/* no-df: entropy must be exactly SEEDLEN; XOR the zero-padded perso/addin. */
	if (a_len != CTR_DRBG_SEEDLEN || b_len > CTR_DRBG_SEEDLEN || c_len > CTR_DRBG_SEEDLEN)
		return false;
	memcpy(seed, a, CTR_DRBG_SEEDLEN);
	for (size_t i = 0; i < b_len; i++)
		seed[i] ^= b[i];
	for (size_t i = 0; i < c_len; i++)
		seed[i] ^= c[i];
	return true;
}

bool rf_2a4m1_ctr_drbg_instantiate(struct rf_2a4m1_ctr_drbg *d, bool use_df,
                          const uint8_t *entropy, size_t entropy_len,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *perso, size_t perso_len)
{
	uint8_t seed[CTR_DRBG_SEEDLEN];

	d->use_df = use_df;
	if (use_df) {
		if (!rf_2a4m1_build_seed(true, seed, entropy, entropy_len, nonce, nonce_len,
		                perso, perso_len))
			return false;
	} else {
		/* no-df: nonce is not part of the seed (CAVP NonceLen = 0). */
		if (!rf_2a4m1_build_seed(false, seed, entropy, entropy_len, perso, perso_len, NULL, 0))
			return false;
	}

	memset(d->rf_2a4m1_key, 0, CTR_DRBG_KEYLEN);   /* Key = 0^keylen */
	memset(d->v, 0, CTR_DRBG_BLOCKLEN);   /* V   = 0^blocklen */
	rf_2a4m1_ctr_drbg_update(d, seed);
	d->reseed_counter = 1;
	d->ready = true;

	rf_2a4m1_crypto_wipe(seed, sizeof seed);
	return true;
}

bool rf_2a4m1_ctr_drbg_reseed(struct rf_2a4m1_ctr_drbg *d,
                     const uint8_t *entropy, size_t entropy_len,
                     const uint8_t *addin, size_t addin_len)
{
	uint8_t seed[CTR_DRBG_SEEDLEN];

	if (!d->ready)
		return false;
	if (!rf_2a4m1_build_seed(d->use_df, seed, entropy, entropy_len, addin, addin_len, NULL, 0))
		return false;

	rf_2a4m1_ctr_drbg_update(d, seed);
	d->reseed_counter = 1;

	rf_2a4m1_crypto_wipe(seed, sizeof seed);
	return true;
}

int rf_2a4m1_ctr_drbg_generate(struct rf_2a4m1_ctr_drbg *d, uint8_t *out, size_t out_len,
                      const uint8_t *addin, size_t addin_len)
{
	uint8_t add[CTR_DRBG_SEEDLEN];
	struct rf_2a4m1_aes128_ctx a;
	uint8_t ctr4[64], ks4[64];
	size_t off = 0;

	if (!d->ready)
		return -1;
	if (d->reseed_counter > CTR_DRBG_RESEED_INTERVAL)
		return 0;   /* reseed required — nothing generated */

	/* Process additional input (step 2). When present it is applied to the state
	 * BEFORE generation; the same transformed value is re-applied after (step 6).
	 * When absent, `add` is the SEEDLEN zero string used only in step 6. */
	if (addin && addin_len) {
		if (d->use_df) {
			if (!rf_2a4m1_block_cipher_df(addin, addin_len, add, CTR_DRBG_SEEDLEN))
				return -1;
		} else {
			if (addin_len > CTR_DRBG_SEEDLEN)
				return -1;
			memset(add, 0, CTR_DRBG_SEEDLEN);
			memcpy(add, addin, addin_len);
		}
		rf_2a4m1_ctr_drbg_update(d, add);
	} else {
		memset(add, 0, CTR_DRBG_SEEDLEN);
	}

	rf_2a4m1_aes128_init(&a, d->rf_2a4m1_key);
	if (out_len <= 32) {
		/* Fuse output generation (0..2 blocks) and step-6 update (2 blocks)
		 * into a single 4-block bitsliced AES call under the same key. */
		size_t n_out = (out_len + CTR_DRBG_BLOCKLEN - 1) / CTR_DRBG_BLOCKLEN;
		size_t n_tot = n_out + 2;
		memset(ctr4, 0, sizeof ctr4);
		for (size_t k = 0; k < n_tot; k++) {
			rf_2a4m1_inc_v(d->v);
			memcpy(ctr4 + CTR_DRBG_BLOCKLEN * k, d->v, CTR_DRBG_BLOCKLEN);
		}
		rf_2a4m1_aes128_encrypt_4blocks(&a, ctr4, ks4);
		if (out_len)
			memcpy(out, ks4, out_len);
		uint8_t *upd = ks4 + CTR_DRBG_BLOCKLEN * n_out;
		for (size_t i = 0; i < CTR_DRBG_SEEDLEN; i++)
			upd[i] ^= add[i];
		memcpy(d->rf_2a4m1_key, upd, CTR_DRBG_KEYLEN);
		memcpy(d->v, upd + CTR_DRBG_KEYLEN, CTR_DRBG_BLOCKLEN);
	} else {
		while (off + 64 <= out_len) {
			for (int k = 0; k < 4; k++) {
				rf_2a4m1_inc_v(d->v);
				memcpy(ctr4 + CTR_DRBG_BLOCKLEN * k, d->v, CTR_DRBG_BLOCKLEN);
			}
			rf_2a4m1_aes128_encrypt_4blocks(&a, ctr4, ks4);
			memcpy(out + off, ks4, 64);
			off += 64;
		}
		size_t rem = out_len - off;
		if (rem > CTR_DRBG_BLOCKLEN) {
			size_t nblks = (rem + CTR_DRBG_BLOCKLEN - 1) / CTR_DRBG_BLOCKLEN;
			memset(ctr4, 0, sizeof ctr4);
			for (size_t k = 0; k < nblks; k++) {
				rf_2a4m1_inc_v(d->v);
				memcpy(ctr4 + CTR_DRBG_BLOCKLEN * k, d->v, CTR_DRBG_BLOCKLEN);
			}
			rf_2a4m1_aes128_encrypt_4blocks(&a, ctr4, ks4);
			memcpy(out + off, ks4, rem);
		} else if (rem > 0) {
			rf_2a4m1_inc_v(d->v);
			rf_2a4m1_aes128_encrypt_block(&a, d->v, ks4);
			memcpy(out + off, ks4, rem);
		}
		rf_2a4m1_ctr_drbg_update_ctx(d, &a, add);   /* step 6: reuse schedule &a */
	}
	d->reseed_counter++;

	rf_2a4m1_crypto_wipe(add, sizeof add);
	rf_2a4m1_crypto_wipe(ctr4, sizeof ctr4);
	rf_2a4m1_crypto_wipe(ks4, sizeof ks4);
	rf_2a4m1_crypto_wipe(&a, sizeof a);
	return 1;
}

static const uint32_t RF_2A4M1_FW_SWAP32 RF_2A4M1_P256_P[8]  = { 0xffffffffu, 0xffffffffu, 0xffffffffu, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000001u, 0xffffffffu };

static const uint32_t RF_2A4M1_FW_SWAP32 RF_2A4M1_P256_N[8]  = { 0xfc632551u, 0xf3b9cac2u, 0xa7179e84u, 0xbce6faadu, 0xffffffffu, 0xffffffffu, 0x00000000u, 0xffffffffu };

static const uint32_t RF_2A4M1_FW_SWAP32 RF_2A4M1_MONT_ONE[8]= { 0x00000001u, 0x00000000u, 0x00000000u, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xfffffffeu, 0x00000000u };

static const uint32_t RF_2A4M1_FW_SWAP32 RF_2A4M1_MONT_R2[8] = { 0x00000003u, 0x00000000u, 0xffffffffu, 0xfffffffbu, 0xfffffffeu, 0xffffffffu, 0xfffffffdu, 0x00000004u };

static const uint32_t RF_2A4M1_FW_SWAP32 RF_2A4M1_MONT_B[8]  = { 0x29c4bddfu, 0xd89cdf62u, 0x78843090u, 0xacf005cdu, 0xf7212ed6u, 0xe5a220abu, 0x04874834u, 0xdc30061du };

static void rf_2a4m1_fe_set(rf_2a4m1_fe r, const uint32_t a[8]) { for (int i = 0; i < 8; i++) r[i] = a[i]; }

static void rf_2a4m1_fe_zero(rf_2a4m1_fe r) { for (int i = 0; i < 8; i++) r[i] = 0; }

static uint32_t rf_2a4m1_fe_is_zero(const rf_2a4m1_fe a) { uint32_t x = 0; for (int i = 0; i < 8; i++) x |= a[i]; return (uint32_t)(x == 0); }

static uint32_t rf_2a4m1_fe_eq(const rf_2a4m1_fe a, const rf_2a4m1_fe b) { uint32_t x = 0; for (int i = 0; i < 8; i++) x |= a[i] ^ b[i]; return (uint32_t)(x == 0); }

static uint32_t rf_2a4m1_u256_sub_borrow(uint32_t r[8], const uint32_t a[8], const uint32_t b[8])
{
	uint64_t br = 0;
	for (int i = 0; i < 8; i++) {
		uint64_t d = (uint64_t)a[i] - b[i] - br;
		r[i] = (uint32_t)d;
		br = (d >> 63) & 1;
	}
	return (uint32_t)br;
}

static int rf_2a4m1_u256_cmp(const uint32_t a[8], const uint32_t b[8])
{
	uint32_t s[8];
	uint32_t lt = rf_2a4m1_u256_sub_borrow(s, a, b);   /* a < b  => a-b borrows */
	uint32_t gt = rf_2a4m1_u256_sub_borrow(s, b, a);   /* a > b  => b-a borrows */
	return (int)gt - (int)lt;
}

static void rf_2a4m1_fe_cmov(rf_2a4m1_fe r, const rf_2a4m1_fe a, uint32_t flag)
{
	uint32_t mask = (uint32_t)0 - (flag & 1u);
	for (int i = 0; i < 8; i++)
		r[i] = (a[i] & mask) | (r[i] & ~mask);
}

static void rf_2a4m1_fe_cond_sub_mod(uint32_t r[8], const uint32_t t[8], uint32_t extra_carry,
                            const uint32_t mod[8])
{
	uint32_t s[8];
	uint32_t br = rf_2a4m1_u256_sub_borrow(s, t, mod);        /* t >= mod  <=>  br == 0 */
	uint32_t do_sub = (extra_carry & 1u) | (br ^ 1u);
	uint32_t mask = (uint32_t)0 - (do_sub & 1u);
	for (int i = 0; i < 8; i++)
		r[i] = (s[i] & mask) | (t[i] & ~mask);
}

static void rf_2a4m1_fe_add(rf_2a4m1_fe r, const rf_2a4m1_fe a, const rf_2a4m1_fe b)
{
	uint64_t c = 0;
	uint32_t t[8];
	for (int i = 0; i < 8; i++) {
		c += (uint64_t)a[i] + b[i];
		t[i] = (uint32_t)c;
		c >>= 32;
	}
	/* subtract p once if there was a carry out (>= 2^256) or t >= p — no branch */
	rf_2a4m1_fe_cond_sub_mod(r, t, (uint32_t)c, RF_2A4M1_P256_P);
}

static void rf_2a4m1_fe_sub(rf_2a4m1_fe r, const rf_2a4m1_fe a, const rf_2a4m1_fe b)
{
	uint32_t t[8];
	uint32_t borrow = rf_2a4m1_u256_sub_borrow(t, a, b);
	uint32_t s[8];
	uint64_t c = 0;
	for (int i = 0; i < 8; i++) {                 /* s = t + p (used only on underflow) */
		c += (uint64_t)t[i] + RF_2A4M1_P256_P[i];
		s[i] = (uint32_t)c;
		c >>= 32;
	}
	uint32_t mask = (uint32_t)0 - borrow;         /* underflow -> select t + p */
	for (int i = 0; i < 8; i++)
		r[i] = (s[i] & mask) | (t[i] & ~mask);
}

static void rf_2a4m1_fe_mul(rf_2a4m1_fe r, const rf_2a4m1_fe a, const rf_2a4m1_fe b)
{
#ifdef __SIZEOF_INT128__
	__extension__ typedef unsigned __int128 p256_u128;
	uint64_t a64[4], b64[4], t[6] = { 0, 0, 0, 0, 0, 0 };
	uint32_t out32[8];

	for (int i = 0; i < 4; i++) {
		a64[i] = (uint64_t)a[2 * i] | ((uint64_t)a[2 * i + 1] << 32);
		b64[i] = (uint64_t)b[2 * i] | ((uint64_t)b[2 * i + 1] << 32);
	}
	for (int i = 0; i < 4; i++) {
		p256_u128 bi = b64[i];
		p256_u128 c = 0;
		for (int j = 0; j < 4; j++) {
			p256_u128 s = (p256_u128)t[j] + (p256_u128)a64[j] * bi + c;
			t[j] = (uint64_t)s;
			c = s >> 64;
		}
		p256_u128 s4 = (p256_u128)t[4] + c;
		t[4] = (uint64_t)s4;
		t[5] = (uint64_t)(s4 >> 64);

		/* Zero-multiply 64-bit Montgomery reduction for m = t[0] (n0inv = 1):
		 * P256_P64 = {2^64-1, 2^32-1, 0, 2^64-2^32+1}. */
		p256_u128 m = t[0];
		p256_u128 s;
		s = (p256_u128)t[1] + (m << 32);
		t[0] = (uint64_t)s;
		c = s >> 64;
		s = (p256_u128)t[2] + c;
		t[1] = (uint64_t)s;
		c = s >> 64;
		s = (p256_u128)t[3] + ((m << 64) - (m << 32) + m) + c;
		t[2] = (uint64_t)s;
		c = s >> 64;
		s = (p256_u128)t[4] + c;
		t[3] = (uint64_t)s;
		t[4] = t[5] + (uint64_t)(s >> 64);
	}
	for (int i = 0; i < 4; i++) {
		out32[2 * i]     = (uint32_t)t[i];
		out32[2 * i + 1] = (uint32_t)(t[i] >> 32);
	}
	rf_2a4m1_fe_cond_sub_mod(r, out32, (uint32_t)t[4], RF_2A4M1_P256_P);
#else
	uint32_t t[10];
	for (int i = 0; i < 10; i++)
		t[i] = 0;

	for (int i = 0; i < 8; i++) {
		uint64_t bi = b[i];
		uint64_t c = 0;
		for (int j = 0; j < 8; j++) {
			uint64_t s = (uint64_t)t[j] + (uint64_t)a[j] * bi + c;
			t[j] = (uint32_t)s;
			c = s >> 32;
		}
		uint64_t s8 = (uint64_t)t[8] + c;
		t[8] = (uint32_t)s8;
		t[9] = (uint32_t)(s8 >> 32);

		/* Zero-multiply Montgomery reduction for m = t[0] (n0inv = 1):
		 * m * P256_P = (m << 256) - (m << 224) + (m << 192) + (m << 96) - m. */
		uint64_t m = t[0];
		uint64_t s;
		t[0] = t[1];
		t[1] = t[2];
		s = (uint64_t)t[3] + m;
		t[2] = (uint32_t)s;
		c = s >> 32;
		s = (uint64_t)t[4] + c;
		t[3] = (uint32_t)s;
		c = s >> 32;
		s = (uint64_t)t[5] + c;
		t[4] = (uint32_t)s;
		c = s >> 32;
		s = (uint64_t)t[6] + m + c;
		t[5] = (uint32_t)s;
		c = s >> 32;
		s = (uint64_t)t[7] + ((m << 32) - m) + c;
		t[6] = (uint32_t)s;
		c = s >> 32;
		s = (uint64_t)t[8] + c;
		t[7] = (uint32_t)s;
		t[8] = t[9] + (uint32_t)(s >> 32);
	}

	/* result in t[0..8] (< 2p, so t[8] in {0,1}); reduce once — branchless. */
	rf_2a4m1_fe_cond_sub_mod(r, t, t[8], RF_2A4M1_P256_P);
#endif
}

static void rf_2a4m1_fe_sqr(rf_2a4m1_fe r, const rf_2a4m1_fe a)
{
#ifdef __SIZEOF_INT128__
	__extension__ typedef unsigned __int128 p256_u128;
	uint64_t a64[4], p[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	uint32_t out32[8];

	for (int i = 0; i < 4; i++)
		a64[i] = (uint64_t)a[2 * i] | ((uint64_t)a[2 * i + 1] << 32);

	/* 6 off-diagonal cross products (i < j), then double once. */
	for (int i = 0; i < 3; i++) {
		p256_u128 ai = a64[i];
		p256_u128 c = 0;
		for (int j = i + 1; j < 4; j++) {
			p256_u128 s = (p256_u128)p[i + j] + ai * (p256_u128)a64[j] + c;
			p[i + j] = (uint64_t)s;
			c = s >> 64;
		}
		p[i + 4] = (uint64_t)c;
	}
	uint64_t carry = 0;
	for (int i = 1; i < 8; i++) {
		uint64_t v = p[i];
		p[i] = (v << 1) | carry;
		carry = v >> 63;
	}
	/* Add 4 diagonal squares a64[i]^2. */
	p256_u128 c = 0;
	for (int i = 0; i < 4; i++) {
		p256_u128 sq = (p256_u128)a64[i] * (p256_u128)a64[i];
		p256_u128 s0 = (p256_u128)p[2 * i] + (uint64_t)sq + c;
		p[2 * i] = (uint64_t)s0;
		p256_u128 s1 = (p256_u128)p[2 * i + 1] + (sq >> 64) + (s0 >> 64);
		p[2 * i + 1] = (uint64_t)s1;
		c = s1 >> 64;
	}
	/* 4 steps of zero-multiply 64-bit P-256 Montgomery reduction on p[0..7]. */
	uint64_t top = 0;
	for (int i = 0; i < 4; i++) {
		p256_u128 m = p[i];
		p256_u128 s;
		s = (p256_u128)p[i + 1] + (m << 32);
		p[i + 1] = (uint64_t)s;
		c = s >> 64;
		s = (p256_u128)p[i + 2] + c;
		p[i + 2] = (uint64_t)s;
		c = s >> 64;
		s = (p256_u128)p[i + 3] + ((m << 64) - (m << 32) + m) + c;
		p[i + 3] = (uint64_t)s;
		c = s >> 64;
		for (int k = i + 4; k < 8; k++) {
			s = (p256_u128)p[k] + c;
			p[k] = (uint64_t)s;
			c = s >> 64;
		}
		top += (uint64_t)c;
	}
	for (int i = 0; i < 4; i++) {
		out32[2 * i]     = (uint32_t)p[4 + i];
		out32[2 * i + 1] = (uint32_t)(p[4 + i] >> 32);
	}
	rf_2a4m1_fe_cond_sub_mod(r, out32, (uint32_t)top, RF_2A4M1_P256_P);
#else
	uint32_t p[16];
	for (int i = 0; i < 16; i++)
		p[i] = 0;

	/* Off-diagonal cross products (i < j), then double once. */
	for (int i = 0; i < 7; i++) {
		uint64_t ai = a[i];
		uint64_t c = 0;
		for (int j = i + 1; j < 8; j++) {
			uint64_t s = (uint64_t)p[i + j] + ai * (uint64_t)a[j] + c;
			p[i + j] = (uint32_t)s;
			c = s >> 32;
		}
		p[i + 8] = (uint32_t)c;
	}
	/* Shift p[1..15] left by 1 bit (* 2). */
	uint32_t carry = 0;
	for (int i = 1; i < 16; i++) {
		uint32_t v = p[i];
		p[i] = (v << 1) | carry;
		carry = v >> 31;
	}
	/* Add diagonal squares a[i]^2. */
	uint64_t c = 0;
	for (int i = 0; i < 8; i++) {
		uint64_t sq = (uint64_t)a[i] * (uint64_t)a[i];
		uint64_t s0 = (uint64_t)p[2 * i] + (uint32_t)sq + c;
		p[2 * i] = (uint32_t)s0;
		uint64_t s1 = (uint64_t)p[2 * i + 1] + (sq >> 32) + (s0 >> 32);
		p[2 * i + 1] = (uint32_t)s1;
		c = s1 >> 32;
	}

	/* 8 steps of zero-multiply P-256 Montgomery reduction on p[0..15]. */
	uint32_t top = 0;
	for (int i = 0; i < 8; i++) {
		uint64_t m = p[i];
		uint64_t s;
		s = (uint64_t)p[i + 3] + m;
		p[i + 3] = (uint32_t)s;
		c = s >> 32;
		s = (uint64_t)p[i + 4] + c;
		p[i + 4] = (uint32_t)s;
		c = s >> 32;
		s = (uint64_t)p[i + 5] + c;
		p[i + 5] = (uint32_t)s;
		c = s >> 32;
		s = (uint64_t)p[i + 6] + m + c;
		p[i + 6] = (uint32_t)s;
		c = s >> 32;
		s = (uint64_t)p[i + 7] + ((m << 32) - m) + c;
		p[i + 7] = (uint32_t)s;
		c = s >> 32;
		for (int k = i + 8; k < 16; k++) {
			s = (uint64_t)p[k] + c;
			p[k] = (uint32_t)s;
			c = s >> 32;
		}
		top += (uint32_t)c;
	}
	rf_2a4m1_fe_cond_sub_mod(r, &p[8], top, RF_2A4M1_P256_P);
#endif
}

static void rf_2a4m1_fe_to_mont(rf_2a4m1_fe r, const rf_2a4m1_fe a) { rf_2a4m1_fe_mul(r, a, RF_2A4M1_MONT_R2); }

static void rf_2a4m1_fe_from_mont(rf_2a4m1_fe r, const rf_2a4m1_fe a)
{
	rf_2a4m1_fe one; rf_2a4m1_fe_zero(one); one[0] = 1;
	rf_2a4m1_fe_mul(r, a, one);
}

static void rf_2a4m1_fe_sqr_n(rf_2a4m1_fe r, const rf_2a4m1_fe a, int n)
{
	rf_2a4m1_fe_set(r, a);
	for (int i = 0; i < n; i++)
		rf_2a4m1_fe_sqr(r, r);
}

static void rf_2a4m1_fe_inv(rf_2a4m1_fe r, const rf_2a4m1_fe a)
{
	rf_2a4m1_fe t2, t3, t6, t12, t15, t30, t32, acc;

	rf_2a4m1_fe_sqr(acc, a);          rf_2a4m1_fe_mul(t2, acc, a);      /* 2^2 - 1 */
	rf_2a4m1_fe_sqr(acc, t2);         rf_2a4m1_fe_mul(t3, acc, a);      /* 2^3 - 1 */
	rf_2a4m1_fe_sqr_n(acc, t3, 3);    rf_2a4m1_fe_mul(t6, acc, t3);     /* 2^6 - 1 */
	rf_2a4m1_fe_sqr_n(acc, t6, 6);    rf_2a4m1_fe_mul(t12, acc, t6);    /* 2^12 - 1 */
	rf_2a4m1_fe_sqr_n(acc, t12, 3);   rf_2a4m1_fe_mul(t15, acc, t3);    /* 2^15 - 1 */
	rf_2a4m1_fe_sqr_n(acc, t15, 15);  rf_2a4m1_fe_mul(t30, acc, t15);   /* 2^30 - 1 */
	rf_2a4m1_fe_sqr_n(acc, t30, 2);   rf_2a4m1_fe_mul(t32, acc, t2);    /* 2^32 - 1 */

	rf_2a4m1_fe_sqr_n(acc, t32, 32);  rf_2a4m1_fe_mul(acc, acc, a);     /* 0xffffffff00000001 */
	rf_2a4m1_fe_sqr_n(acc, acc, 96);                           /* << 96 */
	rf_2a4m1_fe_sqr_n(acc, acc, 32);  rf_2a4m1_fe_mul(acc, acc, t32);   /* | 0xffffffff */
	rf_2a4m1_fe_sqr_n(acc, acc, 32);  rf_2a4m1_fe_mul(acc, acc, t32);   /* | 0xffffffff */
	rf_2a4m1_fe_sqr_n(acc, acc, 30);  rf_2a4m1_fe_mul(acc, acc, t30);   /* | 0x3fffffff */
	rf_2a4m1_fe_sqr_n(acc, acc, 2);   rf_2a4m1_fe_mul(r, acc, a);       /* << 2 | 1 = p - 2 */
}

static void rf_2a4m1_jac_set_inf(struct rf_2a4m1_jac *p) { rf_2a4m1_fe_zero(p->X); rf_2a4m1_fe_zero(p->Y); rf_2a4m1_fe_zero(p->Z); }

static bool rf_2a4m1_jac_is_inf(const struct rf_2a4m1_jac *p) { return rf_2a4m1_fe_is_zero(p->Z) != 0; }

static void rf_2a4m1_jac_cmov(struct rf_2a4m1_jac *r, const struct rf_2a4m1_jac *a, uint32_t flag)
{
	rf_2a4m1_fe_cmov(r->X, a->X, flag);
	rf_2a4m1_fe_cmov(r->Y, a->Y, flag);
	rf_2a4m1_fe_cmov(r->Z, a->Z, flag);
}

static void rf_2a4m1_jac_double(struct rf_2a4m1_jac *out, const struct rf_2a4m1_jac *p)
{
	rf_2a4m1_fe delta, gamma, beta, t1, t2, alpha, fourbeta, X3, Y3, Z3, tmp;
	rf_2a4m1_fe_sqr(delta, p->Z);
	rf_2a4m1_fe_sqr(gamma, p->Y);
	rf_2a4m1_fe_mul(beta, p->X, gamma);
	rf_2a4m1_fe_sub(t1, p->X, delta);
	rf_2a4m1_fe_add(t2, p->X, delta);
	rf_2a4m1_fe_mul(tmp, t1, t2);
	rf_2a4m1_fe_add(alpha, tmp, tmp);          /* 3*(X-δ)(X+δ) */
	rf_2a4m1_fe_add(alpha, alpha, tmp);
	rf_2a4m1_fe_add(t1, beta, beta);           /* 2β */
	rf_2a4m1_fe_add(fourbeta, t1, t1);         /* 4β */
	/* X3 = alpha^2 - 8*beta */
	rf_2a4m1_fe_sqr(X3, alpha);
	rf_2a4m1_fe_add(tmp, fourbeta, fourbeta);  /* 8β */
	rf_2a4m1_fe_sub(X3, X3, tmp);
	/* Z3 = (Y+Z)^2 - gamma - delta */
	rf_2a4m1_fe_add(tmp, p->Y, p->Z);
	rf_2a4m1_fe_sqr(Z3, tmp);
	rf_2a4m1_fe_sub(Z3, Z3, gamma);
	rf_2a4m1_fe_sub(Z3, Z3, delta);
	/* Y3 = alpha*(4*beta - X3) - 8*gamma^2 */
	rf_2a4m1_fe_sub(t2, fourbeta, X3);
	rf_2a4m1_fe_mul(Y3, alpha, t2);
	rf_2a4m1_fe_sqr(tmp, gamma);               /* γ^2 */
	rf_2a4m1_fe_add(tmp, tmp, tmp);            /* 2 */
	rf_2a4m1_fe_add(tmp, tmp, tmp);            /* 4 */
	rf_2a4m1_fe_add(tmp, tmp, tmp);            /* 8γ^2 */
	rf_2a4m1_fe_sub(Y3, Y3, tmp);
	rf_2a4m1_fe_set(out->X, X3); rf_2a4m1_fe_set(out->Y, Y3); rf_2a4m1_fe_set(out->Z, Z3);
}

static void rf_2a4m1_jac_add(struct rf_2a4m1_jac *out, const struct rf_2a4m1_jac *a, const struct rf_2a4m1_jac *b)
{
	rf_2a4m1_fe Z1Z1, Z2Z2, U1, U2, S1, S2, H, r, tmp, tmp2;
	rf_2a4m1_fe_sqr(Z1Z1, a->Z);
	rf_2a4m1_fe_sqr(Z2Z2, b->Z);
	rf_2a4m1_fe_mul(U1, a->X, Z2Z2);
	rf_2a4m1_fe_mul(U2, b->X, Z1Z1);
	rf_2a4m1_fe_mul(tmp, a->Y, b->Z);
	rf_2a4m1_fe_mul(S1, tmp, Z2Z2);
	rf_2a4m1_fe_mul(tmp, b->Y, a->Z);
	rf_2a4m1_fe_mul(S2, tmp, Z1Z1);

	/* generic add-2007-bl (valid when a,b finite and a != ±b) */
	rf_2a4m1_fe I, J, V, Xg, Yg, Zg;
	rf_2a4m1_fe_sub(H, U2, U1);
	rf_2a4m1_fe_add(tmp, H, H);                 /* 2H */
	rf_2a4m1_fe_sqr(I, tmp);                    /* I = (2H)^2 */
	rf_2a4m1_fe_mul(J, H, I);
	rf_2a4m1_fe_sub(tmp, S2, S1);
	rf_2a4m1_fe_add(r, tmp, tmp);               /* r = 2(S2-S1) */
	rf_2a4m1_fe_mul(V, U1, I);
	rf_2a4m1_fe_sqr(Xg, r);                     /* X3 = r^2 - J - 2V */
	rf_2a4m1_fe_sub(Xg, Xg, J);
	rf_2a4m1_fe_add(tmp, V, V);
	rf_2a4m1_fe_sub(Xg, Xg, tmp);
	rf_2a4m1_fe_sub(tmp, V, Xg);                /* Y3 = r*(V - X3) - 2*S1*J */
	rf_2a4m1_fe_mul(Yg, r, tmp);
	rf_2a4m1_fe_mul(tmp, S1, J);
	rf_2a4m1_fe_add(tmp, tmp, tmp);
	rf_2a4m1_fe_sub(Yg, Yg, tmp);
	rf_2a4m1_fe_add(tmp, a->Z, b->Z);           /* Z3 = ((Z1+Z2)^2 - Z1Z1 - Z2Z2) * H */
	rf_2a4m1_fe_sqr(tmp2, tmp);
	rf_2a4m1_fe_sub(tmp2, tmp2, Z1Z1);
	rf_2a4m1_fe_sub(tmp2, tmp2, Z2Z2);
	rf_2a4m1_fe_mul(Zg, tmp2, H);

	/* the doubling result (used when a == b) */
	struct rf_2a4m1_jac D;
	rf_2a4m1_jac_double(&D, a);

	/* constant-time predicates (fe_is_zero / fe_eq are branchless, 0/1) */
	uint32_t ia  = rf_2a4m1_fe_is_zero(a->Z);
	uint32_t ib  = rf_2a4m1_fe_is_zero(b->Z);
	uint32_t fin = (1u - ia) & (1u - ib);
	uint32_t xeq = rf_2a4m1_fe_eq(U1, U2);
	uint32_t yeq = rf_2a4m1_fe_eq(S1, S2);
	uint32_t is_dbl = fin & xeq & yeq;          /* a == b  -> use D */
	uint32_t is_neg = fin & xeq & (1u - yeq);   /* a == -b -> infinity */

	struct rf_2a4m1_jac res;
	rf_2a4m1_fe_set(res.X, Xg); rf_2a4m1_fe_set(res.Y, Yg); rf_2a4m1_fe_set(res.Z, Zg);   /* default: generic */
	rf_2a4m1_jac_cmov(&res, &D, is_dbl);
	struct rf_2a4m1_jac inf; rf_2a4m1_jac_set_inf(&inf);
	rf_2a4m1_jac_cmov(&res, &inf, is_neg);
	rf_2a4m1_jac_cmov(&res, a, ib);                       /* b at infinity -> a */
	rf_2a4m1_jac_cmov(&res, b, ia);                        /* a at infinity -> b (priority) */
	*out = res;
}

static void rf_2a4m1_aff_cmov(struct rf_2a4m1_aff *r, const struct rf_2a4m1_aff *a, uint32_t flag)
{
	rf_2a4m1_fe_cmov(r->x, a->x, flag);
	rf_2a4m1_fe_cmov(r->y, a->y, flag);
}

__attribute__((__noinline__))
static void rf_2a4m1_jac_add_aff(struct rf_2a4m1_jac *out, const struct rf_2a4m1_jac *a, const struct rf_2a4m1_aff *b)
{
	rf_2a4m1_fe Z1Z1, U2, S2, H, r, I, J, V, Xg, Yg, Zg, tmp;

	rf_2a4m1_fe_sqr(Z1Z1, a->Z);
	rf_2a4m1_fe_mul(U2, b->x, Z1Z1);
	rf_2a4m1_fe_mul(tmp, b->y, a->Z);
	rf_2a4m1_fe_mul(S2, tmp, Z1Z1);

	rf_2a4m1_fe_sub(H, U2, a->X);
	rf_2a4m1_fe_add(tmp, H, H);                /* 2H */
	rf_2a4m1_fe_sqr(I, tmp);                   /* I = (2H)^2 */
	rf_2a4m1_fe_mul(J, H, I);
	rf_2a4m1_fe_sub(Zg, S2, a->Y);
	rf_2a4m1_fe_add(r, Zg, Zg);                /* r = 2(S2 - Y1) */
	rf_2a4m1_fe_mul(V, a->X, I);
	rf_2a4m1_fe_sqr(Xg, r);                    /* X3 = r^2 - J - 2V */
	rf_2a4m1_fe_sub(Xg, Xg, J);
	rf_2a4m1_fe_add(Zg, V, V);
	rf_2a4m1_fe_sub(Xg, Xg, Zg);
	rf_2a4m1_fe_sub(Zg, V, Xg);                /* Y3 = r*(V - X3) - 2*Y1*J */
	rf_2a4m1_fe_mul(Yg, r, Zg);
	rf_2a4m1_fe_mul(Zg, a->Y, J);
	rf_2a4m1_fe_add(Zg, Zg, Zg);
	rf_2a4m1_fe_sub(Yg, Yg, Zg);
	rf_2a4m1_fe_mul(Zg, a->Z, tmp);            /* Z3 = 2*Z1*H */

	struct rf_2a4m1_jac D;
	rf_2a4m1_jac_double(&D, a);

	uint32_t ia     = rf_2a4m1_fe_is_zero(a->Z);
	uint32_t fin    = 1u - ia;
	uint32_t xeq    = rf_2a4m1_fe_eq(a->X, U2);
	uint32_t yeq    = rf_2a4m1_fe_eq(a->Y, S2);
	uint32_t is_dbl = fin & xeq & yeq;
	uint32_t is_neg = fin & xeq & (1u - yeq);

	struct rf_2a4m1_jac res, b_jac, inf;
	rf_2a4m1_fe_set(res.X, Xg); rf_2a4m1_fe_set(res.Y, Yg); rf_2a4m1_fe_set(res.Z, Zg);
	rf_2a4m1_jac_cmov(&res, &D, is_dbl);
	rf_2a4m1_jac_set_inf(&inf);
	rf_2a4m1_jac_cmov(&res, &inf, is_neg);
	rf_2a4m1_fe_set(b_jac.X, b->x); rf_2a4m1_fe_set(b_jac.Y, b->y); rf_2a4m1_fe_set(b_jac.Z, RF_2A4M1_MONT_ONE);
	rf_2a4m1_jac_cmov(&res, &b_jac, ia);
	*out = res;
}

__attribute__((__noinline__))
static void rf_2a4m1_jac_precompute_aff8(struct rf_2a4m1_aff tbl[8], const struct rf_2a4m1_jac *P)
{
	struct rf_2a4m1_jac cur = *P;
	rf_2a4m1_fe z[8], prod[8], inv, zi, z2, z3;

	/* Build 1P..8P into tbl[].x/y (holding X/Y) and z[0..7] (holding Z). */
	rf_2a4m1_fe_set(tbl[0].x, cur.X); rf_2a4m1_fe_set(tbl[0].y, cur.Y); rf_2a4m1_fe_set(z[0], cur.Z);
	rf_2a4m1_jac_double(&cur, P);
	rf_2a4m1_fe_set(tbl[1].x, cur.X); rf_2a4m1_fe_set(tbl[1].y, cur.Y); rf_2a4m1_fe_set(z[1], cur.Z);
	for (int j = 2; j < 8; j++) {
		struct rf_2a4m1_jac nxt;
		rf_2a4m1_jac_add(&nxt, &cur, P);
		cur = nxt;
		rf_2a4m1_fe_set(tbl[j].x, cur.X); rf_2a4m1_fe_set(tbl[j].y, cur.Y); rf_2a4m1_fe_set(z[j], cur.Z);
	}

	/* Montgomery simultaneous inversion of z[0..7] (substitute MONT_ONE if 0). */
	rf_2a4m1_fe_set(prod[0], z[0]);
	rf_2a4m1_fe_cmov(prod[0], RF_2A4M1_MONT_ONE, rf_2a4m1_fe_is_zero(prod[0]));
	for (int j = 1; j < 8; j++) {
		rf_2a4m1_fe zj;
		rf_2a4m1_fe_set(zj, z[j]);
		rf_2a4m1_fe_cmov(zj, RF_2A4M1_MONT_ONE, rf_2a4m1_fe_is_zero(zj));
		rf_2a4m1_fe_mul(prod[j], prod[j - 1], zj);
	}
	rf_2a4m1_fe_inv(inv, prod[7]);
	for (int j = 7; j >= 0; j--) {
		rf_2a4m1_fe zj;
		rf_2a4m1_fe_set(zj, z[j]);
		rf_2a4m1_fe_cmov(zj, RF_2A4M1_MONT_ONE, rf_2a4m1_fe_is_zero(zj));
		if (j > 0) {
			rf_2a4m1_fe_mul(zi, inv, prod[j - 1]);
			rf_2a4m1_fe_mul(inv, inv, zj);
		} else {
			rf_2a4m1_fe_set(zi, inv);
		}
		rf_2a4m1_fe_sqr(z2, zi);
		rf_2a4m1_fe_mul(z3, z2, zi);
		rf_2a4m1_fe_mul(tbl[j].x, tbl[j].x, z2);
		rf_2a4m1_fe_mul(tbl[j].y, tbl[j].y, z3);
	}
	rf_2a4m1_crypto_wipe(&cur, sizeof cur);
	rf_2a4m1_crypto_wipe(z, sizeof z);
	rf_2a4m1_crypto_wipe(prod, sizeof prod);
}

static void rf_2a4m1_jac_mul(struct rf_2a4m1_jac *R, const uint8_t k[32], const struct rf_2a4m1_jac *P)
{
	struct rf_2a4m1_aff tbl[8];
	uint8_t abs_d[64], sign[64];
	struct rf_2a4m1_jac acc, t, inf;
	uint32_t carry = 0;

	rf_2a4m1_jac_precompute_aff8(tbl, P);

	/* Branchless signed 4-bit recoding (LSB nibble 0 to MSB nibble 63). */
	for (int i = 0; i < 64; i++) {
		uint32_t nib = (uint32_t)((k[31 - (i >> 1)] >> ((i & 1) << 2)) & 0x0fu);
		uint32_t v = nib + carry;
		uint32_t gt8 = ((8u - v) >> 31) & 1u;
		uint32_t mask = 0u - gt8;
		abs_d[i] = (uint8_t)(((16u - v) & mask) | (v & ~mask));
		sign[i] = (uint8_t)gt8;
		carry = gt8;
	}

	rf_2a4m1_jac_set_inf(&acc);
	rf_2a4m1_jac_cmov(&acc, P, carry);

	for (int i = 63; i >= 0; i--) {
		rf_2a4m1_jac_double(&acc, &acc);
		rf_2a4m1_jac_double(&acc, &acc);
		rf_2a4m1_jac_double(&acc, &acc);
		rf_2a4m1_jac_double(&acc, &acc);

		uint32_t d = abs_d[i];
		struct rf_2a4m1_aff q;
		rf_2a4m1_fe ny;
		rf_2a4m1_fe_zero(q.x);
		rf_2a4m1_fe_zero(q.y);
		for (uint32_t j = 1; j <= 8; j++) {
			uint32_t diff = d ^ j;
			uint32_t eq = 1u - (((diff | (0u - diff)) >> 31) & 1u);
			rf_2a4m1_aff_cmov(&q, &tbl[j - 1], eq);
		}
		rf_2a4m1_fe_sub(ny, RF_2A4M1_P256_P, q.y);
		rf_2a4m1_fe_cmov(q.y, ny, sign[i]);

		rf_2a4m1_jac_add_aff(&t, &acc, &q);
		uint32_t nz = ((d | (0u - d)) >> 31) & 1u;
		rf_2a4m1_jac_cmov(&acc, &t, nz);
	}

	rf_2a4m1_jac_set_inf(&inf);
	rf_2a4m1_jac_cmov(&acc, &inf, rf_2a4m1_fe_is_zero(P->Z));
	*R = acc;
	rf_2a4m1_crypto_wipe(tbl, sizeof tbl);
	rf_2a4m1_crypto_wipe(abs_d, sizeof abs_d);
	rf_2a4m1_crypto_wipe(sign, sizeof sign);
}

static bool rf_2a4m1_jac_to_affine(rf_2a4m1_fe x, rf_2a4m1_fe y, const struct rf_2a4m1_jac *p)
{
	if (rf_2a4m1_jac_is_inf(p))
		return false;
	rf_2a4m1_fe zinv, zinv2, zinv3;
	rf_2a4m1_fe_inv(zinv, p->Z);
	rf_2a4m1_fe_sqr(zinv2, zinv);
	rf_2a4m1_fe_mul(zinv3, zinv2, zinv);
	rf_2a4m1_fe_mul(x, p->X, zinv2);
	rf_2a4m1_fe_mul(y, p->Y, zinv3);
	return true;
}

static void rf_2a4m1_be_to_fe(rf_2a4m1_fe r, const uint8_t b[32])
{
	for (int i = 0; i < 8; i++) {
		const uint8_t *q = &b[(7 - i) * 4];
		r[i] = ((uint32_t)q[0] << 24) | ((uint32_t)q[1] << 16) |
		       ((uint32_t)q[2] << 8) | (uint32_t)q[3];
	}
}

static void rf_2a4m1_fe_to_be(uint8_t b[32], const rf_2a4m1_fe a)
{
	for (int i = 0; i < 8; i++) {
		uint8_t *q = &b[(7 - i) * 4];
		q[0] = (uint8_t)(a[i] >> 24); q[1] = (uint8_t)(a[i] >> 16);
		q[2] = (uint8_t)(a[i] >> 8);  q[3] = (uint8_t)a[i];
	}
}

static bool rf_2a4m1_scalar_in_range(const uint8_t k[32])
{
	rf_2a4m1_fe s;
	rf_2a4m1_be_to_fe(s, k);
	if (rf_2a4m1_fe_is_zero(s))
		return false;
	return rf_2a4m1_u256_cmp(s, RF_2A4M1_P256_N) < 0;
}

static bool rf_2a4m1_point_on_curve(const rf_2a4m1_fe xm, const rf_2a4m1_fe ym)
{
	rf_2a4m1_fe y2, x3, t, rhs, three_x;
	rf_2a4m1_fe_sqr(y2, ym);
	rf_2a4m1_fe_sqr(x3, xm);
	rf_2a4m1_fe_mul(x3, x3, xm);
	rf_2a4m1_fe_add(three_x, xm, xm);
	rf_2a4m1_fe_add(three_x, three_x, xm);     /* 3x */
	rf_2a4m1_fe_sub(t, x3, three_x);           /* x^3 - 3x */
	rf_2a4m1_fe_add(rhs, t, RF_2A4M1_MONT_B);           /* + b */
	return rf_2a4m1_fe_eq(y2, rhs);
}

bool rf_2a4m1_p256_ecdh(const uint8_t priv[RF_2A4M1_P256_SCALAR_LEN], const uint8_t peer_pub[RF_2A4M1_P256_POINT_LEN],
               uint8_t dhkey[RF_2A4M1_P256_COORD_LEN])
{
	if (!rf_2a4m1_scalar_in_range(priv))
		return false;
	rf_2a4m1_fe px, py, pxm, pym;
	rf_2a4m1_be_to_fe(px, peer_pub);
	rf_2a4m1_be_to_fe(py, peer_pub + 32);
	/* coordinates must be canonical (< p) and the point on the curve, non-zero */
	if (rf_2a4m1_u256_cmp(px, RF_2A4M1_P256_P) >= 0 || rf_2a4m1_u256_cmp(py, RF_2A4M1_P256_P) >= 0)
		return false;
	if (rf_2a4m1_fe_is_zero(px) && rf_2a4m1_fe_is_zero(py))
		return false;
	rf_2a4m1_fe_to_mont(pxm, px);
	rf_2a4m1_fe_to_mont(pym, py);
	if (!rf_2a4m1_point_on_curve(pxm, pym))
		return false;
	struct rf_2a4m1_jac Q, R;
	rf_2a4m1_fe_set(Q.X, pxm); rf_2a4m1_fe_set(Q.Y, pym); rf_2a4m1_fe_set(Q.Z, RF_2A4M1_MONT_ONE);
	rf_2a4m1_jac_mul(&R, priv, &Q);
	rf_2a4m1_fe xm, x;
	rf_2a4m1_fe ym_unused;
	if (!rf_2a4m1_jac_to_affine(xm, ym_unused, &R))
		return false;                 /* shared point at infinity — invalid */
	rf_2a4m1_fe_from_mont(x, xm);
	rf_2a4m1_fe_to_be(dhkey, x);
	return true;
}

static void rf_2a4m1_fe_sqrt(rf_2a4m1_fe r, const rf_2a4m1_fe a)
{
	rf_2a4m1_fe t2, t3, t6, t12, t15, t30, t32, acc;

	rf_2a4m1_fe_sqr(acc, a);          rf_2a4m1_fe_mul(t2, acc, a);      /* 2^2 - 1 */
	rf_2a4m1_fe_sqr(acc, t2);         rf_2a4m1_fe_mul(t3, acc, a);      /* 2^3 - 1 */
	rf_2a4m1_fe_sqr_n(acc, t3, 3);    rf_2a4m1_fe_mul(t6, acc, t3);     /* 2^6 - 1 */
	rf_2a4m1_fe_sqr_n(acc, t6, 6);    rf_2a4m1_fe_mul(t12, acc, t6);    /* 2^12 - 1 */
	rf_2a4m1_fe_sqr_n(acc, t12, 3);   rf_2a4m1_fe_mul(t15, acc, t3);    /* 2^15 - 1 */
	rf_2a4m1_fe_sqr_n(acc, t15, 15);  rf_2a4m1_fe_mul(t30, acc, t15);   /* 2^30 - 1 */
	rf_2a4m1_fe_sqr_n(acc, t30, 2);   rf_2a4m1_fe_mul(t32, acc, t2);    /* 2^32 - 1 */

	rf_2a4m1_fe_sqr_n(acc, t32, 32);  rf_2a4m1_fe_mul(acc, acc, a);     /* << 32 | 1 */
	rf_2a4m1_fe_sqr_n(acc, acc, 96);  rf_2a4m1_fe_mul(acc, acc, a);     /* << 96 | 1 */
	rf_2a4m1_fe_sqr_n(r, acc, 94);                             /* << 94 = (p+1)/4 */
}

static const uint32_t RF_2A4M1_FW_SWAP32 RF_2A4M1_MONT_NEG_B_DIV_A[8] = {
	0x6341949fu, 0x9d899fcbu, 0x7d816585u, 0x8efaac9au,
	0xa7b5ba47u, 0xa1e0b58eu, 0x01826d67u, 0xf4100209u
};

static const uint32_t RF_2A4M1_FW_SWAP32 RF_2A4M1_MONT_B_DIV_ZA[8] = {
	0xf0535ba9u, 0x5c8dc32du, 0x8c8cf08du, 0xc17f77a9u,
	0x43f892a0u, 0x7696788eu, 0x99c03e24u, 0x98680033u
};

static const uint32_t RF_2A4M1_FW_SWAP32 RF_2A4M1_MONT_SQRT_NEG_Z3[8] = {
	0xf64fdbe7u, 0x53e43951u, 0x966a1a66u, 0xb2806c63u,
	0x3298bf50u, 0x1ac5d59cu, 0xba997e27u, 0xa3323851u
};

static int rf_2a4m1_fe_sgn0(const rf_2a4m1_fe a)
{
	rf_2a4m1_fe n;
	rf_2a4m1_fe_from_mont(n, a);
	return (int)(n[0] & 1u);
}

static bool rf_2a4m1_load_point(struct rf_2a4m1_jac *P, const uint8_t pt[64])
{
	rf_2a4m1_fe x, y;
	rf_2a4m1_be_to_fe(x, pt);
	rf_2a4m1_be_to_fe(y, pt + 32);
	if (rf_2a4m1_u256_cmp(x, RF_2A4M1_P256_P) >= 0 || rf_2a4m1_u256_cmp(y, RF_2A4M1_P256_P) >= 0)
		return false;
	rf_2a4m1_fe_to_mont(P->X, x);
	rf_2a4m1_fe_to_mont(P->Y, y);
	rf_2a4m1_fe_set(P->Z, RF_2A4M1_MONT_ONE);
	return true;
}

static bool rf_2a4m1_store_point(uint8_t out[64], const struct rf_2a4m1_jac *P)
{
	rf_2a4m1_fe xm, ym, x, y;
	if (!rf_2a4m1_jac_to_affine(xm, ym, P))
		return false;
	rf_2a4m1_fe_from_mont(x, xm);
	rf_2a4m1_fe_from_mont(y, ym);
	rf_2a4m1_fe_to_be(out, x);
	rf_2a4m1_fe_to_be(out + 32, y);
	return true;
}

bool rf_2a4m1_p256_scalar_valid(const uint8_t s[32]) { return rf_2a4m1_scalar_in_range(s); }

bool rf_2a4m1_p256_point_valid(const uint8_t pt[64])
{
	rf_2a4m1_fe x, y, xm, ym;
	rf_2a4m1_be_to_fe(x, pt);
	rf_2a4m1_be_to_fe(y, pt + 32);
	if (rf_2a4m1_u256_cmp(x, RF_2A4M1_P256_P) >= 0 || rf_2a4m1_u256_cmp(y, RF_2A4M1_P256_P) >= 0)
		return false;
	if (rf_2a4m1_fe_is_zero(x) && rf_2a4m1_fe_is_zero(y))
		return false;
	rf_2a4m1_fe_to_mont(xm, x);
	rf_2a4m1_fe_to_mont(ym, y);
	return rf_2a4m1_point_on_curve(xm, ym);
}

void rf_2a4m1_p256_point_negate(const uint8_t in[64], uint8_t out[64])
{
	rf_2a4m1_fe y, rf_2a4m1_zero, ny;
	rf_2a4m1_be_to_fe(y, in + 32);
	rf_2a4m1_fe_zero(rf_2a4m1_zero);
	rf_2a4m1_fe_sub(ny, rf_2a4m1_zero, y);              /* (p - y) mod p ; 0 -> 0 */
	memcpy(out, in, 32);
	rf_2a4m1_fe_to_be(out + 32, ny);
}

bool rf_2a4m1_p256_point_mul(const uint8_t scalar[32], const uint8_t pt[64], uint8_t out[64])
{
	if (!rf_2a4m1_p256_point_valid(pt))
		return false;
	struct rf_2a4m1_jac P, R;
	if (!rf_2a4m1_load_point(&P, pt))
		return false;
	rf_2a4m1_jac_mul(&R, scalar, &P);
	return rf_2a4m1_store_point(out, &R);
}

bool rf_2a4m1_p256_point_add(const uint8_t a[64], const uint8_t b[64], uint8_t out[64])
{
	if (!rf_2a4m1_p256_point_valid(a) || !rf_2a4m1_p256_point_valid(b))
		return false;
	struct rf_2a4m1_jac A, B, R;
	if (!rf_2a4m1_load_point(&A, a) || !rf_2a4m1_load_point(&B, b))
		return false;
	rf_2a4m1_jac_add(&R, &A, &B);
	return rf_2a4m1_store_point(out, &R);
}

void rf_2a4m1_p256_scalar_reduce_mod_nm1_plus1(const uint8_t in[32], uint8_t out[32])
{
	static const uint32_t RF_2A4M1_FW_SWAP32 RF_2A4M1_N_MINUS_1[8] = {
		0xfc632550u, 0xf3b9cac2u, 0xa7179e84u, 0xbce6faadu,
		0xffffffffu, 0xffffffffu, 0x00000000u, 0xffffffffu
	};
	rf_2a4m1_fe v;
	rf_2a4m1_be_to_fe(v, in);
	rf_2a4m1_fe_cond_sub_mod(v, v, 0, RF_2A4M1_N_MINUS_1);        /* v mod (n-1): one branchless sub */
	uint64_t c = 1;                             /* + 1 : v was <= n-2, so v+1 <= n-1 */
	for (int i = 0; i < 8; i++) {
		c += v[i];
		v[i] = (uint32_t)c;
		c >>= 32;
	}
	rf_2a4m1_fe_to_be(out, v);
}

void rf_2a4m1_p256_scalar_add_n(const uint8_t a[32], const uint8_t b[32], uint8_t out[32])
{
	/* be_to_fe / fe_to_be are pure byte packing (mod-independent), so reuse them. */
	rf_2a4m1_fe x, y, t;
	rf_2a4m1_be_to_fe(x, a);
	rf_2a4m1_be_to_fe(y, b);
	uint64_t c = 0;
	for (int i = 0; i < 8; i++) {
		c += (uint64_t)x[i] + y[i];
		t[i] = (uint32_t)c;
		c >>= 32;
	}
	/* a,b < n -> sum < 2n: one branchless conditional subtraction of n */
	rf_2a4m1_fe_cond_sub_mod(t, t, (uint32_t)c, RF_2A4M1_P256_N);
	rf_2a4m1_fe_to_be(out, t);
}

bool rf_2a4m1_p256_sswu(const uint8_t u_be[32], uint8_t out[64])
{
	/* Reuse scratch fe locals (10 arrays) so KASAN builds stay well below
	 * CONFIG_FRAME_WARN=2048 and firmware stacks stay compact. Fully branchless:
	 * precomputed -B/A and B/(Z*A) eliminate fe_inv(A) and the denom==0 branch,
	 * and the single-sqrt identity y2 = sqrt(-Z^3) * u^3 * sqrt(gx1) avoids a
	 * second exponentiation and fe_is_square(). */
	rf_2a4m1_fe rf_2a4m1_u, A, Z, rf_2a4m1_zero, Zu2, x1, gx1, x2, u3, t1;
	uint32_t u_lsb;

	rf_2a4m1_be_to_fe(rf_2a4m1_u, u_be);
	if (rf_2a4m1_u256_cmp(rf_2a4m1_u, RF_2A4M1_P256_P) >= 0)
		return false;
	u_lsb = rf_2a4m1_u[0] & 1u;
	rf_2a4m1_fe_to_mont(t1, rf_2a4m1_u);                                                   /* t1 = um */
	rf_2a4m1_fe_zero(rf_2a4m1_zero);
	rf_2a4m1_fe_add(rf_2a4m1_u, RF_2A4M1_MONT_ONE, RF_2A4M1_MONT_ONE); rf_2a4m1_fe_add(rf_2a4m1_u, rf_2a4m1_u, RF_2A4M1_MONT_ONE);               /* u = 3 */
	rf_2a4m1_fe_sub(A, rf_2a4m1_zero, rf_2a4m1_u);                                                  /* A = -3 */
	rf_2a4m1_fe_add(x1, rf_2a4m1_u, rf_2a4m1_u); rf_2a4m1_fe_add(x1, x1, rf_2a4m1_u); rf_2a4m1_fe_add(x1, x1, RF_2A4M1_MONT_ONE);       /* x1 = 10 */
	rf_2a4m1_fe_sub(Z, rf_2a4m1_zero, x1);                                                 /* Z = -10 */

	rf_2a4m1_fe_sqr(rf_2a4m1_u, t1);                                                       /* u = u2 */
	rf_2a4m1_fe_mul(u3, rf_2a4m1_u, t1);                                                   /* u3 = u^3 */
	rf_2a4m1_fe_mul(Zu2, Z, rf_2a4m1_u);                                                   /* Zu2 = Z*u2 */
	rf_2a4m1_fe_sqr(t1, Zu2);                                                     /* t1 = Z^2*u4 */
	rf_2a4m1_fe_add(t1, t1, Zu2);                                                 /* t1 = denom */
	rf_2a4m1_fe_inv(rf_2a4m1_u, t1);                                                       /* u = tv1 = inv0(denom) */

	rf_2a4m1_fe_add(t1, RF_2A4M1_MONT_ONE, rf_2a4m1_u);                                             /* 1 + tv1 */
	rf_2a4m1_fe_mul(x1, RF_2A4M1_MONT_NEG_B_DIV_A, t1);                                    /* (-B/A)*(1 + tv1) */
	rf_2a4m1_fe_cmov(x1, RF_2A4M1_MONT_B_DIV_ZA, rf_2a4m1_fe_is_zero(rf_2a4m1_u));                           /* denom==0 -> B/(Z*A) */

	rf_2a4m1_fe_sqr(rf_2a4m1_u, x1); rf_2a4m1_fe_mul(t1, rf_2a4m1_u, x1);                                    /* t1 = x1^3 */
	rf_2a4m1_fe_mul(rf_2a4m1_u, A, x1);                                                    /* u = A*x1 */
	rf_2a4m1_fe_add(gx1, t1, rf_2a4m1_u); rf_2a4m1_fe_add(gx1, gx1, RF_2A4M1_MONT_B);

	rf_2a4m1_fe_mul(x2, Zu2, x1);

	/* Single-sqrt branchless candidate selection:
	 * s = gx1^((p+1)/4). If s^2 == gx1 then y = s, x = x1; else s^2 == -gx1
	 * so y2 = sqrt(-Z^3) * u^3 * s satisfies y2^2 = Z^3 * u^6 * gx1 = gx2. */
	rf_2a4m1_fe_sqrt(rf_2a4m1_u, gx1);                                                     /* u = s */
	rf_2a4m1_fe_sqr(t1, rf_2a4m1_u);
	uint32_t sq = rf_2a4m1_fe_eq(t1, gx1) ? 1u : 0u;
	rf_2a4m1_fe_mul(t1, RF_2A4M1_MONT_SQRT_NEG_Z3, u3);
	rf_2a4m1_fe_mul(gx1, t1, rf_2a4m1_u);                                                  /* gx1 = y2 */
	rf_2a4m1_fe_cmov(x2, x1, sq);                                                 /* x2 = x */
	rf_2a4m1_fe_cmov(gx1, rf_2a4m1_u, sq);                                                 /* gx1 = y */

	rf_2a4m1_fe_sub(t1, rf_2a4m1_zero, gx1);                                               /* t1 = -y */
	uint32_t neg = ((int)u_lsb != rf_2a4m1_fe_sgn0(gx1)) ? 1u : 0u;
	rf_2a4m1_fe_cmov(gx1, t1, neg);
	rf_2a4m1_fe_from_mont(t1, x2);
	rf_2a4m1_fe_to_be(out, t1);
	rf_2a4m1_fe_from_mont(t1, gx1);
	rf_2a4m1_fe_to_be(out + 32, t1);
	return true;
}

bool rf_2a4m1_p256_point_from_x(const uint8_t x_be[32], uint8_t out[64])
{
	rf_2a4m1_fe x, xm, x3, three_x, t, rhs, y;
	rf_2a4m1_be_to_fe(x, x_be);
	if (rf_2a4m1_u256_cmp(x, RF_2A4M1_P256_P) >= 0)
		return false;
	rf_2a4m1_fe_to_mont(xm, x);
	rf_2a4m1_fe_sqr(x3, xm); rf_2a4m1_fe_mul(x3, x3, xm);                       /* x^3          */
	rf_2a4m1_fe_add(three_x, xm, xm); rf_2a4m1_fe_add(three_x, three_x, xm);    /* 3x           */
	rf_2a4m1_fe_sub(t, x3, three_x);                                   /* x^3 - 3x     */
	rf_2a4m1_fe_add(rhs, t, RF_2A4M1_MONT_B);                                   /* x^3 - 3x + b */
	rf_2a4m1_fe_sqrt(y, rhs);
	rf_2a4m1_fe_sqr(t, y);
	if (!rf_2a4m1_fe_eq(t, rhs))
		return false;
	if (rf_2a4m1_fe_sgn0(y) != 0) {                                    /* select the even root */
		rf_2a4m1_fe rf_2a4m1_zero, ny;
		rf_2a4m1_fe_zero(rf_2a4m1_zero);
		rf_2a4m1_fe_sub(ny, rf_2a4m1_zero, y);
		rf_2a4m1_fe_set(y, ny);
	}
	rf_2a4m1_fe xn, yn;
	rf_2a4m1_fe_from_mont(xn, xm);
	rf_2a4m1_fe_from_mont(yn, y);
	rf_2a4m1_fe_to_be(out, xn);
	rf_2a4m1_fe_to_be(out + 32, yn);
	return true;
}

static void rf_2a4m1_fe_reduce_once(rf_2a4m1_fe r, const rf_2a4m1_fe a)
{
	rf_2a4m1_fe_cond_sub_mod(r, a, 0, RF_2A4M1_P256_P);
}

bool rf_2a4m1_p256_reduce_mod_p(const uint8_t *in, size_t in_len, uint8_t out[32])
{
	if (in_len == 0 || in_len > 48)
		return false;
	uint8_t pad[32];
	rf_2a4m1_fe lo, red;
	if (in_len <= 32) {
		memset(pad, 0, 32);
		memcpy(pad + (32 - in_len), in, in_len);   /* right-align big-endian */
		rf_2a4m1_be_to_fe(lo, pad);
		rf_2a4m1_fe_reduce_once(red, lo);
		rf_2a4m1_fe_to_be(out, red);
		return true;
	}
	size_t hlen = in_len - 32;                     /* 1..16: hi part < 2^128 < p */
	uint8_t hpad[32];
	rf_2a4m1_fe hi, hiR, res;
	memset(hpad, 0, 32);
	memcpy(hpad + (32 - hlen), in, hlen);
	memcpy(pad, in + hlen, 32);
	rf_2a4m1_be_to_fe(hi, hpad);
	rf_2a4m1_be_to_fe(lo, pad);
	rf_2a4m1_fe_reduce_once(red, lo);
	rf_2a4m1_fe_to_mont(hiR, hi);                            /* hi * 2^256 mod p */
	rf_2a4m1_fe_add(res, hiR, red);
	rf_2a4m1_fe_to_be(out, res);
	return true;
}

static inline uint64_t rf_2a4m1_gcmp_be64(const uint8_t p[8])
{
	return ((uint64_t)p[0] << 56) | ((uint64_t)p[1] << 48) |
	       ((uint64_t)p[2] << 40) | ((uint64_t)p[3] << 32) |
	       ((uint64_t)p[4] << 24) | ((uint64_t)p[5] << 16) |
	       ((uint64_t)p[6] << 8)  |  (uint64_t)p[7];
}

static inline void rf_2a4m1_gcmp_put_be64(uint8_t p[8], uint64_t v)
{
	p[0] = (uint8_t)(v >> 56); p[1] = (uint8_t)(v >> 48);
	p[2] = (uint8_t)(v >> 40); p[3] = (uint8_t)(v >> 32);
	p[4] = (uint8_t)(v >> 24); p[5] = (uint8_t)(v >> 16);
	p[6] = (uint8_t)(v >> 8);  p[7] = (uint8_t)v;
}

static inline uint64_t rf_2a4m1_gcmp_rev64(uint64_t x)
{
	x = ((x & 0x5555555555555555ULL) << 1) | ((x >> 1) & 0x5555555555555555ULL);
	x = ((x & 0x3333333333333333ULL) << 2) | ((x >> 2) & 0x3333333333333333ULL);
	x = ((x & 0x0f0f0f0f0f0f0f0fULL) << 4) | ((x >> 4) & 0x0f0f0f0f0f0f0f0fULL);
	x = ((x & 0x00ff00ff00ff00ffULL) << 8) | ((x >> 8) & 0x00ff00ff00ff00ffULL);
	x = ((x & 0x0000ffff0000ffffULL) << 16) | ((x >> 16) & 0x0000ffff0000ffffULL);
	return (x << 32) | (x >> 32);
}

static inline void rf_2a4m1_ghash_lanes_init(struct rf_2a4m1_ghash_lanes *l, uint64_t b)
{
	const uint64_t m0 = 0x1084210842108421ULL;
	l->b0 = b & m0;
	l->b1 = b & (m0 << 1);
	l->b2 = b & (m0 << 2);
	l->b3 = b & (m0 << 3);
	l->b4 = b & (m0 << 4);
}

static inline void rf_2a4m1_ghash_key_init(struct rf_2a4m1_ghash_key *hk, uint64_t h0, uint64_t h1)
{
	hk->h0 = h0;
	hk->h1 = h1;
#ifdef __SIZEOF_INT128__
	rf_2a4m1_ghash_lanes_init(&hk->l0, h0);
	rf_2a4m1_ghash_lanes_init(&hk->l1, h1);
	rf_2a4m1_ghash_lanes_init(&hk->l01, h0 ^ h1);
#endif
}

static inline void rf_2a4m1_gcmp_clmul64_key(uint64_t a, uint64_t b,
				    const struct rf_2a4m1_ghash_lanes *bl,
				    uint64_t *r_lo, uint64_t *r_hi)
{
#ifdef __SIZEOF_INT128__
	const uint64_t m0 = 0x1084210842108421ULL;
	const __uint128_t M0 = ((__uint128_t)0x2108421084210842ULL << 64) | m0;
	const __uint128_t M1 = M0 << 1;
	const __uint128_t M2 = M0 << 2;
	const __uint128_t M3 = M0 << 3;
	const __uint128_t M4 = M0 << 4;
	__uint128_t a0 = a & m0, a1 = a & (m0 << 1), a2 = a & (m0 << 2),
		    a3 = a & (m0 << 3), a4 = a & (m0 << 4);
	__uint128_t b0 = bl->b0, b1 = bl->b1, b2 = bl->b2, b3 = bl->b3, b4 = bl->b4;
	__uint128_t z0 = ((a0 * b0) ^ (a1 * b4) ^ (a2 * b3) ^ (a3 * b2) ^ (a4 * b1)) & M0;
	__uint128_t z1 = ((a0 * b1) ^ (a1 * b0) ^ (a2 * b4) ^ (a3 * b3) ^ (a4 * b2)) & M1;
	__uint128_t z2 = ((a0 * b2) ^ (a1 * b1) ^ (a2 * b0) ^ (a3 * b4) ^ (a4 * b3)) & M2;
	__uint128_t z3 = ((a0 * b3) ^ (a1 * b2) ^ (a2 * b1) ^ (a3 * b0) ^ (a4 * b4)) & M3;
	__uint128_t z4 = ((a0 * b4) ^ (a1 * b3) ^ (a2 * b2) ^ (a3 * b1) ^ (a4 * b0)) & M4;
	__uint128_t z = z0 | z1 | z2 | z3 | z4;

	(void)b;
	*r_lo = (uint64_t)z;
	*r_hi = (uint64_t)(z >> 64);
#else
	uint32_t a0 = (uint32_t)a, a1 = (uint32_t)(a >> 32);
	uint32_t b0 = (uint32_t)b, b1 = (uint32_t)(b >> 32);
	uint32_t xs[3] = { a0, a1, a0 ^ a1 };
	uint32_t ys[3] = { b0, b1, b0 ^ b1 };
	uint64_t pr[3] = {0};

	(void)bl;
	for (int k = 0; k < 3; k++) {
		uint64_t x0 = xs[k] & 0x11111111u;
		uint64_t x1 = xs[k] & 0x22222222u;
		uint64_t x2 = xs[k] & 0x44444444u;
		uint64_t x3 = xs[k] & 0x88888888u;
		uint64_t y0 = ys[k] & 0x11111111u;
		uint64_t y1 = ys[k] & 0x22222222u;
		uint64_t y2 = ys[k] & 0x44444444u;
		uint64_t y3 = ys[k] & 0x88888888u;
		uint64_t z0 = ((x0 * y0) ^ (x1 * y3) ^ (x2 * y2) ^ (x3 * y1)) & 0x1111111111111111ULL;
		uint64_t z1 = ((x0 * y1) ^ (x1 * y0) ^ (x2 * y3) ^ (x3 * y2)) & 0x2222222222222222ULL;
		uint64_t z2 = ((x0 * y2) ^ (x1 * y1) ^ (x2 * y0) ^ (x3 * y3)) & 0x4444444444444444ULL;
		uint64_t z3 = ((x0 * y3) ^ (x1 * y2) ^ (x2 * y1) ^ (x3 * y0)) & 0x8888888888888888ULL;
		pr[k] = z0 | z1 | z2 | z3;
	}
	uint64_t mid = pr[2] ^ pr[0] ^ pr[1];
	*r_lo = pr[0] ^ (mid << 32);
	*r_hi = pr[1] ^ (mid >> 32);
#endif
}

static void rf_2a4m1_ghash_mul(uint64_t *y0, uint64_t *y1, const struct rf_2a4m1_ghash_key *hk)
{
	uint64_t x0 = *y0, x1 = *y1;
	uint64_t lo0, lo1, hi0, hi1, m0, m1;
	uint64_t c0, c1, c2, c3;

#ifdef __SIZEOF_INT128__
	rf_2a4m1_gcmp_clmul64_key(x0, hk->h0, &hk->l0, &lo0, &lo1);
	rf_2a4m1_gcmp_clmul64_key(x1, hk->h1, &hk->l1, &hi0, &hi1);
	rf_2a4m1_gcmp_clmul64_key(x0 ^ x1, hk->h0 ^ hk->h1, &hk->l01, &m0, &m1);
#else
	rf_2a4m1_gcmp_clmul64_key(x0, hk->h0, NULL, &lo0, &lo1);
	rf_2a4m1_gcmp_clmul64_key(x1, hk->h1, NULL, &hi0, &hi1);
	rf_2a4m1_gcmp_clmul64_key(x0 ^ x1, hk->h0 ^ hk->h1, NULL, &m0, &m1);
#endif
	m0 ^= lo0 ^ hi0;
	m1 ^= lo1 ^ hi1;
	c0 = lo0;
	c1 = lo1 ^ m0;
	c2 = hi0 ^ m1;
	c3 = hi1;

	/* Reduce (c3, c2) modulo x^128 + x^7 + x^2 + x + 1. */
	c2 ^= (c3 >> 63) ^ (c3 >> 62) ^ (c3 >> 57);
	c1 ^= c3 ^ (c3 << 1) ^ (c3 << 2) ^ (c3 << 7);
	c1 ^= (c2 >> 63) ^ (c2 >> 62) ^ (c2 >> 57);
	c0 ^= c2 ^ (c2 << 1) ^ (c2 << 2) ^ (c2 << 7);

	*y0 = c0;
	*y1 = c1;
}

static void rf_2a4m1_ghash_blocks(uint64_t *y0, uint64_t *y1, const struct rf_2a4m1_ghash_key *hk,
                         const uint8_t *data, size_t len)
{
	size_t full = len / 16;

	for (size_t b = 0; b < full; b++) {
		const uint8_t *p = data + b * 16;
		*y0 ^= rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(p));
		*y1 ^= rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(p + 8));
		rf_2a4m1_ghash_mul(y0, y1, hk);
	}
	size_t rem = len - full * 16;
	if (rem) {
		uint8_t pad[16];
		memset(pad, 0, 16);
		memcpy(pad, data + full * 16, rem);
		*y0 ^= rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(pad));
		*y1 ^= rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(pad + 8));
		rf_2a4m1_ghash_mul(y0, y1, hk);
		rf_2a4m1_crypto_wipe(pad, sizeof pad);
	}
}

static void rf_2a4m1_gcm_ghash(const uint8_t h[16],
                      const uint8_t *aad, size_t aad_len,
                      const uint8_t *ct, size_t ct_len, uint8_t out[16])
{
	struct rf_2a4m1_ghash_key hk;
	uint64_t y0 = 0, y1 = 0;

	rf_2a4m1_ghash_key_init(&hk, rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(h)),
	               rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(h + 8)));
	rf_2a4m1_ghash_blocks(&y0, &y1, &hk, aad, aad_len);
	rf_2a4m1_ghash_blocks(&y0, &y1, &hk, ct, ct_len);

	y0 ^= rf_2a4m1_gcmp_rev64((uint64_t)aad_len * 8);
	y1 ^= rf_2a4m1_gcmp_rev64((uint64_t)ct_len * 8);
	rf_2a4m1_ghash_mul(&y0, &y1, &hk);
	rf_2a4m1_gcmp_put_be64(out, rf_2a4m1_gcmp_rev64(y0));
	rf_2a4m1_gcmp_put_be64(out + 8, rf_2a4m1_gcmp_rev64(y1));
	rf_2a4m1_crypto_wipe(&hk, sizeof hk);
}

static void rf_2a4m1_inc32(uint8_t ctr[16])
{
	for (int i = 15; i >= 12; i--)
		if (++ctr[i])
			break;
}

static void rf_2a4m1_gcm_cipher_init(struct rf_2a4m1_gcm_cipher *bc, const uint8_t *rf_2a4m1_key, size_t key_len)
{
	if (key_len == 32) { bc->nr = 14; rf_2a4m1_aes256_init(&bc->rf_2a4m1_u.c256, rf_2a4m1_key); }
	else               { bc->nr = 10; rf_2a4m1_aes128_init(&bc->rf_2a4m1_u.c128, rf_2a4m1_key); }
}

static void rf_2a4m1_gcm_cipher_enc(const struct rf_2a4m1_gcm_cipher *bc,
                           const uint8_t in[16], uint8_t out[16])
{
	if (bc->nr == 14) rf_2a4m1_aes256_encrypt_block(&bc->rf_2a4m1_u.c256, in, out);
	else              rf_2a4m1_aes128_encrypt_block(&bc->rf_2a4m1_u.c128, in, out);
}

static void rf_2a4m1_gcm_cipher_enc4(const struct rf_2a4m1_gcm_cipher *bc,
                            const uint8_t in[64], uint8_t out[64])
{
	if (bc->nr == 14) rf_2a4m1_aes256_encrypt_4blocks(&bc->rf_2a4m1_u.c256, in, out);
	else              rf_2a4m1_aes128_encrypt_4blocks(&bc->rf_2a4m1_u.c128, in, out);
}

static void rf_2a4m1_gcm_gctr(const struct rf_2a4m1_gcm_cipher *bc, const uint8_t icb[16],
                     const uint8_t *in, uint8_t *out, size_t len)
{
	uint8_t ctr[16], ctr4[64], ks4[64];
	size_t off = 0;

	memcpy(ctr, icb, 16);
	while (off + 64 <= len) {
		for (int k = 0; k < 4; k++) {
			memcpy(ctr4 + 16 * k, ctr, 16);
			rf_2a4m1_inc32(ctr);
		}
		rf_2a4m1_gcm_cipher_enc4(bc, ctr4, ks4);
		for (size_t j = 0; j < 64; j++)
			out[off + j] = (uint8_t)(in[off + j] ^ ks4[j]);
		off += 64;
	}
	size_t rem = len - off;
	if (rem > 16) {
		size_t nblks = (rem + 15) / 16;
		memset(ctr4, 0, sizeof ctr4);
		for (size_t k = 0; k < nblks; k++) {
			memcpy(ctr4 + 16 * k, ctr, 16);
			rf_2a4m1_inc32(ctr);
		}
		rf_2a4m1_gcm_cipher_enc4(bc, ctr4, ks4);
		for (size_t j = 0; j < rem; j++)
			out[off + j] = (uint8_t)(in[off + j] ^ ks4[j]);
	} else if (rem > 0) {
		rf_2a4m1_gcm_cipher_enc(bc, ctr, ks4);
		for (size_t j = 0; j < rem; j++)
			out[off + j] = (uint8_t)(in[off + j] ^ ks4[j]);
	}
	rf_2a4m1_crypto_wipe(ks4, sizeof ks4);
}

static void rf_2a4m1_gcm_j0(const uint8_t iv[12], uint8_t j0[16])
{
	memcpy(j0, iv, 12);
	j0[12] = 0; j0[13] = 0; j0[14] = 0; j0[15] = 1;
}

static void rf_2a4m1_gcm_encrypt_core(const struct rf_2a4m1_gcm_cipher *bc, const uint8_t iv[12],
                             const uint8_t *aad, size_t aad_len,
                             const uint8_t *pt, size_t pt_len,
                             uint8_t *ct, uint8_t tag[16])
{
	uint8_t in4[64], out4[64], icb[16], s[16];
	size_t head = pt_len < 32 ? pt_len : 32;

	memset(in4, 0, 16);
	rf_2a4m1_gcm_j0(iv, in4 + 16);
	memcpy(in4 + 32, in4 + 16, 16);
	rf_2a4m1_inc32(in4 + 32);
	memcpy(in4 + 48, in4 + 32, 16);
	rf_2a4m1_inc32(in4 + 48);
	rf_2a4m1_gcm_cipher_enc4(bc, in4, out4);            /* H, E_K(J0), ks1, ks2 */

	for (size_t j = 0; j < head; j++)
		ct[j] = (uint8_t)(pt[j] ^ out4[32 + j]);
	if (pt_len > 32) {
		memcpy(icb, in4 + 48, 16);
		rf_2a4m1_inc32(icb);
		rf_2a4m1_gcm_gctr(bc, icb, pt + 32, ct + 32, pt_len - 32);
	}

	rf_2a4m1_gcm_ghash(out4, aad, aad_len, ct, pt_len, s);
	for (int i = 0; i < 16; i++)
		tag[i] = (uint8_t)(s[i] ^ out4[16 + i]); /* T = S ⊕ E_K(J0) */

	rf_2a4m1_crypto_wipe(out4, sizeof out4);
	rf_2a4m1_crypto_wipe(s, sizeof s);
}

static int rf_2a4m1_gcm_decrypt_core(const struct rf_2a4m1_gcm_cipher *bc, const uint8_t iv[12],
                            const uint8_t *aad, size_t aad_len,
                            const uint8_t *ct, size_t ct_len,
                            const uint8_t tag[16], uint8_t *pt)
{
	uint8_t in4[64], out4[64], icb[16], s[16], t[16];

	memset(in4, 0, 16);
	rf_2a4m1_gcm_j0(iv, in4 + 16);
	memcpy(in4 + 32, in4 + 16, 16);
	rf_2a4m1_inc32(in4 + 32);
	memcpy(in4 + 48, in4 + 32, 16);
	rf_2a4m1_inc32(in4 + 48);
	rf_2a4m1_gcm_cipher_enc4(bc, in4, out4);            /* H, E_K(J0), ks1, ks2 */

	rf_2a4m1_gcm_ghash(out4, aad, aad_len, ct, ct_len, s);
	for (int i = 0; i < 16; i++)
		t[i] = (uint8_t)(s[i] ^ out4[16 + i]);

	bool ok = rf_2a4m1_crypto_ct_eq(t, tag, 16);
	if (ok) {                                  /* release plaintext ONLY on a good tag */
		size_t head = ct_len < 32 ? ct_len : 32;
		for (size_t j = 0; j < head; j++)
			pt[j] = (uint8_t)(ct[j] ^ out4[32 + j]);
		if (ct_len > 32) {
			memcpy(icb, in4 + 48, 16);
			rf_2a4m1_inc32(icb);
			rf_2a4m1_gcm_gctr(bc, icb, ct + 32, pt + 32, ct_len - 32);
		}
	}

	rf_2a4m1_crypto_wipe(out4, sizeof out4);
	rf_2a4m1_crypto_wipe(s, sizeof s);
	rf_2a4m1_crypto_wipe(t, sizeof t);
	return ok ? 0 : -1;
}

void rf_2a4m1_gcm_encrypt(const uint8_t rf_2a4m1_key[16], const uint8_t iv[12],
                 const uint8_t *aad, size_t aad_len,
                 const uint8_t *pt, size_t pt_len,
                 uint8_t *ct, uint8_t tag[16])
{
	struct rf_2a4m1_gcm_cipher bc;
	rf_2a4m1_gcm_cipher_init(&bc, rf_2a4m1_key, 16);
	rf_2a4m1_gcm_encrypt_core(&bc, iv, aad, aad_len, pt, pt_len, ct, tag);
	rf_2a4m1_crypto_wipe(&bc, sizeof bc);
}

int rf_2a4m1_gcm_decrypt(const uint8_t rf_2a4m1_key[16], const uint8_t iv[12],
                const uint8_t *aad, size_t aad_len,
                const uint8_t *ct, size_t ct_len,
                const uint8_t tag[16], uint8_t *pt)
{
	struct rf_2a4m1_gcm_cipher bc;
	rf_2a4m1_gcm_cipher_init(&bc, rf_2a4m1_key, 16);
	int r = rf_2a4m1_gcm_decrypt_core(&bc, iv, aad, aad_len, ct, ct_len, tag, pt);
	rf_2a4m1_crypto_wipe(&bc, sizeof bc);
	return r;
}

void rf_2a4m1_gcm256_encrypt(const uint8_t rf_2a4m1_key[32], const uint8_t iv[12],
                    const uint8_t *aad, size_t aad_len,
                    const uint8_t *pt, size_t pt_len,
                    uint8_t *ct, uint8_t tag[16])
{
	struct rf_2a4m1_gcm_cipher bc;
	rf_2a4m1_gcm_cipher_init(&bc, rf_2a4m1_key, 32);
	rf_2a4m1_gcm_encrypt_core(&bc, iv, aad, aad_len, pt, pt_len, ct, tag);
	rf_2a4m1_crypto_wipe(&bc, sizeof bc);
}

int rf_2a4m1_gcm256_decrypt(const uint8_t rf_2a4m1_key[32], const uint8_t iv[12],
                   const uint8_t *aad, size_t aad_len,
                   const uint8_t *ct, size_t ct_len,
                   const uint8_t tag[16], uint8_t *pt)
{
	struct rf_2a4m1_gcm_cipher bc;
	rf_2a4m1_gcm_cipher_init(&bc, rf_2a4m1_key, 32);
	int r = rf_2a4m1_gcm_decrypt_core(&bc, iv, aad, aad_len, ct, ct_len, tag, pt);
	rf_2a4m1_crypto_wipe(&bc, sizeof bc);
	return r;
}

void rf_2a4m1_gcm_gmac_vec(const uint8_t *rf_2a4m1_key, size_t key_len, const uint8_t iv[12],
                  const uint8_t *const seg[], const size_t seg_len[], size_t nseg,
                  uint8_t tag[16])
{
	struct rf_2a4m1_gcm_cipher bc;
	struct rf_2a4m1_ghash_key hk;
	uint8_t in4[64], out4[64], buf[16], y[16];
	uint64_t y0 = 0, y1 = 0;
	size_t fill = 0;
	uint64_t bits = 0;

	rf_2a4m1_gcm_cipher_init(&bc, rf_2a4m1_key, key_len);
	memset(in4, 0, sizeof in4);
	rf_2a4m1_gcm_j0(iv, in4 + 16);
	rf_2a4m1_gcm_cipher_enc4(&bc, in4, out4);           /* out4[0..15]=H, out4[16..31]=E_K(J0) */
	rf_2a4m1_ghash_key_init(&hk, rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(out4)),
	               rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(out4 + 8)));

	/* GHASH over the pieces as one string; only its end is padded with zeros. */
	memset(buf, 0, 16);
	for (size_t s = 0; s < nseg; s++) {
		bits += (uint64_t)seg_len[s] * 8;
		for (size_t i = 0; i < seg_len[s]; i++) {
			buf[fill++] = seg[s][i];
			if (fill == 16) {
				y0 ^= rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(buf));
				y1 ^= rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(buf + 8));
				rf_2a4m1_ghash_mul(&y0, &y1, &hk);
				memset(buf, 0, 16);
				fill = 0;
			}
		}
	}
	if (fill) {
		y0 ^= rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(buf));
		y1 ^= rf_2a4m1_gcmp_rev64(rf_2a4m1_gcmp_be64(buf + 8));
		rf_2a4m1_ghash_mul(&y0, &y1, &hk);
	}
	y0 ^= rf_2a4m1_gcmp_rev64(bits);                    /* [len(AAD)]_64 ‖ [0]_64 */
	rf_2a4m1_ghash_mul(&y0, &y1, &hk);
	rf_2a4m1_gcmp_put_be64(y, rf_2a4m1_gcmp_rev64(y0));
	rf_2a4m1_gcmp_put_be64(y + 8, rf_2a4m1_gcmp_rev64(y1));

	for (int i = 0; i < 16; i++)
		tag[i] = (uint8_t)(y[i] ^ out4[16 + i]);

	rf_2a4m1_crypto_wipe(&bc, sizeof bc);
	rf_2a4m1_crypto_wipe(&hk, sizeof hk);
	rf_2a4m1_crypto_wipe(buf, sizeof buf);
	rf_2a4m1_crypto_wipe(out4, sizeof out4);
	rf_2a4m1_crypto_wipe(y, sizeof y);
}

static inline bool rf_2a4m1_fc_is_qos_data(const uint8_t *hdr)
{
	return ((hdr[0] & 0x0c) == 0x08) && (hdr[0] & 0x80);   /* data type + QoS subtype bit */
}

static inline bool rf_2a4m1_fc_has_a4(const uint8_t *hdr)
{
	return (hdr[1] & 0x03) == 0x03;                        /* ToDS && FromDS */
}

static size_t rf_2a4m1_gcmp_build_aad_nonce(const uint8_t *hdr, size_t hdr_len, uint64_t pn,
                                   uint8_t aad[RF_2A4M1_GCMP_AAD_MAX], uint8_t nonce[12])
{
	const bool qos = rf_2a4m1_fc_is_qos_data(hdr);
	const bool a4  = rf_2a4m1_fc_has_a4(hdr);
	const bool mgmt = (hdr[0] & 0x0c) == 0x00;             /* FC type == Management (individual robust mgmt under PMF) */

	/* GCMP nonce = A2(6) ‖ PN(6), 12 octets — NO Nonce-Flags octet (unlike CCMP's 13-byte
	 * flags‖A2‖PN), so there is no Management bit to set here; the mgmt distinction affects
	 * only the AAD FC[0] masking below (§12.5.5.3.3, which mirrors CCMP's §12.5.3.3.3). */
	memcpy(&nonce[0], hdr + 10, 6);                        /* A2 */
	nonce[6]  = (uint8_t)(pn >> 40);
	nonce[7]  = (uint8_t)(pn >> 32);
	nonce[8]  = (uint8_t)(pn >> 24);
	nonce[9]  = (uint8_t)(pn >> 16);
	nonce[10] = (uint8_t)(pn >> 8);
	nonce[11] = (uint8_t)(pn);

	size_t o = 0;
	aad[o++] = mgmt ? hdr[0] : (uint8_t)(hdr[0] & 0x8f);   /* §12.5.5.3.3 FC[0]: subtype bits 4-6 masked for DATA only, KEPT for mgmt (PMF interop) */
	/* FC[1]: mask Retry/PwrMgt/MoreData -- AND Order for QoS data, exactly as ccmp.c
	 * now does and for the same reason (§12.5.5.3.3 mirrors §12.5.3.3.3; the kernel
	 * masks it once, in net/mac80211/wpa.c, and both our ciphers must agree with it).
	 * WPA3 data runs through this file, so leaving the bit in here would have left the
	 * product's second data cipher wrong after CCMP was fixed -- same expression,
	 * same one-bit consequence. */
	{
		uint8_t fc1 = (uint8_t)(hdr[1] & 0xc7);
		if (qos)
			fc1 &= (uint8_t)~0x80;
		aad[o++] = fc1;
	}
	memcpy(&aad[o], hdr + 4, 6);  o += 6;                  /* A1 */
	memcpy(&aad[o], hdr + 10, 6); o += 6;                  /* A2 */
	memcpy(&aad[o], hdr + 16, 6); o += 6;                  /* A3 */
	aad[o++] = (uint8_t)(hdr[22] & 0x0f);                  /* SC: keep frag, mask seq */
	aad[o++] = 0x00;
	if (a4) { memcpy(&aad[o], hdr + 24, 6); o += 6; }      /* A4 (ToDS&&FromDS) */
	if (qos) {
		const uint8_t *qc = hdr + (a4 ? 30 : 24);
		aad[o++] = (uint8_t)(qc[0] & 0x0f);               /* QoS: TID only */
		aad[o++] = 0x00;
	}
	(void)hdr_len;
	if (o > RF_2A4M1_GCMP_AAD_MAX)
		return 0;                     /* unreachable while the static assert above holds */
	return o;
}

static size_t rf_2a4m1_gcmp_encap(uint8_t *out, size_t out_cap,
                         const uint8_t *hdr, size_t hdr_len,
                         const uint8_t *payload, size_t payload_len,
                         const uint8_t *tk, size_t tk_len, uint8_t key_id, uint64_t pn)
{
	size_t total = hdr_len + GCMP_HDR_LEN + payload_len + GCMP_MIC_LEN;
	if (total > out_cap || hdr_len < 24)
		return 0;

	memcpy(out, hdr, hdr_len);
	out[1] |= 0x40;                                        /* force Protected bit */

	/* GCMP header (8 octets): PN0 PN1 rsvd (ExtIV|KeyID) PN2 PN3 PN4 PN5. */
	uint8_t *gh = out + hdr_len;
	gh[0] = (uint8_t)(pn);
	gh[1] = (uint8_t)(pn >> 8);
	gh[2] = 0x00;
	gh[3] = (uint8_t)(0x20 | ((key_id & 0x3) << 6));       /* ExtIV=1 */
	gh[4] = (uint8_t)(pn >> 16);
	gh[5] = (uint8_t)(pn >> 24);
	gh[6] = (uint8_t)(pn >> 32);
	gh[7] = (uint8_t)(pn >> 40);

	uint8_t aad[RF_2A4M1_GCMP_AAD_MAX], nonce[12];
	size_t aad_len = rf_2a4m1_gcmp_build_aad_nonce(out, hdr_len, pn, aad, nonce);
	if (aad_len == 0)
		return 0;                     /* fail-closed: never emit a frame over a refused AAD */

	uint8_t *body = out + hdr_len + GCMP_HDR_LEN;
	uint8_t tag[16];
	if (tk_len == GCMP256_TK_LEN)
		rf_2a4m1_gcm256_encrypt(tk, nonce, aad, aad_len, payload, payload_len, body, tag);
	else
		rf_2a4m1_gcm_encrypt(tk, nonce, aad, aad_len, payload, payload_len, body, tag);
	memcpy(body + payload_len, tag, GCMP_MIC_LEN);

	rf_2a4m1_crypto_wipe(aad, sizeof aad);
	rf_2a4m1_crypto_wipe(nonce, sizeof nonce);
	rf_2a4m1_crypto_wipe(tag, sizeof tag);
	return total;
}

static int rf_2a4m1_gcmp_decap(const uint8_t *in, size_t in_len, size_t hdr_len,
                      const uint8_t *tk, size_t tk_len, uint8_t *out, size_t out_cap,
                      uint64_t *pn_out, struct rf_2a4m1_gcmp_replay *rp)
{
	if (hdr_len < 24 || in_len < hdr_len + GCMP_HDR_LEN + GCMP_MIC_LEN)
		return RF_2A4M1_GCMP_E_FORMAT;
	const uint8_t *gh = in + hdr_len;
	if (!(gh[3] & 0x20))                                   /* ExtIV must be set for GCMP */
		return RF_2A4M1_GCMP_E_FORMAT;

	uint64_t pn = (uint64_t)gh[0] | ((uint64_t)gh[1] << 8) |
	              ((uint64_t)gh[4] << 16) | ((uint64_t)gh[5] << 24) |
	              ((uint64_t)gh[6] << 32) | ((uint64_t)gh[7] << 40);
	if (pn_out)
		*pn_out = pn;

	size_t body_len = in_len - hdr_len - GCMP_HDR_LEN - GCMP_MIC_LEN;
	if (body_len > out_cap)
		return RF_2A4M1_GCMP_E_FORMAT;

	uint8_t aad[RF_2A4M1_GCMP_AAD_MAX], nonce[12];
	size_t aad_len = rf_2a4m1_gcmp_build_aad_nonce(in, hdr_len, pn, aad, nonce);
	if (aad_len == 0)
		return RF_2A4M1_GCMP_E_FORMAT;         /* refused AAD: never verify against a short one */
	const uint8_t *ct     = in + hdr_len + GCMP_HDR_LEN;
	const uint8_t *rx_tag = ct + body_len;

	int r = (tk_len == GCMP256_TK_LEN)
	        ? rf_2a4m1_gcm256_decrypt(tk, nonce, aad, aad_len, ct, body_len, rx_tag, out)
	        : rf_2a4m1_gcm_decrypt(tk, nonce, aad, aad_len, ct, body_len, rx_tag, out);
	rf_2a4m1_crypto_wipe(aad, sizeof aad);
	rf_2a4m1_crypto_wipe(nonce, sizeof nonce);
	if (r != 0) {
		rf_2a4m1_crypto_wipe(out, body_len);
		return RF_2A4M1_GCMP_E_MIC;
	}
	/* MIC-BEFORE-REPLAY. This check used to sit above, before the AES-GCM verify, as a cost
	 * optimisation -- which inverted the invariant every sibling path documents and enforces
	 * (ccmp_decrypt_rx, bip_mmie_verify, and gcmp_decrypt_rx itself, which passes rp = NULL
	 * here precisely to defer replay until after the MIC). The result was two public RX entry
	 * points in ONE file with different security orderings, and an off-path attacker who could
	 * distinguish GCMP_E_REPLAY from GCMP_E_MIC on an unauthenticated frame -- a probe of the
	 * current PN window. No state was corrupted (the counter only advances on accept), but the
	 * oracle was free. */
	if (rp && rp->valid && pn <= rp->last_pn) {
		rf_2a4m1_crypto_wipe(out, body_len);
		return RF_2A4M1_GCMP_E_REPLAY;
	}
	if (rp) {                                              /* advance the window on accept */
		rp->last_pn = pn;
		rp->valid = true;
	}
	return (int)body_len;
}

size_t rf_2a4m1_gcmp_encrypt_mpdu(uint8_t *out, size_t out_cap,
                         const uint8_t *hdr, size_t hdr_len,
                         const uint8_t *payload, size_t payload_len,
                         const uint8_t tk[16], uint8_t key_id, uint64_t pn)
{
	return rf_2a4m1_gcmp_encap(out, out_cap, hdr, hdr_len, payload, payload_len,
	                  tk, GCMP128_TK_LEN, key_id, pn);
}

size_t rf_2a4m1_gcmp256_encrypt_mpdu(uint8_t *out, size_t out_cap,
                            const uint8_t *hdr, size_t hdr_len,
                            const uint8_t *payload, size_t payload_len,
                            const uint8_t tk[32], uint8_t key_id, uint64_t pn)
{
	return rf_2a4m1_gcmp_encap(out, out_cap, hdr, hdr_len, payload, payload_len,
	                  tk, GCMP256_TK_LEN, key_id, pn);
}

static int rf_2a4m1_gcmp_decap_rx(const uint8_t *in, size_t in_len, size_t hdr_len,
                         const uint8_t *tk, size_t tk_len, uint8_t *out, size_t out_cap,
                         uint64_t *pn_out, struct rf_2a4m1_pn_replay *rp)
{
	uint64_t pn = 0;
	int r = rf_2a4m1_gcmp_decap(in, in_len, hdr_len, tk, tk_len, out, out_cap, &pn, NULL);
	if (pn_out)
		*pn_out = pn;
	if (r < 0)
		return r;                          /* GCMP_E_FORMAT / GCMP_E_MIC (crypto first) */
	if (rp) {
		unsigned tid = rf_2a4m1_pn_replay_tid(in);
		if (!rf_2a4m1_pn_replay_ok(rp, tid, pn)) {
			rf_2a4m1_crypto_wipe(out, (size_t)r);
			return RF_2A4M1_GCMP_E_REPLAY;
		}
		rf_2a4m1_pn_replay_commit(rp, tid, pn);
	}
	return r;
}

int rf_2a4m1_gcmp_decrypt_rx(const uint8_t *in, size_t in_len, size_t hdr_len,
                    const uint8_t tk[16], uint8_t *out, size_t out_cap,
                    uint64_t *pn_out, struct rf_2a4m1_pn_replay *rp)
{
	return rf_2a4m1_gcmp_decap_rx(in, in_len, hdr_len, tk, GCMP128_TK_LEN, out, out_cap, pn_out, rp);
}

int rf_2a4m1_gcmp256_decrypt_rx(const uint8_t *in, size_t in_len, size_t hdr_len,
                       const uint8_t tk[32], uint8_t *out, size_t out_cap,
                       uint64_t *pn_out, struct rf_2a4m1_pn_replay *rp)
{
	return rf_2a4m1_gcmp_decap_rx(in, in_len, hdr_len, tk, GCMP256_TK_LEN, out, out_cap, pn_out, rp);
}

bool rf_2a4m1_owe_derive(const uint8_t priv[RF_2A4M1_P256_SCALAR_LEN],
                const uint8_t own_pub[RF_2A4M1_P256_POINT_LEN], const uint8_t peer_pub[RF_2A4M1_P256_POINT_LEN],
                bool own_is_client, uint8_t pmk[RF_2A4M1_SHA256_DIGEST_LEN], uint8_t pmkid[16])
{
	uint8_t z[RF_2A4M1_P256_COORD_LEN];
	if (!rf_2a4m1_p256_ecdh(priv, peer_pub, z))
		return false;

	/* C = client(STA) public key, A = AP public key, in that order. On the wire (RFC
	 * 8110 / hostapd's crypto_ecdh_get_pubkey(ecdh,0)) an ECC OWE public value is the
	 * 32-byte X-COORDINATE only — so the salt and the PMKID hash key on C.x and A.x,
	 * the leading P256_COORD_LEN octets of each uncompressed X||Y point here. Keying on
	 * X alone is exact: the peer reconstructs ±point from X, and both the ECDH shared
	 * secret and these X-only inputs are invariant under the Y sign. */
	const uint8_t *C = own_is_client ? own_pub : peer_pub;
	const uint8_t *A = own_is_client ? peer_pub : own_pub;

	/* salt = C.x | A.x | group(19, little-endian 2 octets) — verified byte-exact against stock
	 * wpa_supplicant's PRK (offline HMAC over its captured z: HMAC(key=C.x|A.x|group_LE, msg=z)). */
	uint8_t salt[2 * RF_2A4M1_P256_COORD_LEN + 2];
	memcpy(salt, C, RF_2A4M1_P256_COORD_LEN);
	memcpy(salt + RF_2A4M1_P256_COORD_LEN, A, RF_2A4M1_P256_COORD_LEN);
	salt[2 * RF_2A4M1_P256_COORD_LEN]     = 19;    /* group 19, LE16 */
	salt[2 * RF_2A4M1_P256_COORD_LEN + 1] = 0;

	uint8_t prk[RF_2A4M1_SHA256_DIGEST_LEN];
	rf_2a4m1_hkdf_sha256_extract(salt, sizeof salt, z, RF_2A4M1_P256_COORD_LEN, prk);
	rf_2a4m1_hkdf_sha256_expand(prk, RF_2A4M1_SHA256_DIGEST_LEN,
	                   (const uint8_t *)"OWE Key Generation", 18, pmk, RF_2A4M1_SHA256_DIGEST_LEN);

	/* PMKID = Truncate-128(SHA-256(C.x | A.x)) */
	uint8_t hbuf[2 * RF_2A4M1_P256_COORD_LEN], hash[RF_2A4M1_SHA256_DIGEST_LEN];
	memcpy(hbuf, C, RF_2A4M1_P256_COORD_LEN);
	memcpy(hbuf + RF_2A4M1_P256_COORD_LEN, A, RF_2A4M1_P256_COORD_LEN);
	rf_2a4m1_sha256(hbuf, sizeof hbuf, hash);
	memcpy(pmkid, hash, 16);
	/* wipe the ECDH shared secret + HKDF PRK (PMK already delivered to caller). */
	rf_2a4m1_crypto_wipe(z, sizeof z);
	rf_2a4m1_crypto_wipe(prk, sizeof prk);
	return true;
}

static const uint8_t RF_2A4M1_SAE_KEYSEED_SALT[RF_2A4M1_SAE_KEY_LEN] = { 0 };

bool rf_2a4m1_sae_derive_pt_h2e(uint8_t pt[RF_2A4M1_P256_POINT_LEN],
                       const uint8_t *ssid, size_t ssid_len,
                       const uint8_t *password, size_t password_len,
                       const uint8_t *identifier, size_t identifier_len)
{
	/* pwd-seed = HKDF-Extract(salt = SSID, IKM = password [|| identifier]) */
	uint8_t ikm[256];
	if (password_len > sizeof ikm || identifier_len > sizeof ikm - password_len)
		return false;   /* overflow-safe bound (no size_t wrap) */
	memcpy(ikm, password, password_len);
	if (identifier_len)
		memcpy(ikm + password_len, identifier, identifier_len);
	uint8_t pwd_seed[RF_2A4M1_SHA256_DIGEST_LEN];
	rf_2a4m1_hkdf_sha256_extract(ssid, ssid_len, ikm, password_len + identifier_len, pwd_seed);
	rf_2a4m1_crypto_wipe(ikm, sizeof ikm);   /* raw password material consumed */

	/* For j in {1,2}: pwd-value = HKDF-Expand(pwd-seed, "SAE Hash to Element uj Pj", L),
	 * L = ceil((ceil(log2 p) + 128)/8) = 48 for P-256; u = OS2IP(pwd-value) mod p;
	 * Pj = SSWU(u). PT = P1 + P2 (the MAC-independent password token). */
	static const char *rf_2a4m1_info[2] = {
		"SAE Hash to Element u1 P1", "SAE Hash to Element u2 P2"
	};
	uint8_t P1[RF_2A4M1_P256_POINT_LEN], P2[RF_2A4M1_P256_POINT_LEN];
	uint8_t *Ppt[2] = { P1, P2 };
	bool ok = true;
	for (int j = 0; j < 2; j++) {
		uint8_t pwd_value[48], rf_2a4m1_u[RF_2A4M1_P256_COORD_LEN];
		rf_2a4m1_hkdf_sha256_expand(pwd_seed, RF_2A4M1_SHA256_DIGEST_LEN,
		                   (const uint8_t *)rf_2a4m1_info[j], 25, pwd_value, sizeof pwd_value);
		if (!rf_2a4m1_p256_reduce_mod_p(pwd_value, sizeof pwd_value, rf_2a4m1_u) || !rf_2a4m1_p256_sswu(rf_2a4m1_u, Ppt[j]))
			ok = false;
		rf_2a4m1_crypto_wipe(pwd_value, sizeof pwd_value);   /* password-derived transients */
		rf_2a4m1_crypto_wipe(rf_2a4m1_u, sizeof rf_2a4m1_u);
		if (!ok)
			break;
	}
	rf_2a4m1_crypto_wipe(pwd_seed, sizeof pwd_seed);         /* pwd-seed consumed */
	if (!ok)
		return false;
	return rf_2a4m1_p256_point_add(P1, P2, pt);
}

bool rf_2a4m1_sae_derive_pwe_from_pt(uint8_t pwe[RF_2A4M1_P256_POINT_LEN], const uint8_t pt[RF_2A4M1_P256_POINT_LEN],
                            const rf_2a4m1_mac_addr *mac_a, const rf_2a4m1_mac_addr *mac_b)
{
	if (!rf_2a4m1_p256_point_valid(pt))
		return false;
	/* val = H(<0>, MAX(A,B) || MIN(A,B)); the two 6-octet MACs ordered by value.
	 * HMAC-SHA256 with an all-zero key == HKDF-Extract(salt=0). (802.11 §12.4.4.3.3) */
	int a_ge_b = 1;                       /* MAX==A unless A < B */
	for (int i = 0; i < RF_2A4M1_ETH_ALEN; i++) {
		if (mac_a->a[i] != mac_b->a[i]) { a_ge_b = mac_a->a[i] > mac_b->a[i]; break; }
	}
	const rf_2a4m1_mac_addr *hi = a_ge_b ? mac_a : mac_b;
	const rf_2a4m1_mac_addr *lo = a_ge_b ? mac_b : mac_a;
	uint8_t maxmin[2 * RF_2A4M1_ETH_ALEN];
	memcpy(maxmin, hi->a, RF_2A4M1_ETH_ALEN);
	memcpy(maxmin + RF_2A4M1_ETH_ALEN, lo->a, RF_2A4M1_ETH_ALEN);
	uint8_t val[RF_2A4M1_SHA256_DIGEST_LEN];
	rf_2a4m1_hmac_sha256(RF_2A4M1_SAE_KEYSEED_SALT, sizeof RF_2A4M1_SAE_KEYSEED_SALT, maxmin, sizeof maxmin, val);

	/* val = (val mod (n-1)) + 1  ->  a scalar in [1, n-1]; PWE = val * PT. */
	uint8_t k[RF_2A4M1_SAE_KEY_LEN];
	rf_2a4m1_p256_scalar_reduce_mod_nm1_plus1(val, k);
	bool ok = rf_2a4m1_p256_point_mul(k, pt, pwe);
	rf_2a4m1_crypto_wipe(k, sizeof k);   /* PWE-derivation scalar consumed */
	return ok;
}

static const uint8_t RF_2A4M1_P256_PRIME_BE[RF_2A4M1_P256_COORD_LEN] = {
	0xff,0xff,0xff,0xff, 0x00,0x00,0x00,0x01, 0x00,0x00,0x00,0x00, 0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00, 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff
};

bool rf_2a4m1_sae_derive_pwe_hnp(uint8_t pwe[RF_2A4M1_P256_POINT_LEN],
                        const uint8_t *password, size_t password_len,
                        const uint8_t *identifier, size_t identifier_len,
                        const rf_2a4m1_mac_addr *mac_a, const rf_2a4m1_mac_addr *mac_b)
{
	/* salt (HMAC key) = MAX(A,B) ‖ MIN(A,B) — the two MACs ordered by value. */
	int a_ge_b = 1;
	for (int i = 0; i < RF_2A4M1_ETH_ALEN; i++) {
		if (mac_a->a[i] != mac_b->a[i]) { a_ge_b = mac_a->a[i] > mac_b->a[i]; break; }
	}
	const rf_2a4m1_mac_addr *hi = a_ge_b ? mac_a : mac_b;
	const rf_2a4m1_mac_addr *lo = a_ge_b ? mac_b : mac_a;
	uint8_t maxmin[2 * RF_2A4M1_ETH_ALEN];
	memcpy(maxmin, hi->a, RF_2A4M1_ETH_ALEN);
	memcpy(maxmin + RF_2A4M1_ETH_ALEN, lo->a, RF_2A4M1_ETH_ALEN);

	/* HMAC message = password [‖ identifier] ‖ counter (1 octet). */
	uint8_t msg[256];
	if (password_len > sizeof msg - 1 ||
	    identifier_len > sizeof msg - 1 - password_len)
		return false;                 /* overflow-safe bound (no size_t wrap) */
	memcpy(msg, password, password_len);
	if (identifier_len)
		memcpy(msg + password_len, identifier, identifier_len);
	size_t msg_len = password_len + identifier_len;   /* counter appended per-iteration */

	bool     found    = false;
	uint8_t  pwe_even[RF_2A4M1_P256_POINT_LEN];
	uint8_t  save_lsb = 0;

	/* counter is a single octet: run 1..255. found within the first few iters w.p. ~1
	 * (each iter is a valid PWE with p≈1/2); we still run >= k for the timing rail. */
	for (int c = 1; c <= 255 && (!found || c <= RF_2A4M1_SAE_HNP_MIN_ITER); c++) {
		msg[msg_len] = (uint8_t)c;
		uint8_t pwd_seed[RF_2A4M1_SHA256_DIGEST_LEN];
		rf_2a4m1_hmac_sha256(maxmin, sizeof maxmin, msg, msg_len + 1, pwd_seed);
		/* pwd-value = KDF-Length-256(pwd-seed, "SAE Hunting and Pecking", p). */
		uint8_t pwd_value[RF_2A4M1_P256_COORD_LEN];
		rf_2a4m1_ieee80211_kdf_length(pwd_seed, RF_2A4M1_SHA256_DIGEST_LEN,
		                     "SAE Hunting and Pecking", 23,
		                     RF_2A4M1_P256_PRIME_BE, sizeof RF_2A4M1_P256_PRIME_BE,
		                     pwd_value, 256);
		/* p256_point_from_x: false if pwd-value >= p OR x³−3x+b is a non-residue;
		 * else returns the even-y root. Both failures == "no PWE this counter". */
		uint8_t cand[RF_2A4M1_P256_POINT_LEN];
		if (rf_2a4m1_p256_point_from_x(pwd_value, cand)) {
			if (!found) {
				memcpy(pwe_even, cand, RF_2A4M1_P256_POINT_LEN);
				save_lsb = pwd_seed[RF_2A4M1_SHA256_DIGEST_LEN - 1] & 1u;   /* LSB(pwd-seed) */
				found = true;
			}
		}
		rf_2a4m1_crypto_wipe(pwd_seed, sizeof pwd_seed);      /* password-derived transient */
		rf_2a4m1_crypto_wipe(pwd_value, sizeof pwd_value);
		rf_2a4m1_crypto_wipe(cand, sizeof cand);
	}
	rf_2a4m1_crypto_wipe(msg, sizeof msg);                        /* raw password material */
	if (!found)
		return false;

	/* PWE = (x, y) with LSB(y) == save. p256_point_from_x gave the even-y (LSB 0) root;
	 * negate to the odd root iff save == 1. */
	if (save_lsb)
		rf_2a4m1_p256_point_negate(pwe_even, pwe);
	else
		memcpy(pwe, pwe_even, RF_2A4M1_P256_POINT_LEN);
	rf_2a4m1_crypto_wipe(pwe_even, sizeof pwe_even);
	return rf_2a4m1_p256_point_valid(pwe);
}

enum rf_2a4m1_sae_pwe_method rf_2a4m1_sae_pwe_method_for_peer_ex(const uint8_t *rsnxe, size_t rsnxe_len,
                                               bool allow_hnp)
{
	if (rsnxe && rsnxe_len >= 1 && (rsnxe[0] & (1u << 5)))
		return RF_2A4M1_SAE_PWE_H2E;
	if (allow_hnp)
		return RF_2A4M1_SAE_PWE_HNP;
	return RF_2A4M1_SAE_PWE_REFUSE;   /* no unauth H&P fallback — refuse the connect */
}

bool rf_2a4m1_sae_commit_pwe_material(struct rf_2a4m1_sae *s, const uint8_t pwe[RF_2A4M1_P256_POINT_LEN],
                             const uint8_t rnd[RF_2A4M1_SAE_KEY_LEN], const uint8_t mask[RF_2A4M1_SAE_KEY_LEN])
{
	if (!rf_2a4m1_p256_point_valid(pwe) || !rf_2a4m1_p256_scalar_valid(rnd) || !rf_2a4m1_p256_scalar_valid(mask))
		return false;
	memcpy(s->pwe, pwe, RF_2A4M1_P256_POINT_LEN);
	memcpy(s->rnd, rnd, RF_2A4M1_SAE_KEY_LEN);
	/* commit-scalar = (rand + mask) mod n */
	rf_2a4m1_p256_scalar_add_n(rnd, mask, s->commit_scalar);
	if (!rf_2a4m1_p256_scalar_valid(s->commit_scalar))     /* reject the degenerate 0 */
		return false;
	{   /* RFC 7664 §5.3 — commit-scalar must be > 1 */
		uint8_t one[RF_2A4M1_SAE_KEY_LEN] = { 0 };
		one[RF_2A4M1_SAE_KEY_LEN - 1] = 1;
		if (rf_2a4m1_crypto_ct_eq(s->commit_scalar, one, RF_2A4M1_SAE_KEY_LEN))
			return false;
	}
	/* COMMIT-ELEMENT = inverse(mask * PWE) = -(mask * PWE). `pwe` is caller-owned
	 * (H2E derives a local one in sae_commit; H&P passes its buffer) — not wiped here. */
	uint8_t me[RF_2A4M1_P256_POINT_LEN];
	if (!rf_2a4m1_p256_point_mul(mask, pwe, me))
		return false;
	rf_2a4m1_p256_point_negate(me, s->commit_element);
	rf_2a4m1_crypto_wipe(me, sizeof me);     /* mask*PWE intermediate consumed */
	s->have_keys = false;
	return true;
}

bool rf_2a4m1_sae_commit_pwe(struct rf_2a4m1_sae *s, const uint8_t pwe[RF_2A4M1_P256_POINT_LEN])
{
	uint8_t rnd[RF_2A4M1_SAE_KEY_LEN], mask[RF_2A4M1_SAE_KEY_LEN];
	bool ok = false;

	for (int i = 0; i < RF_2A4M1_SAE_COMMIT_TRIES && !ok; i++) {
		if (!rf_2a4m1_crypto_random_bytes(rnd, sizeof rnd) ||
		    !rf_2a4m1_crypto_random_bytes(mask, sizeof mask))
			break;                       /* no entropy -> no commit */
		ok = rf_2a4m1_sae_commit_pwe_material(s, pwe, rnd, mask);
	}
	rf_2a4m1_crypto_wipe(rnd, sizeof rnd);
	rf_2a4m1_crypto_wipe(mask, sizeof mask);
	return ok;
}

bool rf_2a4m1_sae_commit(struct rf_2a4m1_sae *s, const uint8_t pt[RF_2A4M1_P256_POINT_LEN],
                const rf_2a4m1_mac_addr *mac_a, const rf_2a4m1_mac_addr *mac_b)
{
	uint8_t pwe[RF_2A4M1_P256_POINT_LEN];
	bool ok;

	if (!rf_2a4m1_sae_derive_pwe_from_pt(pwe, pt, mac_a, mac_b))
		return false;
	ok = rf_2a4m1_sae_commit_pwe(s, pwe);
	rf_2a4m1_crypto_wipe(pwe, sizeof pwe);   /* local H2E PWE copy (s->pwe retains it) */
	return ok;
}

bool rf_2a4m1_sae_process_commit(struct rf_2a4m1_sae *s, const uint8_t peer_scalar[RF_2A4M1_SAE_KEY_LEN],
                        const uint8_t peer_element[RF_2A4M1_P256_POINT_LEN])
{
	/* C17: WHICH check refused the peer's Commit. "sae_process_commit failed" was one
	 * undifferentiated reason (dbg_fail_reason=2) and could not distinguish a refused
	 * group, a scalar out of range, an element that is not on the curve, the RFC 7664
	 * scalar>1 bound, a reflection, or an arithmetic failure on the KDF leg -- four of
	 * which call for completely different fixes. Default 5 = reached the KDF leg and
	 * failed there; the named checks below overwrite it. 0 = accepted.
	 */
	s->commit_reject = 5;
	if (!rf_2a4m1_p256_scalar_valid(peer_scalar)) {
		s->commit_reject = 1;   /* scalar out of range (0 or >= n) */
		return false;
	}
	if (!rf_2a4m1_p256_point_valid(peer_element)) {
		s->commit_reject = 2;   /* element is not a valid point on P-256 */
		return false;
	}
	{   /* F10 (peer side): RFC 7664 §5.3 — a commit-scalar must be > 1. p256_scalar_valid
	     * rejects only 0 and >= n, so 1 slipped through. The identical bound is enforced on
	     * OUR OWN scalar in sae_commit(); it was never applied to the peer's. */
		uint8_t one[RF_2A4M1_SAE_KEY_LEN] = { 0 };
		one[RF_2A4M1_SAE_KEY_LEN - 1] = 1;
		if (rf_2a4m1_crypto_ct_eq(peer_scalar, one, RF_2A4M1_SAE_KEY_LEN)) {
			s->commit_reject = 3;   /* peer scalar == 1 (RFC 7664 §5.3) */
			return false;
		}
	}
	/* reflection — reject a peer commit identical to our own (802.11 §12.4.5.4) */
	if (rf_2a4m1_crypto_ct_eq(peer_scalar, s->commit_scalar, RF_2A4M1_SAE_KEY_LEN) &&
	    rf_2a4m1_crypto_ct_eq(peer_element, s->commit_element, RF_2A4M1_P256_POINT_LEN)) {
		s->commit_reject = 4;   /* reflection: the peer Commit IS our own */
		return false;
	}
	/* K = rand * (peer-scalar * PWE + peer-element); the shared secret k = K.x. */
	uint8_t t[RF_2A4M1_P256_POINT_LEN], t2[RF_2A4M1_P256_POINT_LEN], K[RF_2A4M1_P256_POINT_LEN];
	/* Each of these three early returns used to bypass the F12 wipe block at the end, leaving
	 * t (= peer_scalar * PWE) and, on the last one, K (the shared secret itself) on the stack.
	 * crypto.h states the rule as wipe "on every error-return path where it was populated" --
	 * these were three violations of this file's own contract, on the failure paths an
	 * attacker controls (a malformed peer element is what makes point_add fail). */
	if (!rf_2a4m1_p256_point_mul(peer_scalar, s->pwe, t)) {
		rf_2a4m1_crypto_wipe(t, sizeof t);
		return false;
	}
	if (!rf_2a4m1_p256_point_add(t, peer_element, t2)) {
		rf_2a4m1_crypto_wipe(t, sizeof t); rf_2a4m1_crypto_wipe(t2, sizeof t2);
		return false;
	}
	if (!rf_2a4m1_p256_point_mul(s->rnd, t2, K)) {
		rf_2a4m1_crypto_wipe(t, sizeof t); rf_2a4m1_crypto_wipe(t2, sizeof t2); rf_2a4m1_crypto_wipe(K, sizeof K);
		return false;
	}
	const uint8_t *k = K;                          /* K.x = first 32 bytes */

	/* keyseed = HMAC-SHA256(<0>^32, k) */
	uint8_t keyseed[RF_2A4M1_SHA256_DIGEST_LEN];
	rf_2a4m1_hmac_sha256(RF_2A4M1_SAE_KEYSEED_SALT, sizeof RF_2A4M1_SAE_KEYSEED_SALT, k, RF_2A4M1_P256_COORD_LEN, keyseed);
	/* context = (commit-scalar + peer-commit-scalar) mod n */
	uint8_t ctx[RF_2A4M1_SAE_KEY_LEN];
	rf_2a4m1_p256_scalar_add_n(s->commit_scalar, peer_scalar, ctx);
	/* KCK || PMK = KDF-Length-512(keyseed, "SAE KCK and PMK", context) */
	uint8_t kck_pmk[2 * RF_2A4M1_SAE_KEY_LEN];
	rf_2a4m1_ieee80211_kdf_length(keyseed, RF_2A4M1_SHA256_DIGEST_LEN, "SAE KCK and PMK", 15,
	                     ctx, sizeof ctx, kck_pmk, 512);
	memcpy(s->kck, kck_pmk, RF_2A4M1_SAE_KEY_LEN);
	memcpy(s->pmk, kck_pmk + RF_2A4M1_SAE_KEY_LEN, RF_2A4M1_SAE_KEY_LEN);
	memcpy(s->pmkid, ctx, 16);                      /* PMKID = L(context, 0, 128) */

	memcpy(s->peer_scalar, peer_scalar, RF_2A4M1_SAE_KEY_LEN);
	memcpy(s->peer_element, peer_element, RF_2A4M1_P256_POINT_LEN);
	s->have_keys = true;
	/* wipe the shared-secret + key-derivation transients (KCK/PMK now live in s). */
	rf_2a4m1_crypto_wipe(t, sizeof t);
	rf_2a4m1_crypto_wipe(t2, sizeof t2);
	rf_2a4m1_crypto_wipe(K, sizeof K);
	rf_2a4m1_crypto_wipe(keyseed, sizeof keyseed);
	rf_2a4m1_crypto_wipe(kck_pmk, sizeof kck_pmk);
	return true;
}

static void rf_2a4m1_sae_cn(const uint8_t kck[RF_2A4M1_SAE_KEY_LEN], uint16_t send_confirm,
                   const uint8_t *sc1, const uint8_t *el1,
                   const uint8_t *sc2, const uint8_t *el2, uint8_t out[RF_2A4M1_SAE_KEY_LEN])
{
	uint8_t m[2 + RF_2A4M1_SAE_KEY_LEN + RF_2A4M1_P256_POINT_LEN + RF_2A4M1_SAE_KEY_LEN + RF_2A4M1_P256_POINT_LEN];
	size_t o = 0;
	m[o++] = (uint8_t)(send_confirm & 0xff);
	m[o++] = (uint8_t)((send_confirm >> 8) & 0xff);
	memcpy(m + o, sc1, RF_2A4M1_SAE_KEY_LEN);       o += RF_2A4M1_SAE_KEY_LEN;
	memcpy(m + o, el1, RF_2A4M1_P256_POINT_LEN);    o += RF_2A4M1_P256_POINT_LEN;
	memcpy(m + o, sc2, RF_2A4M1_SAE_KEY_LEN);       o += RF_2A4M1_SAE_KEY_LEN;
	memcpy(m + o, el2, RF_2A4M1_P256_POINT_LEN);    o += RF_2A4M1_P256_POINT_LEN;
	rf_2a4m1_hmac_sha256(kck, RF_2A4M1_SAE_KEY_LEN, m, o, out);
}

void rf_2a4m1_sae_confirm(const struct rf_2a4m1_sae *s, uint16_t send_confirm, uint8_t out[RF_2A4M1_SAE_KEY_LEN])
{
	rf_2a4m1_sae_cn(s->kck, send_confirm, s->commit_scalar, s->commit_element,
	       s->peer_scalar, s->peer_element, out);
}

void rf_2a4m1_sae_wipe(struct rf_2a4m1_sae *s)
{
	if (s)
		rf_2a4m1_crypto_wipe(s, sizeof *s);
}

bool rf_2a4m1_sae_verify_confirm(const struct rf_2a4m1_sae *s, uint16_t send_confirm,
                        const uint8_t peer_confirm[RF_2A4M1_SAE_KEY_LEN])
{
	/* A confirm can only be verified AFTER the peer commit was processed — that is
	 * what derives the KCK (sae_process_commit sets have_keys). Verifying earlier
	 * would key the MIC on the still-zero KCK of a freshly-inited struct, which an
	 * attacker can reproduce (KCK=0, peer scalar/element=0 all known) — accepting a
	 * confirm with no valid commit and no real PMK (802.11 §12.4: confirm follows a
	 * validated commit). Reject before the keys exist. */
	if (!s->have_keys)
		return false;
	uint8_t exp[RF_2A4M1_SAE_KEY_LEN];
	rf_2a4m1_sae_cn(s->kck, send_confirm, s->peer_scalar, s->peer_element,
	       s->commit_scalar, s->commit_element, exp);
	bool ok = rf_2a4m1_crypto_ct_eq(exp, peer_confirm, RF_2A4M1_SAE_KEY_LEN);
	rf_2a4m1_crypto_wipe(exp, sizeof exp);
	return ok;
}

static uint32_t rf_2a4m1_rol32(uint32_t v, unsigned n) { return (v << n) | (v >> (32 - n)); }

static void rf_2a4m1_sha1_sw_init(struct rf_2a4m1_sha1_ctx *c)
{
	c->h[0] = 0x67452301u; c->h[1] = 0xEFCDAB89u; c->h[2] = 0x98BADCFEu;
	c->h[3] = 0x10325476u; c->h[4] = 0xC3D2E1F0u;
	c->nbits = 0;
	c->buf_len = 0;
}

static void rf_2a4m1_sha1_compress_words(uint32_t h[5], uint32_t w[16])
{
#define RF_2A4M1_SHA1_W(i) (w[(i) & 15] = rf_2a4m1_rol32(w[((i) + 13) & 15] ^ w[((i) + 8) & 15] ^ \
                                       w[((i) + 2) & 15] ^ w[(i) & 15], 1))
#define RF_2A4M1_SHA1_R0(v, w0, x, y, z, i) do { \
	(z) += (((w0) & ((x) ^ (y))) ^ (y)) + w[(i)] + 0x5A827999u + rf_2a4m1_rol32((v), 5); \
	(w0) = rf_2a4m1_rol32((w0), 30); \
} while (0)
#define RF_2A4M1_SHA1_R1(v, w0, x, y, z, i) do { \
	(z) += (((w0) & ((x) ^ (y))) ^ (y)) + RF_2A4M1_SHA1_W(i) + 0x5A827999u + rf_2a4m1_rol32((v), 5); \
	(w0) = rf_2a4m1_rol32((w0), 30); \
} while (0)
#define RF_2A4M1_SHA1_R2(v, w0, x, y, z, i) do { \
	(z) += ((w0) ^ (x) ^ (y)) + RF_2A4M1_SHA1_W(i) + 0x6ED9EBA1u + rf_2a4m1_rol32((v), 5); \
	(w0) = rf_2a4m1_rol32((w0), 30); \
} while (0)
#define RF_2A4M1_SHA1_R3(v, w0, x, y, z, i) do { \
	(z) += ((((w0) | (x)) & (y)) | ((w0) & (x))) + RF_2A4M1_SHA1_W(i) + 0x8F1BBCDCu + rf_2a4m1_rol32((v), 5); \
	(w0) = rf_2a4m1_rol32((w0), 30); \
} while (0)
#define RF_2A4M1_SHA1_R4(v, w0, x, y, z, i) do { \
	(z) += ((w0) ^ (x) ^ (y)) + RF_2A4M1_SHA1_W(i) + 0xCA62C1D6u + rf_2a4m1_rol32((v), 5); \
	(w0) = rf_2a4m1_rol32((w0), 30); \
} while (0)

	uint32_t a = h[0], b = h[1], d = h[2], e = h[3], f = h[4];

	RF_2A4M1_SHA1_R0(a, b, d, e, f, 0);  RF_2A4M1_SHA1_R0(f, a, b, d, e, 1);
	RF_2A4M1_SHA1_R0(e, f, a, b, d, 2);  RF_2A4M1_SHA1_R0(d, e, f, a, b, 3);
	RF_2A4M1_SHA1_R0(b, d, e, f, a, 4);  RF_2A4M1_SHA1_R0(a, b, d, e, f, 5);
	RF_2A4M1_SHA1_R0(f, a, b, d, e, 6);  RF_2A4M1_SHA1_R0(e, f, a, b, d, 7);
	RF_2A4M1_SHA1_R0(d, e, f, a, b, 8);  RF_2A4M1_SHA1_R0(b, d, e, f, a, 9);
	RF_2A4M1_SHA1_R0(a, b, d, e, f, 10); RF_2A4M1_SHA1_R0(f, a, b, d, e, 11);
	RF_2A4M1_SHA1_R0(e, f, a, b, d, 12); RF_2A4M1_SHA1_R0(d, e, f, a, b, 13);
	RF_2A4M1_SHA1_R0(b, d, e, f, a, 14); RF_2A4M1_SHA1_R0(a, b, d, e, f, 15);
	RF_2A4M1_SHA1_R1(f, a, b, d, e, 16); RF_2A4M1_SHA1_R1(e, f, a, b, d, 17);
	RF_2A4M1_SHA1_R1(d, e, f, a, b, 18); RF_2A4M1_SHA1_R1(b, d, e, f, a, 19);

	for (int i = 20; i < 40; i += 5) {
		RF_2A4M1_SHA1_R2(a, b, d, e, f, i + 0); RF_2A4M1_SHA1_R2(f, a, b, d, e, i + 1);
		RF_2A4M1_SHA1_R2(e, f, a, b, d, i + 2); RF_2A4M1_SHA1_R2(d, e, f, a, b, i + 3);
		RF_2A4M1_SHA1_R2(b, d, e, f, a, i + 4);
	}
	for (int i = 40; i < 60; i += 5) {
		RF_2A4M1_SHA1_R3(a, b, d, e, f, i + 0); RF_2A4M1_SHA1_R3(f, a, b, d, e, i + 1);
		RF_2A4M1_SHA1_R3(e, f, a, b, d, i + 2); RF_2A4M1_SHA1_R3(d, e, f, a, b, i + 3);
		RF_2A4M1_SHA1_R3(b, d, e, f, a, i + 4);
	}
	for (int i = 60; i < 80; i += 5) {
		RF_2A4M1_SHA1_R4(a, b, d, e, f, i + 0); RF_2A4M1_SHA1_R4(f, a, b, d, e, i + 1);
		RF_2A4M1_SHA1_R4(e, f, a, b, d, i + 2); RF_2A4M1_SHA1_R4(d, e, f, a, b, i + 3);
		RF_2A4M1_SHA1_R4(b, d, e, f, a, i + 4);
	}

	h[0] += a; h[1] += b; h[2] += d; h[3] += e; h[4] += f;
#undef RF_2A4M1_SHA1_R4
#undef RF_2A4M1_SHA1_R3
#undef RF_2A4M1_SHA1_R2
#undef RF_2A4M1_SHA1_R1
#undef RF_2A4M1_SHA1_R0
#undef RF_2A4M1_SHA1_W
}

static void rf_2a4m1_sha1_block(struct rf_2a4m1_sha1_ctx *c, const uint8_t *p)
{
	uint32_t w[16];
	for (int i = 0; i < 16; i++)
		w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) |
		       ((uint32_t)p[i * 4 + 2] << 8) | (uint32_t)p[i * 4 + 3];
	rf_2a4m1_sha1_compress_words(c->h, w);
	rf_2a4m1_crypto_wipe(w, sizeof w);
}

static void rf_2a4m1_sha1_sw_update(struct rf_2a4m1_sha1_ctx *c, const uint8_t *data, size_t len)
{
	if (len == 0)
		return;
	c->nbits += (uint64_t)len * 8;
	if (c->buf_len > 0) {
		size_t take = RF_2A4M1_SHA1_BLOCK_LEN - c->buf_len;
		if (take > len)
			take = len;
		memcpy(c->buf + c->buf_len, data, take);
		c->buf_len += take;
		data += take;
		len -= take;
		if (c->buf_len == RF_2A4M1_SHA1_BLOCK_LEN) {
			rf_2a4m1_sha1_block(c, c->buf);
			c->buf_len = 0;
		}
	}
	while (len >= RF_2A4M1_SHA1_BLOCK_LEN) {
		rf_2a4m1_sha1_block(c, data);
		data += RF_2A4M1_SHA1_BLOCK_LEN;
		len -= RF_2A4M1_SHA1_BLOCK_LEN;
	}
	if (len > 0) {
		memcpy(c->buf, data, len);
		c->buf_len = len;
	}
}

static void rf_2a4m1_sha1_sw_final(struct rf_2a4m1_sha1_ctx *c, uint8_t out[RF_2A4M1_SHA1_DIGEST_LEN])
{
	uint64_t nbits = c->nbits;
	c->buf[c->buf_len++] = 0x80;
	if (c->buf_len > RF_2A4M1_SHA1_BLOCK_LEN - 8) {
		if (c->buf_len < RF_2A4M1_SHA1_BLOCK_LEN)
			memset(c->buf + c->buf_len, 0, RF_2A4M1_SHA1_BLOCK_LEN - c->buf_len);
		rf_2a4m1_sha1_block(c, c->buf);
		c->buf_len = 0;
	}
	if (c->buf_len < RF_2A4M1_SHA1_BLOCK_LEN - 8)
		memset(c->buf + c->buf_len, 0, (RF_2A4M1_SHA1_BLOCK_LEN - 8) - c->buf_len);
	for (int i = 0; i < 8; i++)
		c->buf[RF_2A4M1_SHA1_BLOCK_LEN - 8 + i] = (uint8_t)(nbits >> (8 * (7 - i)));
	rf_2a4m1_sha1_block(c, c->buf);
	for (int i = 0; i < 5; i++) {
		out[i * 4]     = (uint8_t)(c->h[i] >> 24);
		out[i * 4 + 1] = (uint8_t)(c->h[i] >> 16);
		out[i * 4 + 2] = (uint8_t)(c->h[i] >> 8);
		out[i * 4 + 3] = (uint8_t)c->h[i];
	}
}

void rf_2a4m1_sha1_sw(const uint8_t *data, size_t len, uint8_t out[RF_2A4M1_SHA1_DIGEST_LEN])
{
	struct rf_2a4m1_sha1_ctx c;
	rf_2a4m1_sha1_sw_init(&c);
	rf_2a4m1_sha1_sw_update(&c, data, len);
	rf_2a4m1_sha1_sw_final(&c, out);
}

void rf_2a4m1_sha1_init(struct rf_2a4m1_sha1_ctx *c)                              { rf_2a4m1_sha1_sw_init(c); }

void rf_2a4m1_sha1_update(struct rf_2a4m1_sha1_ctx *c, const uint8_t *d, size_t n) { rf_2a4m1_sha1_sw_update(c, d, n); }

void rf_2a4m1_sha1_final(struct rf_2a4m1_sha1_ctx *c, uint8_t out[RF_2A4M1_SHA1_DIGEST_LEN]) { rf_2a4m1_sha1_sw_final(c, out); }

void rf_2a4m1_sha1(const uint8_t *data, size_t len, uint8_t out[RF_2A4M1_SHA1_DIGEST_LEN]) { rf_2a4m1_sha1_sw(data, len, out); }

void rf_2a4m1_hmac_sha1(const uint8_t *rf_2a4m1_key, size_t key_len,
               const uint8_t *msg, size_t msg_len, uint8_t out[RF_2A4M1_SHA1_DIGEST_LEN])
{
	uint8_t pad[RF_2A4M1_SHA1_BLOCK_LEN];
	uint8_t inner[RF_2A4M1_SHA1_DIGEST_LEN];
	struct rf_2a4m1_sha1_ctx c;

	memset(pad, 0, sizeof pad);
	if (key_len > RF_2A4M1_SHA1_BLOCK_LEN)
		rf_2a4m1_sha1(rf_2a4m1_key, key_len, pad);        /* K' = H(K), then zero-padded */
	else if (key_len)
		memcpy(pad, rf_2a4m1_key, key_len);

	for (int i = 0; i < RF_2A4M1_SHA1_BLOCK_LEN; i++)
		pad[i] ^= 0x36u;
	rf_2a4m1_sha1_init(&c);
	rf_2a4m1_sha1_update(&c, pad, RF_2A4M1_SHA1_BLOCK_LEN);
	rf_2a4m1_sha1_update(&c, msg, msg_len);
	rf_2a4m1_sha1_final(&c, inner);

	for (int i = 0; i < RF_2A4M1_SHA1_BLOCK_LEN; i++)
		pad[i] ^= (uint8_t)(0x36u ^ 0x5Cu);
	rf_2a4m1_sha1_init(&c);
	rf_2a4m1_sha1_update(&c, pad, RF_2A4M1_SHA1_BLOCK_LEN);
	rf_2a4m1_sha1_update(&c, inner, RF_2A4M1_SHA1_DIGEST_LEN);
	rf_2a4m1_sha1_final(&c, out);
	rf_2a4m1_crypto_wipe(pad, sizeof pad);
	rf_2a4m1_crypto_wipe(inner, sizeof inner);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
}

static void rf_2a4m1_sha1_hmac_precompute(const uint8_t *rf_2a4m1_key, size_t key_len,
                                 uint32_t ipad_h[5], uint32_t opad_h[5])
{
	uint8_t pad[RF_2A4M1_SHA1_BLOCK_LEN];
	struct rf_2a4m1_sha1_ctx c;

	memset(pad, 0, sizeof pad);
	if (key_len > RF_2A4M1_SHA1_BLOCK_LEN)
		rf_2a4m1_sha1_sw(rf_2a4m1_key, key_len, pad);
	else if (key_len)
		memcpy(pad, rf_2a4m1_key, key_len);

	for (int i = 0; i < RF_2A4M1_SHA1_BLOCK_LEN; i++)
		pad[i] ^= 0x36u;
	rf_2a4m1_sha1_sw_init(&c);
	rf_2a4m1_sha1_block(&c, pad);
	memcpy(ipad_h, c.h, 5 * sizeof(uint32_t));

	for (int i = 0; i < RF_2A4M1_SHA1_BLOCK_LEN; i++)
		pad[i] ^= (uint8_t)(0x36u ^ 0x5Cu);
	rf_2a4m1_sha1_sw_init(&c);
	rf_2a4m1_sha1_block(&c, pad);
	memcpy(opad_h, c.h, 5 * sizeof(uint32_t));

	rf_2a4m1_crypto_wipe(pad, sizeof pad);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
}

static void rf_2a4m1_sha1_compress_20(uint32_t h[5], const uint32_t msg5[5], uint32_t w[16])
{
	w[0] = msg5[0]; w[1] = msg5[1]; w[2] = msg5[2]; w[3] = msg5[3]; w[4] = msg5[4];
	w[5] = 0x80000000u;
	for (int i = 6; i < 15; i++)
		w[i] = 0;
	w[15] = 672u;   /* (64-byte pad + 20-byte digest) * 8 bits */
	rf_2a4m1_sha1_compress_words(h, w);
}

void rf_2a4m1_pbkdf2_hmac_sha1(const uint8_t *pw, size_t pw_len,
                      const uint8_t *salt, size_t salt_len,
                      uint32_t iter, uint8_t *out, size_t dk_len)
{
	uint8_t block[RF_2A4M1_SHA1_BLOCK_LEN + 4];   /* salt is short in WPA2 (SSID); guard below */
	uint32_t counter = 1;
	size_t done = 0;

	/* Precompute HMAC inner/outer SHA-1 5-word states once (cuts compressions in half
	 * and runs U_2..U_iter directly on 5-word state without byte repacking). */
	uint8_t kbuf[RF_2A4M1_SHA1_BLOCK_LEN];
	uint32_t ipad_h[5], opad_h[5], w[16] = {0};
	struct rf_2a4m1_sha1_ctx c;

	memset(kbuf, 0, sizeof kbuf);
	if (pw_len > RF_2A4M1_SHA1_BLOCK_LEN)
		rf_2a4m1_sha1_sw(pw, pw_len, kbuf);
	else
		memcpy(kbuf, pw, pw_len);

	for (int i = 0; i < RF_2A4M1_SHA1_BLOCK_LEN; i++)
		block[i] = kbuf[i] ^ 0x36u;
	rf_2a4m1_sha1_sw_init(&c);
	rf_2a4m1_sha1_sw_update(&c, block, RF_2A4M1_SHA1_BLOCK_LEN);
	memcpy(ipad_h, c.h, sizeof ipad_h);

	for (int i = 0; i < RF_2A4M1_SHA1_BLOCK_LEN; i++)
		block[i] = kbuf[i] ^ 0x5Cu;
	rf_2a4m1_sha1_sw_init(&c);
	rf_2a4m1_sha1_sw_update(&c, block, RF_2A4M1_SHA1_BLOCK_LEN);
	memcpy(opad_h, c.h, sizeof opad_h);

	while (done < dk_len) {
		uint8_t u1[RF_2A4M1_SHA1_DIGEST_LEN];
		uint32_t rf_2a4m1_u[5], t[5], h[5];
		size_t sl = salt_len;

		if (sl > RF_2A4M1_SHA1_BLOCK_LEN)
			sl = RF_2A4M1_SHA1_BLOCK_LEN;
		memcpy(block, salt, sl);
		block[sl]     = (uint8_t)(counter >> 24);
		block[sl + 1] = (uint8_t)(counter >> 16);
		block[sl + 2] = (uint8_t)(counter >> 8);
		block[sl + 3] = (uint8_t)counter;

		memcpy(c.h, ipad_h, sizeof ipad_h);
		c.nbits = RF_2A4M1_SHA1_BLOCK_LEN * 8;
		c.buf_len = 0;
		rf_2a4m1_sha1_sw_update(&c, block, sl + 4);
		rf_2a4m1_sha1_sw_final(&c, u1);
		for (int i = 0; i < 5; i++)
			rf_2a4m1_u[i] = ((uint32_t)u1[i * 4] << 24) | ((uint32_t)u1[i * 4 + 1] << 16) |
			       ((uint32_t)u1[i * 4 + 2] << 8) | (uint32_t)u1[i * 4 + 3];
		memcpy(h, opad_h, sizeof h);
		rf_2a4m1_sha1_compress_20(h, rf_2a4m1_u, w);
		for (int i = 0; i < 5; i++) {
			rf_2a4m1_u[i] = h[i];
			t[i] = h[i];
		}

		for (uint32_t j = 1; j < iter; j++) {
			memcpy(h, ipad_h, sizeof h);
			rf_2a4m1_sha1_compress_20(h, rf_2a4m1_u, w);
			memcpy(rf_2a4m1_u, opad_h, sizeof rf_2a4m1_u);
			rf_2a4m1_sha1_compress_20(rf_2a4m1_u, h, w);
			for (int i = 0; i < 5; i++)
				t[i] ^= rf_2a4m1_u[i];
		}

		for (int i = 0; i < 5; i++) {
			u1[i * 4]     = (uint8_t)(t[i] >> 24);
			u1[i * 4 + 1] = (uint8_t)(t[i] >> 16);
			u1[i * 4 + 2] = (uint8_t)(t[i] >> 8);
			u1[i * 4 + 3] = (uint8_t)t[i];
		}
		size_t take = dk_len - done;
		if (take > RF_2A4M1_SHA1_DIGEST_LEN)
			take = RF_2A4M1_SHA1_DIGEST_LEN;
		memcpy(out + done, u1, take);
		done += take;
		counter++;
		rf_2a4m1_crypto_wipe(u1, sizeof u1);
		rf_2a4m1_crypto_wipe(rf_2a4m1_u, sizeof rf_2a4m1_u);
		rf_2a4m1_crypto_wipe(t, sizeof t);
		rf_2a4m1_crypto_wipe(h, sizeof h);
	}
	rf_2a4m1_crypto_wipe(kbuf, sizeof kbuf);
	rf_2a4m1_crypto_wipe(block, sizeof block);
	rf_2a4m1_crypto_wipe(ipad_h, sizeof ipad_h);
	rf_2a4m1_crypto_wipe(opad_h, sizeof opad_h);
	rf_2a4m1_crypto_wipe(w, sizeof w);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
}

void rf_2a4m1_ieee80211_prf(const uint8_t *rf_2a4m1_key, size_t key_len,
                   const char *label, size_t label_len,
                   const uint8_t *data, size_t data_len,
                   uint8_t *out, size_t out_len)
{
	/* input = label || 0x00 || data || i. Bound the assembly buffer: WPA2 uses a
	 * 22-octet label + 76-octet data (2*6 MAC + 2*32 nonce), so 128 is ample. */
	uint8_t in[128];
	uint8_t r[RF_2A4M1_SHA1_DIGEST_LEN];
	size_t base = 0;
	uint8_t i = 0;
	size_t done = 0;

	memcpy(in, label, label_len);       base = label_len;
	in[base++] = 0x00;
	memcpy(in + base, data, data_len);  base += data_len;

	uint32_t ipad_h[5], opad_h[5];
	uint8_t inner[RF_2A4M1_SHA1_DIGEST_LEN];
	struct rf_2a4m1_sha1_ctx c;

	rf_2a4m1_sha1_hmac_precompute(rf_2a4m1_key, key_len, ipad_h, opad_h);
	while (done < out_len) {
		in[base] = i;
		memcpy(c.h, ipad_h, sizeof ipad_h);
		c.nbits = RF_2A4M1_SHA1_BLOCK_LEN * 8;
		c.buf_len = 0;
		rf_2a4m1_sha1_sw_update(&c, in, base + 1);
		rf_2a4m1_sha1_sw_final(&c, inner);

		memcpy(c.h, opad_h, sizeof opad_h);
		c.nbits = RF_2A4M1_SHA1_BLOCK_LEN * 8;
		c.buf_len = 0;
		rf_2a4m1_sha1_sw_update(&c, inner, RF_2A4M1_SHA1_DIGEST_LEN);
		rf_2a4m1_sha1_sw_final(&c, r);

		size_t take = out_len - done;
		if (take > RF_2A4M1_SHA1_DIGEST_LEN)
			take = RF_2A4M1_SHA1_DIGEST_LEN;
		memcpy(out + done, r, take);
		done += take;
		i++;
	}
	rf_2a4m1_crypto_wipe(ipad_h, sizeof ipad_h);
	rf_2a4m1_crypto_wipe(opad_h, sizeof opad_h);
	rf_2a4m1_crypto_wipe(inner, sizeof inner);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
	rf_2a4m1_crypto_wipe(in, sizeof in);
	rf_2a4m1_crypto_wipe(r, sizeof r);
}

static int rf_2a4m1_mac_lt(const rf_2a4m1_mac_addr *x, const rf_2a4m1_mac_addr *y)
{
	for (int i = 0; i < RF_2A4M1_ETH_ALEN; i++) {
		if (x->a[i] < y->a[i]) return 1;
		if (x->a[i] > y->a[i]) return 0;
	}
	return 0;
}

static int rf_2a4m1_nonce_lt(const uint8_t *x, const uint8_t *y)
{
	for (int i = 0; i < RF_2A4M1_WPA_NONCE_LEN; i++) {
		if (x[i] < y[i]) return 1;
		if (x[i] > y[i]) return 0;
	}
	return 0;
}

void rf_2a4m1_wpa_derive_ptk(const uint8_t pmk[RF_2A4M1_WPA_PMK_LEN],
                    const rf_2a4m1_mac_addr *aa, const rf_2a4m1_mac_addr *spa,
                    const uint8_t anonce[RF_2A4M1_WPA_NONCE_LEN],
                    const uint8_t snonce[RF_2A4M1_WPA_NONCE_LEN],
                    uint8_t ptk[RF_2A4M1_WPA_PTK_LEN])
{
	uint8_t data[2 * RF_2A4M1_ETH_ALEN + 2 * RF_2A4M1_WPA_NONCE_LEN];
	const rf_2a4m1_mac_addr *lo_m = rf_2a4m1_mac_lt(aa, spa) ? aa : spa;
	const rf_2a4m1_mac_addr *hi_m = rf_2a4m1_mac_lt(aa, spa) ? spa : aa;
	const uint8_t *lo_n = rf_2a4m1_nonce_lt(anonce, snonce) ? anonce : snonce;
	const uint8_t *hi_n = rf_2a4m1_nonce_lt(anonce, snonce) ? snonce : anonce;
	size_t p = 0;
	memcpy(data + p, lo_m->a, RF_2A4M1_ETH_ALEN); p += RF_2A4M1_ETH_ALEN;
	memcpy(data + p, hi_m->a, RF_2A4M1_ETH_ALEN); p += RF_2A4M1_ETH_ALEN;
	memcpy(data + p, lo_n, RF_2A4M1_WPA_NONCE_LEN); p += RF_2A4M1_WPA_NONCE_LEN;
	memcpy(data + p, hi_n, RF_2A4M1_WPA_NONCE_LEN); p += RF_2A4M1_WPA_NONCE_LEN;

	rf_2a4m1_ieee80211_prf(pmk, RF_2A4M1_WPA_PMK_LEN, "Pairwise key expansion", 22,
	              data, p, ptk, RF_2A4M1_WPA_PTK_LEN);
}

static const uint32_t RF_2A4M1_K256[64] RF_2A4M1_FW_SWAP32 = {
	0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
	0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
	0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
	0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
	0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
	0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
	0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
	0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
	0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
	0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
	0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static uint32_t rf_2a4m1_ror32(uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); }

static void rf_2a4m1_sha256_block(struct rf_2a4m1_sha256_ctx *c, const uint8_t *p)
{
#define RF_2A4M1_SHA256_S0(x) (rf_2a4m1_ror32((x), 2) ^ rf_2a4m1_ror32((x), 13) ^ rf_2a4m1_ror32((x), 22))
#define RF_2A4M1_SHA256_S1(x) (rf_2a4m1_ror32((x), 6) ^ rf_2a4m1_ror32((x), 11) ^ rf_2a4m1_ror32((x), 25))
#define RF_2A4M1_SHA256_CH(x, y, z)  (((x) & (y)) ^ ((~(x)) & (z)))
#define RF_2A4M1_SHA256_MAJ(x, y, z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
#define RF_2A4M1_SHA256_SIG0(x) (rf_2a4m1_ror32((x), 7) ^ rf_2a4m1_ror32((x), 18) ^ ((x) >> 3))
#define RF_2A4M1_SHA256_SIG1(x) (rf_2a4m1_ror32((x), 17) ^ rf_2a4m1_ror32((x), 19) ^ ((x) >> 10))
#define RF_2A4M1_SHA256_STEP(a, b, cc, d, e, f, g, h, kv, wv) do { \
	uint32_t _t1 = (h) + RF_2A4M1_SHA256_S1(e) + RF_2A4M1_SHA256_CH(e, f, g) + (kv) + (wv); \
	uint32_t _t2 = RF_2A4M1_SHA256_S0(a) + RF_2A4M1_SHA256_MAJ(a, b, cc); \
	(d) += _t1; \
	(h) = _t1 + _t2; \
} while (0)
#define RF_2A4M1_SHA256_EXP(i) \
	(w[(i)] += RF_2A4M1_SHA256_SIG0(w[((i) + 1) & 15]) + w[((i) + 9) & 15] + \
	           RF_2A4M1_SHA256_SIG1(w[((i) + 14) & 15]))

	uint32_t w[16];
	for (int i = 0; i < 16; i++)
		w[i] = ((uint32_t)p[4 * i] << 24) | ((uint32_t)p[4 * i + 1] << 16) |
		       ((uint32_t)p[4 * i + 2] << 8) | (uint32_t)p[4 * i + 3];

	uint32_t a = c->h[0], b = c->h[1], cc = c->h[2], d = c->h[3];
	uint32_t e = c->h[4], f = c->h[5], g = c->h[6], h = c->h[7];

	RF_2A4M1_SHA256_STEP(a, b, cc, d, e, f, g, h, RF_2A4M1_K256[0],  w[0]);
	RF_2A4M1_SHA256_STEP(h, a, b, cc, d, e, f, g, RF_2A4M1_K256[1],  w[1]);
	RF_2A4M1_SHA256_STEP(g, h, a, b, cc, d, e, f, RF_2A4M1_K256[2],  w[2]);
	RF_2A4M1_SHA256_STEP(f, g, h, a, b, cc, d, e, RF_2A4M1_K256[3],  w[3]);
	RF_2A4M1_SHA256_STEP(e, f, g, h, a, b, cc, d, RF_2A4M1_K256[4],  w[4]);
	RF_2A4M1_SHA256_STEP(d, e, f, g, h, a, b, cc, RF_2A4M1_K256[5],  w[5]);
	RF_2A4M1_SHA256_STEP(cc, d, e, f, g, h, a, b, RF_2A4M1_K256[6],  w[6]);
	RF_2A4M1_SHA256_STEP(b, cc, d, e, f, g, h, a, RF_2A4M1_K256[7],  w[7]);
	RF_2A4M1_SHA256_STEP(a, b, cc, d, e, f, g, h, RF_2A4M1_K256[8],  w[8]);
	RF_2A4M1_SHA256_STEP(h, a, b, cc, d, e, f, g, RF_2A4M1_K256[9],  w[9]);
	RF_2A4M1_SHA256_STEP(g, h, a, b, cc, d, e, f, RF_2A4M1_K256[10], w[10]);
	RF_2A4M1_SHA256_STEP(f, g, h, a, b, cc, d, e, RF_2A4M1_K256[11], w[11]);
	RF_2A4M1_SHA256_STEP(e, f, g, h, a, b, cc, d, RF_2A4M1_K256[12], w[12]);
	RF_2A4M1_SHA256_STEP(d, e, f, g, h, a, b, cc, RF_2A4M1_K256[13], w[13]);
	RF_2A4M1_SHA256_STEP(cc, d, e, f, g, h, a, b, RF_2A4M1_K256[14], w[14]);
	RF_2A4M1_SHA256_STEP(b, cc, d, e, f, g, h, a, RF_2A4M1_K256[15], w[15]);

	for (int t = 16; t < 64; t += 16) {
		RF_2A4M1_SHA256_STEP(a, b, cc, d, e, f, g, h, RF_2A4M1_K256[t + 0],  RF_2A4M1_SHA256_EXP(0));
		RF_2A4M1_SHA256_STEP(h, a, b, cc, d, e, f, g, RF_2A4M1_K256[t + 1],  RF_2A4M1_SHA256_EXP(1));
		RF_2A4M1_SHA256_STEP(g, h, a, b, cc, d, e, f, RF_2A4M1_K256[t + 2],  RF_2A4M1_SHA256_EXP(2));
		RF_2A4M1_SHA256_STEP(f, g, h, a, b, cc, d, e, RF_2A4M1_K256[t + 3],  RF_2A4M1_SHA256_EXP(3));
		RF_2A4M1_SHA256_STEP(e, f, g, h, a, b, cc, d, RF_2A4M1_K256[t + 4],  RF_2A4M1_SHA256_EXP(4));
		RF_2A4M1_SHA256_STEP(d, e, f, g, h, a, b, cc, RF_2A4M1_K256[t + 5],  RF_2A4M1_SHA256_EXP(5));
		RF_2A4M1_SHA256_STEP(cc, d, e, f, g, h, a, b, RF_2A4M1_K256[t + 6],  RF_2A4M1_SHA256_EXP(6));
		RF_2A4M1_SHA256_STEP(b, cc, d, e, f, g, h, a, RF_2A4M1_K256[t + 7],  RF_2A4M1_SHA256_EXP(7));
		RF_2A4M1_SHA256_STEP(a, b, cc, d, e, f, g, h, RF_2A4M1_K256[t + 8],  RF_2A4M1_SHA256_EXP(8));
		RF_2A4M1_SHA256_STEP(h, a, b, cc, d, e, f, g, RF_2A4M1_K256[t + 9],  RF_2A4M1_SHA256_EXP(9));
		RF_2A4M1_SHA256_STEP(g, h, a, b, cc, d, e, f, RF_2A4M1_K256[t + 10], RF_2A4M1_SHA256_EXP(10));
		RF_2A4M1_SHA256_STEP(f, g, h, a, b, cc, d, e, RF_2A4M1_K256[t + 11], RF_2A4M1_SHA256_EXP(11));
		RF_2A4M1_SHA256_STEP(e, f, g, h, a, b, cc, d, RF_2A4M1_K256[t + 12], RF_2A4M1_SHA256_EXP(12));
		RF_2A4M1_SHA256_STEP(d, e, f, g, h, a, b, cc, RF_2A4M1_K256[t + 13], RF_2A4M1_SHA256_EXP(13));
		RF_2A4M1_SHA256_STEP(cc, d, e, f, g, h, a, b, RF_2A4M1_K256[t + 14], RF_2A4M1_SHA256_EXP(14));
		RF_2A4M1_SHA256_STEP(b, cc, d, e, f, g, h, a, RF_2A4M1_K256[t + 15], RF_2A4M1_SHA256_EXP(15));
	}

	c->h[0] += a; c->h[1] += b; c->h[2] += cc; c->h[3] += d;
	c->h[4] += e; c->h[5] += f; c->h[6] += g; c->h[7] += h;
	rf_2a4m1_crypto_wipe(w, sizeof w);
#undef RF_2A4M1_SHA256_EXP
#undef RF_2A4M1_SHA256_STEP
#undef RF_2A4M1_SHA256_SIG1
#undef RF_2A4M1_SHA256_SIG0
#undef RF_2A4M1_SHA256_MAJ
#undef RF_2A4M1_SHA256_CH
#undef RF_2A4M1_SHA256_S1
#undef RF_2A4M1_SHA256_S0
}

static void rf_2a4m1_sha256_sw_init(struct rf_2a4m1_sha256_ctx *c)
{
	c->h[0] = 0x6a09e667u; c->h[1] = 0xbb67ae85u; c->h[2] = 0x3c6ef372u;
	c->h[3] = 0xa54ff53au; c->h[4] = 0x510e527fu; c->h[5] = 0x9b05688cu;
	c->h[6] = 0x1f83d9abu; c->h[7] = 0x5be0cd19u;
	c->nbits = 0;
	c->buf_len = 0;
}

static void rf_2a4m1_sha256_sw_update(struct rf_2a4m1_sha256_ctx *c, const uint8_t *data, size_t len)
{
	if (len == 0)
		return;
	c->nbits += (uint64_t)len * 8;
	if (c->buf_len > 0) {
		size_t take = RF_2A4M1_SHA256_BLOCK_LEN - c->buf_len;
		if (take > len)
			take = len;
		memcpy(c->buf + c->buf_len, data, take);
		c->buf_len += take;
		data += take;
		len -= take;
		if (c->buf_len == RF_2A4M1_SHA256_BLOCK_LEN) {
			rf_2a4m1_sha256_block(c, c->buf);
			c->buf_len = 0;
		}
	}
	while (len >= RF_2A4M1_SHA256_BLOCK_LEN) {
		rf_2a4m1_sha256_block(c, data);
		data += RF_2A4M1_SHA256_BLOCK_LEN;
		len -= RF_2A4M1_SHA256_BLOCK_LEN;
	}
	if (len > 0) {
		memcpy(c->buf, data, len);
		c->buf_len = len;
	}
}

static void rf_2a4m1_sha256_sw_final(struct rf_2a4m1_sha256_ctx *c, uint8_t out[RF_2A4M1_SHA256_DIGEST_LEN])
{
	uint64_t nbits = c->nbits;
	c->buf[c->buf_len++] = 0x80;
	if (c->buf_len > 56) {
		if (c->buf_len < RF_2A4M1_SHA256_BLOCK_LEN)
			memset(c->buf + c->buf_len, 0, RF_2A4M1_SHA256_BLOCK_LEN - c->buf_len);
		rf_2a4m1_sha256_block(c, c->buf);
		c->buf_len = 0;
	}
	if (c->buf_len < 56)
		memset(c->buf + c->buf_len, 0, 56 - c->buf_len);
	for (int i = 0; i < 8; i++)
		c->buf[56 + i] = (uint8_t)(nbits >> (8 * (7 - i)));
	rf_2a4m1_sha256_block(c, c->buf);
	for (int i = 0; i < 8; i++) {
		out[4 * i]     = (uint8_t)(c->h[i] >> 24);
		out[4 * i + 1] = (uint8_t)(c->h[i] >> 16);
		out[4 * i + 2] = (uint8_t)(c->h[i] >> 8);
		out[4 * i + 3] = (uint8_t)c->h[i];
	}
}

void rf_2a4m1_sha256_sw(const uint8_t *data, size_t len, uint8_t out[RF_2A4M1_SHA256_DIGEST_LEN])
{
	struct rf_2a4m1_sha256_ctx c;
	rf_2a4m1_sha256_sw_init(&c);
	rf_2a4m1_sha256_sw_update(&c, data, len);
	rf_2a4m1_sha256_sw_final(&c, out);
}

void rf_2a4m1_sha256_init(struct rf_2a4m1_sha256_ctx *c)                              { rf_2a4m1_sha256_sw_init(c); }

void rf_2a4m1_sha256_update(struct rf_2a4m1_sha256_ctx *c, const uint8_t *d, size_t n) { rf_2a4m1_sha256_sw_update(c, d, n); }

void rf_2a4m1_sha256_final(struct rf_2a4m1_sha256_ctx *c, uint8_t out[RF_2A4M1_SHA256_DIGEST_LEN]) { rf_2a4m1_sha256_sw_final(c, out); }

void rf_2a4m1_sha256(const uint8_t *data, size_t len, uint8_t out[RF_2A4M1_SHA256_DIGEST_LEN]) { rf_2a4m1_sha256_sw(data, len, out); }

void rf_2a4m1_hmac_sha256(const uint8_t *rf_2a4m1_key, size_t key_len,
                 const uint8_t *msg, size_t msg_len, uint8_t out[RF_2A4M1_SHA256_DIGEST_LEN])
{
	uint8_t pad[RF_2A4M1_SHA256_BLOCK_LEN];
	uint8_t inner[RF_2A4M1_SHA256_DIGEST_LEN];
	struct rf_2a4m1_sha256_ctx c;

	memset(pad, 0, sizeof pad);
	if (key_len > RF_2A4M1_SHA256_BLOCK_LEN)
		rf_2a4m1_sha256(rf_2a4m1_key, key_len, pad);        /* K' = H(K) when K longer than block */
	else if (key_len)
		memcpy(pad, rf_2a4m1_key, key_len);

	for (int i = 0; i < RF_2A4M1_SHA256_BLOCK_LEN; i++)
		pad[i] ^= 0x36u;
	rf_2a4m1_sha256_init(&c);
	rf_2a4m1_sha256_update(&c, pad, RF_2A4M1_SHA256_BLOCK_LEN);
	rf_2a4m1_sha256_update(&c, msg, msg_len);
	rf_2a4m1_sha256_final(&c, inner);

	for (int i = 0; i < RF_2A4M1_SHA256_BLOCK_LEN; i++)
		pad[i] ^= (uint8_t)(0x36u ^ 0x5cu);
	rf_2a4m1_sha256_init(&c);
	rf_2a4m1_sha256_update(&c, pad, RF_2A4M1_SHA256_BLOCK_LEN);
	rf_2a4m1_sha256_update(&c, inner, RF_2A4M1_SHA256_DIGEST_LEN);
	rf_2a4m1_sha256_final(&c, out);
	rf_2a4m1_crypto_wipe(pad, sizeof pad);
	rf_2a4m1_crypto_wipe(inner, sizeof inner);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
}

static void rf_2a4m1_sha256_hmac_precompute(const uint8_t *rf_2a4m1_key, size_t key_len,
                                   uint32_t ipad_h[8], uint32_t opad_h[8])
{
	uint8_t pad[RF_2A4M1_SHA256_BLOCK_LEN];
	struct rf_2a4m1_sha256_ctx c;

	memset(pad, 0, sizeof pad);
	if (key_len > RF_2A4M1_SHA256_BLOCK_LEN)
		rf_2a4m1_sha256_sw(rf_2a4m1_key, key_len, pad);
	else if (key_len)
		memcpy(pad, rf_2a4m1_key, key_len);

	for (int i = 0; i < RF_2A4M1_SHA256_BLOCK_LEN; i++)
		pad[i] ^= 0x36u;
	rf_2a4m1_sha256_sw_init(&c);
	rf_2a4m1_sha256_block(&c, pad);
	memcpy(ipad_h, c.h, 8 * sizeof(uint32_t));

	for (int i = 0; i < RF_2A4M1_SHA256_BLOCK_LEN; i++)
		pad[i] ^= (uint8_t)(0x36u ^ 0x5cu);
	rf_2a4m1_sha256_sw_init(&c);
	rf_2a4m1_sha256_block(&c, pad);
	memcpy(opad_h, c.h, 8 * sizeof(uint32_t));

	rf_2a4m1_crypto_wipe(pad, sizeof pad);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
}

void rf_2a4m1_hkdf_sha256_extract(const uint8_t *salt, size_t salt_len,
                         const uint8_t *ikm, size_t ikm_len, uint8_t prk[RF_2A4M1_SHA256_DIGEST_LEN])
{
	uint8_t rf_2a4m1_zero[RF_2A4M1_SHA256_DIGEST_LEN];
	if (salt == 0 || salt_len == 0) {
		memset(rf_2a4m1_zero, 0, sizeof rf_2a4m1_zero);     /* RFC 5869: absent salt = HashLen zeros */
		salt = rf_2a4m1_zero;
		salt_len = RF_2A4M1_SHA256_DIGEST_LEN;
	}
	rf_2a4m1_hmac_sha256(salt, salt_len, ikm, ikm_len, prk);   /* PRK = HMAC(salt, IKM) */
}

void rf_2a4m1_hkdf_sha256_expand(const uint8_t *prk, size_t prk_len,
                        const uint8_t *rf_2a4m1_info, size_t info_len,
                        uint8_t *out, size_t out_len)
{
	uint8_t t[RF_2A4M1_SHA256_DIGEST_LEN];
	uint8_t inner[RF_2A4M1_SHA256_DIGEST_LEN];
	struct rf_2a4m1_sha256_ctx c;
	size_t t_len = 0;
	uint8_t counter = 1;
	size_t done = 0;

	uint32_t ipad_h[8], opad_h[8];
	rf_2a4m1_sha256_hmac_precompute(prk, prk_len, ipad_h, opad_h);

	while (done < out_len) {
		/* T(i) = HMAC(PRK, T(i-1) || info || i) */
		memcpy(c.h, ipad_h, sizeof ipad_h);
		c.nbits = RF_2A4M1_SHA256_BLOCK_LEN * 8;
		c.buf_len = 0;
		if (t_len)
			rf_2a4m1_sha256_update(&c, t, t_len);
		rf_2a4m1_sha256_update(&c, rf_2a4m1_info, info_len);
		rf_2a4m1_sha256_update(&c, &counter, 1);
		rf_2a4m1_sha256_final(&c, inner);

		memcpy(c.h, opad_h, sizeof opad_h);
		c.nbits = RF_2A4M1_SHA256_BLOCK_LEN * 8;
		c.buf_len = 0;
		rf_2a4m1_sha256_update(&c, inner, RF_2A4M1_SHA256_DIGEST_LEN);
		rf_2a4m1_sha256_final(&c, t);
		t_len = RF_2A4M1_SHA256_DIGEST_LEN;
		size_t take = out_len - done;
		if (take > RF_2A4M1_SHA256_DIGEST_LEN)
			take = RF_2A4M1_SHA256_DIGEST_LEN;
		memcpy(out + done, t, take);
		done += take;
		counter++;
	}

	rf_2a4m1_crypto_wipe(ipad_h, sizeof ipad_h);
	rf_2a4m1_crypto_wipe(opad_h, sizeof opad_h);
	rf_2a4m1_crypto_wipe(inner, sizeof inner);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
	rf_2a4m1_crypto_wipe(t, sizeof t);
}

void rf_2a4m1_ieee80211_kdf_length(const uint8_t *rf_2a4m1_key, size_t key_len,
                          const char *label, size_t label_len,
                          const uint8_t *ctx, size_t ctx_len,
                          uint8_t *out, size_t out_bits)
{
	size_t out_len = (out_bits + 7) / 8;
	uint8_t len_le[2] = { (uint8_t)(out_bits & 0xff), (uint8_t)((out_bits >> 8) & 0xff) };
	uint8_t blk[RF_2A4M1_SHA256_DIGEST_LEN];
	uint8_t inner[RF_2A4M1_SHA256_DIGEST_LEN];
	struct rf_2a4m1_sha256_ctx c;
	uint16_t i = 1;
	size_t done = 0;

	uint32_t ipad_h[8], opad_h[8];
	rf_2a4m1_sha256_hmac_precompute(rf_2a4m1_key, key_len, ipad_h, opad_h);

	while (done < out_len) {
		uint8_t i_le[2] = { (uint8_t)(i & 0xff), (uint8_t)((i >> 8) & 0xff) };
		memcpy(c.h, ipad_h, sizeof ipad_h);
		c.nbits = RF_2A4M1_SHA256_BLOCK_LEN * 8;
		c.buf_len = 0;
		rf_2a4m1_sha256_update(&c, i_le, 2);
		rf_2a4m1_sha256_update(&c, (const uint8_t *)label, label_len);
		rf_2a4m1_sha256_update(&c, ctx, ctx_len);
		rf_2a4m1_sha256_update(&c, len_le, 2);
		rf_2a4m1_sha256_final(&c, inner);

		memcpy(c.h, opad_h, sizeof opad_h);
		c.nbits = RF_2A4M1_SHA256_BLOCK_LEN * 8;
		c.buf_len = 0;
		rf_2a4m1_sha256_update(&c, inner, RF_2A4M1_SHA256_DIGEST_LEN);
		rf_2a4m1_sha256_final(&c, blk);
		size_t take = out_len - done;
		if (take > RF_2A4M1_SHA256_DIGEST_LEN)
			take = RF_2A4M1_SHA256_DIGEST_LEN;
		memcpy(out + done, blk, take);
		done += take;
		i++;
	}

	rf_2a4m1_crypto_wipe(ipad_h, sizeof ipad_h);
	rf_2a4m1_crypto_wipe(opad_h, sizeof opad_h);
	rf_2a4m1_crypto_wipe(inner, sizeof inner);
	rf_2a4m1_crypto_wipe(blk, sizeof blk);
	rf_2a4m1_crypto_wipe(&c, sizeof c);

	/* mask trailing bits if out_bits is not a byte multiple (SAE uses 512, exact) */
	if (out_bits % 8) {
		unsigned rem = (unsigned)(out_bits % 8);
		out[out_len - 1] &= (uint8_t)(0xff << (8 - rem));
	}
}

static void rf_2a4m1_real_data_crypt(uint8_t *buf, size_t len, const uint8_t *tk,
                            const rf_2a4m1_mac_addr *src, uint64_t pn)
{
	struct rf_2a4m1_aes128_ctx c;
	uint8_t ctr4[64], ks4[64], dk[16];
	/* DOMAIN SEPARATION -- do not remove. The Temporal Key ALSO keys the PMF management path's
	 * CCMP (connect.c protected-Action and protected-Deauth), whose confidentiality layer is
	 * likewise AES-CTR under the SAME tk with its own counter (mgmt_tx_pn) that starts at 0 and
	 * is never reset alongside data_tx_pn. Two independent CTR streams under one key collide the
	 * instant their counter blocks do, and the only thing separating them was that CCM's first
	 * octet is 0x01 while ours is A2[0] -- which would have to be a group address to equal 0x01.
	 * That is an accident of MAC addressing, not an invariant, and it would break under a
	 * locally-administered address or any future reordering of this counter block.
	 *
	 * So derive a DISTINCT data-plane key with a one-block PRF, AES(tk, fixed domain block), and
	 * key the stream with that. The two streams are then unrelated regardless of counter layout. */
	static const uint8_t rf_2a4m1_domain[16] = {
		's','8','0','2','1','x','-','d','a','t','a','-','p','l','n',0x01 };
	if (!buf || !len || !tk || !src)
		return;
	rf_2a4m1_aes128_init(&c, tk);
	rf_2a4m1_aes128_encrypt_block(&c, rf_2a4m1_domain, dk);
	rf_2a4m1_aes128_init(&c, dk);
	for (size_t k = 0; k < 4; k++) {
		memcpy(ctr4 + k * 16, src->a, RF_2A4M1_ETH_ALEN);
		for (int i = 0; i < 6; i++)
			ctr4[k * 16 + RF_2A4M1_ETH_ALEN + i] = (uint8_t)(pn >> (8 * (5 - i)));
	}
	size_t off = 0;
	uint32_t blk = 0;
	while (off + 64 <= len) {
		for (size_t k = 0; k < 4; k++) {
			uint32_t b = blk + (uint32_t)k;
			ctr4[k * 16 + 12] = (uint8_t)(b >> 24);
			ctr4[k * 16 + 13] = (uint8_t)(b >> 16);
			ctr4[k * 16 + 14] = (uint8_t)(b >> 8);
			ctr4[k * 16 + 15] = (uint8_t)b;
		}
		rf_2a4m1_aes128_encrypt_4blocks(&c, ctr4, ks4);
		for (size_t j = 0; j < 64; j++)
			buf[off + j] ^= ks4[j];
		off += 64;
		blk += 4;
	}
	if (off < len) {
		size_t rem = len - off;
		size_t nblks = (rem + 15) / 16;
		for (size_t k = 0; k < nblks && k < 4; k++) {
			uint32_t b = blk + (uint32_t)k;
			ctr4[k * 16 + 12] = (uint8_t)(b >> 24);
			ctr4[k * 16 + 13] = (uint8_t)(b >> 16);
			ctr4[k * 16 + 14] = (uint8_t)(b >> 8);
			ctr4[k * 16 + 15] = (uint8_t)b;
		}
		if (nblks == 1)
			rf_2a4m1_aes128_encrypt_block(&c, ctr4, ks4);
		else
			rf_2a4m1_aes128_encrypt_4blocks(&c, ctr4, ks4);
		for (size_t j = 0; j < rem; j++)
			buf[off + j] ^= ks4[j];
	}
	rf_2a4m1_crypto_wipe(ctr4, sizeof ctr4);
	rf_2a4m1_crypto_wipe(ks4, sizeof ks4);
	rf_2a4m1_crypto_wipe(dk, sizeof dk);
	rf_2a4m1_crypto_wipe(&c, sizeof c);
}

static void rf_2a4m1_real_kdf(uint8_t ptk[RF_2A4M1_SME_PTK_LEN], const uint8_t *pmk,
                     const uint8_t anonce[RF_2A4M1_SME_NONCE_LEN], const uint8_t snonce[RF_2A4M1_SME_NONCE_LEN],
                     const rf_2a4m1_mac_addr *a, const rf_2a4m1_mac_addr *b)
{
	/* The on-wire 4-way nonce is now the full 32-octet Key Nonce, so pass it straight to
	 * wpa_derive_ptk — the old 8->32 zero-extend pad is gone. wpa_derive_ptk canonicalizes
	 * MAC + nonce order, so both peers agree. */
	_Static_assert(RF_2A4M1_SME_NONCE_LEN == RF_2A4M1_WPA_NONCE_LEN,
	               "4-way nonce must be the full 32-octet WPA Key Nonce");
	rf_2a4m1_wpa_derive_ptk(pmk, a, b, anonce, snonce, ptk);
}

static void rf_2a4m1_real_mic(uint8_t out[RF_2A4M1_SME_MIC_LEN], const uint8_t *kck,
                     const uint8_t *frame, size_t len)
{
	uint8_t full[RF_2A4M1_SHA1_DIGEST_LEN];
	rf_2a4m1_hmac_sha1(kck, RF_2A4M1_SME_KCK_LEN, frame, len, full);   /* HMAC-SHA1-128: first 16 octets */
	memcpy(out, full, RF_2A4M1_SME_MIC_LEN);
	rf_2a4m1_crypto_wipe(full, sizeof full);
}

static size_t rf_2a4m1_real_key_wrap(uint8_t *out, size_t out_cap, const uint8_t *kek,
                            const uint8_t *in, size_t in_len)
{
	return rf_2a4m1_aes_key_wrap(kek, in, in_len, out, out_cap);
}

static size_t rf_2a4m1_real_key_unwrap(uint8_t *out, size_t out_cap, const uint8_t *kek,
                              const uint8_t *in, size_t in_len)
{
	return rf_2a4m1_aes_key_unwrap(kek, in, in_len, out, out_cap);
}

const struct rf_2a4m1_sme_crypto rf_2a4m1_sme_crypto_real = {
	.kdf        = rf_2a4m1_real_kdf,
	.mic        = rf_2a4m1_real_mic,
	.key_wrap   = rf_2a4m1_real_key_wrap,
	.key_unwrap = rf_2a4m1_real_key_unwrap,
	.data_crypt = rf_2a4m1_real_data_crypt,
};

