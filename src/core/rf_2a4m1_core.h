// SPDX-License-Identifier: GPL-2.0
//
// rf-2a4m1 -- GPL Wi-Fi driver for MediaTek MT7601U USB silicon.
// Shared core declarations (types, constants, prototypes).
//
// Copyright (c) GenBasic.
// Licensed under the GNU General Public License, version 2.
//
// This file is machine-generated. Do not hand-edit.

// rf-2a4m1 -- GPL Wi-Fi driver for MediaTek MT7601U USB dongles.
//
// Device support (USB VID:PID match table):
//   0e8d:7601   MediaTek MT7601U
//   148f:7601   Ralink/MediaTek MT7601U
//   148f:760b   Ralink/MediaTek MT7601U (OEM)
//
// This driver is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License, version 2, as
// published by the Free Software Foundation.  MODULE_LICENSE("GPL").

#ifndef RF_2A4M1_CORE_H
#define RF_2A4M1_CORE_H

#ifdef RF_2A4M1_FREESTANDING
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
/* Host/kernel/platform-supplied primitives. */
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
#else
#include <linux/types.h>	/* uint8_t..uint64_t, bool, size_t */
#include <linux/string.h>	/* memcpy / memset */
#include <linux/spinlock.h>	/* spinlock_t / spin_lock_irqsave */
#endif
size_t rf_2a4m1_plat_random(uint8_t *buf, size_t len);
uint64_t rf_2a4m1_plat_time_ms(void);
void rf_2a4m1_plat_crit_enter(void);
void rf_2a4m1_plat_crit_exit(void);

/* -- constants (macros) -- */
#define RF_2A4M1_AES128_KEY_LEN 16
#define RF_2A4M1_AES256_KEY_LEN 32
#define RF_2A4M1_AES_BLOCK_LEN  16
#define RF_2A4M1_AIRTIME_DEFAULT_QUANTUM_US 4000u
#define RF_2A4M1_AIRTIME_DEFAULT_WEIGHT    256u
#define RF_2A4M1_AIRTIME_F_2GHZ_SIGEXT     (1u << 4)
#define RF_2A4M1_AIRTIME_F_HE_GI_16        (1u << 2)
#define RF_2A4M1_AIRTIME_F_HE_GI_32        (1u << 3)
#define RF_2A4M1_AIRTIME_F_SHORT_GI        (1u << 1)
#define RF_2A4M1_AIRTIME_F_SHORT_PREAMBLE  (1u << 0)
#define RF_2A4M1_AIRTIME_MAX_DEFICIT_US    16000
#define RF_2A4M1_AIRTIME_MAX_STAS          32u
#define RF_2A4M1_AIRTIME_MAX_WEIGHT        4096u
#define RF_2A4M1_AIRTIME_MIN_DEFICIT_US    (-32000)
#define RF_2A4M1_AIRTIME_MIN_WEIGHT        1u
#define RF_2A4M1_AIRTIME_NUM_AC            4u
#define RF_2A4M1_AMSDU_SUBFRAME_HDR_LEN 14
#define RF_2A4M1_AP_GRP_Q_MAX 64
#define RF_2A4M1_AP_M2U_ADDR_LEN 6
#define RF_2A4M1_AP_PS_FRAME_MAX   1536
#define RF_2A4M1_AP_PS_INFLIGHT_N  8
#define RF_2A4M1_AP_PS_MAX_AGE_MS  2000
#define RF_2A4M1_AP_PS_Q_MAX       64
#define RF_2A4M1_AP_PS_RETRY_CAP   16
#define RF_2A4M1_AP_PS_TIM_OCTETS  8
#define RF_2A4M1_AP_TXSTAT_EXT_RETRY_MASK	0xffu
#define AP_TXSTAT_RETRY_HIST_N		8
#define BA_MAX_WIN               64
#define BA_PARAM_AMSDU           0x0001
#define BA_PARAM_BUFSIZE_MASK    0xffc0
#define BA_PARAM_BUFSIZE_SHIFT   6
#define BA_PARAM_POLICY_IMMEDIATE 0x0002
#define BA_PARAM_TID_MASK        0x003c
#define BA_PARAM_TID_SHIFT       2
#define RF_2A4M1_BA_REL_MAX    BA_MAX_WIN
#define BA_REORDER_TIMEOUT_MS 100u
#define RF_2A4M1_BA_RX_TID_MAX 8
#define RF_2A4M1_BIP_GMAC_MIC_LEN    16
#define RF_2A4M1_BIP_GMAC_MMIE_BODY  (RF_2A4M1_BIP_KEYID_LEN + RF_2A4M1_BIP_IPN_LEN + RF_2A4M1_BIP_GMAC_MIC_LEN)
#define RF_2A4M1_BIP_GMAC_MMIE_LEN   (2 + RF_2A4M1_BIP_GMAC_MMIE_BODY)
#define RF_2A4M1_BIP_IGTK256_LEN     32
#define RF_2A4M1_BIP_IGTK_LEN        16
#define RF_2A4M1_BIP_IPN_LEN         6
#define RF_2A4M1_BIP_KEYID_LEN       2
#define RF_2A4M1_BIP_MGMT_HDR_LEN    24
#define RF_2A4M1_BIP_MIC_LEN         8
#define RF_2A4M1_BIP_MMIE_BODY       (RF_2A4M1_BIP_KEYID_LEN + RF_2A4M1_BIP_IPN_LEN + RF_2A4M1_BIP_MIC_LEN)
#define RF_2A4M1_BIP_MMIE_EID        76
#define RF_2A4M1_BIP_MMIE_LEN        (2 + RF_2A4M1_BIP_MMIE_BODY)
#define RF_2A4M1_CCMP256_MIC_LEN 16
#define RF_2A4M1_CCMP_HDR_LEN    8
#define RF_2A4M1_CCMP_MIC_LEN    8
#define CORE_TIMER_MAX_FIRES_PER_RUN 128u
#define CORE_TIMER_MAX_SLOTS 32u
#define CTR_DRBG_BLOCKLEN 16
#define CTR_DRBG_KEYLEN   16
#define CTR_DRBG_MAX_INPUT 128
#define CTR_DRBG_RESEED_INTERVAL 0x1000000000000ULL
#define CTR_DRBG_SEEDLEN  32
#define DELBA_PARAM_INITIATOR    0x0800
#define DELBA_PARAM_TID_MASK     0xf000
#define DELBA_PARAM_TID_SHIFT    12
#define RF_2A4M1_EAPOL_DESC_RSN  2
#define RF_2A4M1_EAPOL_FIXED_LEN 99
#define EAPOL_HDR_LEN          4u
#define RF_2A4M1_EAPOL_MIC_LEN   16
#define RF_2A4M1_EAPOL_TYPE_KEY         3u
#define RF_2A4M1_EAPOL_VERSION   2
#define RF_2A4M1_EDCA_ACI_MASK             0x60
#define RF_2A4M1_EDCA_ACI_SHIFT            5
#define RF_2A4M1_EDCA_AIFSN_MASK           0x0f
#define RF_2A4M1_EDCA_PARAM_BODY_LEN       18
#define RF_2A4M1_ETH_ALEN 6
#define FBC_MAX_INSNS 64u
#define RF_2A4M1_FT_ACTION_REQUEST   1
#define RF_2A4M1_FT_ACTION_RESPONSE  2
#define RF_2A4M1_FT_FTE_MIC_LEN 16
#define RF_2A4M1_FT_KEY_NAME_LEN     16
#define RF_2A4M1_FT_MDE_BODY_LEN 3
#define RF_2A4M1_FT_MDE_CAP_FT_OVER_DS  0x01
#define RF_2A4M1_FT_MDID_LEN          2
#define RF_2A4M1_FT_NAME_SALT_LEN    16
#define RF_2A4M1_FT_NONCE_LEN        32
#define RF_2A4M1_FT_PMK_R0_LEN       32
#define RF_2A4M1_FT_PMK_R1_LEN       32
#define RF_2A4M1_FT_PTK256_LEN       64
#define RF_2A4M1_FT_PTK_LEN          48
#define FT_SUBELEM_BIGTK  6
#define FT_SUBELEM_GTK    2
#define FT_SUBELEM_IGTK   4
#define RF_2A4M1_FW_CTRL_E_ACTION  (-3)
#define RF_2A4M1_FW_CTRL_E_ARG  (-5)
#define RF_2A4M1_FW_CTRL_E_NRULES  (-4)
#define RF_2A4M1_FW_CTRL_E_PATLEN  (-1)
#define RF_2A4M1_FW_CTRL_E_SPACE   (-2)
#define RF_2A4M1_FW_IDENTITY_ABI       0x0001u
#define RF_2A4M1_FW_IDENTITY_MAGIC     0x47420000u
#define RF_2A4M1_FW_IDENTITY_NWORDS    4u
#define RF_2A4M1_FW_MOD_ABI_VER    1u
#define RF_2A4M1_FW_MOD_HDR_SZ 16u
#define FW_MOD_MAX        4u
#define RF_2A4M1_FW_MOD_SCHEMA_VER 1u
#define RF_2A4M1_FW_RULE_HDR_SZ   6u
#define RF_2A4M1_FW_RULE_MAX        8u
#define RF_2A4M1_FW_RULE_PAT_MAX    8u
#define RF_2A4M1_FW_RULE_SCHEMA_VER 1u
#define RF_2A4M1_FW_RULE_WIRE_SZ  (6u + 2u * RF_2A4M1_FW_RULE_PAT_MAX)
#define RF_2A4M1_FW_SWAP32
#define RF_2A4M1_FW_WOW_CFG_AKM_OFF         32u
#define RF_2A4M1_FW_WOW_CFG_BEACONPROT_OFF  49u
#define RF_2A4M1_FW_WOW_CFG_BIGTK_IPN_OFF   58u
#define RF_2A4M1_FW_WOW_CFG_BIGTK_KEYID_OFF 51u
#define RF_2A4M1_FW_WOW_CFG_BIGTK_OFF       80u
#define RF_2A4M1_FW_WOW_CFG_CIPHER_OFF      33u
#define RF_2A4M1_FW_WOW_CFG_IGTK_IPN_OFF    52u
#define RF_2A4M1_FW_WOW_CFG_IGTK_KEYID_OFF  50u
#define RF_2A4M1_FW_WOW_CFG_IGTK_OFF        64u
#define RF_2A4M1_FW_WOW_CFG_KCK_OFF         0u
#define RF_2A4M1_FW_WOW_CFG_KEK_OFF         16u
#define RF_2A4M1_FW_WOW_CFG_KEY_LEN         16u
#define RF_2A4M1_FW_WOW_CFG_MFP_OFF         48u
#define RF_2A4M1_FW_WOW_CFG_REPLAY_OFF      40u
#define RF_2A4M1_FW_WOW_CONFIG_WIRE_LEN     48u
#define RF_2A4M1_FW_WOW_CONFIG_WIRE_WPA3R3_LEN 96u
#define FW_WOW_MASK_BYTES    ((RF_2A4M1_FW_WOW_MAX_PAT_LEN + 7u) / 8u)
#define RF_2A4M1_FW_WOW_MAX_PATTERNS  8u
#define RF_2A4M1_FW_WOW_MAX_PAT_LEN   128u
#define RF_2A4M1_FW_WOW_TRIG_4WAY_HANDSHAKE  (1u << 5)
#define RF_2A4M1_FW_WOW_TRIG_ARP_FAIL        (1u << 7)
#define RF_2A4M1_FW_WOW_TRIG_DISCONNECT      (1u << 0)
#define RF_2A4M1_FW_WOW_TRIG_EAP_IDENT_REQ   (1u << 4)
#define RF_2A4M1_FW_WOW_TRIG_GTK_REKEY_FAIL  (1u << 3)
#define RF_2A4M1_FW_WOW_TRIG_MAGIC_PKT       (1u << 1)
#define RF_2A4M1_FW_WOW_TRIG_NET_DETECT      (1u << 6)
#define RF_2A4M1_FW_WOW_TRIG_PATTERNS        (1u << 2)
#define GCMP128_TK_LEN  16
#define GCMP256_TK_LEN  32
#define GCMP_HDR_LEN    8
#define GCMP_MIC_LEN    16
#define RF_2A4M1_HAL_BAND_2G4  0x01
#define HAL_MAX_CHAINS 4
#define HAL_TX_MAX_STAGES 4
#define HT_CAP_BODY_LEN        26
#define HT_CAP_RX_STBC_SHIFT     8
#define HT_CAP_SGI_20            0x0020
#define HT_CAP_SGI_40            0x0040
#define HT_CAP_SUP_WIDTH_20_40   0x0002
#define HT_MCS_SET_LEN         16
#define HT_OPER_BODY_LEN       22
#define HT_OP_SEC_CHAN_OFFSET_MASK 0x03
#define HT_OP_STA_CHAN_WIDTH_ANY   0x04
#define HT_RA_MAX_RUNGS 16u
#define HT_SEC_CHAN_ABOVE          1
#define HT_SEC_CHAN_BELOW          3
#define RF_2A4M1_IBSS_MAX_PEERS         16u
#define RF_2A4M1_IBSS_MAX_SSID_LEN      32u
#define RF_2A4M1_IBSS_PARAMS_EID        6u
#define RF_2A4M1_IBSS_PARAMS_IE_LEN     2u
#define RF_2A4M1_MESH_CAT_SELF_PROTECTED  15
#define MESH_CLOSE_RCVD_TIMEOUT       52
#define RF_2A4M1_MESH_CONFIG_BODY 7
#define RF_2A4M1_MESH_EID_CONFIG          113
#define RF_2A4M1_MESH_EID_ID              114
#define RF_2A4M1_MESH_EID_PEERING_MGMT    117
#define RF_2A4M1_MESH_EID_PERR            132
#define RF_2A4M1_MESH_EID_PREP            131
#define RF_2A4M1_MESH_EID_PREQ            130
#define MESH_EID_RANN            126
#define MESH_HWMP_ARITH_SHIFT     8
#define RF_2A4M1_MESH_HWMP_DISC_CACHE 16
#define RF_2A4M1_MESH_HWMP_MAX_DESTS       4
#define RF_2A4M1_MESH_HWMP_MAX_METRIC      0xffffffffu
#define RF_2A4M1_MESH_HWMP_MAX_SN_DELTA 32
#define RF_2A4M1_MESH_HWMP_MAX_TARGETS     4
#define MESH_HWMP_TEST_FRAME_LEN  8192
#define RF_2A4M1_MESH_MAX_ID_LEN 32
#define RF_2A4M1_MESH_MAX_PATHS 16
#define RF_2A4M1_MESH_MPM_DEFAULT_MAX_RETRIES  3
#define RF_2A4M1_MESH_MPM_PROTO_MPM   0
#define RF_2A4M1_MESH_PMK_LEN 16
#define RF_2A4M1_MESH_PREQ_FLAG_ADDR_EXT   0x40
#define RF_2A4M1_MESH_PREQ_TARGET_TO       0x01
#define RF_2A4M1_MESH_PREQ_TARGET_USN      0x04
#define RF_2A4M1_MESH_SP_ACT_CLOSE        3
#define RF_2A4M1_MESH_SP_ACT_CONFIRM      2
#define RF_2A4M1_MESH_SP_ACT_OPEN         1
#define RF_2A4M1_MGMT_HDR_LEN 24
#define RF_2A4M1_MGMT_HTC_LEN  4
#define RF_2A4M1_MGMT_SSID_MAX 32
#define MT7601U_PAD_ERR             (-1)
#define MT7601U_PAD_NONE             0
#define MT7601U_PAD_REFUSE_SHORT     4
#define MT7601U_PAD_REMOVED          1
#define MT7601U_PAD_REMOVED_ALIGN    2
#define MT7601U_PAD_REMOVED_NOZERO   3
#define MT7601U_PAD_RULE_TRUST       1
#define MT7601U_PAD_RULE_VERIFY      0
#define MT7601U_RXWI_SIZE 28
#define MT7601U_TXWI_SIZE 20
#define MT7601U_USB_MAX_FRAME  2048
#define MT_DMA_FCE_LEN   4
#define MT_DMA_HDRS      8
#define MT_DMA_HDR_LEN   4
#define MT_INFO_TYPE_PACKET 0
#define MT_MSG_PORT_WLAN    0
#define MT_PHY_TYPE_CCK   0
#define MT_PHY_TYPE_HT    2
#define MT_PHY_TYPE_HT_GF 3
#define MT_PHY_TYPE_OFDM  1
#define MT_QSEL_EDCA        2
#define MT_RATE_BW_40        0x0080
#define MT_RATE_MCS_MASK     0x007f
#define MT_RATE_PHY_MASK     0xc000
#define MT_RATE_PHY_SHIFT    14
#define MT_RATE_SGI          0x0100
#define MT_RATE_STBC_MASK    0x0600
#define MT_RATE_STBC_SHIFT   9
#define MT_RXD_INFO_LEN_MASK   0x00003fffu
#define MT_RXD_PKT_INFO_80211  0x00080000u
#define MT_RXINFO_AMPDU    0x00008000u
#define MT_RXINFO_CRCERR   0x00000100u
#define MT_RXINFO_DECRYPT  0x00010000u
#define MT_RXINFO_ICVERR   0x00000200u
#define MT_RXINFO_L2PAD    0x00004000u
#define MT_RXINFO_MICERR   0x00000400u
#define MT_RXWI_CTL_BSS_IDX_MASK  0x00001c00u
#define MT_RXWI_CTL_BSS_IDX_SHIFT 10
#define MT_RXWI_CTL_KEY_IDX_MASK  0x00000300u
#define MT_RXWI_CTL_KEY_IDX_SHIFT 8
#define MT_RXWI_CTL_MPDU_LEN_MASK  0x0fff0000u
#define MT_RXWI_CTL_MPDU_LEN_SHIFT 16
#define MT_RXWI_CTL_TID_MASK      0xf0000000u
#define MT_RXWI_CTL_TID_SHIFT     28
#define MT_RXWI_CTL_WCID_MASK     0x000000ffu
#define MT_RXWI_GAIN_LNA_ID_SHIFT  6
#define MT_RXWI_GAIN_RSSI_VAL_MASK 0x3f
#define MT_RXWI_OFF_CTL      4
#define MT_RXWI_OFF_FREQ_OFF 19
#define MT_RXWI_OFF_GAIN     18
#define MT_RXWI_OFF_RATE     10
#define MT_RXWI_OFF_RXINFO   0
#define MT_RXWI_OFF_SNR      16
#define MT_TXD_INFO_DPORT_SHIFT    27
#define MT_TXD_INFO_LEN_MASK       0x0000ffffu
#define MT_TXD_INFO_TYPE_SHIFT     30
#define MT_TXD_PKT_INFO_80211      0x00080000u
#define MT_TXD_PKT_INFO_QSEL_SHIFT 25
#define MT_TXD_PKT_INFO_WIV        0x01000000u
#define MT_TXS_FIFO_ACKREQ      0x00000080u
#define MT_TXS_FIFO_AGGR        0x00000040u
#define MT_TXS_FIFO_PID_MASK    0x0000001eu
#define MT_TXS_FIFO_PID_SHIFT   1
#define MT_TXS_FIFO_RATE_MASK   0xffff0000u
#define MT_TXS_FIFO_RATE_SHIFT  16
#define MT_TXS_FIFO_SUCCESS     0x00000020u
#define MT_TXS_FIFO_VALID       0x00000001u
#define MT_TXS_FIFO_WCID_MASK   0x0000ff00u
#define MT_TXS_FIFO_WCID_SHIFT  8
#define MT_TXWI_ACK_CTL_NSEQ  0x02
#define MT_TXWI_ACK_CTL_REQ   0x01
#define MT_TXWI_FLAGS_AMPDU   0x0010
#define MT_TXWI_LEN_BYTE_MASK  0x0fff
#define MT_TXWI_LEN_PKTID_MASK  0xf000
#define MT_TXWI_LEN_PKTID_SHIFT 12
#define MT_TXWI_OFF_ACK_CTL  4
#define MT_TXWI_OFF_EIV      12
#define MT_TXWI_OFF_FLAGS    0
#define MT_TXWI_OFF_IV       8
#define MT_TXWI_OFF_LEN      6
#define MT_TXWI_OFF_RATE     2
#define MT_TXWI_OFF_WCID     5
#define RF_2A4M1_MULTIVIF_DEFAULT_DWELL_MS   50u
#define RF_2A4M1_MULTIVIF_MAX_VIFS           4u
#define MULTIVIF_TBTT_GUARD_MS      10u
#define RF_2A4M1_P256_COORD_LEN  32
#define RF_2A4M1_P256_POINT_LEN  64
#define RF_2A4M1_P256_SCALAR_LEN 32
#define RF_2A4M1_PMF_ACTION_HT                 7
#define RF_2A4M1_PMF_ACTION_PUBLIC             4
#define RF_2A4M1_PMF_ACTION_SA_QUERY           8
#define RF_2A4M1_PMF_ACTION_SELF_PROTECTED   15
#define RF_2A4M1_PMF_ACTION_UNPROTECTED_DMG  20
#define RF_2A4M1_PMF_ACTION_UNPROTECTED_S1G  23
#define RF_2A4M1_PMF_ACTION_UNPROTECTED_WNM   11
#define RF_2A4M1_PMF_ACTION_VENDOR_SPECIFIC  127
#define RF_2A4M1_PMF_ACTION_VHT              21
#define RF_2A4M1_PMF_AKM_OWE            18
#define RF_2A4M1_PMF_AKM_PSK             2
#define RF_2A4M1_PMF_AKM_SAE             8
#define RF_2A4M1_PMF_BIGTK_KDE_DATATYPE 14
#define RF_2A4M1_PMF_CIPHER_CCMP128      4
#define RF_2A4M1_PMF_CIPHER_CCMP256     10
#define RF_2A4M1_PMF_CIPHER_GCMP128      8
#define RF_2A4M1_PMF_CIPHER_GCMP256      9
#define RF_2A4M1_PMF_EID_EXTENSION       255
#define RF_2A4M1_PMF_EID_EXT_OCI          54
#define RF_2A4M1_PMF_EID_RSN            48
#define RF_2A4M1_PMF_EID_TIMEOUT_INTERVAL       56
#define RF_2A4M1_PMF_IGTK_KDE_DATATYPE 9
#define RF_2A4M1_PMF_OCI_KDE_DATATYPE     13
#define RF_2A4M1_PMF_OCI_LEN               3
#define RF_2A4M1_PMF_RSN_CAP_MFPC   0x0080
#define RF_2A4M1_PMF_RSN_CAP_MFPR   0x0040
#define RF_2A4M1_PMF_RSN_CAP_OCVC       0x4000
#define RF_2A4M1_PMF_SA_QUERY_LEN       4
#define RF_2A4M1_PMF_SA_QUERY_REQUEST   0
#define RF_2A4M1_PMF_SA_QUERY_RESPONSE  1
#define RF_2A4M1_PMF_STATUS_COMEBACK             30
#define RF_2A4M1_PMF_STATUS_MFP_VIOLATION        31
#define RF_2A4M1_PMF_STATUS_SUCCESS              0
#define RF_2A4M1_PMF_STYPE_ACTION     13
#define RF_2A4M1_PMF_STYPE_ACTION_NOACK 14
#define PMF_STYPE_BEACON        8
#define RF_2A4M1_PMF_STYPE_DEAUTH     12
#define RF_2A4M1_PMF_STYPE_DISASSOC   10
#define RF_2A4M1_PMF_TD_KDE_DATATYPE 8
#define RF_2A4M1_PMF_TIMEOUT_TYPE_ASSOC_COMEBACK 3
#define RF_2A4M1_PMF_WFA_OUI_0 0x50
#define RF_2A4M1_PMF_WFA_OUI_1 0x6f
#define RF_2A4M1_PMF_WFA_OUI_2 0x9a
#define PMKSA_BSSID_LEN		6u
#define PMKSA_CACHE_MAX		16u
#define PMKSA_PMKID_LEN		16u
#define PMKSA_PMK_MAX_LEN	48u
#define RF_2A4M1_PNO_MAX_MATCHSETS  16u
#define RF_2A4M1_PNO_MAX_PLANS      8u
#define RF_2A4M1_PNO_MAX_RESULTS    32u
#define RF_2A4M1_PNO_MAX_SSID_LEN   32u
#define RF_2A4M1_PN_REPLAY_NONQOS 16
#define RF_2A4M1_PN_REPLAY_PN_MAX 0xffffffffffffULL
#define RF_2A4M1_PN_REPLAY_TIDS   17
#define PSPOLL_AID_TOP2           0xc000
#define RF_2A4M1_PSPOLL_FC                 0x00a4
#define RF_2A4M1_PSPOLL_LEN                16
#define RF_2A4M1_QOS_ACTION_ADDTS_REQ      0
#define RF_2A4M1_QOS_ACTION_ADDTS_RSP      1
#define RF_2A4M1_QOS_ACTION_DELTS          2
#define RF_2A4M1_QOS_AC_COUNT 4
#define RF_2A4M1_QOS_ADM_DEFAULT_AC_LIMIT  0x8000u
#define RF_2A4M1_QOS_ADM_MAX_TS 16
#define QOS_INFO_UAPSD_BE         0x08
#define QOS_INFO_UAPSD_BK         0x04
#define QOS_INFO_UAPSD_VI         0x02
#define QOS_INFO_UAPSD_VO         0x01
#define RIC_EID_DESCRIPTOR   75
#define RF_2A4M1_RIC_EID_RDE          57
#define RF_2A4M1_RIC_MAX_RESOURCES     4
#define RF_2A4M1_RIC_RDE_BODY_LEN      4
#define RF_2A4M1_RIC_STATUS_DENIED     1
#define RF_2A4M1_RIC_STATUS_SUCCESS    0
#define RF_2A4M1_ROAM_CAT_FT           6
#define ROAM_CAT_RADIO_MEAS   5
#define RF_2A4M1_ROAM_EID_FAST_BSS_TRANS  55
#define ROAM_EID_MEAS_REPORT    39
#define ROAM_EID_MEAS_REQUEST   38
#define RF_2A4M1_ROAM_EID_MOBILITY_DOMAIN 54
#define ROAM_EID_NEIGHBOR_REPORT 52
#define ROAM_EID_RM_ENABLED_CAPS 70
#define ROAM_EID_TPC_REPORT     35
#define RRM_ACT_LINK_MEAS_REP    3
#define RRM_ACT_LINK_MEAS_REQ    2
#define RRM_ACT_MEAS_REPORT      1
#define RRM_ACT_MEAS_REQUEST     0
#define RRM_ACT_NEIGHBOR_REP     5
#define RRM_ACT_NEIGHBOR_REQ     4
#define RRM_BEACON_MODE_ACTIVE   1
#define RRM_BEACON_MODE_TABLE    2
#define RRM_CAP_LEN 5
#define RRM_MEAS_TYPE_BEACON     5
#define RRM_NEIGHBOR_MAX 8
#define RRM_NRI_REACHABLE       0x0003
#define RRM_NRI_REACH_UNKNOWN   0x0002
#define RRM_NR_FIXED_LEN 13
#define RRM_REPORT_MODE_INCAPABLE 0x02
#define RRM_REPORT_MODE_REFUSED   0x04
#define RF_2A4M1_SAE_AC_TOKEN_LEN                  32
#define SAE_CONFIRM_LEN        32
#define SAE_ELEMENT_LEN        64
#define RF_2A4M1_SAE_GROUP_19         19
#define RF_2A4M1_SAE_KEY_LEN 32
#define SAE_SCALAR_LEN         32
#define SEQ_MOD                  4096
#define RF_2A4M1_SHA1_BLOCK_LEN  64
#define RF_2A4M1_SHA1_DIGEST_LEN 20
#define RF_2A4M1_SHA256_BLOCK_LEN  64
#define RF_2A4M1_SHA256_DIGEST_LEN 32
#define RF_2A4M1_SME_ACTION_BODY_MAX 200
#define SME_AP_AUTH_TIMEOUT_DEFAULT 10u
#define RF_2A4M1_SME_ASSOC_RSNE_MAX 255
#define RF_2A4M1_SME_DATA_MAX  64
#define RF_2A4M1_SME_FRAME_MAX 448
#define RF_2A4M1_SME_GTK256_LEN 32
#define RF_2A4M1_SME_GTK_LEN    16
#define RF_2A4M1_SME_KCK_LEN   16
#define RF_2A4M1_SME_KCK_OFF    0
#define RF_2A4M1_SME_KDE_MAX   256
#define RF_2A4M1_SME_KEK_OFF    16
#define RF_2A4M1_SME_KI_ACK       0x0080
#define RF_2A4M1_SME_KI_ENCRYPTED 0x1000
#define SME_KI_INSTALL   0x0040
#define RF_2A4M1_SME_KI_M1  (RF_2A4M1_SME_KI_VER_AES | RF_2A4M1_SME_KI_PAIRWISE | RF_2A4M1_SME_KI_ACK)
#define RF_2A4M1_SME_KI_M2  (RF_2A4M1_SME_KI_VER_AES | RF_2A4M1_SME_KI_PAIRWISE | RF_2A4M1_SME_KI_MIC)
#define RF_2A4M1_SME_KI_M3  (RF_2A4M1_SME_KI_VER_AES | RF_2A4M1_SME_KI_PAIRWISE | SME_KI_INSTALL | RF_2A4M1_SME_KI_ACK | RF_2A4M1_SME_KI_MIC | RF_2A4M1_SME_KI_SECURE | RF_2A4M1_SME_KI_ENCRYPTED)
#define RF_2A4M1_SME_KI_M4  (RF_2A4M1_SME_KI_VER_AES | RF_2A4M1_SME_KI_PAIRWISE | RF_2A4M1_SME_KI_MIC | RF_2A4M1_SME_KI_SECURE)
#define RF_2A4M1_SME_KI_MIC       0x0100
#define RF_2A4M1_SME_KI_PAIRWISE  0x0008
#define RF_2A4M1_SME_KI_SECURE    0x0200
#define RF_2A4M1_SME_KI_VER_AES   0x0002
#define RF_2A4M1_SME_KI_VER_AKM   0x0000
#define RF_2A4M1_SME_MIC_LEN   16
#define RF_2A4M1_SME_NONCE_LEN 32
#define RF_2A4M1_SME_PMK_LEN   32
#define RF_2A4M1_SME_PTK256_LEN 64
#define RF_2A4M1_SME_PTK_LEN    48
#define RF_2A4M1_SME_SAE_RETX_INTERVAL_MS 1000
#define RF_2A4M1_SME_SAE_RETX_MAX 3
#define RF_2A4M1_SME_TK256_LEN  32
#define RF_2A4M1_SME_TK_LEN     16
#define RF_2A4M1_SME_TK_OFF     32
#define RF_2A4M1_SURVEY_MAX_CHANNELS 40u
#define TDLS_ACT_DISCOVERY_REQ   10
#define RF_2A4M1_TDLS_ACT_SETUP_CONFIRM   2
#define RF_2A4M1_TDLS_ACT_SETUP_REQ       0
#define RF_2A4M1_TDLS_ACT_SETUP_RESP      1
#define RF_2A4M1_TDLS_ACT_TEARDOWN        3
#define RF_2A4M1_TDLS_CATEGORY            12
#define RF_2A4M1_TDLS_EID_FTIE             55
#define RF_2A4M1_TDLS_EID_LINK_ID          101
#define RF_2A4M1_TDLS_EID_TIMEOUT_INTERVAL 56
#define RF_2A4M1_TDLS_FTIE_FIXED   82
#define RF_2A4M1_TDLS_LINK_ID_BODY 18
#define RF_2A4M1_TDLS_MIC_LEN      16
#define RF_2A4M1_TDLS_MIC_SEQ_CONFIRM  3
#define RF_2A4M1_TDLS_MIC_SEQ_RESP     2
#define RF_2A4M1_TDLS_MIC_SEQ_TEARDOWN 4
#define RF_2A4M1_TDLS_NONCE_LEN    32
#define RF_2A4M1_TDLS_PAYLOAD_TYPE        0x02
#define TDLS_PUBLIC_ACT_DISC_RESP 14
#define TDLS_PUBLIC_CATEGORY     4
#define RF_2A4M1_TDLS_TIE_BODY     5
#define RF_2A4M1_TDLS_TIE_TYPE_KEY_LIFETIME 2
#define RF_2A4M1_TDLS_TPK256_LEN   (RF_2A4M1_TDLS_TPK_KCK_LEN + TDLS_TPK_TK256_LEN)
#define RF_2A4M1_TDLS_TPK_KCK_LEN  16
#define RF_2A4M1_TDLS_TPK_LEN      (RF_2A4M1_TDLS_TPK_KCK_LEN + TDLS_TPK_TK_LEN)
#define TDLS_TPK_TK256_LEN 32
#define TDLS_TPK_TK_LEN   16
#define RF_2A4M1_TSPEC_BODY_LEN            55
#define RF_2A4M1_TXPWR_2G_CH_MAX       14u
#define RF_2A4M1_TXPWR_5G_SUBBANDS     4u
#define RF_2A4M1_TXPWR_QDBM(dbm)       ((int32_t)(dbm) * 4)
#define RF_2A4M1_WDS_ETH_HDR_LEN        14u
#define RF_2A4M1_WDS_FC_FROMDS          0x0200u
#define RF_2A4M1_WDS_FC_SUBTYPE_QOS     0x0080u
#define RF_2A4M1_WDS_FC_TODS            0x0100u
#define RF_2A4M1_WDS_FC_TYPE_DATA       0x0008u
#define WDS_FDB_SIZE           32u
#define RF_2A4M1_WDS_HDR_LEN            30u
#define RF_2A4M1_WDS_LLC_SNAP_LEN       8u
#define WDS_MAX_PEERS          16u
#define RF_2A4M1_WDS_QOS_HDR_LEN        32u
#define WLAN_ACTION_BLOCK_ACK    3
#define RF_2A4M1_WLAN_ACTION_CAT_QOS       1
#define RF_2A4M1_WLAN_AUTH_OPEN       0
#define RF_2A4M1_WLAN_AUTH_SAE        3
#define WLAN_BA_ACTION_ADDBA_REQ 0
#define WLAN_BA_ACTION_ADDBA_RSP 1
#define WLAN_BA_ACTION_DELBA     2
#define RF_2A4M1_WLAN_CAPABILITY_ESS      0x0001
#define RF_2A4M1_WLAN_CAPABILITY_PRIVACY  0x0010
#define RF_2A4M1_WLAN_CAPABILITY_SHORT_PREAMBLE 0x0020
#define RF_2A4M1_WLAN_EID_DS_PARAMS   3
#define RF_2A4M1_WLAN_EID_EDCA_PARAM_SET   12
#define RF_2A4M1_WLAN_EID_EXTENSION   255
#define RF_2A4M1_WLAN_EID_EXT_ANTI_CLOGGING_TOKEN  93
#define RF_2A4M1_WLAN_EID_EXT_OWE_DH_PARAM 32
#define WLAN_EID_HT_CAP        45
#define WLAN_EID_HT_OPERATION  61
#define RF_2A4M1_WLAN_EID_RSN         48
#define RF_2A4M1_WLAN_EID_SSID        0
#define RF_2A4M1_WLAN_EID_SUPP_RATES  1
#define RF_2A4M1_WLAN_EID_TSPEC            13
#define RF_2A4M1_WLAN_EID_VENDOR_SPECIFIC  221
#define RF_2A4M1_WLAN_FC_FROMDS 0x0200
#define RF_2A4M1_WLAN_FC_ORDER  0x8000
#define RF_2A4M1_WLAN_FC_STYPE_ACTION     13
#define RF_2A4M1_WLAN_FC_STYPE_ASSOC_REQ  0
#define RF_2A4M1_WLAN_FC_STYPE_ASSOC_RESP 1
#define RF_2A4M1_WLAN_FC_STYPE_AUTH       11
#define RF_2A4M1_WLAN_FC_STYPE_BEACON     8
#define WLAN_FC_STYPE_DEAUTH     12
#define RF_2A4M1_WLAN_FC_STYPE_PROBE_REQ  4
#define RF_2A4M1_WLAN_FC_STYPE_PROBE_RESP 5
#define RF_2A4M1_WLAN_FC_STYPE_REASSOC_REQ  2
#define RF_2A4M1_WLAN_FC_STYPE_REASSOC_RESP 3
#define RF_2A4M1_WLAN_FC_TODS   0x0100
#define RF_2A4M1_WLAN_FC_TYPE_MGMT        0
#define RF_2A4M1_WLAN_STATUS_ANTI_CLOGGING_TOKEN   76
#define WLAN_STATUS_REQUEST_DECLINED 37
#define RF_2A4M1_WLAN_STATUS_SAE_HASH_TO_ELEMENT   126
#define RF_2A4M1_WLAN_STATUS_SUCCESS               0
#define RF_2A4M1_WMM_INFO_BODY_LEN         7
#define RF_2A4M1_WMM_OUI_0                 0x00
#define RF_2A4M1_WMM_OUI_1                 0x50
#define RF_2A4M1_WMM_OUI_2                 0xf2
#define RF_2A4M1_WMM_OUI_SUBTYPE_INFO      0
#define RF_2A4M1_WMM_OUI_SUBTYPE_PARAM     1
#define RF_2A4M1_WMM_OUI_TYPE              2
#define RF_2A4M1_WMM_PARAM_BODY_LEN        24
#define RF_2A4M1_WMM_VERSION               1
#define WNM_GTK_MAX_LEN 32
#define WNM_GTK_RSC_LEN  8
#define WNM_SLEEP_ACTION_ENTER   0
#define WNM_SLEEP_ACTION_EXIT    1
#define WNM_SLEEP_STATUS_ACCEPT          0
#define WNM_SLEEP_STATUS_DENIED_KEY      4
#define WNM_SLEEP_STATUS_UPDATE          1
#define RF_2A4M1_WPA_NONCE_LEN 32
#define RF_2A4M1_WPA_PMK_LEN   32
#define RF_2A4M1_WPA_PTK_LEN   48

/* -- forward declarations -- */
struct mt7601u_cal_backend;
struct mt7601u_hal;
struct rf_2a4m1_aes128_ctx;
struct rf_2a4m1_aes256_ctx;
struct rf_2a4m1_airtime_sched;
struct rf_2a4m1_airtime_sta;
struct rf_2a4m1_airtime_tx_spec;
struct rf_2a4m1_amsdu_builder;
struct rf_2a4m1_amsdu_reader;
struct rf_2a4m1_ap_m2u_sta;
struct rf_2a4m1_ap_ps_frame;
struct rf_2a4m1_ap_ps_group;
struct rf_2a4m1_ap_ps_sta;
struct rf_2a4m1_ap_txstat;
struct rf_2a4m1_ba_agreement;
struct rf_2a4m1_ba_rx_session;
struct rf_2a4m1_beacon_info;
struct rf_2a4m1_chan_def;
struct rf_2a4m1_channel_survey;
struct rf_2a4m1_channel_survey_table;
struct rf_2a4m1_core_timer_slot;
struct rf_2a4m1_core_timer_table;
struct rf_2a4m1_cqm_ctx;
struct rf_2a4m1_ctr_drbg;
struct rf_2a4m1_edca_ac;
struct rf_2a4m1_edca_ac_rec;
struct rf_2a4m1_edca_param;
struct rf_2a4m1_ft_action_req;
struct rf_2a4m1_ft_action_resp;
struct rf_2a4m1_ft_fte;
struct rf_2a4m1_fw_ctrl_caps;
struct rf_2a4m1_fw_ctrl_wow_pat;
struct rf_2a4m1_fw_ctrl_wow_pmf;
struct rf_2a4m1_fw_fbc_prog;
struct rf_2a4m1_fw_mod_engine;
struct rf_2a4m1_fw_mod_info;
struct rf_2a4m1_fw_mod_slot;
struct rf_2a4m1_fw_rule;
struct rf_2a4m1_fw_rule_table;
struct rf_2a4m1_fw_wow_pat_ctx;
struct rf_2a4m1_fw_wow_pattern;
struct rf_2a4m1_fw_wow_wakeup;
struct rf_2a4m1_gcmp_replay;
struct rf_2a4m1_hal;
struct rf_2a4m1_hal_caps;
struct rf_2a4m1_hal_cfg;
struct rf_2a4m1_hal_coex_ops;
struct rf_2a4m1_hal_ops;
struct rf_2a4m1_hal_tx_rate_stage;
struct rf_2a4m1_hal_tx_status;
struct rf_2a4m1_ht_cap;
struct rf_2a4m1_ht_op_chan;
struct rf_2a4m1_ht_oper;
struct rf_2a4m1_ht_ra;
struct rf_2a4m1_ht_ra_cfg;
struct rf_2a4m1_ht_rc;
struct rf_2a4m1_ibss_peer;
struct rf_2a4m1_ibss_state;
struct rf_2a4m1_ie_reader;
struct rf_2a4m1_ie_writer;
struct rf_2a4m1_key;
struct rf_2a4m1_lmac_cfg;
struct rf_2a4m1_mesh_close_frame;
struct rf_2a4m1_mesh_config;
struct rf_2a4m1_mesh_confirm_frame;
struct rf_2a4m1_mesh_hwmp;
struct rf_2a4m1_mesh_hwmp_disc;
struct rf_2a4m1_mesh_id;
struct rf_2a4m1_mesh_open_frame;
struct rf_2a4m1_mesh_path;
struct rf_2a4m1_mesh_path_table;
struct rf_2a4m1_mesh_peer;
struct rf_2a4m1_mesh_peering_ie;
struct rf_2a4m1_mesh_perr;
struct rf_2a4m1_mesh_perr_dest;
struct rf_2a4m1_mesh_prep;
struct rf_2a4m1_mesh_preq;
struct rf_2a4m1_mesh_preq_target;
struct rf_2a4m1_mesh_rann;
struct rf_2a4m1_mgmt_hdr;
struct rf_2a4m1_mpdu;
struct rf_2a4m1_multivif_sched;
struct rf_2a4m1_multivif_slot;
struct rf_2a4m1_multivif_switch_evt;
struct rf_2a4m1_pmf_igtk;
struct rf_2a4m1_pmf_oci;
struct rf_2a4m1_pmf_rsne_info;
struct rf_2a4m1_pmf_sa_query;
struct rf_2a4m1_pmksa_cache;
struct rf_2a4m1_pmksa_entry;
struct rf_2a4m1_pn_replay;
struct rf_2a4m1_pno_ctx;
struct rf_2a4m1_pno_matchset;
struct rf_2a4m1_pno_plan;
struct rf_2a4m1_pno_result;
struct rf_2a4m1_pno_roam_cand;
struct rf_2a4m1_qos_admission;
struct rf_2a4m1_qos_ctrl;
struct rf_2a4m1_rd;
struct rf_2a4m1_reorder_buf;
struct rf_2a4m1_rf_freq_cal;
struct rf_2a4m1_rf_tssi_loop;
struct rf_2a4m1_ric_descriptor;
struct rf_2a4m1_ric_rde;
struct rf_2a4m1_ric_request;
struct rf_2a4m1_ric_response;
struct rf_2a4m1_rrm_beacon_report;
struct rf_2a4m1_rrm_beacon_req;
struct rf_2a4m1_rrm_heard;
struct rf_2a4m1_rrm_link_report;
struct rf_2a4m1_rrm_live;
struct rf_2a4m1_rrm_neighbor;
struct rf_2a4m1_rrm_neighbor_table;
struct rf_2a4m1_rrm_sta;
struct rf_2a4m1_rxinfo;
struct rf_2a4m1_sae;
struct rf_2a4m1_sae_commit;
struct rf_2a4m1_sae_confirm;
struct rf_2a4m1_sha1_ctx;
struct rf_2a4m1_sha256_ctx;
struct rf_2a4m1_sme;
struct rf_2a4m1_sme_crypto;
struct rf_2a4m1_sme_ft;
struct rf_2a4m1_sme_radio;
struct rf_2a4m1_sme_tdls;
struct rf_2a4m1_sme_timer_cfg;
struct rf_2a4m1_sme_timers;
struct rf_2a4m1_sme_wnm;
struct rf_2a4m1_sta_cfg;
struct rf_2a4m1_tdls_discovery_req;
struct rf_2a4m1_tdls_discovery_resp;
struct rf_2a4m1_tdls_ftie;
struct rf_2a4m1_tdls_link_id;
struct rf_2a4m1_tdls_peer;
struct rf_2a4m1_tdls_setup_confirm;
struct rf_2a4m1_tdls_setup_req;
struct rf_2a4m1_tdls_setup_resp;
struct rf_2a4m1_tdls_teardown;
struct rf_2a4m1_tim;
struct rf_2a4m1_ts_admission;
struct rf_2a4m1_ts_info;
struct rf_2a4m1_tspec;
struct rf_2a4m1_tx_params;
struct rf_2a4m1_txpwr_ctx;
struct rf_2a4m1_wds_fdb_entry;
struct rf_2a4m1_wds_hdr;
struct rf_2a4m1_wds_peer;
struct rf_2a4m1_wds_table;
struct rf_2a4m1_wnm_gtk;
struct rf_2a4m1_wnm_sleep_ap;
struct rf_2a4m1_wnm_sleep_elem;
struct rf_2a4m1_wnm_sleep_req;
struct rf_2a4m1_wnm_sleep_resp;
struct rf_2a4m1_wnm_sleep_sta;
struct rf_2a4m1_wr;

/* -- types -- */
typedef struct { uint8_t a[RF_2A4M1_ETH_ALEN]; } rf_2a4m1_mac_addr;
typedef enum {
	RF_2A4M1_S8021X_OK         =  0,
	RF_2A4M1_S8021X_ERR_INVAL  = -1,    
	RF_2A4M1_S8021X_ERR_NOSPACE= -2,    
	RF_2A4M1_S8021X_ERR_STATE  = -3,    
	RF_2A4M1_S8021X_ERR_NOTFOUND= -4,   
	RF_2A4M1_S8021X_ERR_REJECTED= -5,   
	 
	RF_2A4M1_S8021X_ERR_NOENTROPY= -6,
} rf_2a4m1_s8021x_status;
enum rf_2a4m1_hal_gen { RF_2A4M1_HAL_GEN_LEGACY = 0, RF_2A4M1_HAL_GEN_HT = 4};
enum rf_2a4m1_hal_phy_mode {
	RF_2A4M1_HAL_PHY_CCK = 0,    
	RF_2A4M1_HAL_PHY_OFDM,       
	RF_2A4M1_HAL_PHY_HT,         
	RF_2A4M1_HAL_PHY_VHT,        
	RF_2A4M1_HAL_PHY_HE,         
	RF_2A4M1_HAL_PHY_EHT,        
};
enum rf_2a4m1_hal_cal { RF_2A4M1_HAL_CAL_ALL = 0, RF_2A4M1_HAL_CAL_RF, RF_2A4M1_HAL_CAL_RX_DCOC, RF_2A4M1_HAL_CAL_TX_LO, RF_2A4M1_HAL_CAL_TEMP };
enum rf_2a4m1_hal_opmode { RF_2A4M1_HAL_OPMODE_STA = 0, RF_2A4M1_HAL_OPMODE_AP, RF_2A4M1_HAL_OPMODE_MONITOR, RF_2A4M1_HAL_OPMODE_MESH };
struct rf_2a4m1_hal_caps {
	uint8_t  max_gen;           
	uint8_t  bands;             
	uint16_t max_bw_mhz;        
	uint8_t  tx_chains, rx_chains;
	uint16_t max_mcs;           
	uint32_t feat;              
	uint8_t  n_links;           
	bool     operational;       
	bool     lower_mac_does_acks;   
	bool     is_sim;                
	bool     crypto_offload;        
	uint8_t  n_key_slots;           
	uint8_t  n_sta_slots;           
};
struct rf_2a4m1_chan_def {
	uint8_t  band;              
	uint16_t center_mhz;        
	uint16_t center2_mhz;       
	uint16_t width_mhz;         
	uint8_t  primary_idx;       
};
struct rf_2a4m1_key {
	uint8_t  type;              
	uint8_t  cipher;            
	uint8_t  key_id;            
	uint8_t  key_len;           
	uint8_t  material[32];      
	rf_2a4m1_mac_addr peer;              
};
struct rf_2a4m1_sta_cfg {
	rf_2a4m1_mac_addr addr;
	uint16_t aid;
	uint8_t  gen;               
	uint8_t  n_ss;              
	uint16_t max_mcs;
	uint16_t ampdu_len;         
	bool     qos, ht;
};
struct rf_2a4m1_edca_ac { uint16_t cw_min, cw_max; uint8_t aifsn; uint16_t txop; };
struct rf_2a4m1_lmac_cfg {
	struct rf_2a4m1_edca_ac ac[4];       
	uint16_t sifs_us, slot_us;
	bool     auto_resp;         
	uint8_t  rts_retry, data_retry;
};
struct rf_2a4m1_mpdu { uint8_t *data; uint16_t len; uint16_t cap; };
struct rf_2a4m1_tx_params {
	uint8_t  wcid;              
	uint8_t  ac;                
	uint8_t  tid;               
	uint8_t  gen;               
	uint8_t  phy_mode;          
	uint16_t mcs;               
	uint16_t bw_mhz;
	uint8_t  n_ss;
	 
	bool     short_gi, ldpc, stbc;
	bool     ampdu;             
	uint8_t  ba_size;           
	uint8_t  ampdu_density;     
	bool     hw_seqno;          
	int8_t   power_dbm;
	uint8_t  retries;
	bool     no_ack;            
	bool     rts;               
	uint8_t  rate_id_force;     
	uint8_t  key_slot;          
	uint32_t iv, eiv;           
	bool     iv_valid;          
	uint8_t  link_id;           
	uint8_t  pktid;             
};
struct rf_2a4m1_rxinfo {
	const uint8_t *data; uint16_t len;
	uint8_t  gen;               
	uint8_t  phy_mode;          
	uint16_t mcs, bw_mhz;
	uint8_t  n_ss;
	bool     short_gi;
	bool     stbc;              
	int8_t   rssi, snr;         
	int8_t   rssi_chain[HAL_MAX_CHAINS];   
	int8_t   freq_off;          
	uint8_t  antenna;           
	 
	bool     fcs_ok;            
	bool     crc_err;           
	bool     phy_err;           
	bool     crypto_ok;         
	bool     crypto_err;        
	bool     ampdu;             
	uint8_t  ppdu_cnt;          
	 
	uint8_t  wcid;              
	uint8_t  bss_idx;           
	uint8_t  tid;               
	uint8_t  key_idx;           
	uint8_t  link_id;           
};
typedef void (*hal_rx_cb)(struct rf_2a4m1_hal *h, const struct rf_2a4m1_rxinfo *rx, void *ctx);
struct rf_2a4m1_hal_tx_rate_stage {
	uint8_t  phy_mode;          
	uint16_t mcs;               
	uint16_t bw_mhz;
	uint8_t  tries;             
};
struct rf_2a4m1_hal_tx_status {
	 
	uint8_t  cookie;            
	uint8_t  wcid;              
	uint8_t  tid;               
	uint8_t  link_id;           
	 
	bool     valid;             
	bool     acked;             
	bool     failed;            
	bool     no_ack;            
	bool     ampdu;             
	bool     is_probe;          
	uint8_t  retries;           
	 
	uint8_t  phy_mode;          
	uint8_t  gen;               
	uint16_t mcs;               
	uint16_t bw_mhz;
	uint8_t  n_ss;
	bool     short_gi;
	bool     stbc;
	 
	uint8_t  n_stages;          
	struct rf_2a4m1_hal_tx_rate_stage stage[HAL_TX_MAX_STAGES];
};
typedef void (*hal_tx_status_cb)(struct rf_2a4m1_hal *h, const struct rf_2a4m1_hal_tx_status *ts, void *ctx);
struct rf_2a4m1_hal_cfg {
	rf_2a4m1_mac_addr    addr;           
	uint8_t     opmode;         
	struct rf_2a4m1_chan_def chan;       
	hal_rx_cb   rx_cb;          
	void       *rx_ctx;         
};
struct rf_2a4m1_hal_ops {
	 
	int (*start)(struct rf_2a4m1_hal *h, const struct rf_2a4m1_hal_cfg *cfg);
	void (*stop)(struct rf_2a4m1_hal *h);
	int (*set_channel)(struct rf_2a4m1_hal *h, const struct rf_2a4m1_chan_def *c);      
	 
	int (*tx)(struct rf_2a4m1_hal *h, struct rf_2a4m1_mpdu *m, const struct rf_2a4m1_tx_params *tp);
	int (*set_key)(struct rf_2a4m1_hal *h, uint8_t slot, const struct rf_2a4m1_key *k);    
	int (*set_sta)(struct rf_2a4m1_hal *h, uint8_t wcid, const struct rf_2a4m1_sta_cfg *s); 
	int (*set_rx_filter)(struct rf_2a4m1_hal *h, uint32_t pass_mask);             
	int (*calibrate)(struct rf_2a4m1_hal *h, enum rf_2a4m1_hal_cal what);                  
	int (*set_lower_mac)(struct rf_2a4m1_hal *h, const struct rf_2a4m1_lmac_cfg *cfg);     
	 
	const struct rf_2a4m1_hal_coex_ops *coex;
};
struct rf_2a4m1_hal {
	const struct rf_2a4m1_hal_ops *ops;
	struct rf_2a4m1_hal_caps       caps;
	void                 *priv;    
	hal_rx_cb             rx_cb;
	void                 *rx_ctx;
	hal_tx_status_cb      tx_status_cb;    
	void                 *tx_status_ctx;
};
struct rf_2a4m1_sha1_ctx {
	uint32_t h[5];
	uint64_t nbits;               
	uint8_t  buf[RF_2A4M1_SHA1_BLOCK_LEN];
	size_t   buf_len;
};
struct rf_2a4m1_aes128_ctx {
	uint32_t rk[44];             
	uint16_t rk_bs[11][8];       
};
struct rf_2a4m1_aes256_ctx {
	uint32_t rk[60];             
	uint16_t rk_bs[15][8];       
};
enum {
	RF_2A4M1_CCMP_RX_E_CRYPTO = -1,   
	RF_2A4M1_CCMP_RX_E_REPLAY = -2,   
};
struct rf_2a4m1_sha256_ctx {
	uint32_t h[8];
	uint64_t nbits;
	uint8_t  buf[RF_2A4M1_SHA256_BLOCK_LEN];
	size_t   buf_len;
};
struct rf_2a4m1_sae {
	uint8_t pwe[RF_2A4M1_P256_POINT_LEN];             
	uint8_t rnd[RF_2A4M1_SAE_KEY_LEN];                
	uint8_t commit_scalar[RF_2A4M1_SAE_KEY_LEN];      
	uint8_t commit_element[RF_2A4M1_P256_POINT_LEN];  
	 
	int commit_reject;
	uint8_t peer_scalar[RF_2A4M1_SAE_KEY_LEN];
	uint8_t peer_element[RF_2A4M1_P256_POINT_LEN];
	uint8_t kck[RF_2A4M1_SAE_KEY_LEN];
	uint8_t pmk[RF_2A4M1_SAE_KEY_LEN];
	uint8_t pmkid[16];
	bool    have_keys;
};
enum rf_2a4m1_sae_pwe_method { RF_2A4M1_SAE_PWE_HNP = 0, RF_2A4M1_SAE_PWE_H2E = 1, RF_2A4M1_SAE_PWE_REFUSE = 2 };
enum rf_2a4m1_bip_status {
	RF_2A4M1_BIP_OK            =  0,
	RF_2A4M1_BIP_ERR_MIC       = -1,    
	RF_2A4M1_BIP_ERR_REPLAY    = -2,    
	RF_2A4M1_BIP_ERR_MALFORMED = -3,    
};
struct rf_2a4m1_pn_replay {
	uint64_t highest[RF_2A4M1_PN_REPLAY_TIDS];    
	bool     seen[RF_2A4M1_PN_REPLAY_TIDS];       
};
struct rf_2a4m1_ie_reader { const uint8_t *buf; size_t len; size_t pos; };
struct rf_2a4m1_ie_writer { uint8_t *buf; size_t cap; size_t pos; };
struct rf_2a4m1_mgmt_hdr {
	uint8_t  type;                 
	uint8_t  subtype;              
	uint16_t fc;                   
	rf_2a4m1_mac_addr addr1, addr2, addr3;  
	uint16_t seq_ctrl;
	bool     has_htc;              
	const uint8_t *body;           
	uint16_t body_len;
};
struct rf_2a4m1_beacon_info {
	uint16_t cap;                      
	uint8_t  channel;                  
	uint8_t  ssid_len;                 
	uint8_t  ssid[RF_2A4M1_MGMT_SSID_MAX];
	bool     has_rsn;                  
};
enum rf_2a4m1_qos_ac  { RF_2A4M1_QOS_AC_BK = 0, RF_2A4M1_QOS_AC_BE = 1, RF_2A4M1_QOS_AC_VI = 2, RF_2A4M1_QOS_AC_VO = 3 };
enum rf_2a4m1_qos_aci { RF_2A4M1_QOS_ACI_BE = 0, RF_2A4M1_QOS_ACI_BK = 1, RF_2A4M1_QOS_ACI_VI = 2, RF_2A4M1_QOS_ACI_VO = 3 };
struct rf_2a4m1_edca_ac_rec {
	uint8_t  aci_aifsn;     
	uint8_t  ecw;           
	uint16_t txop_limit;    
};
struct rf_2a4m1_edca_param {
	uint8_t qos_info;
	struct rf_2a4m1_edca_ac_rec ac[RF_2A4M1_QOS_AC_COUNT];    
};
enum rf_2a4m1_qos_ack_policy {
	RF_2A4M1_QOS_ACK_NORMAL      = 0,    
	RF_2A4M1_QOS_ACK_NOACK       = 1,    
	RF_2A4M1_QOS_ACK_NO_EXPLICIT = 2,    
	RF_2A4M1_QOS_ACK_BLOCK       = 3,    
};
struct rf_2a4m1_qos_ctrl {
	uint8_t tid;           
	bool    eosp;          
	uint8_t ack_policy;    
	bool    amsdu;         
	uint8_t hi;            
};
struct rf_2a4m1_ts_info {
	bool    traffic_type;    
	uint8_t tsid;            
	uint8_t direction;       
	uint8_t access_policy;   
	bool    aggregation;     
	bool    apsd;            
	uint8_t user_priority;   
	uint8_t ack_policy;      
	bool    schedule;        
};
struct rf_2a4m1_tspec {
	struct rf_2a4m1_ts_info ts;
	uint16_t nominal_msdu, max_msdu;
	uint32_t min_si, max_si, inactivity, suspension, service_start;
	uint32_t min_rate, mean_rate, peak_rate, burst_size, delay_bound, min_phy_rate;
	uint16_t surplus_bw;     
	uint16_t medium_time;    
};
enum rf_2a4m1_qos_admit_result {
	RF_2A4M1_QOS_ADMIT_OK = 0,             
	RF_2A4M1_QOS_ADMIT_REFUSED_LIMIT,      
	RF_2A4M1_QOS_ADMIT_REFUSED_FULL,       
	RF_2A4M1_QOS_ADMIT_REFUSED_DUP,        
	RF_2A4M1_QOS_ADMIT_REFUSED_ARG,        
};
struct rf_2a4m1_ts_admission {
	bool     in_use;
	uint8_t  tsid;           
	uint8_t  ac;             
	uint8_t  direction;      
	uint16_t medium_time;    
};
struct rf_2a4m1_qos_admission {
	struct rf_2a4m1_ts_admission ts[RF_2A4M1_QOS_ADM_MAX_TS];
	uint32_t ac_total[RF_2A4M1_QOS_AC_COUNT];    
	uint32_t ac_limit[RF_2A4M1_QOS_AC_COUNT];    
};
struct rf_2a4m1_tim {
	uint8_t dtim_count;
	uint8_t dtim_period;
	uint8_t bitmap_control;    
	const uint8_t *pvb;        
	uint8_t pvb_len;
};
struct rf_2a4m1_ap_ps_frame {
	uint16_t len;
	 
	uint8_t  retries;
	 
	bool     has_seq;
	uint16_t seq11;
	 
	bool     from_direct;
	 
	uint32_t first_ms;
	uint8_t  data[RF_2A4M1_AP_PS_FRAME_MAX];
};
struct rf_2a4m1_ap_ps_sta {
	bool     doze;                   
	uint8_t  head, tail, count;      
	uint32_t n_doze_on, n_doze_off;  
	uint32_t n_queued, n_released;   
	uint32_t n_dropped;              
	uint32_t n_pspoll, n_rejected;   
	bool     woke_recent;          
	 
	uint32_t n_retry, n_retry_ok, n_retry_drop, n_fail_awake;
	 
	uint32_t n_fail_awake_retry, n_fail_awake_retry_ok, n_fail_awake_retry_drop;
	uint32_t n_doze_byfail;
	uint32_t n_ref_retry_direct;
	 
	uint32_t n_age_drop, n_cap_drop, n_max_requeues;
	 
	uint32_t n_rel_pm0, n_rel_pspoll, n_rel_retry;
	uint32_t n_ref_beacon;
	uint32_t n_halt_pm1;
	 
	uint32_t n_pm1_rx, n_pm0_rx;
	uint32_t n_rx_null, n_rx_qnull, n_rx_data, n_rx_mgmt, n_rx_other;
	 
	struct rf_2a4m1_ap_ps_frame it[RF_2A4M1_AP_PS_INFLIGHT_N];
	uint16_t it_seq11[RF_2A4M1_AP_PS_INFLIGHT_N];
	bool     it_used[RF_2A4M1_AP_PS_INFLIGHT_N];
	bool     it_sleeping[RF_2A4M1_AP_PS_INFLIGHT_N];  
	 
	bool     it_direct[RF_2A4M1_AP_PS_INFLIGHT_N];
	struct rf_2a4m1_ap_ps_frame f[RF_2A4M1_AP_PS_Q_MAX];
};
enum rf_2a4m1_ap_ps_verdict {
	RF_2A4M1_AP_PS_SEND = 0,    
	RF_2A4M1_AP_PS_QUEUED,      
	RF_2A4M1_AP_PS_QUEUED_DROP, 
	RF_2A4M1_AP_PS_REJECTED     
};
enum rf_2a4m1_ap_ps_retry_action {
	RF_2A4M1_AP_PS_RETRY_NONE = 0,
	RF_2A4M1_AP_PS_RETRY_REQUEUE,
	RF_2A4M1_AP_PS_RETRY_DROP
};
struct rf_2a4m1_ap_ps_group {
	uint8_t  head, tail, count;
	 
	uint8_t  dtim_count;
	uint8_t  dtim_period;
	 
	uint32_t n_queued, n_released, n_dropped, n_dtim;
	struct rf_2a4m1_ap_ps_frame f[RF_2A4M1_AP_GRP_Q_MAX];
};
struct rf_2a4m1_ap_m2u_sta {
	bool used;    
	bool keyed;   
};
enum rf_2a4m1_ap_txstat_verdict {
	RF_2A4M1_AP_TXSTAT_PENDING = 0,    
	RF_2A4M1_AP_TXSTAT_OK,             
	RF_2A4M1_AP_TXSTAT_FAIL,           
	RF_2A4M1_AP_TXSTAT_NOSTAT,         
	RF_2A4M1_AP_TXSTAT_WCID_MISMATCH   
};
struct rf_2a4m1_ap_txstat {
	uint32_t tx_ok, tx_fail, no_status, ackreq, dup_report, wcid_mismatch;
	uint32_t retry_hist[8];   
	 
	uint32_t mac_retry_hist[AP_TXSTAT_RETRY_HIST_N];
	uint32_t n_ext_read;
	uint8_t max_ext_retry;
};
enum rf_2a4m1_airtime_phy {
	RF_2A4M1_AIRTIME_PHY_CCK  = 0,
	RF_2A4M1_AIRTIME_PHY_OFDM = 1,
	RF_2A4M1_AIRTIME_PHY_HT   = 2,
	RF_2A4M1_AIRTIME_PHY_VHT  = 3,
	RF_2A4M1_AIRTIME_PHY_HE   = 4,
};
struct rf_2a4m1_airtime_tx_spec {
	uint8_t  phy;           
	uint8_t  mcs_or_rate;   
	uint8_t  bw_mhz;        
	uint8_t  nss;           
	uint8_t  flags;         
	uint16_t bytes;         
};
struct rf_2a4m1_airtime_sta {
	uint8_t  in_use;
	uint8_t  queued_ac_mask;                   
	uint16_t weight;                           
	int32_t  deficit_us[RF_2A4M1_AIRTIME_NUM_AC];       
	uint32_t tx_airtime_us[RF_2A4M1_AIRTIME_NUM_AC];    
	uint32_t rx_airtime_us[RF_2A4M1_AIRTIME_NUM_AC];    
	uint32_t last_active_ms;                   
};
struct rf_2a4m1_airtime_sched {
	struct rf_2a4m1_airtime_sta stas[RF_2A4M1_AIRTIME_MAX_STAS];
	uint8_t  rr_cursor[RF_2A4M1_AIRTIME_NUM_AC];
	uint32_t quantum_us;
	uint32_t total_tx_us;
	uint32_t total_rx_us;
};
enum rf_2a4m1_pmf_mode {
	RF_2A4M1_PMF_MODE_DISABLED = 0,    
	RF_2A4M1_PMF_MODE_OPTIONAL = 1,    
	RF_2A4M1_PMF_MODE_REQUIRED = 2,    
};
struct rf_2a4m1_pmf_rsne_info {
	uint8_t  group_cipher;       
	uint8_t  pairwise_cipher;    
	uint8_t  akm;                
	uint8_t  group_mgmt_cipher;  
	uint16_t rsn_caps;
	uint16_t pmkid_count;
	bool     has_group_mgmt;
};
enum rf_2a4m1_pmf_protect_kind {
	RF_2A4M1_PMF_PROTECT_NONE = 0,    
	RF_2A4M1_PMF_PROTECT_BIP  = 1,    
	RF_2A4M1_PMF_PROTECT_CCMP = 2,    
};
enum rf_2a4m1_pmf_bip_suite {
	RF_2A4M1_PMF_BIP_CMAC128 = 6,     
	RF_2A4M1_PMF_BIP_GMAC128 = 11,    
	RF_2A4M1_PMF_BIP_GMAC256 = 12,    
	RF_2A4M1_PMF_BIP_CMAC256 = 13,    
};
struct rf_2a4m1_pmf_igtk {
	uint8_t  rf_2a4m1_key[32];              
	uint8_t  key_len;              
	uint8_t  suite;                
	uint16_t key_id;               
	uint64_t ipn_tx;               
	uint64_t ipn_rx;               
	bool     installed;
};
enum rf_2a4m1_pmf_sa_query_state {
	RF_2A4M1_PMF_SA_QUERY_IDLE    = 0,    
	RF_2A4M1_PMF_SA_QUERY_PENDING = 1,    
	RF_2A4M1_PMF_SA_QUERY_ANSWERED= 2,    
	RF_2A4M1_PMF_SA_QUERY_TIMEOUT = 3,    
};
struct rf_2a4m1_pmf_sa_query {
	uint8_t  state;
	uint16_t trans_id;       
	uint16_t next_tid;       
	unsigned retries;        
	unsigned max_retries;    
	unsigned timeout_ticks;  
	unsigned elapsed;        
};
struct rf_2a4m1_pmf_oci { uint8_t op_class; uint8_t prim_chan; uint8_t seg1_freq; };
struct rf_2a4m1_rrm_neighbor {
	rf_2a4m1_mac_addr bssid;
	uint32_t bssid_info;
	uint8_t  op_class;
	uint8_t  channel;
	uint8_t  phy_type;
	uint8_t  preference;    
	bool     has_preference;
};
struct rf_2a4m1_rrm_beacon_req {
	uint8_t  token;               
	uint8_t  request_mode;        
	uint8_t  op_class;
	uint8_t  channel;             
	uint16_t rand_interval;       
	uint16_t duration;            
	uint8_t  measure_mode;        
	rf_2a4m1_mac_addr bssid;               
};
struct rf_2a4m1_rrm_beacon_report {
	uint8_t  token;               
	uint8_t  report_mode;         
	uint8_t  op_class;
	uint8_t  channel;
	uint64_t start_time;          
	uint16_t duration;            
	uint8_t  frame_info;          
	uint8_t  rcpi;                
	uint8_t  rsni;                
	rf_2a4m1_mac_addr bssid;
	uint8_t  antenna_id;
	uint32_t parent_tsf;
};
struct rf_2a4m1_rrm_heard {
	rf_2a4m1_mac_addr bssid;
	uint8_t  ssid[32], ssid_len;
	uint8_t  op_class, channel;   
	uint8_t  phy_type;            
	int8_t   rssi;                
	bool     live;                
};
struct rf_2a4m1_rrm_live {
	uint8_t  channel;                   
	uint16_t duration, rand_interval;   
	bool     active;                    
	uint8_t  ssid[32], ssid_len;        
};
struct rf_2a4m1_rrm_link_report {
	uint8_t dialog_token;
	int8_t  tx_power, link_margin;
	uint8_t rx_antenna, tx_antenna, rcpi, rsni;
};
struct rf_2a4m1_rrm_neighbor_table {
	struct rf_2a4m1_rrm_neighbor n[RRM_NEIGHBOR_MAX];
	size_t count;
};
struct rf_2a4m1_rrm_sta {
	bool     have_pending;    
	uint8_t  pending_dialog;
	bool     have_peer;       
	rf_2a4m1_mac_addr peer;
};
struct rf_2a4m1_ft_fte {
	uint8_t  element_count;              
	uint8_t  mic[RF_2A4M1_FT_FTE_MIC_LEN];
	uint8_t  anonce[RF_2A4M1_FT_NONCE_LEN];
	uint8_t  snonce[RF_2A4M1_FT_NONCE_LEN];
	rf_2a4m1_mac_addr r1kh_id;    bool has_r1kh;
	uint8_t  r0kh_id[48]; uint8_t r0kh_len; bool has_r0kh;
};
struct rf_2a4m1_ft_action_req {
	rf_2a4m1_mac_addr sta_addr;       
	rf_2a4m1_mac_addr target_addr;    
	const uint8_t *elems;    
	size_t   elems_len;
};
struct rf_2a4m1_ft_action_resp {
	rf_2a4m1_mac_addr sta_addr;
	rf_2a4m1_mac_addr target_addr;
	uint16_t status;
	const uint8_t *elems;
	size_t   elems_len;
};
struct rf_2a4m1_ric_rde { uint8_t rdie_id; uint8_t desc_count; uint16_t status; };
struct rf_2a4m1_ric_descriptor { uint8_t resource_type; uint8_t var[8]; uint8_t var_len; };
struct rf_2a4m1_ric_request { uint8_t rdie_id; size_t count; struct rf_2a4m1_tspec rf_2a4m1_tspec[RF_2A4M1_RIC_MAX_RESOURCES]; };
struct rf_2a4m1_ric_response {
	uint8_t  rdie_id;
	size_t   count;
	uint16_t status[RF_2A4M1_RIC_MAX_RESOURCES];
	bool     granted[RF_2A4M1_RIC_MAX_RESOURCES];
	struct rf_2a4m1_tspec rf_2a4m1_tspec[RF_2A4M1_RIC_MAX_RESOURCES];    
};
enum rf_2a4m1_cqm_event {
	RF_2A4M1_CQM_EV_NONE        = 0,
	RF_2A4M1_CQM_EV_RSSI_LOW    = 1,
	RF_2A4M1_CQM_EV_RSSI_HIGH   = 2,
	RF_2A4M1_CQM_EV_BEACON_LOSS = 3,
	RF_2A4M1_CQM_EV_PKT_LOSS    = 4,
};
enum rf_2a4m1_cqm_rssi_state {
	RF_2A4M1_CQM_RSSI_UNKNOWN = 0,
	RF_2A4M1_CQM_RSSI_LOW     = 1,
	RF_2A4M1_CQM_RSSI_HIGH    = 2,
};
struct rf_2a4m1_cqm_ctx {
	 
	int32_t  rssi_ewma_q3;
	bool     rssi_valid;
	uint8_t  ewma_shift;        

	 
	bool     thold_enabled;
	int32_t  rssi_thold_dbm;    
	uint32_t rssi_hyst_dbm;     
	int32_t  last_event_dbm;
	uint8_t  rssi_state;        

	 
	bool     range_enabled;
	int32_t  range_low_dbm;
	int32_t  range_high_dbm;

	 
	uint32_t bcn_miss_limit;
	uint32_t bcn_miss_streak;
	bool     bcn_loss_fired;

	uint32_t pkt_loss_limit;
	uint32_t pkt_loss_streak;
	bool     pkt_loss_fired;

	 
	uint32_t ev_low_count;
	uint32_t ev_high_count;
	uint32_t ev_bcn_loss_count;
	uint32_t ev_pkt_loss_count;
};
enum rf_2a4m1_txpwr_user_mode {
	RF_2A4M1_TXPWR_MODE_AUTO  = 0,
	RF_2A4M1_TXPWR_MODE_LIMIT = 1,
	RF_2A4M1_TXPWR_MODE_FIXED = 2,
};
enum rf_2a4m1_txpwr_band_idx {
	RF_2A4M1_TXPWR_BAND_2G = 0,
	RF_2A4M1_TXPWR_BAND_5G = 1,
};
struct rf_2a4m1_txpwr_ctx {
	 
	int32_t chip_min_qdbm;
	int32_t chip_max_2g_qdbm;
	int32_t chip_max_5g_qdbm;

	 
	int32_t reg_2g_qdbm[RF_2A4M1_TXPWR_2G_CH_MAX];
	int32_t reg_5g_qdbm[RF_2A4M1_TXPWR_5G_SUBBANDS];

	 
	bool    sar_2g_set;
	int32_t sar_2g_qdbm;
	bool    sar_5g_set;
	int32_t sar_5g_qdbm;

	 
	uint8_t user_mode;       
	int32_t user_qdbm;

	 
	int32_t thermal_backoff_qdbm;
};
struct rf_2a4m1_pno_matchset {
	uint8_t  ssid[RF_2A4M1_PNO_MAX_SSID_LEN];
	uint8_t  ssid_len;
	bool     has_rssi_thold;
	int32_t  rssi_thold_dbm;
};
struct rf_2a4m1_pno_plan {
	uint32_t interval_ms;
	uint32_t iterations;  
};
struct rf_2a4m1_pno_result {
	uint8_t  bssid[6];
	uint8_t  ssid[RF_2A4M1_PNO_MAX_SSID_LEN];
	uint8_t  ssid_len;
	uint8_t  channel;
	int32_t  rssi_dbm;
	bool     valid;
};
struct rf_2a4m1_pno_ctx {
	bool                 active;
	uint64_t             reqid;
	int32_t              min_rssi_dbm;
	bool                 has_min_rssi;

	struct rf_2a4m1_pno_matchset  matchsets[RF_2A4M1_PNO_MAX_MATCHSETS];
	uint8_t              n_matchsets;

	struct rf_2a4m1_pno_plan      plans[RF_2A4M1_PNO_MAX_PLANS];
	uint8_t              n_plans;
	uint8_t              cur_plan;
	uint32_t             cur_iter;

	struct rf_2a4m1_pno_result    results[RF_2A4M1_PNO_MAX_RESULTS];
	uint8_t              n_results;
	uint32_t             scans_run;
	uint32_t             matches_found;
};
struct rf_2a4m1_pno_roam_cand {
	int32_t  rssi_dbm;        
	uint16_t freq_mhz;        
	uint16_t bw_mhz;          
	uint8_t  chan_util_pct;   
	bool     has_ft;          
	bool     has_sae;         
};
enum rf_2a4m1_ibss_fsm_state {
	RF_2A4M1_IBSS_STATE_IDLE   = 0,
	RF_2A4M1_IBSS_STATE_JOINED = 1,
};
struct rf_2a4m1_ibss_peer {
	uint8_t  in_use;
	rf_2a4m1_mac_addr mac;
	int8_t   rssi_dbm;
	uint32_t last_seen_ms;
};
struct rf_2a4m1_ibss_state {
	uint8_t          state;          
	uint8_t          ssid[RF_2A4M1_IBSS_MAX_SSID_LEN];
	uint8_t          ssid_len;
	rf_2a4m1_mac_addr         bssid;
	uint8_t          channel;
	uint16_t         beacon_int_tu;
	uint16_t         atim_window;
	uint64_t         tsf_us;
	uint32_t         merge_count;
	struct rf_2a4m1_ibss_peer peers[RF_2A4M1_IBSS_MAX_PEERS];
};
struct rf_2a4m1_rf_freq_cal {
	int32_t  cap_code;         
	int32_t  cap_min;          
	int32_t  cap_max;          
	int32_t  deadband;         
	int32_t  max_step;         
	int32_t  foff_sum;         
	uint16_t foff_count;
	uint16_t min_samples;      
	uint32_t updates_applied;
};
struct rf_2a4m1_rf_tssi_loop {
	int32_t  ref_tssi;         
	int32_t  slope_q8;         
	int32_t  comp_qdbm;        
	int32_t  comp_min_qdbm;    
	int32_t  comp_max_qdbm;    
	int32_t  step_max_qdbm;    
	int32_t  ewma_tssi_q3;     
	bool     tssi_valid;
	int32_t  temp_ref;         
	int32_t  temp_last;        
	uint32_t ticks;
};
struct rf_2a4m1_channel_survey {
	uint16_t freq_mhz;        
	bool     have_noise;
	int8_t   noise_dbm;       
	int8_t   rssi_ewma;       
	int8_t   rssi_min;
	int8_t   rssi_max;
	uint32_t rx_frames;
	uint32_t rx_beacons;
	uint64_t time_active_ms;  
	uint64_t time_busy_ms;    
	uint64_t time_rx_ms;      
	uint64_t time_tx_ms;      
};
struct rf_2a4m1_channel_survey_table {
	uint32_t count;
	struct rf_2a4m1_channel_survey ch[RF_2A4M1_SURVEY_MAX_CHANNELS];
};
enum rf_2a4m1_multivif_type {
	RF_2A4M1_VIF_TYPE_STA     = 0,
	RF_2A4M1_VIF_TYPE_AP      = 1,
	RF_2A4M1_VIF_TYPE_P2P_GO  = 2,
	RF_2A4M1_VIF_TYPE_P2P_CLI = 3,
	RF_2A4M1_VIF_TYPE_IBSS    = 4,
	RF_2A4M1_VIF_TYPE_MONITOR = 5,
};
struct rf_2a4m1_multivif_slot {
	uint8_t  in_use;
	uint8_t  active;            
	uint8_t  type;              
	rf_2a4m1_mac_addr mac;
	uint8_t  channel;
	uint8_t  bw_mhz;            
	uint16_t dwell_ms;          
	uint16_t beacon_int_tu;     
	uint32_t next_tbtt_ms;      
	uint32_t total_airtime_ms;  
};
struct rf_2a4m1_multivif_switch_evt {
	uint8_t changed;            
	uint8_t from_channel;
	uint8_t to_channel;
	uint8_t to_bw_mhz;
	uint8_t pause_vif_mask;     
	uint8_t resume_vif_mask;    
};
struct rf_2a4m1_multivif_sched {
	struct rf_2a4m1_multivif_slot vifs[RF_2A4M1_MULTIVIF_MAX_VIFS];
	uint8_t  cur_channel;
	uint8_t  cur_bw_mhz;
	uint8_t  cur_vif_idx;
	uint32_t slice_start_ms;
	uint32_t last_tick_ms;
	uint32_t switch_count;
};
struct rf_2a4m1_wds_hdr {
	uint16_t fc;
	uint16_t duration;
	rf_2a4m1_mac_addr ra;         
	rf_2a4m1_mac_addr ta;         
	rf_2a4m1_mac_addr da;         
	uint16_t seq_ctl;
	rf_2a4m1_mac_addr sa;         
	uint8_t  has_qos;
	uint16_t qos_ctl;
};
struct rf_2a4m1_wds_peer {
	uint8_t  in_use;
	rf_2a4m1_mac_addr mac;
	uint32_t tx_frames;
	uint32_t rx_frames;
	uint32_t last_seen_ms;
};
struct rf_2a4m1_wds_fdb_entry {
	uint8_t  in_use;
	rf_2a4m1_mac_addr client_mac;
	uint8_t  peer_idx;   
	uint32_t last_seen_ms;
};
struct rf_2a4m1_wds_table {
	struct rf_2a4m1_wds_peer      peers[WDS_MAX_PEERS];
	struct rf_2a4m1_wds_fdb_entry fdb[WDS_FDB_SIZE];
};
struct rf_2a4m1_fw_wow_pattern {
	uint8_t  pattern[RF_2A4M1_FW_WOW_MAX_PAT_LEN];
	uint8_t  mask[FW_WOW_MASK_BYTES];  
	uint16_t len;
	uint16_t pkt_offset;
	bool     valid;
};
struct rf_2a4m1_fw_wow_wakeup {
	uint32_t trigger;        
	int16_t  pattern_idx;    
};
struct rf_2a4m1_fw_wow_pat_ctx {
	bool                  armed;
	uint32_t              triggers;
	uint8_t               our_mac[6];
	struct rf_2a4m1_fw_wow_pattern patterns[RF_2A4M1_FW_WOW_MAX_PATTERNS];
	uint8_t               n_patterns;
	struct rf_2a4m1_fw_wow_wakeup  last_wakeup;
	uint32_t              wakeups_fired;
	uint32_t              pkts_suppressed;
};
struct rf_2a4m1_tdls_link_id {
	rf_2a4m1_mac_addr bssid;
	rf_2a4m1_mac_addr init_addr;    
	rf_2a4m1_mac_addr resp_addr;    
};
struct rf_2a4m1_tdls_ftie {
	uint8_t mic[RF_2A4M1_TDLS_MIC_LEN];
	uint8_t anonce[RF_2A4M1_TDLS_NONCE_LEN];
	uint8_t snonce[RF_2A4M1_TDLS_NONCE_LEN];
};
struct rf_2a4m1_tdls_setup_req {
	uint8_t  dialog_token;
	uint16_t cap_info;
	struct rf_2a4m1_tdls_ftie ftie;         
	uint32_t key_lifetime;
	struct rf_2a4m1_tdls_link_id lid;
};
struct rf_2a4m1_tdls_setup_resp {
	uint16_t status;
	uint8_t  dialog_token;
	uint16_t cap_info;
	struct rf_2a4m1_tdls_ftie ftie;         
	uint32_t key_lifetime;
	struct rf_2a4m1_tdls_link_id lid;
};
struct rf_2a4m1_tdls_setup_confirm {
	uint16_t status;
	uint8_t  dialog_token;
	struct rf_2a4m1_tdls_ftie ftie;         
	uint32_t key_lifetime;
	struct rf_2a4m1_tdls_link_id lid;
};
struct rf_2a4m1_tdls_teardown {
	uint16_t reason;
	bool     has_ftie;             
	struct rf_2a4m1_tdls_ftie ftie;
	struct rf_2a4m1_tdls_link_id lid;
};
struct rf_2a4m1_tdls_discovery_req {
	uint8_t  dialog_token;
	struct rf_2a4m1_tdls_link_id lid;
};
struct rf_2a4m1_tdls_discovery_resp {
	uint8_t  dialog_token;
	uint16_t cap_info;
	struct rf_2a4m1_tdls_link_id lid;
};
enum rf_2a4m1_tdls_state {
	RF_2A4M1_TDLS_IDLE = 0,      
	RF_2A4M1_TDLS_REQ_SENT,      
	RF_2A4M1_TDLS_SETUP,         
	RF_2A4M1_TDLS_ESTABLISHED,   
	RF_2A4M1_TDLS_TEARDOWN,      
};
struct rf_2a4m1_tdls_peer {
	uint8_t  state;                
	bool     is_initiator;
	rf_2a4m1_mac_addr self;
	rf_2a4m1_mac_addr peer;
	rf_2a4m1_mac_addr bssid;
	struct rf_2a4m1_tdls_link_id lid;       
	uint8_t  snonce[RF_2A4M1_TDLS_NONCE_LEN];   
	uint8_t  anonce[RF_2A4M1_TDLS_NONCE_LEN];   
	uint8_t  tpk[RF_2A4M1_TDLS_TPK256_LEN];
	uint8_t  tpk_len;              
	bool     have_tpk;
	uint8_t  dialog_token;
	uint32_t key_lifetime;
};
struct rf_2a4m1_wnm_sleep_elem {
	uint8_t  action_type;    
	uint8_t  status;         
	uint16_t interval;       
};
struct rf_2a4m1_wnm_sleep_req {
	uint8_t dialog_token;
	struct rf_2a4m1_wnm_sleep_elem elem;
};
struct rf_2a4m1_wnm_gtk {
	uint8_t rf_2a4m1_key[WNM_GTK_MAX_LEN];
	uint8_t key_id;                     
	uint8_t len;                        
	uint8_t rsc[WNM_GTK_RSC_LEN];       
	bool    installed;
};
struct rf_2a4m1_wnm_sleep_resp {
	uint8_t  dialog_token;
	struct rf_2a4m1_wnm_sleep_elem elem;
	const uint8_t *key_data;    
	size_t   key_data_len;
};
enum rf_2a4m1_wnm_sleep_state {
	RF_2A4M1_WNM_SLEEP_ACTIVE = 0,       
	RF_2A4M1_WNM_SLEEP_REQUESTED,        
	RF_2A4M1_WNM_SLEEP_SLEEPING,         
	RF_2A4M1_WNM_SLEEP_EXIT_REQUESTED,   
};
struct rf_2a4m1_wnm_sleep_sta {
	uint8_t  state;
	uint8_t  dialog_token;      
	uint16_t interval;          
	uint8_t  last_status;       
	struct rf_2a4m1_wnm_gtk  gtk;        
	struct rf_2a4m1_pmf_igtk igtk;       
	struct rf_2a4m1_pmf_igtk bigtk;      
	uint8_t  bip_suite;         
	bool     keys_refreshed;    
	bool     igtk_refreshed;    
	bool     bigtk_refreshed;   
};
struct rf_2a4m1_wnm_sleep_ap {
	struct rf_2a4m1_wnm_gtk gtk;                  
	uint8_t  igtk[RF_2A4M1_BIP_IGTK256_LEN];      
	uint8_t  igtk_len;                   
	uint16_t igtk_key_id;                
	uint64_t igtk_ipn;                   
	uint8_t  bigtk[RF_2A4M1_BIP_IGTK256_LEN];     
	uint8_t  bigtk_len;                  
	uint16_t bigtk_key_id;               
	uint64_t bigtk_ipn;                  
	bool     sta_sleeping;               
};
struct rf_2a4m1_mesh_id {
	uint8_t len;                      
	uint8_t id[RF_2A4M1_MESH_MAX_ID_LEN];
};
struct rf_2a4m1_mesh_config {
	uint8_t path_sel_proto;     
	uint8_t path_sel_metric;    
	uint8_t congestion_ctrl;    
	uint8_t sync_method;        
	uint8_t auth_proto;         
	uint8_t formation_info;     
	uint8_t capability;         
};
enum rf_2a4m1_mesh_mpm_kind { RF_2A4M1_MESH_MPM_OPEN = 0, RF_2A4M1_MESH_MPM_CONFIRM = 1, RF_2A4M1_MESH_MPM_CLOSE = 2 };
struct rf_2a4m1_mesh_peering_ie {
	uint16_t protocol_id;       
	uint16_t local_link_id;     
	bool     has_peer_link_id;
	uint16_t peer_link_id;      
	bool     has_reason;
	uint16_t reason;            
	bool     has_pmk;
	uint8_t  pmk[RF_2A4M1_MESH_PMK_LEN];
};
struct rf_2a4m1_mesh_open_frame {
	uint16_t capability;               
	struct rf_2a4m1_mesh_id     mid;
	struct rf_2a4m1_mesh_config cfg;
	struct rf_2a4m1_mesh_peering_ie mpm;        
};
struct rf_2a4m1_mesh_confirm_frame {
	uint16_t capability;
	uint16_t aid;                      
	struct rf_2a4m1_mesh_id     mid;
	struct rf_2a4m1_mesh_config cfg;
	struct rf_2a4m1_mesh_peering_ie mpm;        
};
struct rf_2a4m1_mesh_close_frame {
	struct rf_2a4m1_mesh_id     mid;
	struct rf_2a4m1_mesh_peering_ie mpm;        
};
enum rf_2a4m1_mesh_mpm_state {
	RF_2A4M1_MESH_MPM_IDLE = 0,      
	RF_2A4M1_MESH_MPM_OPN_SNT,       
	RF_2A4M1_MESH_MPM_CNF_RCVD,      
	RF_2A4M1_MESH_MPM_OPN_RCVD,      
	RF_2A4M1_MESH_MPM_ESTAB,         
	RF_2A4M1_MESH_MPM_HOLDING,       
};
struct rf_2a4m1_mesh_peer {
	uint8_t  state;                    
	rf_2a4m1_mac_addr self;
	rf_2a4m1_mac_addr peer;
	struct rf_2a4m1_mesh_id     mid;            
	struct rf_2a4m1_mesh_config cfg;
	uint16_t local_link_id;            
	uint16_t peer_link_id;             
	bool     have_peer_link_id;
	uint16_t capability;
	uint16_t aid;
	uint8_t  retries;
	uint8_t  max_retries;
	uint16_t close_reason;
};
struct rf_2a4m1_mesh_preq_target {
	uint8_t  flags;                    
	rf_2a4m1_mac_addr addr;                     
	uint32_t hwmp_sn;                  
};
struct rf_2a4m1_mesh_preq {
	uint8_t  flags;
	uint8_t  hop_count;
	uint8_t  ttl;
	uint32_t path_disc_id;             
	rf_2a4m1_mac_addr originator;               
	uint32_t originator_sn;            
	uint32_t lifetime;
	uint32_t metric;
	uint8_t  target_count;             
	struct rf_2a4m1_mesh_preq_target targets[RF_2A4M1_MESH_HWMP_MAX_TARGETS];
};
struct rf_2a4m1_mesh_prep {
	uint8_t  flags;
	uint8_t  hop_count;
	uint8_t  ttl;
	rf_2a4m1_mac_addr target;                   
	uint32_t target_sn;                
	uint32_t lifetime;
	uint32_t metric;
	rf_2a4m1_mac_addr originator;               
	uint32_t originator_sn;            
};
struct rf_2a4m1_mesh_perr_dest {
	uint8_t  flags;
	rf_2a4m1_mac_addr addr;                     
	uint32_t hwmp_sn;                  
	uint16_t reason;                   
};
struct rf_2a4m1_mesh_perr {
	uint8_t  ttl;
	uint8_t  dest_count;               
	struct rf_2a4m1_mesh_perr_dest dests[RF_2A4M1_MESH_HWMP_MAX_DESTS];
};
struct rf_2a4m1_mesh_rann {
	uint8_t  flags;
	uint8_t  hop_count;
	uint8_t  ttl;
	rf_2a4m1_mac_addr root;                     
	uint32_t hwmp_sn;                  
	uint32_t interval;                
	uint32_t metric;
};
struct rf_2a4m1_mesh_path {
	bool     valid;
	rf_2a4m1_mac_addr dest;
	rf_2a4m1_mac_addr next_hop;
	uint32_t metric;
	uint32_t sn;                       
	uint32_t lifetime;                 
	uint32_t used_seq;                 
	uint8_t  hop_count;
};
struct rf_2a4m1_mesh_path_table {
	uint32_t clock;                    
	struct rf_2a4m1_mesh_path paths[RF_2A4M1_MESH_MAX_PATHS];
};
struct rf_2a4m1_mesh_hwmp_disc {
	bool     valid;
	rf_2a4m1_mac_addr originator;
	uint32_t path_disc_id;
	uint32_t used_seq;                 
};
struct rf_2a4m1_mesh_hwmp {
	rf_2a4m1_mac_addr self;
	uint32_t hwmp_sn;                  
	struct rf_2a4m1_mesh_path_table table;
	uint32_t disc_clock;               
	struct rf_2a4m1_mesh_hwmp_disc disc[RF_2A4M1_MESH_HWMP_DISC_CACHE];
};
struct rf_2a4m1_ht_cap {
	uint16_t cap_info;                  
	uint8_t  ampdu_params;              
	uint8_t  mcs_set[HT_MCS_SET_LEN];   
	uint16_t ext_cap;                   
	uint32_t txbf_cap;                  
	uint8_t  asel_cap;                  
};
struct rf_2a4m1_ht_oper {
	uint8_t primary_chan;                  
	uint8_t rf_2a4m1_info[5];                       
	uint8_t basic_mcs_set[HT_MCS_SET_LEN]; 
};
enum rf_2a4m1_ba_state {
	RF_2A4M1_BA_IDLE = 0,       
	RF_2A4M1_BA_PENDING,        
	RF_2A4M1_BA_ESTABLISHED,    
};
struct rf_2a4m1_ba_agreement {
	enum rf_2a4m1_ba_state state;
	uint8_t  tid;
	uint8_t  dialog_token;
	bool     amsdu;
	bool     immediate;
	uint16_t buf_size;
	uint16_t timeout;
	uint16_t ssn;
};
struct rf_2a4m1_reorder_buf {
	uint16_t win_start;                  
	uint16_t win_size;                   
	bool     present[BA_MAX_WIN];        
	uint16_t sn[BA_MAX_WIN];             
	uint64_t hole_since_ms;              
	uint32_t reorder_timeout_ms;         
	bool     hole_armed;                 
	void   (*deliver)(void *ctx, uint16_t sn);
	void    *ctx;
};
struct rf_2a4m1_amsdu_builder {
	uint8_t *buf;
	size_t   cap;       
	size_t   pos;       
	size_t   max_len;   
	size_t   count;     
};
struct rf_2a4m1_amsdu_reader { const uint8_t *buf; size_t len; size_t pos; };
enum rf_2a4m1_ht_prot_mode {
	RF_2A4M1_HT_PROT_MODE_NONE        = 0,   
	RF_2A4M1_HT_PROT_MODE_NONMEMBER   = 1,   
	RF_2A4M1_HT_PROT_MODE_20MHZ       = 2,   
	RF_2A4M1_HT_PROT_MODE_NONHT_MIXED = 3,   
};
struct rf_2a4m1_ht_op_chan {
	uint8_t  primary;
	uint8_t  center;            
	uint16_t bw_mhz;            
};
struct rf_2a4m1_ht_rc {
	uint8_t  max_mcs;           
	uint8_t  cur_mcs;           
	uint8_t  consec_ok;         
	uint8_t  probe_threshold;   
};
enum rf_2a4m1_ht_ra_phase {
	RF_2A4M1_HT_RA_IDLE  = 0,
	RF_2A4M1_HT_RA_PROBE = 1,
	RF_2A4M1_HT_RA_BACK  = 2,
};
struct rf_2a4m1_ht_ra_cfg {
	uint32_t win_ms;        
	uint32_t min_frames;    
	uint8_t  sat_pct;       
	uint8_t  margin_pct;    
	uint8_t  drift_mul;     
	uint8_t  gap_max;       
	uint8_t  lo;            
	uint8_t  hi;            
	uint8_t  start;         
};
struct rf_2a4m1_ht_ra {
	struct rf_2a4m1_ht_ra_cfg cfg;
	uint8_t  n_rungs;
	uint8_t  idx;           
	int8_t   probe_idx;     
	uint8_t  phase;         
	uint8_t  alt;           
	uint8_t  collapse;      
	uint8_t  gap[HT_RA_MAX_RUNGS];
	uint8_t  gap_left[HT_RA_MAX_RUNGS];
	uint64_t win_start_ms;
	uint32_t win_bytes;
	uint32_t win_frames;
	uint32_t win_wait_us;
	uint32_t base_bps;
	uint32_t a1_bps;
	uint32_t b_bps;
	uint32_t drift_pct;
	uint32_t drift_n;
	uint32_t n_win, n_scored, n_unsat;
	uint32_t n_probe, n_accept, n_reject, n_abort, n_collapse;
};
enum rf_2a4m1_fw_mcu_cmd {
	RF_2A4M1_FW_CMD_FUN_SET_OP     = 1,     
	RF_2A4M1_FW_CMD_LOAD_CR        = 2,
	RF_2A4M1_FW_CMD_BURST_WRITE    = 8,     
	RF_2A4M1_FW_CMD_READ_MODIFY_WRITE = 9,
	RF_2A4M1_FW_CMD_RANDOM_READ    = 10,    
	RF_2A4M1_FW_CMD_BURST_READ     = 11,
	RF_2A4M1_FW_CMD_RANDOM_WRITE   = 12,    
	 
	RF_2A4M1_FW_CMD_CALIBRATION_OP = 31,    

	 
	 
	RF_2A4M1_FW_CMD_IDENTITY       = 7,     
	RF_2A4M1_FW_CMD_REPORT         = 13,    
	RF_2A4M1_FW_CMD_RESET          = 14,    
	RF_2A4M1_FW_CMD_CAL_REPORT     = 15,    
	RF_2A4M1_FW_CMD_WOW_CONFIG     = 17,    
	RF_2A4M1_FW_CMD_RULE_LOAD      = 18,    
	 
	RF_2A4M1_FW_CMD_MOD_LOAD       = 26,    
	RF_2A4M1_FW_CMD_MOD_ACTIVATE   = 27,    
	RF_2A4M1_FW_CMD_MOD_UNLOAD     = 28,    
	RF_2A4M1_FW_CMD_MOD_STATUS     = 29,    
	RF_2A4M1_FW_CMD_LED_MODE_OP    = 19,    
	RF_2A4M1_FW_CMD_POWER_SAVING_OP = 23,   
};
enum rf_2a4m1_fw_wow_akm {                           
	RF_2A4M1_FW_WOW_AKM_SHA1 = 0,                
	RF_2A4M1_FW_WOW_AKM_CMAC = 1,                
};
enum rf_2a4m1_fw_wow_cipher {                        
	RF_2A4M1_FW_WOW_CIPHER_CCMP128 = 0,          
};
struct rf_2a4m1_fw_fbc_prog {
	uint16_t n_insns;
	uint32_t insn[FBC_MAX_INSNS];
};
enum rf_2a4m1_fw_rule_action {
	RF_2A4M1_FW_RULE_ACT_NONE    = 0,    
	RF_2A4M1_FW_RULE_ACT_WAKE    = 1,    
	RF_2A4M1_FW_RULE_ACT_DROP    = 2,    
	RF_2A4M1_FW_RULE_ACT_FORWARD = 3,    
	RF_2A4M1_FW_RULE_ACT_COUNT   = 4,    
	RF_2A4M1_FW_RULE_ACT__MAX
};
enum rf_2a4m1_fw_rule_op {
	RF_2A4M1_FW_RULE_OP_MATCH   = 0,     
	RF_2A4M1_FW_RULE_OP_NOMATCH = 1,     
	RF_2A4M1_FW_RULE_OP__MAX
};
struct rf_2a4m1_fw_rule {
	uint8_t  action;                  
	uint8_t  op;                      
	uint16_t offset;                  
	uint8_t  len;                     
	uint8_t  mask[RF_2A4M1_FW_RULE_PAT_MAX];
	uint8_t  value[RF_2A4M1_FW_RULE_PAT_MAX];
};
struct rf_2a4m1_fw_rule_table {
	uint16_t schema_ver;
	uint16_t rule_set_id;
	uint8_t  n_rules;
	struct rf_2a4m1_fw_rule rules[RF_2A4M1_FW_RULE_MAX];
	uint32_t match_counts[RF_2A4M1_FW_RULE_MAX];    
};
enum rf_2a4m1_fw_hook {
	RF_2A4M1_FW_HOOK_RX_INTERCEPT = 0,    
	RF_2A4M1_FW_HOOK_TX_ORIG,             
	RF_2A4M1_FW_HOOK_TIMER,              
	RF_2A4M1_FW_HOOK_CAL,                
	RF_2A4M1_FW_HOOK_CONN_EVENT,         
	RF_2A4M1_FW_HOOK_COMMAND,            
	RF_2A4M1_FW_HOOK__MAX
};
enum rf_2a4m1_fw_mod_blob_kind {
	RF_2A4M1_FW_MOD_BLOB_RULES = 0,      
	RF_2A4M1_FW_MOD_BLOB_BYTECODE,       
	RF_2A4M1_FW_MOD_BLOB_TEMPLATE,       
	RF_2A4M1_FW_MOD_BLOB__MAX
};
enum rf_2a4m1_fw_mod_reject {
	RF_2A4M1_FW_MOD_OK = 0,
	RF_2A4M1_FW_MOD_R_SHORT,             
	RF_2A4M1_FW_MOD_R_SCHEMA,            
	RF_2A4M1_FW_MOD_R_ABI,               
	RF_2A4M1_FW_MOD_R_HOOK,              
	RF_2A4M1_FW_MOD_R_KIND,              
	RF_2A4M1_FW_MOD_R_LEN,               
	RF_2A4M1_FW_MOD_R_CRC,               
	RF_2A4M1_FW_MOD_R_BLOB,              
	RF_2A4M1_FW_MOD_R_NOSLOT,            
	RF_2A4M1_FW_MOD_R_NOTFOUND,          
};
struct rf_2a4m1_fw_mod_slot {
	uint8_t  used;
	uint8_t  active;            
	uint8_t  faulted;           
	uint8_t  hook;              
	uint8_t  blob_kind;         
	uint16_t mod_id;
	uint16_t abi_ver;
	uint32_t invocations;       
	uint32_t fault_count;
	union {
		struct rf_2a4m1_fw_rule_table rules;  
		struct rf_2a4m1_fw_fbc_prog   prog;   
	} rf_2a4m1_u;
};
struct rf_2a4m1_fw_mod_engine {
	struct rf_2a4m1_fw_mod_slot  slots[FW_MOD_MAX];
	struct rf_2a4m1_fw_mod_slot *hook_vec[RF_2A4M1_FW_HOOK__MAX];
	uint32_t loads_ok, loads_rejected, activations, detaches;
};
struct rf_2a4m1_fw_mod_info {
	uint8_t  used, active, faulted, hook, blob_kind;
	uint16_t mod_id, abi_ver;
	uint32_t invocations, fault_count;
};
struct rf_2a4m1_fw_ctrl_caps {
	uint32_t fw_version;    
	uint32_t caps_lo;       
	uint32_t caps_hi;       
};
struct rf_2a4m1_fw_ctrl_wow_pat {
	uint16_t       offset;
	const uint8_t *mask;    uint32_t mask_bytes;    
	const uint8_t *pattern; uint32_t pat_len;       
};
struct rf_2a4m1_fw_ctrl_wow_pmf {
	uint8_t        mfp_active, beacon_prot;
	const uint8_t *igtk;  uint8_t igtk_keyid;  uint64_t igtk_ipn;
	const uint8_t *bigtk; uint8_t bigtk_keyid; uint64_t bigtk_ipn;
};
struct rf_2a4m1_sme_ft {
	 
	bool         enabled;
	uint16_t     mdid;                           
	uint8_t      ssid[32];    uint8_t ssid_len;
	uint8_t      r0kh_id[48]; uint8_t r0kh_len;
	uint8_t      pmk_r0[RF_2A4M1_FT_PMK_R0_LEN];
	uint8_t      pmk_r0_name[RF_2A4M1_FT_KEY_NAME_LEN];
	bool         r0_valid;                       
	uint8_t      snonce[RF_2A4M1_FT_NONCE_LEN], anonce[RF_2A4M1_FT_NONCE_LEN];
	uint8_t      pmk_r1[RF_2A4M1_FT_PMK_R1_LEN], pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN];
	uint8_t      ptk[RF_2A4M1_SME_PTK256_LEN];            
	uint8_t      ptk_name[RF_2A4M1_FT_KEY_NAME_LEN];
	bool         reassoc_armed;                  
	bool         roam_pending;                   
	rf_2a4m1_mac_addr     target;                         
	bool         completed;                      
	unsigned     reassocs;                       
	struct rf_2a4m1_sme  *ds_target;                      
	 
	bool         ric_request_on;
	struct rf_2a4m1_tspec ric_req;
	struct rf_2a4m1_tspec ric_granted_tspec;
	bool         ric_granted;
	uint16_t     ric_status;
	bool         ric_resp_received;
	bool         ric_ap_deny;
	unsigned     ric_ap_grants, ric_ap_denials;
};
struct rf_2a4m1_sme_tdls {
	struct rf_2a4m1_tdls_peer peer;            
	bool             active;          
	struct rf_2a4m1_sme      *relay;           
	unsigned         rx;              
	unsigned         relayed;         
	unsigned         relay_refused;   
};
struct rf_2a4m1_sme_wnm {
	struct rf_2a4m1_wnm_sleep_sta sta;      
	struct rf_2a4m1_wnm_sleep_ap  ap;       
	unsigned             rekeys;   
};
struct rf_2a4m1_pmksa_entry {
	bool		used;
	uint8_t		bssid[PMKSA_BSSID_LEN];
	uint8_t		pmkid[PMKSA_PMKID_LEN];
	uint8_t		pmk[PMKSA_PMK_MAX_LEN];
	uint8_t		pmk_len;
	uint8_t		akm;
	uint64_t	created_ms;
	uint64_t	last_used_ms;
	uint64_t	expires_ms;	 
};
struct rf_2a4m1_pmksa_cache {
	struct rf_2a4m1_pmksa_entry	entries[PMKSA_CACHE_MAX];
	uint64_t		evictions;
	uint64_t		expirations;
};
typedef void (*core_timer_cb_t)(void *ctx, uint32_t id, uint64_t now_ms);
struct rf_2a4m1_core_timer_slot {
	uint64_t        deadline_ms;
	core_timer_cb_t cb;
	void           *ctx;
	uint32_t        id;
};
struct rf_2a4m1_core_timer_table {
	struct rf_2a4m1_core_timer_slot slots[CORE_TIMER_MAX_SLOTS];
	uint32_t               count;
};
enum rf_2a4m1_sme_timer_id {
	RF_2A4M1_SME_TMR_AUTH       = 1u,   
	RF_2A4M1_SME_TMR_ASSOC      = 2u,   
	RF_2A4M1_SME_TMR_4WAY       = 3u,   
	RF_2A4M1_SME_TMR_SA_QUERY   = 4u,   
	RF_2A4M1_SME_TMR_BA_REORDER = 5u,   
	RF_2A4M1_SME_TMR_TWT_WAKE   = 6u,   
	RF_2A4M1_SME_TMR_TWT_SP_END = 7u,   
	RF_2A4M1_SME_TMR_PS_LISTEN  = 8u,   
	RF_2A4M1_SME_TMR_WNM_SLEEP  = 9u,   
	RF_2A4M1_SME_TMR_ASSOC_RETX = 10u,  
};
struct rf_2a4m1_sme_timer_cfg {
	uint32_t auth_ms;         
	uint32_t assoc_ms;        
	uint32_t assoc_retx_ms;   
	uint32_t assoc_tries;     
	uint32_t fourway_ms;      
	uint32_t sa_query_ms;     
	uint32_t dtim_period_ms;  
};
typedef void (*sme_sa_query_tick_fn)(struct rf_2a4m1_sme *s);
typedef void (*sme_twt_sp_fn)(struct rf_2a4m1_sme *s, bool sp_active);
typedef void (*sme_ps_wake_fn)(struct rf_2a4m1_sme *s);
typedef void (*sme_wnm_wake_fn)(struct rf_2a4m1_sme *s);
struct rf_2a4m1_sme_timers {
	struct rf_2a4m1_sme              *rf_2a4m1_sme;
	struct rf_2a4m1_core_timer_table  table;
	struct rf_2a4m1_sme_timer_cfg     cfg;
	sme_sa_query_tick_fn     sa_query_tick_cb;
	sme_twt_sp_fn            twt_sp_cb;
	sme_ps_wake_fn           ps_wake_cb;
	sme_wnm_wake_fn          wnm_wake_cb;
	uint8_t                  last_state;
	bool                     ps_doze_active;
	uint64_t                 ps_period_ms;
	uint32_t                 timeout_auth;
	uint32_t                 timeout_assoc;
	uint32_t                 assoc_sent;      
	uint32_t                 assoc_retx;      
	uint32_t                 timeout_4way;
	uint32_t                 sa_query_ticks;
	uint32_t                 ba_reorder_releases;
	uint32_t                 twt_wakes;
	uint32_t                 twt_sp_ends;
	uint32_t                 ps_listen_wakes;
	uint32_t                 wnm_sleep_wakes;
};
struct rf_2a4m1_rd {
	const uint8_t *p;
	size_t len, pos;
	bool err;
};
struct rf_2a4m1_wr {
	uint8_t *p;
	size_t cap, pos;
	bool err;
};
struct rf_2a4m1_ctr_drbg {
	uint8_t  rf_2a4m1_key[CTR_DRBG_KEYLEN];    
	uint8_t  v[CTR_DRBG_BLOCKLEN];    
	uint64_t reseed_counter;          
	bool     use_df;                  
	bool     ready;                   
};
struct rf_2a4m1_gcmp_replay {
	uint64_t last_pn;    
	bool     valid;      
};
enum {
	RF_2A4M1_GCMP_E_FORMAT = -1,    
	RF_2A4M1_GCMP_E_MIC    = -2,    
	RF_2A4M1_GCMP_E_REPLAY = -3,    
};
struct rf_2a4m1_sae_commit {
	uint16_t group;                       
	uint8_t  scalar[SAE_SCALAR_LEN];      
	uint8_t  element[SAE_ELEMENT_LEN];    
};
struct rf_2a4m1_sae_confirm {
	uint16_t send_confirm;                
	uint8_t  confirm[SAE_CONFIRM_LEN];    
};
struct rf_2a4m1_sme_crypto {
	 
	void   (*kdf)(uint8_t ptk[RF_2A4M1_SME_PTK_LEN], const uint8_t *pmk,
	              const uint8_t anonce[RF_2A4M1_SME_NONCE_LEN], const uint8_t snonce[RF_2A4M1_SME_NONCE_LEN],
	              const rf_2a4m1_mac_addr *a, const rf_2a4m1_mac_addr *b);
	 
	void   (*mic)(uint8_t out[RF_2A4M1_SME_MIC_LEN], const uint8_t *kck,
	              const uint8_t *frame, size_t len);
	 
	size_t (*key_wrap)(uint8_t *out, size_t out_cap, const uint8_t *kek,
	                   const uint8_t *in, size_t in_len);
	size_t (*key_unwrap)(uint8_t *out, size_t out_cap, const uint8_t *kek,
	                     const uint8_t *in, size_t in_len);
	 
	void   (*data_crypt)(uint8_t *buf, size_t len, const uint8_t *tk,
	                     const rf_2a4m1_mac_addr *src, uint64_t pn);
};
struct rf_2a4m1_ba_rx_session {
	struct rf_2a4m1_reorder_buf reorder;   
	uint16_t ssn;                 
	uint16_t bufsize;             
	uint16_t stall;               
	uint32_t rx_n;                
	uint8_t  dt;                  
	bool     valid;               
};
enum rf_2a4m1_sme_role  { RF_2A4M1_SME_ROLE_STA = 0, RF_2A4M1_SME_ROLE_AP = 1 };
enum rf_2a4m1_sme_state { RF_2A4M1_SME_INIT = 0, RF_2A4M1_SME_SCANNING, RF_2A4M1_SME_AUTHED, RF_2A4M1_SME_ASSOCED, RF_2A4M1_SME_4WAY, RF_2A4M1_SME_CONNECTED, RF_2A4M1_SME_FAILED };
enum rf_2a4m1_sme_akm   { RF_2A4M1_SME_AKM_PSK = 0, RF_2A4M1_SME_AKM_SAE = 1, RF_2A4M1_SME_AKM_OWE = 2 };
struct rf_2a4m1_sme_radio {
	uint16_t bw_mhz;            
	uint8_t  ampdu_exp;         
	uint8_t  ampdu_density;     
	uint8_t  rx_stbc;           
	uint8_t  su_bfee_sts;       
};
struct rf_2a4m1_sme {
	uint8_t   role;
	uint8_t   state;
	rf_2a4m1_mac_addr  self, peer;
	uint8_t   pmk[RF_2A4M1_SME_PMK_LEN];
	const struct rf_2a4m1_sme_crypto *crypto;
	struct rf_2a4m1_hal *rf_2a4m1_hal;            
	 
	bool      entropy_ok;
	uint8_t   anonce[RF_2A4M1_SME_NONCE_LEN], snonce[RF_2A4M1_SME_NONCE_LEN];
	uint8_t   ptk[RF_2A4M1_SME_PTK256_LEN], gtk[RF_2A4M1_SME_GTK256_LEN];
	uint8_t   tk_len;           
	uint8_t   pairwise_cipher;  
	uint8_t   gtk_keyid;        
	uint64_t  gtk_rsc;          
	uint64_t  gtk_tx_pn;        
	uint64_t  replay;           
	 
	uint8_t   rekey_ptk[RF_2A4M1_SME_PTK256_LEN];  
	uint64_t  rekey_replay;     
	bool      rekey_pending;    
	bool      m3_sent;          
	 
	bool      rx_hw_decrypted;    
	bool      mgmt_rx_pn_valid;
	uint64_t  mgmt_rx_pn;
	unsigned  mgmt_prot_replay;   
	bool      ptk_installed, gtk_installed, connected;
	 
	unsigned  link_lost_seq;       
	uint16_t  link_lost_reason;    
	uint8_t   link_lost_subtype;   
	uint8_t   link_lost_protected; 
	uint64_t  nonce_salt;
	 
	uint16_t  seq;              
	uint16_t  aid;              
	uint8_t   channel;          
	uint8_t   ssid_len;         
	uint8_t   ssid[RF_2A4M1_MGMT_SSID_MAX];
	 
	unsigned  bss_ann_total;    
	unsigned  bss_ann_peer_ok;  
	uint8_t   bss_ann_ssid_len; 
	uint8_t   bss_ann_ssid[RF_2A4M1_MGMT_SSID_MAX];
	 
	uint16_t  bss_ann_body_len; 
	uint8_t   bss_ann_subtype;  
	uint8_t   bss_ann_body0[16]; 
	 
	unsigned  dbg_rx_calls;     
	unsigned  dbg_rx_mgmt;      
	uint8_t   assoc_ies[64];    
	uint8_t   assoc_ies_len;    
	bool      assoc_rm;         
	void    (*action_rx)(void *ctx, const uint8_t *hdr, const uint8_t *body, size_t len);
	void     *action_rx_ctx;
	uint32_t  action_rx_sc;     
	unsigned  dbg_rx_auth;      
	unsigned  dbg_rx_auth_ok;   
	unsigned  dbg_rx_auth_drop; 
	 
	unsigned  dbg_rx_auth_d_parse; 
	unsigned  dbg_rx_auth_d_algo;  
	unsigned  dbg_rx_auth_d_txn;   
	uint16_t  dbg_rx_auth_blen;    
	uint8_t   dbg_rx_auth_body0[8]; 
	unsigned  bad_mic;          
	 
	unsigned  eapol_m1_rx, eapol_m2_tx, eapol_m3_rx, eapol_m4_tx;
	unsigned  eapol_g1_rx, eapol_g2_tx;   
	unsigned  eapol_g1_tx, eapol_g2_rx;   
	unsigned  group_rekeys;               
	bool      group_rekey_pending;        
	uint64_t  group_rekey_replay;         
	uint16_t  ap_auth_ticks;              
	uint16_t  ap_auth_timeout;            
	unsigned  ap_auth_timeouts;           
	 
	unsigned  eapol_m3_retx;
	 
	unsigned  eapol_m1_retx;
	unsigned  eapol_m1_early;   
	 
	unsigned  dbg_assoc_resp_rx;       
	unsigned  dbg_assoc_resp_nostate;  
	unsigned  dbg_assoc_resp_reject;   
	 
	unsigned  dbg_assoc_resp_no_rsne;
	unsigned  dbg_assoc_resp_ies;      
	 
	unsigned  dbg_fail_reason;         
	unsigned  dbg_commit_reject;       
	 
	unsigned  dbg_sae_c2_status;         
	unsigned  dbg_sae_c2_reject;         
	unsigned  dbg_sae_c2_blen;           
	uint16_t  dbg_sae_c2_rstatus;        
	 
	unsigned  dbg_ac_token_rx;           
	unsigned  dbg_ac_resend;             
	unsigned  dbg_ac_token_missing;      
	unsigned  dbg_ac_resend_dup;         
	unsigned  dbg_ac_build_fail;         
	uint8_t   dbg_my_commit_status;      
	uint16_t  dbg_ap_commit_status;      
	uint8_t   dbg_rsnxe_seen;            
	 
	uint8_t   dbg_ann_ie_ids[12];
	uint8_t   dbg_ann_ie_count;
	uint16_t  dbg_ann_body_len;
	 
	uint8_t   sae_rsnxe[8];
	uint8_t   sae_rsnxe_len;
	uint8_t   sae_h2e_mode;              
	 
	uint8_t   ap_rsnxe[4];
	uint8_t   ap_rsnxe_len;
	 
	uint8_t   ap_extra[96];
	uint8_t   ap_extra_len;
	 
	uint8_t   ap_m3_rsne[96];
	uint8_t   ap_m3_rsne_len;
	 
	uint8_t   ann_rsne[72];
	uint8_t   ann_rsne_len;
	 
	unsigned  dbg_m3_rsne_mismatch;    
	unsigned  dbg_m3_rsne_absent;      
	uint16_t  dbg_m3_rsne_mismatch_len;
	uint8_t   dbg_ann_rsne_len;        
	 
	uint8_t   dbg_m3_kde[72];
	uint8_t   dbg_m3_kde_len;
	 
	uint8_t   m3_rsne_required;
	 
	uint8_t   sae_commit_buf[256];
	size_t    sae_commit_len;
	unsigned  dbg_rx_entry_failed;     
	unsigned  dbg_demux_failed;        
	unsigned  dbg_demux_short;         
	unsigned  dbg_peer_drop;           
	unsigned  dbg_pmf_walk;            
	unsigned  dbg_pmf_rsne;            
	unsigned  dbg_pmf_zero_caps;       
	uint16_t  dbg_pmf_caps;            
	 
	bool      early_m1_valid;
	uint16_t  early_m1_len;
	uint8_t   early_m1[RF_2A4M1_EAPOL_FIXED_LEN + RF_2A4M1_SME_KDE_MAX];
	 
	unsigned  data_rx;
	uint16_t  rx_data_len;
	uint8_t   rf_2a4m1_rx_data[RF_2A4M1_SME_DATA_MAX];
	 
	uint8_t   akm;                  
	 
	uint8_t   assoc_rsne[RF_2A4M1_SME_ASSOC_RSNE_MAX];
	uint8_t   assoc_rsne_len;
	 
	uint8_t   sae_pw_len;
	uint8_t   sae_pw[64];
	struct rf_2a4m1_sae rf_2a4m1_sae;
	uint8_t   sae_phase;            
	 
	bool      sae_retx_armed;       
	uint8_t   sae_retx_try;         
	uint16_t  sae_confirm_sc;       
	unsigned  sae_retx_commit;      
	unsigned  sae_retx_confirm;     
	unsigned  sae_retx_giveup;      
	 
	uint8_t   sae_ac_token[RF_2A4M1_SAE_AC_TOKEN_LEN];
	uint8_t   sae_ac_token_len;     
	uint8_t   sae_ac_sent;          
	bool      sae_ok;               
	unsigned  sae_commit_tx, sae_commit_rx, sae_confirm_tx, sae_confirm_rx;
	 
	uint8_t   owe_priv[RF_2A4M1_P256_SCALAR_LEN];
	uint8_t   owe_pub[RF_2A4M1_P256_POINT_LEN];  
	bool      owe_kp_ok;              
	bool      owe_ok;                 
	unsigned  owe_dh_tx, owe_dh_rx;
	 
	bool             qos_advertise;    
	bool             qos_enabled;      
	struct rf_2a4m1_edca_param edca;            
	struct rf_2a4m1_edca_param edca_advert;     
	bool             edca_advert_set;  
	uint8_t          rx_tid;           
	uint8_t          rx_ac;            
	 
	struct rf_2a4m1_qos_admission admission;    
	uint16_t         addts_last_status;     
	bool             addts_resp_received;   
	uint8_t          addts_dialog;          
	unsigned         addts_grants, addts_denials;   
	 
	uint8_t          rf_2a4m1_pmf_mode;         
	uint8_t          bip_suite;        
	bool             mfp_active;       
	uint16_t         pmf_peer_caps;    
	struct rf_2a4m1_pmf_igtk  igtk;             
	 
	bool             beacon_prot_enabled;  
	struct rf_2a4m1_pmf_igtk  bigtk;            
	bool             ocv_enabled;      
	bool             ocv_auto;         
	struct rf_2a4m1_pmf_oci   oci_local;        
	unsigned         ocv_fail;         
	unsigned         ocv_missing;      
	unsigned         ocv_ok;           
	 
	unsigned         bip_ok;           
	unsigned         bip_mic;          
	unsigned         bip_replay;       
	unsigned         bip_malformed;    
	unsigned         bigtk_installed;  
	unsigned         bigtk_ok;         
	unsigned         bigtk_fail;       
	unsigned         bigtk_replay;     
	unsigned         bigtk_no_mmie;    
	unsigned         bigtk_fail_streak;  
	bool             td_advertise;     
	uint8_t          td_advert_bitmap; 
	uint8_t          td_bitmap;        
	bool             td_received;      
	 
	struct rf_2a4m1_pmf_sa_query sa_query;      
	unsigned         sa_query_comebacks;   
	unsigned         sa_query_resolved;    
	unsigned         mgmt_unprot_dropped;  
	unsigned         mgmt_prot_badmic;     
	unsigned         mgmt_prot_honored;    
	 
	struct rf_2a4m1_sme_ft *ft;
	 
	bool           ht_advertise;        
	struct rf_2a4m1_sme_radio radio;             
	bool           ht_enabled;          
	struct rf_2a4m1_ht_oper rf_2a4m1_ht_oper;             
	struct rf_2a4m1_ht_oper ht_oper_advert;      
	bool           ht_oper_advert_set;  
	struct rf_2a4m1_ht_cap  ht_peer_cap;         
	bool           ht_peer_cap_set;
	 
	struct rf_2a4m1_ba_agreement ba;             
	bool           ba_recipient;        
	uint8_t        ba_recip_tid;        
	 
	struct rf_2a4m1_ba_rx_session ba_rx[RF_2A4M1_BA_RX_TID_MAX];
	uint8_t        ba_rx_sess;          
	uint8_t        ba_rx_sess_max;      
	uint16_t       ba_rx_stall_max;     
	uint16_t       ba_rel_sn[RF_2A4M1_BA_REL_MAX];   
	uint16_t       ba_rel_n;
	bool           ba_responder_off;    
	unsigned       ba_rx_req, ba_tx_rsp, ba_delba_rx;
	 
	unsigned       ba_addba_dup, ba_addba_reneg, ba_addba_open, ba_addba_declined;
	unsigned       ba_reorder_in, ba_reorder_drop, ba_reorder_out;
	 
	struct rf_2a4m1_sme_tdls *tdls;
	 
	struct rf_2a4m1_sme_wnm  *wnm;
	 
	uint64_t         data_tx_pn;          
	uint64_t       (*tx_pn_fn)(void *ctx);  
	void            *tx_pn_ctx;
	struct rf_2a4m1_pn_replay data_rx_replay;      
	uint8_t          installed_tk[RF_2A4M1_SME_TK256_LEN];  
	bool             data_key_valid;      
	unsigned         data_replay;         
	unsigned         eapol_replay_drop;   
	unsigned         auth_req_foreign_drop;  
	 
	unsigned         ba_tx_req, ba_rx_rsp, ba_ok;
	unsigned         saq_tx_req, saq_rx_rsp, saq_ok;
	uint16_t         saq_trans_id;
	 
	unsigned         deauth_tx;
	bool             deauth_protected;
	 
	struct rf_2a4m1_sme_timers *timers;
	uint64_t           now_ms;
	void (*timers_sync_fn)(struct rf_2a4m1_sme_timers *st, uint64_t now_ms);
	void (*timers_cancel_fn)(struct rf_2a4m1_sme_timers *st);
	 
	void (*assoc_resend_fn)(struct rf_2a4m1_sme *s);
};
typedef void (*sme_action_rx_fn)(void *ctx, const uint8_t *hdr, const uint8_t *body, size_t len);
struct mt7601u_hal {
	struct rf_2a4m1_hal rf_2a4m1_hal;
	 
	uint8_t  last_txwi[MT7601U_TXWI_SIZE];
	uint8_t  last_bulkout[MT7601U_USB_MAX_FRAME];  
	uint16_t last_bulkout_len;
	uint16_t last_frame_len;
	uint32_t tx_count;
	 
	const struct mt7601u_cal_backend *cal;
	void                             *cal_ctx;
	uint32_t                          cal_calls;    
};
struct mt7601u_cal_backend {
	int (*cycle)(void *ctx);         
	int (*rf)(void *ctx);            
	int (*rx_dcoc)(void *ctx);       
	int (*tx_lo)(void *ctx);         
	int (*temp)(void *ctx);          
};

/* -- function prototypes (public core surface) -- */
void rf_2a4m1_addts_ap_on_req(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
void rf_2a4m1_addts_on_delts(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
size_t rf_2a4m1_addts_req_build(uint8_t *out, size_t cap, uint8_t dialog, const struct rf_2a4m1_tspec *t);
bool rf_2a4m1_addts_req_parse(const uint8_t *in, size_t len, uint8_t *dialog, struct rf_2a4m1_tspec *out);
size_t rf_2a4m1_addts_rsp_build(uint8_t *out, size_t cap, uint8_t dialog, uint16_t status,
                       const struct rf_2a4m1_tspec *t);
bool rf_2a4m1_addts_rsp_parse(const uint8_t *in, size_t len, uint8_t *dialog, uint16_t *status,
                     struct rf_2a4m1_tspec *out);
void rf_2a4m1_addts_sta_on_resp(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
void rf_2a4m1_aes128_cmac(const uint8_t rf_2a4m1_key[RF_2A4M1_AES128_KEY_LEN],
                 const uint8_t *msg, size_t msg_len, uint8_t mac[RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes128_cmac_vec(const uint8_t rf_2a4m1_key[RF_2A4M1_AES128_KEY_LEN], const uint8_t *const seg[],
                     const size_t seg_len[], size_t nseg, uint8_t mac[RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes128_decrypt_block(const struct rf_2a4m1_aes128_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes128_decrypt_block_soft(const struct rf_2a4m1_aes128_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes128_encrypt_4blocks(const struct rf_2a4m1_aes128_ctx *c,
                            const uint8_t in[4 * RF_2A4M1_AES_BLOCK_LEN],
                            uint8_t out[4 * RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes128_encrypt_block(const struct rf_2a4m1_aes128_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes128_encrypt_block_soft(const struct rf_2a4m1_aes128_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes128_init(struct rf_2a4m1_aes128_ctx *c, const uint8_t rf_2a4m1_key[RF_2A4M1_AES128_KEY_LEN]);
void rf_2a4m1_aes256_cmac_vec(const uint8_t rf_2a4m1_key[RF_2A4M1_AES256_KEY_LEN], const uint8_t *const seg[],
                     const size_t seg_len[], size_t nseg, uint8_t mac[RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes256_encrypt_4blocks(const struct rf_2a4m1_aes256_ctx *c,
                            const uint8_t in[4 * RF_2A4M1_AES_BLOCK_LEN],
                            uint8_t out[4 * RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes256_encrypt_block(const struct rf_2a4m1_aes256_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes256_encrypt_block_soft(const struct rf_2a4m1_aes256_ctx *c,
                          const uint8_t in[RF_2A4M1_AES_BLOCK_LEN], uint8_t out[RF_2A4M1_AES_BLOCK_LEN]);
void rf_2a4m1_aes256_init(struct rf_2a4m1_aes256_ctx *c, const uint8_t rf_2a4m1_key[RF_2A4M1_AES256_KEY_LEN]);
size_t rf_2a4m1_aes_key_unwrap(const uint8_t kek[RF_2A4M1_AES128_KEY_LEN],
                      const uint8_t *in, size_t in_len, uint8_t *out, size_t out_cap);
size_t rf_2a4m1_aes_key_wrap(const uint8_t kek[RF_2A4M1_AES128_KEY_LEN],
                    const uint8_t *in, size_t in_len, uint8_t *out, size_t out_cap);
uint32_t rf_2a4m1_airtime_calc_tx_us(const struct rf_2a4m1_airtime_tx_spec *spec);
rf_2a4m1_s8021x_status rf_2a4m1_airtime_charge_rx(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id,
				uint8_t ac, uint32_t duration_us, uint32_t now_ms);
rf_2a4m1_s8021x_status rf_2a4m1_airtime_charge_tx(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id,
				uint8_t ac, uint32_t duration_us, uint32_t now_ms);
void rf_2a4m1_airtime_decay_idle(struct rf_2a4m1_airtime_sched *sched, uint32_t now_ms, uint32_t idle_timeout_ms);
uint32_t rf_2a4m1_airtime_overhead_us(uint8_t phy, uint8_t is_2ghz, uint8_t is_block_ack);
void rf_2a4m1_airtime_sched_init(struct rf_2a4m1_airtime_sched *sched, uint32_t quantum_us);
rf_2a4m1_s8021x_status rf_2a4m1_airtime_sta_add(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id, uint16_t weight);
rf_2a4m1_s8021x_status rf_2a4m1_airtime_sta_del(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id);
rf_2a4m1_s8021x_status rf_2a4m1_airtime_sta_set_weight(struct rf_2a4m1_airtime_sched *sched, uint8_t sta_id, uint16_t weight);
bool rf_2a4m1_amsdu_build_add(struct rf_2a4m1_amsdu_builder *b, const rf_2a4m1_mac_addr *da, const rf_2a4m1_mac_addr *sa,
                     const uint8_t *msdu, uint16_t msdu_len);
void rf_2a4m1_amsdu_build_init(struct rf_2a4m1_amsdu_builder *b, uint8_t *buf, size_t cap, size_t max_len);
bool rf_2a4m1_amsdu_read_next(struct rf_2a4m1_amsdu_reader *r, rf_2a4m1_mac_addr *da, rf_2a4m1_mac_addr *sa,
                     const uint8_t **msdu, uint16_t *msdu_len);
bool rf_2a4m1_ap_arp_m2u_needed(uint16_t ethertype, const uint8_t *da);
int rf_2a4m1_ap_arp_m2u_plan(const struct rf_2a4m1_ap_m2u_sta *stas, int n,
                    unsigned int *out, int out_max);
enum rf_2a4m1_ap_ps_verdict rf_2a4m1_ap_grp_admit(struct rf_2a4m1_ap_ps_group *g, const uint8_t *msdu,
                                uint16_t len, bool any_doze);
bool rf_2a4m1_ap_grp_beacon_tick(struct rf_2a4m1_ap_ps_group *g);
uint8_t rf_2a4m1_ap_grp_dtim_count(const struct rf_2a4m1_ap_ps_group *g);
void rf_2a4m1_ap_grp_flush(struct rf_2a4m1_ap_ps_group *g);
const uint8_t *rf_2a4m1_ap_grp_head(const struct rf_2a4m1_ap_ps_group *g, uint16_t *len);
uint8_t rf_2a4m1_ap_grp_pending(const struct rf_2a4m1_ap_ps_group *g);
bool rf_2a4m1_ap_grp_release(struct rf_2a4m1_ap_ps_group *g, uint8_t *out, size_t cap, bool *more);
bool rf_2a4m1_ap_grp_tim_bit(const struct rf_2a4m1_ap_ps_group *g);
size_t rf_2a4m1_ap_grp_tim_build(struct rf_2a4m1_ap_ps_group *g, uint8_t *out, size_t cap,
                        uint8_t *pvb, uint8_t pvb_len);
enum rf_2a4m1_ap_ps_verdict rf_2a4m1_ap_ps_admit(struct rf_2a4m1_ap_ps_sta *s, const uint8_t *msdu, uint16_t len);
bool rf_2a4m1_ap_ps_any_dozing(struct rf_2a4m1_ap_ps_sta *const *stas, int n);
void rf_2a4m1_ap_ps_flush(struct rf_2a4m1_ap_ps_sta *s);
const struct rf_2a4m1_ap_ps_frame *rf_2a4m1_ap_ps_frame_head(const struct rf_2a4m1_ap_ps_sta *s);
void rf_2a4m1_ap_ps_group_init(struct rf_2a4m1_ap_ps_group *g, uint8_t dtim_period);
const uint8_t *rf_2a4m1_ap_ps_head(const struct rf_2a4m1_ap_ps_sta *s, uint16_t *len);
void rf_2a4m1_ap_ps_inflight_clear(struct rf_2a4m1_ap_ps_sta *s);
void rf_2a4m1_ap_ps_inflight_drop(struct rf_2a4m1_ap_ps_sta *s, uint16_t seq11);
int rf_2a4m1_ap_ps_inflight_find(const struct rf_2a4m1_ap_ps_sta *s, uint16_t seq11);
uint32_t rf_2a4m1_ap_ps_max_age_ms(void);
bool rf_2a4m1_ap_ps_may_release_beacon(const struct rf_2a4m1_ap_ps_sta *s);
bool rf_2a4m1_ap_ps_may_release_pm0(const struct rf_2a4m1_ap_ps_sta *s);
bool rf_2a4m1_ap_ps_may_release_pspoll(const struct rf_2a4m1_ap_ps_sta *s);
bool rf_2a4m1_ap_ps_may_release_retry(const struct rf_2a4m1_ap_ps_sta *s, const struct rf_2a4m1_ap_ps_frame *head);
void rf_2a4m1_ap_ps_note_halt_pm1(struct rf_2a4m1_ap_ps_sta *s);
void rf_2a4m1_ap_ps_note_released_pm0(struct rf_2a4m1_ap_ps_sta *s, uint32_t n);
void rf_2a4m1_ap_ps_note_released_pspoll(struct rf_2a4m1_ap_ps_sta *s, uint32_t n);
void rf_2a4m1_ap_ps_note_released_retry(struct rf_2a4m1_ap_ps_sta *s, uint32_t n);
void rf_2a4m1_ap_ps_note_rx_data(struct rf_2a4m1_ap_ps_sta *s, bool pm);
void rf_2a4m1_ap_ps_note_rx_mgmt(struct rf_2a4m1_ap_ps_sta *s, bool pm);
void rf_2a4m1_ap_ps_note_rx_null(struct rf_2a4m1_ap_ps_sta *s, bool qos, bool pm);
void rf_2a4m1_ap_ps_note_rx_other(struct rf_2a4m1_ap_ps_sta *s, bool pm);
void rf_2a4m1_ap_ps_note_tx(struct rf_2a4m1_ap_ps_sta *s, const uint8_t *msdu, uint16_t len,
		   uint16_t seq11, uint8_t retries, bool sleeping, uint32_t first_ms);
uint8_t rf_2a4m1_ap_ps_pending(const struct rf_2a4m1_ap_ps_sta *s);
bool rf_2a4m1_ap_ps_release(struct rf_2a4m1_ap_ps_sta *s, uint8_t *out, size_t cap, bool *more);
uint32_t rf_2a4m1_ap_ps_retry_cap(void);
void rf_2a4m1_ap_ps_set_doze(struct rf_2a4m1_ap_ps_sta *s, bool doze);
void rf_2a4m1_ap_ps_sta_init(struct rf_2a4m1_ap_ps_sta *s);
bool rf_2a4m1_ap_ps_tim_bit(const struct rf_2a4m1_ap_ps_sta *s, uint16_t aid);
enum rf_2a4m1_ap_ps_retry_action rf_2a4m1_ap_ps_tx_report(struct rf_2a4m1_ap_ps_sta *s, uint16_t seq11,
					bool success, uint32_t now_ms);
enum rf_2a4m1_ap_txstat_verdict rf_2a4m1_ap_txstat_classify(bool reported, bool success, uint8_t reports,
                                         uint16_t expected_wcid, uint16_t report_wcid);
void rf_2a4m1_ap_txstat_dup(struct rf_2a4m1_ap_txstat *t, uint8_t reports);
uint8_t rf_2a4m1_ap_txstat_ext_retry(uint32_t ext);
void rf_2a4m1_ap_txstat_init(struct rf_2a4m1_ap_txstat *t);
void rf_2a4m1_ap_txstat_note(struct rf_2a4m1_ap_txstat *t, enum rf_2a4m1_ap_txstat_verdict v, uint8_t reports,
                    bool ackreq);
void rf_2a4m1_ap_txstat_note_retry(struct rf_2a4m1_ap_txstat *t, uint8_t retry);
size_t rf_2a4m1_ba_build_addba_req(uint8_t *out, size_t cap, uint8_t dialog_token, uint8_t tid,
                          bool amsdu, bool immediate, uint16_t buf_size,
                          uint16_t timeout, uint16_t ssn);
size_t rf_2a4m1_ba_build_addba_rsp(uint8_t *out, size_t cap, uint8_t dialog_token, uint16_t status,
                          uint8_t tid, bool amsdu, bool immediate, uint16_t buf_size,
                          uint16_t timeout);
size_t rf_2a4m1_ba_originator_addba(struct rf_2a4m1_ba_agreement *a, uint8_t *out, size_t cap,
                           uint8_t dialog_token, uint8_t tid, bool amsdu, bool immediate,
                           uint16_t buf_size, uint16_t timeout, uint16_t ssn);
rf_2a4m1_s8021x_status rf_2a4m1_ba_originator_on_addba_rsp(struct rf_2a4m1_ba_agreement *a, const uint8_t *body,
                                         size_t len);
bool rf_2a4m1_ba_parse_addba_req(const uint8_t *body, size_t len, uint8_t *dialog_token,
                        uint8_t *tid, bool *amsdu, bool *immediate, uint16_t *buf_size,
                        uint16_t *timeout, uint16_t *ssn);
bool rf_2a4m1_ba_parse_addba_rsp(const uint8_t *body, size_t len, uint8_t *dialog_token,
                        uint16_t *status, uint8_t *tid, bool *amsdu, bool *immediate,
                        uint16_t *buf_size, uint16_t *timeout);
bool rf_2a4m1_ba_parse_delba(const uint8_t *body, size_t len, uint8_t *tid, bool *initiator,
                    uint16_t *reason);
void rf_2a4m1_ba_reorder_flush(struct rf_2a4m1_reorder_buf *rb);
void rf_2a4m1_ba_reorder_init(struct rf_2a4m1_reorder_buf *rb, uint16_t ssn, uint16_t win_size,
                     void (*deliver)(void *ctx, uint16_t sn), void *ctx);
int rf_2a4m1_ba_reorder_next_deadline_ms(const struct rf_2a4m1_reorder_buf *rb, uint64_t *out_ms);
uint16_t rf_2a4m1_ba_reorder_pending(const struct rf_2a4m1_reorder_buf *rb);
uint32_t rf_2a4m1_ba_reorder_poll(struct rf_2a4m1_reorder_buf *rb, uint64_t now_ms);
void rf_2a4m1_ba_reorder_release_hole(struct rf_2a4m1_reorder_buf *rb);
rf_2a4m1_s8021x_status rf_2a4m1_ba_reorder_rx(struct rf_2a4m1_reorder_buf *rb, uint16_t sn);
bool rf_2a4m1_ba_seq_before(uint16_t a, uint16_t b);
uint16_t rf_2a4m1_ba_seq_sub(uint16_t a, uint16_t b);
size_t rf_2a4m1_bip_cmac256_mmie_protect(uint8_t *out, size_t out_cap,
                                const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                const uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN],
                                const uint8_t ipn[RF_2A4M1_BIP_IPN_LEN], uint16_t key_id);
int rf_2a4m1_bip_cmac256_mmie_verify(const uint8_t *frame, size_t frame_len,
                            const uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN],
                            uint64_t *replay_ctr, uint16_t *key_id_out);
size_t rf_2a4m1_bip_gmac128_mmie_protect(uint8_t *out, size_t out_cap,
                                const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                                const uint8_t ipn[RF_2A4M1_BIP_IPN_LEN], uint16_t key_id);
int rf_2a4m1_bip_gmac128_mmie_verify(const uint8_t *frame, size_t frame_len,
                            const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                            uint64_t *replay_ctr, uint16_t *key_id_out);
size_t rf_2a4m1_bip_gmac256_mmie_protect(uint8_t *out, size_t out_cap,
                                const uint8_t *hdr, const uint8_t *body, size_t body_len,
                                const uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN],
                                const uint8_t ipn[RF_2A4M1_BIP_IPN_LEN], uint16_t key_id);
int rf_2a4m1_bip_gmac256_mmie_verify(const uint8_t *frame, size_t frame_len,
                            const uint8_t igtk[RF_2A4M1_BIP_IGTK256_LEN],
                            uint64_t *replay_ctr, uint16_t *key_id_out);
size_t rf_2a4m1_bip_mmie_protect(uint8_t *out, size_t out_cap,
                        const uint8_t *hdr, const uint8_t *body, size_t body_len,
                        const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                        const uint8_t ipn[RF_2A4M1_BIP_IPN_LEN], uint16_t key_id);
int rf_2a4m1_bip_mmie_verify(const uint8_t *frame, size_t frame_len,
                    const uint8_t igtk[RF_2A4M1_BIP_IGTK_LEN],
                    uint64_t *replay_ctr, uint16_t *key_id_out);
int rf_2a4m1_ccmp256_decrypt(const uint8_t *in, size_t in_len, size_t hdr_len,
                    const uint8_t tk[32], uint8_t *out, size_t out_cap, uint64_t *pn_out);
size_t rf_2a4m1_ccmp256_encrypt(uint8_t *out, size_t out_cap,
                       const uint8_t *hdr, size_t hdr_len,
                       const uint8_t *payload, size_t payload_len,
                       const uint8_t tk[32], uint8_t key_id, uint64_t pn);
int rf_2a4m1_ccmp_decrypt(const uint8_t *in, size_t in_len, size_t hdr_len,
                 const uint8_t tk[16], uint8_t *out, size_t out_cap, uint64_t *pn_out);
int rf_2a4m1_ccmp_decrypt_rx(const uint8_t *in, size_t in_len, size_t hdr_len,
                    const uint8_t tk[16], uint8_t *out, size_t out_cap,
                    uint64_t *pn_out, struct rf_2a4m1_pn_replay *rp);
size_t rf_2a4m1_ccmp_encrypt(uint8_t *out, size_t out_cap,
                    const uint8_t *hdr, size_t hdr_len,
                    const uint8_t *payload, size_t payload_len,
                    const uint8_t tk[16], uint8_t key_id, uint64_t pn);
void rf_2a4m1_copy_mem(uint8_t *dst, const uint8_t *src, size_t n);
int rf_2a4m1_core_timer_arm(struct rf_2a4m1_core_timer_table *t, uint32_t id,
		   uint64_t deadline_ms, core_timer_cb_t cb, void *ctx);
int rf_2a4m1_core_timer_arm_in(struct rf_2a4m1_core_timer_table *t, uint32_t id,
		      uint64_t now_ms, uint32_t delay_ms,
		      core_timer_cb_t cb, void *ctx);
int rf_2a4m1_core_timer_cancel(struct rf_2a4m1_core_timer_table *t, uint32_t id);
int rf_2a4m1_core_timer_pending(const struct rf_2a4m1_core_timer_table *t, uint32_t id);
void rf_2a4m1_core_timer_table_init(struct rf_2a4m1_core_timer_table *t);
int rf_2a4m1_core_timers_next_ms(const struct rf_2a4m1_core_timer_table *t,
			uint64_t *out_deadline_ms);
uint32_t rf_2a4m1_core_timers_run(struct rf_2a4m1_core_timer_table *t, uint64_t now_ms);
void rf_2a4m1_cqm_init(struct rf_2a4m1_cqm_ctx *c);
enum rf_2a4m1_cqm_event rf_2a4m1_cqm_on_rssi(struct rf_2a4m1_cqm_ctx *c, int32_t rssi_dbm);
void rf_2a4m1_cqm_reset_link(struct rf_2a4m1_cqm_ctx *c);
int32_t rf_2a4m1_cqm_rssi_dbm(const struct rf_2a4m1_cqm_ctx *c);
void rf_2a4m1_cqm_set_rssi_config(struct rf_2a4m1_cqm_ctx *c, int32_t rssi_thold_dbm,
                         uint32_t rssi_hyst_dbm);
bool rf_2a4m1_crypto_ct_eq(const uint8_t *a, const uint8_t *b, size_t len);
bool rf_2a4m1_crypto_entropy_ok(void);
__attribute__((weak))
size_t rf_2a4m1_crypto_platform_entropy(uint8_t *buf, size_t len);
bool rf_2a4m1_crypto_random_bytes(uint8_t *out, size_t len);
int rf_2a4m1_ctr_drbg_generate(struct rf_2a4m1_ctr_drbg *d, uint8_t *out, size_t out_len,
                      const uint8_t *addin, size_t addin_len);
bool rf_2a4m1_ctr_drbg_instantiate(struct rf_2a4m1_ctr_drbg *d, bool use_df,
                          const uint8_t *entropy, size_t entropy_len,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *perso, size_t perso_len);
bool rf_2a4m1_ctr_drbg_reseed(struct rf_2a4m1_ctr_drbg *d,
                     const uint8_t *entropy, size_t entropy_len,
                     const uint8_t *addin, size_t addin_len);
size_t rf_2a4m1_delts_build(uint8_t *out, size_t cap, const struct rf_2a4m1_ts_info *ts, uint16_t reason);
bool rf_2a4m1_delts_parse(const uint8_t *in, size_t len, struct rf_2a4m1_ts_info *ts, uint16_t *reason);
void rf_2a4m1_edca_apply_to_lmac(const struct rf_2a4m1_edca_param *p, struct rf_2a4m1_edca_ac *out);
void rf_2a4m1_edca_defaults(struct rf_2a4m1_edca_param *p);
void rf_2a4m1_edca_fill_lmac_defaults(struct rf_2a4m1_edca_ac *out);
bool rf_2a4m1_edca_param_parse(const uint8_t *body, uint8_t dlen, struct rf_2a4m1_edca_param *out);
size_t rf_2a4m1_ft_action_req_build(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *sta, const rf_2a4m1_mac_addr *target,
                           const uint8_t *elems, size_t elems_len);
bool rf_2a4m1_ft_action_req_parse(const uint8_t *in, size_t len, struct rf_2a4m1_ft_action_req *r);
size_t rf_2a4m1_ft_action_resp_build(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *sta, const rf_2a4m1_mac_addr *target,
                            uint16_t status, const uint8_t *elems, size_t elems_len);
bool rf_2a4m1_ft_action_resp_parse(const uint8_t *in, size_t len, struct rf_2a4m1_ft_action_resp *r);
void rf_2a4m1_ft_ap_on_auth1(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src, const uint8_t *body, size_t len);
void rf_2a4m1_ft_ap_on_ds_request(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
void rf_2a4m1_ft_ap_on_reassoc(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
bool rf_2a4m1_ft_derive_pmk_r0(const uint8_t *xxkey, size_t xxkey_len,
                      const uint8_t *ssid, size_t ssid_len,
                      const uint8_t mdid[RF_2A4M1_FT_MDID_LEN],
                      const uint8_t *r0kh_id, size_t r0kh_len,
                      const rf_2a4m1_mac_addr *s0kh_id,
                      uint8_t pmk_r0[RF_2A4M1_FT_PMK_R0_LEN], uint8_t pmk_r0_name[RF_2A4M1_FT_KEY_NAME_LEN]);
bool rf_2a4m1_ft_derive_pmk_r1(const uint8_t pmk_r0[RF_2A4M1_FT_PMK_R0_LEN],
                      const uint8_t pmk_r0_name[RF_2A4M1_FT_KEY_NAME_LEN],
                      const rf_2a4m1_mac_addr *r1kh_id, const rf_2a4m1_mac_addr *s1kh_id,
                      uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN], uint8_t pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN]);
bool rf_2a4m1_ft_derive_ptk_len(const uint8_t pmk_r1[RF_2A4M1_FT_PMK_R1_LEN],
                       const uint8_t pmk_r1_name[RF_2A4M1_FT_KEY_NAME_LEN],
                       const uint8_t snonce[RF_2A4M1_FT_NONCE_LEN], const uint8_t anonce[RF_2A4M1_FT_NONCE_LEN],
                       const rf_2a4m1_mac_addr *bssid, const rf_2a4m1_mac_addr *sta_addr,
                       uint8_t *ptk, size_t ptk_len, uint8_t ptk_name[RF_2A4M1_FT_KEY_NAME_LEN]);
size_t rf_2a4m1_ft_fte_build(uint8_t *out, size_t cap, const struct rf_2a4m1_ft_fte *f);
bool rf_2a4m1_ft_fte_mic(const uint8_t kck[16], const rf_2a4m1_mac_addr *sta, const rf_2a4m1_mac_addr *ap, uint8_t seq,
                const uint8_t *rsne, size_t rsne_len,
                const uint8_t *mde, size_t mde_len,
                const uint8_t *fte, size_t fte_len,
                const uint8_t key_name[RF_2A4M1_FT_KEY_NAME_LEN],
                const uint8_t *extra, size_t extra_len, uint8_t mic[RF_2A4M1_FT_FTE_MIC_LEN]);
bool rf_2a4m1_ft_fte_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_ft_fte *f);
size_t rf_2a4m1_ft_mde_build(uint8_t *out, size_t cap, uint16_t mdid, uint8_t ft_cap_policy);
bool rf_2a4m1_ft_mde_parse(const uint8_t *ie, size_t len, uint16_t *mdid, uint8_t *ft_cap_policy);
void rf_2a4m1_ft_sta_on_auth2(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
void rf_2a4m1_ft_sta_on_ds_response(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
void rf_2a4m1_ft_sta_on_reassoc(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
int rf_2a4m1_fw_ctrl_ack_ok(const uint32_t *resp, uint32_t nwords);
int rf_2a4m1_fw_ctrl_identity_ok(const uint32_t *resp, uint32_t nwords, struct rf_2a4m1_fw_ctrl_caps *caps);
int rf_2a4m1_fw_ctrl_mod_load_desc(uint16_t mod_id, uint8_t hook, uint8_t blob_kind,
			  const uint8_t *blob, uint16_t blob_len,
			  uint8_t *out, uint32_t out_max, uint32_t *out_len);
int rf_2a4m1_fw_ctrl_wow_config_build(const uint8_t *kck, const uint8_t *kek, uint8_t akm, uint8_t cipher,
			     uint64_t replay_ctr, const struct rf_2a4m1_fw_ctrl_wow_pmf *pmf,
			     uint8_t *out, uint32_t out_max, uint32_t *out_len);
int rf_2a4m1_fw_ctrl_wowlan_to_rule(uint8_t action, uint16_t offset,
			   const uint8_t *mask_bits, uint32_t mask_bytes,
			   const uint8_t *pattern, uint32_t pat_len,
			   uint16_t rule_set_id,
			   uint8_t *out, uint32_t out_max, uint32_t *out_len);
int rf_2a4m1_fw_ctrl_wowlan_to_ruleset(uint8_t action, const struct rf_2a4m1_fw_ctrl_wow_pat *pats, uint32_t n,
			      uint16_t rule_set_id, uint8_t *out, uint32_t out_max, uint32_t *out_len);
uint32_t rf_2a4m1_fw_mod_crc32(const uint8_t *p, uint32_t n);
int rf_2a4m1_fw_wow_pat_add(struct rf_2a4m1_fw_wow_pat_ctx *ctx,
                   const uint8_t *pattern, const uint8_t *mask,
                   size_t len, uint16_t pkt_offset);
void rf_2a4m1_fw_wow_pat_arm(struct rf_2a4m1_fw_wow_pat_ctx *ctx, uint32_t triggers);
void rf_2a4m1_fw_wow_pat_disarm(struct rf_2a4m1_fw_wow_pat_ctx *ctx);
bool rf_2a4m1_fw_wow_pat_eval_eth(struct rf_2a4m1_fw_wow_pat_ctx *ctx,
                         const uint8_t *eth, size_t eth_len,
                         struct rf_2a4m1_fw_wow_wakeup *out);
bool rf_2a4m1_fw_wow_pat_eval_event(struct rf_2a4m1_fw_wow_pat_ctx *ctx, uint32_t event_trig,
                           struct rf_2a4m1_fw_wow_wakeup *out);
void rf_2a4m1_fw_wow_pat_init(struct rf_2a4m1_fw_wow_pat_ctx *ctx, const uint8_t our_mac[6]);
int rf_2a4m1_gcm256_decrypt(const uint8_t rf_2a4m1_key[32], const uint8_t iv[12],
                   const uint8_t *aad, size_t aad_len,
                   const uint8_t *ct, size_t ct_len,
                   const uint8_t tag[16], uint8_t *pt);
void rf_2a4m1_gcm256_encrypt(const uint8_t rf_2a4m1_key[32], const uint8_t iv[12],
                    const uint8_t *aad, size_t aad_len,
                    const uint8_t *pt, size_t pt_len,
                    uint8_t *ct, uint8_t tag[16]);
int rf_2a4m1_gcm_decrypt(const uint8_t rf_2a4m1_key[16], const uint8_t iv[12],
                const uint8_t *aad, size_t aad_len,
                const uint8_t *ct, size_t ct_len,
                const uint8_t tag[16], uint8_t *pt);
void rf_2a4m1_gcm_encrypt(const uint8_t rf_2a4m1_key[16], const uint8_t iv[12],
                 const uint8_t *aad, size_t aad_len,
                 const uint8_t *pt, size_t pt_len,
                 uint8_t *ct, uint8_t tag[16]);
void rf_2a4m1_gcm_gmac_vec(const uint8_t *rf_2a4m1_key, size_t key_len, const uint8_t iv[12],
                  const uint8_t *const seg[], const size_t seg_len[], size_t nseg,
                  uint8_t tag[16]);
int rf_2a4m1_gcmp256_decrypt_rx(const uint8_t *in, size_t in_len, size_t hdr_len,
                       const uint8_t tk[32], uint8_t *out, size_t out_cap,
                       uint64_t *pn_out, struct rf_2a4m1_pn_replay *rp);
size_t rf_2a4m1_gcmp256_encrypt_mpdu(uint8_t *out, size_t out_cap,
                            const uint8_t *hdr, size_t hdr_len,
                            const uint8_t *payload, size_t payload_len,
                            const uint8_t tk[32], uint8_t key_id, uint64_t pn);
int rf_2a4m1_gcmp_decrypt_rx(const uint8_t *in, size_t in_len, size_t hdr_len,
                    const uint8_t tk[16], uint8_t *out, size_t out_cap,
                    uint64_t *pn_out, struct rf_2a4m1_pn_replay *rp);
size_t rf_2a4m1_gcmp_encrypt_mpdu(uint8_t *out, size_t out_cap,
                         const uint8_t *hdr, size_t hdr_len,
                         const uint8_t *payload, size_t payload_len,
                         const uint8_t tk[16], uint8_t key_id, uint64_t pn);
size_t rf_2a4m1_gencap_build_caps(struct rf_2a4m1_sme *s, uint8_t *ie, size_t cap, size_t n);
size_t rf_2a4m1_gencap_build_opers(struct rf_2a4m1_sme *s, uint8_t *ie, size_t cap, size_t n);
void rf_2a4m1_gencap_scan_ies(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t len, bool sta);
size_t rf_2a4m1_gtk_kde_build_len(uint8_t *out, size_t cap, const uint8_t *gtk,
                         size_t gtk_len, uint8_t keyid);
bool rf_2a4m1_gtk_kde_find_len(const uint8_t *kd, size_t len, uint8_t *gtk,
                      size_t expected_len, uint8_t *keyid);
void rf_2a4m1_hkdf_sha256_expand(const uint8_t *prk, size_t prk_len,
                        const uint8_t *rf_2a4m1_info, size_t info_len,
                        uint8_t *out, size_t out_len);
void rf_2a4m1_hkdf_sha256_extract(const uint8_t *salt, size_t salt_len,
                         const uint8_t *ikm, size_t ikm_len, uint8_t prk[RF_2A4M1_SHA256_DIGEST_LEN]);
void rf_2a4m1_hmac_sha1(const uint8_t *rf_2a4m1_key, size_t key_len,
               const uint8_t *msg, size_t msg_len, uint8_t out[RF_2A4M1_SHA1_DIGEST_LEN]);
void rf_2a4m1_hmac_sha256(const uint8_t *rf_2a4m1_key, size_t key_len,
                 const uint8_t *msg, size_t msg_len, uint8_t out[RF_2A4M1_SHA256_DIGEST_LEN]);
size_t rf_2a4m1_ht_cap_build(uint8_t *out, size_t cap, const struct rf_2a4m1_ht_cap *c);
bool rf_2a4m1_ht_cap_parse(const uint8_t *body, uint8_t dlen, struct rf_2a4m1_ht_cap *out);
size_t rf_2a4m1_ht_oper_build(uint8_t *out, size_t cap, const struct rf_2a4m1_ht_oper *o);
bool rf_2a4m1_ht_oper_parse(const uint8_t *body, uint8_t dlen, struct rf_2a4m1_ht_oper *out);
void rf_2a4m1_ht_rc_init(struct rf_2a4m1_ht_rc *rc, uint8_t max_mcs);
uint8_t rf_2a4m1_ht_rc_update(struct rf_2a4m1_ht_rc *rc, bool acked);
void rf_2a4m1_ibss_generate_bssid(const uint8_t seed[RF_2A4M1_ETH_ALEN], rf_2a4m1_mac_addr *bssid_out);
int rf_2a4m1_ibss_ie_build(uint8_t *out, size_t cap, uint16_t atim_window);
void rf_2a4m1_ibss_init(struct rf_2a4m1_ibss_state *st);
rf_2a4m1_s8021x_status rf_2a4m1_ibss_join(struct rf_2a4m1_ibss_state *st,
			const uint8_t *ssid, uint8_t ssid_len,
			const rf_2a4m1_mac_addr *bssid, uint8_t channel,
			uint16_t beacon_int_tu, uint16_t atim_window);
void rf_2a4m1_ibss_leave(struct rf_2a4m1_ibss_state *st);
rf_2a4m1_s8021x_status rf_2a4m1_ibss_on_beacon(struct rf_2a4m1_ibss_state *st,
			     const rf_2a4m1_mac_addr *peer_mac,
			     const rf_2a4m1_mac_addr *peer_bssid,
			     const uint8_t *ssid, uint8_t ssid_len,
			     uint64_t peer_tsf_us, int8_t rssi_dbm,
			     uint32_t now_ms, bool *merged_out);
uint8_t rf_2a4m1_ibss_prune_peers(struct rf_2a4m1_ibss_state *st, uint32_t now_ms, uint32_t timeout_ms);
bool rf_2a4m1_ie_read_next(struct rf_2a4m1_ie_reader *r, uint8_t *id, const uint8_t **data, uint8_t *dlen);
bool rf_2a4m1_ie_write(struct rf_2a4m1_ie_writer *w, uint8_t id, const uint8_t *data, uint8_t dlen);
void rf_2a4m1_ieee80211_kdf_length(const uint8_t *rf_2a4m1_key, size_t key_len,
                          const char *label, size_t label_len,
                          const uint8_t *ctx, size_t ctx_len,
                          uint8_t *out, size_t out_bits);
void rf_2a4m1_ieee80211_prf(const uint8_t *rf_2a4m1_key, size_t key_len,
                   const char *label, size_t label_len,
                   const uint8_t *data, size_t data_len,
                   uint8_t *out, size_t out_len);
size_t rf_2a4m1_mesh_close_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_close_frame *f);
bool rf_2a4m1_mesh_close_parse(const uint8_t *in, size_t len, struct rf_2a4m1_mesh_close_frame *f);
size_t rf_2a4m1_mesh_config_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_config *c);
bool rf_2a4m1_mesh_config_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_mesh_config *c);
size_t rf_2a4m1_mesh_confirm_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_confirm_frame *f);
bool rf_2a4m1_mesh_confirm_parse(const uint8_t *in, size_t len, struct rf_2a4m1_mesh_confirm_frame *f);
void rf_2a4m1_mesh_hwmp_init(struct rf_2a4m1_mesh_hwmp *h, const rf_2a4m1_mac_addr *self);
int rf_2a4m1_mesh_hwmp_rx_perr(struct rf_2a4m1_mesh_hwmp *h, const uint8_t *ie, size_t len,
                      const rf_2a4m1_mac_addr *transmitter);
rf_2a4m1_s8021x_status rf_2a4m1_mesh_hwmp_rx_prep(struct rf_2a4m1_mesh_hwmp *h, const uint8_t *ie, size_t len,
                                const rf_2a4m1_mac_addr *transmitter, uint32_t link_metric);
rf_2a4m1_s8021x_status rf_2a4m1_mesh_hwmp_rx_preq(struct rf_2a4m1_mesh_hwmp *h, const uint8_t *ie, size_t len,
                                const rf_2a4m1_mac_addr *transmitter, uint32_t link_metric,
                                uint8_t *out, size_t cap, size_t *out_len);
size_t rf_2a4m1_mesh_hwmp_start_preq(struct rf_2a4m1_mesh_hwmp *h, const rf_2a4m1_mac_addr *target, uint32_t path_disc_id,
                            uint8_t ttl, uint32_t lifetime, uint8_t *out, size_t cap);
size_t rf_2a4m1_mesh_id_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_id *m);
bool rf_2a4m1_mesh_id_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_mesh_id *m);
size_t rf_2a4m1_mesh_mpm_close(struct rf_2a4m1_mesh_peer *p, uint16_t reason, uint8_t *out, size_t cap);
size_t rf_2a4m1_mesh_mpm_open(struct rf_2a4m1_mesh_peer *p, uint8_t *out, size_t cap);
rf_2a4m1_s8021x_status rf_2a4m1_mesh_mpm_rx(struct rf_2a4m1_mesh_peer *p, const rf_2a4m1_mac_addr *src,
                          const uint8_t *in, size_t len,
                          uint8_t *out, size_t cap, size_t *out_len);
size_t rf_2a4m1_mesh_open_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_open_frame *f);
bool rf_2a4m1_mesh_open_parse(const uint8_t *in, size_t len, struct rf_2a4m1_mesh_open_frame *f);
bool rf_2a4m1_mesh_path_invalidate(struct rf_2a4m1_mesh_path_table *t, const rf_2a4m1_mac_addr *dest);
struct rf_2a4m1_mesh_path *rf_2a4m1_mesh_path_lookup(struct rf_2a4m1_mesh_path_table *t, const rf_2a4m1_mac_addr *dest);
void rf_2a4m1_mesh_path_table_init(struct rf_2a4m1_mesh_path_table *t);
bool rf_2a4m1_mesh_path_update(struct rf_2a4m1_mesh_path_table *t, const rf_2a4m1_mac_addr *dest, const rf_2a4m1_mac_addr *next_hop,
                      uint32_t sn, uint32_t metric, uint8_t hop_count, uint32_t lifetime);
void rf_2a4m1_mesh_peer_init(struct rf_2a4m1_mesh_peer *p, const rf_2a4m1_mac_addr *self, const rf_2a4m1_mac_addr *peer,
                    const struct rf_2a4m1_mesh_id *mid, const struct rf_2a4m1_mesh_config *cfg,
                    uint16_t local_link_id);
size_t rf_2a4m1_mesh_peering_ie_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_peering_ie *p);
bool rf_2a4m1_mesh_peering_ie_parse(const uint8_t *ie, size_t len, enum rf_2a4m1_mesh_mpm_kind kind,
                           struct rf_2a4m1_mesh_peering_ie *p);
bool rf_2a4m1_mesh_perr_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_mesh_perr *e);
size_t rf_2a4m1_mesh_prep_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_prep *r);
bool rf_2a4m1_mesh_prep_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_mesh_prep *r);
size_t rf_2a4m1_mesh_preq_build(uint8_t *out, size_t cap, const struct rf_2a4m1_mesh_preq *q);
bool rf_2a4m1_mesh_preq_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_mesh_preq *q);
size_t rf_2a4m1_mgmt_build_assoc_req(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                            const rf_2a4m1_mac_addr *sa, uint16_t seq_ctrl,
                            uint16_t cap_info, uint16_t listen_interval,
                            const uint8_t *ssid, uint8_t ssid_len,
                            const uint8_t *rates, uint8_t n_rates,
                            const uint8_t *rsn, uint8_t rsn_len,
                            const uint8_t *extra_ies, uint8_t extra_ies_len);
size_t rf_2a4m1_mgmt_build_assoc_resp(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *da,
                             const rf_2a4m1_mac_addr *bssid, uint16_t seq_ctrl, uint16_t cap_info,
                             uint16_t status, uint16_t aid,
                             const uint8_t *rates, uint8_t n_rates,
                             const uint8_t *extra_ies, uint8_t extra_ies_len);
size_t rf_2a4m1_mgmt_build_auth_open(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                            const rf_2a4m1_mac_addr *sa, uint16_t seq_ctrl);
size_t rf_2a4m1_mgmt_build_auth_resp(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *da,
                            const rf_2a4m1_mac_addr *bssid, uint16_t seq_ctrl,
                            uint16_t algo, uint16_t status);
size_t rf_2a4m1_mgmt_build_auth_sae_commit(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                                  const rf_2a4m1_mac_addr *sa, uint16_t seq_ctrl, uint16_t status,
                                  uint16_t group,
                                  const uint8_t *scalar, uint8_t scalar_len,
                                  const uint8_t *element, uint8_t element_len);
size_t rf_2a4m1_mgmt_build_auth_sae_commit_ac(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                                     const rf_2a4m1_mac_addr *sa, uint16_t seq_ctrl,
                                     uint16_t status, uint16_t group,
                                     const uint8_t *scalar, uint8_t scalar_len,
                                     const uint8_t *element, uint8_t element_len,
                                     const uint8_t *token, uint8_t token_len, bool h2e);
size_t rf_2a4m1_mgmt_build_auth_sae_confirm(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                                   const rf_2a4m1_mac_addr *sa, uint16_t seq_ctrl,
                                   uint16_t send_confirm,
                                   const uint8_t *confirm, uint8_t confirm_len);
size_t rf_2a4m1_mgmt_build_beacon(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *bssid,
                         uint16_t seq_ctrl, uint64_t timestamp, uint16_t beacon_int,
                         uint16_t cap_info, const uint8_t *ssid, uint8_t ssid_len,
                         uint8_t channel, const uint8_t *rates, uint8_t n_rates,
                         const uint8_t *rsn, uint8_t rsn_len);
size_t rf_2a4m1_mgmt_build_probe_req(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *da,
                            const rf_2a4m1_mac_addr *sa, const rf_2a4m1_mac_addr *bssid, uint16_t seq_ctrl,
                            const uint8_t *ssid, uint8_t ssid_len,
                            const uint8_t *rates, uint8_t n_rates);
size_t rf_2a4m1_mgmt_build_probe_resp(uint8_t *out, size_t cap, const rf_2a4m1_mac_addr *da,
                             const rf_2a4m1_mac_addr *bssid, uint16_t seq_ctrl, uint64_t timestamp,
                             uint16_t beacon_int, uint16_t cap_info,
                             const uint8_t *ssid, uint8_t ssid_len, uint8_t channel,
                             const uint8_t *rates, uint8_t n_rates,
                             const uint8_t *rsn, uint8_t rsn_len);
bool rf_2a4m1_mgmt_parse_assoc_resp(const uint8_t *body, uint16_t blen,
                           uint16_t *cap, uint16_t *status, uint16_t *aid);
bool rf_2a4m1_mgmt_parse_auth(const uint8_t *body, uint16_t blen,
                     uint16_t *algo, uint16_t *txn, uint16_t *status);
bool rf_2a4m1_mgmt_parse_auth_sae_commit(const uint8_t *body, uint16_t blen, uint16_t *group,
                                const uint8_t **scalar, const uint8_t **element);
bool rf_2a4m1_mgmt_parse_auth_sae_confirm(const uint8_t *body, uint16_t blen, uint16_t *send_confirm,
                                 const uint8_t **confirm);
bool rf_2a4m1_mgmt_parse_beacon(const uint8_t *body, uint16_t blen, struct rf_2a4m1_beacon_info *bi);
bool rf_2a4m1_mgmt_parse_hdr(const uint8_t *f, uint16_t len, struct rf_2a4m1_mgmt_hdr *out);
bool rf_2a4m1_mgmt_parse_sae_token_req(const uint8_t *body, uint16_t blen, uint16_t *group,
                              const uint8_t **token, uint8_t *token_len, bool h2e);
int rf_2a4m1_mt7601u_build_txwi(uint8_t out[MT7601U_TXWI_SIZE],
                       const struct rf_2a4m1_tx_params *tp, const struct rf_2a4m1_mpdu *m);
int rf_2a4m1_mt7601u_hal_rx_bulk_in(struct mt7601u_hal *mh, const uint8_t *buf, uint16_t len);
int rf_2a4m1_mt7601u_hal_rx_submit(struct mt7601u_hal *mh, const uint8_t *rxwi, uint16_t rxwi_len,
                          const uint8_t *frame, uint16_t frame_len);
int rf_2a4m1_mt7601u_hal_tx_status(struct mt7601u_hal *mh, uint32_t fifo);
bool rf_2a4m1_mt7601u_pad_odd_align(int verdict);
bool rf_2a4m1_mt7601u_pad_odd_nozero(int verdict);
bool rf_2a4m1_mt7601u_pad_refuse_short(int verdict);
bool rf_2a4m1_mt7601u_pad_stripped(int verdict);
int rf_2a4m1_mt7601u_parse_rxwi(const uint8_t *rxwi, uint16_t rxwi_len,
                       const uint8_t *frame, uint16_t frame_len, struct rf_2a4m1_rxinfo *out);
int rf_2a4m1_mt7601u_parse_tx_status(uint32_t fifo, struct rf_2a4m1_hal_tx_status *out);
int rf_2a4m1_mt7601u_remove_hdr_pad(uint32_t rf_2a4m1_rxinfo, uint8_t *data, uint16_t len,
                           int rule, uint8_t **out_data, uint16_t *out_len);
int rf_2a4m1_mt7601u_rx_strip_hdr_pad(uint32_t rf_2a4m1_rxinfo, uint8_t *data, uint16_t len,
                             uint8_t **out_data, uint16_t *out_len);
int rf_2a4m1_mt7601u_usb_rx_unwrap(const uint8_t *in, uint16_t in_len,
                          const uint8_t **rxwi, uint16_t *rxwi_len,
                          const uint8_t **payload, uint16_t *payload_len);
int rf_2a4m1_mt7601u_usb_rx_wrap(uint8_t *out, uint16_t out_cap,
                        const uint8_t *rxwi, uint16_t rxwi_len,
                        const uint8_t *payload, uint16_t payload_len,
                        uint16_t *out_len);
int rf_2a4m1_mt7601u_usb_tx_wrap(uint8_t *out, uint16_t out_cap,
                        const uint8_t *txwi, uint16_t txwi_len,
                        const uint8_t *payload, uint16_t payload_len,
                        uint8_t qsel, bool wiv, uint16_t *out_len);
uint8_t rf_2a4m1_multivif_active_mask(const struct rf_2a4m1_multivif_sched *s);
int rf_2a4m1_multivif_add(struct rf_2a4m1_multivif_sched *s, enum rf_2a4m1_multivif_type type,
		 const rf_2a4m1_mac_addr *mac, uint8_t channel, uint8_t bw_mhz,
		 uint16_t dwell_ms);
rf_2a4m1_s8021x_status rf_2a4m1_multivif_del(struct rf_2a4m1_multivif_sched *s, uint8_t vif_id);
void rf_2a4m1_multivif_init(struct rf_2a4m1_multivif_sched *s);
rf_2a4m1_s8021x_status rf_2a4m1_multivif_set_active(struct rf_2a4m1_multivif_sched *s, uint8_t vif_id, bool active);
rf_2a4m1_s8021x_status rf_2a4m1_multivif_set_channel(struct rf_2a4m1_multivif_sched *s, uint8_t vif_id,
				   uint8_t channel, uint8_t bw_mhz);
bool rf_2a4m1_owe_derive(const uint8_t priv[RF_2A4M1_P256_SCALAR_LEN],
                const uint8_t own_pub[RF_2A4M1_P256_POINT_LEN], const uint8_t peer_pub[RF_2A4M1_P256_POINT_LEN],
                bool own_is_client, uint8_t pmk[RF_2A4M1_SHA256_DIGEST_LEN], uint8_t pmkid[16]);
bool rf_2a4m1_p256_ecdh(const uint8_t priv[RF_2A4M1_P256_SCALAR_LEN], const uint8_t peer_pub[RF_2A4M1_P256_POINT_LEN],
               uint8_t dhkey[RF_2A4M1_P256_COORD_LEN]);
bool rf_2a4m1_p256_point_add(const uint8_t a[64], const uint8_t b[64], uint8_t out[64]);
bool rf_2a4m1_p256_point_from_x(const uint8_t x_be[32], uint8_t out[64]);
bool rf_2a4m1_p256_point_mul(const uint8_t scalar[32], const uint8_t pt[64], uint8_t out[64]);
void rf_2a4m1_p256_point_negate(const uint8_t in[64], uint8_t out[64]);
bool rf_2a4m1_p256_point_valid(const uint8_t pt[64]);
bool rf_2a4m1_p256_reduce_mod_p(const uint8_t *in, size_t in_len, uint8_t out[32]);
void rf_2a4m1_p256_scalar_add_n(const uint8_t a[32], const uint8_t b[32], uint8_t out[32]);
void rf_2a4m1_p256_scalar_reduce_mod_nm1_plus1(const uint8_t in[32], uint8_t out[32]);
bool rf_2a4m1_p256_scalar_valid(const uint8_t s[32]);
bool rf_2a4m1_p256_sswu(const uint8_t u_be[32], uint8_t out[64]);
void rf_2a4m1_pbkdf2_hmac_sha1(const uint8_t *pw, size_t pw_len,
                      const uint8_t *salt, size_t salt_len,
                      uint32_t iter, uint8_t *out, size_t dk_len);
bool rf_2a4m1_pmf_action_is_robust(uint8_t category);
void rf_2a4m1_pmf_ap_on_spurious_reassoc(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src);
size_t rf_2a4m1_pmf_bigtk_kde_build_len(uint8_t *out, size_t cap, const uint8_t *bigtk, size_t bigtk_len,
                               uint16_t key_id, uint64_t bipn);
bool rf_2a4m1_pmf_bigtk_kde_find_len(const uint8_t *kd, size_t len, uint8_t *bigtk, size_t bigtk_cap,
                            size_t *bigtk_len_out, uint16_t *key_id, uint64_t *bipn);
size_t rf_2a4m1_pmf_build_protected_mgmt(struct rf_2a4m1_pmf_igtk *k, uint8_t *out, size_t cap, uint8_t subtype,
                                const rf_2a4m1_mac_addr *da, const rf_2a4m1_mac_addr *sa, const rf_2a4m1_mac_addr *bssid,
                                const uint8_t *body, size_t body_len, uint16_t seq_ctrl);
size_t rf_2a4m1_pmf_comeback_ie_build(uint8_t *out, size_t cap, uint32_t comeback_tu);
size_t rf_2a4m1_pmf_group_protect(struct rf_2a4m1_pmf_igtk *k, uint8_t *out, size_t cap,
                         const uint8_t *hdr, const uint8_t *body, size_t body_len);
int rf_2a4m1_pmf_group_verify(struct rf_2a4m1_pmf_igtk *k, const uint8_t *frame, size_t len);
void rf_2a4m1_pmf_igtk_install_suite(struct rf_2a4m1_pmf_igtk *k, enum rf_2a4m1_pmf_bip_suite suite,
                            const uint8_t *igtk, size_t igtk_len,
                            uint16_t key_id, uint64_t ipn_start);
size_t rf_2a4m1_pmf_igtk_kde_build_len(uint8_t *out, size_t cap, const uint8_t *igtk, size_t igtk_len,
                              uint16_t key_id, uint64_t ipn);
bool rf_2a4m1_pmf_igtk_kde_find_len(const uint8_t *kd, size_t len, uint8_t *igtk, size_t igtk_cap,
                           size_t *igtk_len_out, uint16_t *key_id, uint64_t *ipn);
void rf_2a4m1_pmf_igtk_wipe(struct rf_2a4m1_pmf_igtk *k);
bool rf_2a4m1_pmf_is_robust_mgmt(uint16_t fc, const uint8_t *body, size_t body_len);
uint16_t rf_2a4m1_pmf_mode_caps(enum rf_2a4m1_pmf_mode mode);
uint16_t rf_2a4m1_pmf_negotiate(enum rf_2a4m1_pmf_mode local, uint16_t peer_rsn_caps, bool *mfp_active);
size_t rf_2a4m1_pmf_oci_element_build(uint8_t *out, size_t cap, const struct rf_2a4m1_pmf_oci *oci);
bool rf_2a4m1_pmf_oci_element_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_pmf_oci *oci);
bool rf_2a4m1_pmf_oci_freq_mhz(uint8_t op_class, uint8_t chan, int *freq_mhz);
size_t rf_2a4m1_pmf_oci_kde_build(uint8_t *out, size_t cap, const struct rf_2a4m1_pmf_oci *oci);
bool rf_2a4m1_pmf_oci_kde_find(const uint8_t *kd, size_t len, struct rf_2a4m1_pmf_oci *oci);
bool rf_2a4m1_pmf_ocv_verify(const struct rf_2a4m1_pmf_oci *peer_oci, const struct rf_2a4m1_pmf_oci *local_chan);
size_t rf_2a4m1_pmf_rsne_build_suites(uint8_t *out, size_t cap,
                             uint8_t group_cipher, uint8_t pairwise_cipher,
                             uint8_t akm, uint16_t rsn_caps, uint8_t bip_suite);
bool rf_2a4m1_pmf_rsne_parse(const uint8_t *ie, size_t len, uint16_t *rsn_caps, bool *has_group_mgmt);
bool rf_2a4m1_pmf_rsne_parse_suites(const uint8_t *ie, size_t len, struct rf_2a4m1_pmf_rsne_info *rf_2a4m1_info);
bool rf_2a4m1_pmf_rx_unprotected_ok(uint16_t fc, const uint8_t *body, size_t body_len, bool mfp_active);
size_t rf_2a4m1_pmf_sa_query_build(uint8_t *out, size_t cap, uint8_t action, uint16_t trans_id);
void rf_2a4m1_pmf_sa_query_init(struct rf_2a4m1_pmf_sa_query *q, unsigned max_retries, unsigned timeout_ticks);
bool rf_2a4m1_pmf_sa_query_on_response(struct rf_2a4m1_pmf_sa_query *q, const uint8_t *in, size_t len);
bool rf_2a4m1_pmf_sa_query_parse(const uint8_t *in, size_t len, uint8_t *action, uint16_t *trans_id);
size_t rf_2a4m1_pmf_sa_query_respond(const uint8_t *in, size_t len, uint8_t *out, size_t cap);
size_t rf_2a4m1_pmf_sa_query_start(struct rf_2a4m1_pmf_sa_query *q, uint8_t *out, size_t cap, uint16_t tid);
size_t rf_2a4m1_pmf_sa_query_tick(struct rf_2a4m1_pmf_sa_query *q, uint8_t *out, size_t cap);
size_t rf_2a4m1_pmf_td_kde_build(uint8_t *out, size_t cap, uint8_t bitmap);
bool rf_2a4m1_pmf_td_kde_find(const uint8_t *kd, size_t len, uint8_t *bitmap);
int rf_2a4m1_pmksa_add(struct rf_2a4m1_pmksa_cache *c,
	      const uint8_t bssid[6], const uint8_t pmkid[PMKSA_PMKID_LEN],
	      const uint8_t *pmk, size_t pmk_len, uint8_t akm,
	      uint64_t now_ms, uint64_t lifetime_ms);
bool rf_2a4m1_pmksa_del(struct rf_2a4m1_pmksa_cache *c, const uint8_t bssid[6],
	       const uint8_t *pmkid);
size_t rf_2a4m1_pmksa_expire(struct rf_2a4m1_pmksa_cache *c, uint64_t now_ms);
void rf_2a4m1_pmksa_flush(struct rf_2a4m1_pmksa_cache *c);
void rf_2a4m1_pmksa_init(struct rf_2a4m1_pmksa_cache *c);
const struct rf_2a4m1_pmksa_entry *rf_2a4m1_pmksa_lookup_bssid(struct rf_2a4m1_pmksa_cache *c,
					     const uint8_t bssid[6],
					     uint64_t now_ms);
const struct rf_2a4m1_pmksa_entry *rf_2a4m1_pmksa_lookup_pmkid(struct rf_2a4m1_pmksa_cache *c,
					     const uint8_t bssid[6],
					     const uint8_t pmkid[PMKSA_PMKID_LEN],
					     uint64_t now_ms);
bool rf_2a4m1_pno_add_matchset(struct rf_2a4m1_pno_ctx *p, const uint8_t *ssid, size_t ssid_len,
                      bool has_rssi_thold, int32_t rssi_thold_dbm);
bool rf_2a4m1_pno_add_plan(struct rf_2a4m1_pno_ctx *p, uint32_t interval_ms, uint32_t iterations);
void rf_2a4m1_pno_clear_results(struct rf_2a4m1_pno_ctx *p);
void rf_2a4m1_pno_init(struct rf_2a4m1_pno_ctx *p);
uint32_t rf_2a4m1_pno_next_interval_ms(struct rf_2a4m1_pno_ctx *p);
bool rf_2a4m1_pno_on_bss(struct rf_2a4m1_pno_ctx *p, const uint8_t bssid[6],
                const uint8_t *ssid, size_t ssid_len,
                uint8_t channel, int32_t rssi_dbm);
bool rf_2a4m1_pno_start(struct rf_2a4m1_pno_ctx *p, uint64_t reqid,
               bool has_min_rssi, int32_t min_rssi_dbm);
void rf_2a4m1_pno_stop(struct rf_2a4m1_pno_ctx *p);
bool rf_2a4m1_pspoll_parse(const uint8_t *in, size_t len, uint16_t *aid,
                  rf_2a4m1_mac_addr *bssid, rf_2a4m1_mac_addr *ta);
enum rf_2a4m1_qos_admit_result rf_2a4m1_qos_admission_admit(struct rf_2a4m1_qos_admission *a, uint8_t tsid, uint8_t ac,
                                          uint8_t direction, uint16_t medium_time);
enum rf_2a4m1_qos_admit_result rf_2a4m1_qos_admission_admit_tspec(struct rf_2a4m1_qos_admission *a, const struct rf_2a4m1_tspec *granted);
void rf_2a4m1_qos_admission_init(struct rf_2a4m1_qos_admission *a);
bool rf_2a4m1_qos_admission_release(struct rf_2a4m1_qos_admission *a, uint8_t tsid);
bool rf_2a4m1_qos_admission_release_ts(struct rf_2a4m1_qos_admission *a, const struct rf_2a4m1_ts_info *ts);
void rf_2a4m1_qos_admission_set_limit(struct rf_2a4m1_qos_admission *a, uint8_t ac, uint32_t limit);
void rf_2a4m1_qos_apply_lmac(struct rf_2a4m1_sme *s);
size_t rf_2a4m1_qos_ctrl_build(uint8_t *out, size_t cap, const struct rf_2a4m1_qos_ctrl *q);
uint16_t rf_2a4m1_qos_ctrl_pack(const struct rf_2a4m1_qos_ctrl *q);
bool rf_2a4m1_qos_ctrl_parse(const uint8_t *in, size_t len, struct rf_2a4m1_qos_ctrl *out);
void rf_2a4m1_qos_ctrl_unpack(uint16_t v, struct rf_2a4m1_qos_ctrl *out);
bool rf_2a4m1_qos_scan_ies(const uint8_t *ies, size_t len,
                  bool *saw_wmm_info, struct rf_2a4m1_edca_param *edca_out, bool *saw_edca);
uint8_t rf_2a4m1_qos_up_to_ac(uint8_t up);
void rf_2a4m1_rf_freq_cal_init(struct rf_2a4m1_rf_freq_cal *fc, int32_t init_cap,
                      int32_t cap_min, int32_t cap_max,
                      int32_t deadband, int32_t max_step);
void rf_2a4m1_rf_freq_cal_sample(struct rf_2a4m1_rf_freq_cal *fc, int32_t freq_off);
bool rf_2a4m1_rf_freq_cal_step(struct rf_2a4m1_rf_freq_cal *fc, int32_t *new_cap);
void rf_2a4m1_rf_tssi_init(struct rf_2a4m1_rf_tssi_loop *tl, int32_t ref_tssi, int32_t slope_q8,
                  int32_t comp_min_qdbm, int32_t comp_max_qdbm,
                  int32_t step_max_qdbm, int32_t temp_ref);
int32_t rf_2a4m1_rf_tssi_update(struct rf_2a4m1_rf_tssi_loop *tl, int32_t raw_tssi, int32_t temp_now);
size_t rf_2a4m1_ric_rde_build(uint8_t *out, size_t cap, const struct rf_2a4m1_ric_rde *r);
bool rf_2a4m1_ric_rde_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_ric_rde *r);
size_t rf_2a4m1_ric_request_build(uint8_t *out, size_t cap, uint8_t rdie_id,
                         const struct rf_2a4m1_tspec *list, size_t n);
bool rf_2a4m1_ric_request_parse(const uint8_t *in, size_t len, struct rf_2a4m1_ric_request *out);
size_t rf_2a4m1_ric_response_build(uint8_t *out, size_t cap, uint8_t rdie_id, const struct rf_2a4m1_tspec *list,
                          const uint16_t *status, size_t n);
bool rf_2a4m1_ric_response_parse(const uint8_t *in, size_t len, struct rf_2a4m1_ric_response *out, size_t *consumed);
void rf_2a4m1_rx_robust_mgmt(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len);
void rf_2a4m1_sa_query_sta_respond(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len);
bool rf_2a4m1_sae_commit(struct rf_2a4m1_sae *s, const uint8_t pt[RF_2A4M1_P256_POINT_LEN],
                const rf_2a4m1_mac_addr *mac_a, const rf_2a4m1_mac_addr *mac_b);
bool rf_2a4m1_sae_commit_pwe(struct rf_2a4m1_sae *s, const uint8_t pwe[RF_2A4M1_P256_POINT_LEN]);
bool rf_2a4m1_sae_commit_pwe_material(struct rf_2a4m1_sae *s, const uint8_t pwe[RF_2A4M1_P256_POINT_LEN],
                             const uint8_t rnd[RF_2A4M1_SAE_KEY_LEN], const uint8_t mask[RF_2A4M1_SAE_KEY_LEN]);
void rf_2a4m1_sae_confirm(const struct rf_2a4m1_sae *s, uint16_t send_confirm, uint8_t out[RF_2A4M1_SAE_KEY_LEN]);
bool rf_2a4m1_sae_derive_pt_h2e(uint8_t pt[RF_2A4M1_P256_POINT_LEN],
                       const uint8_t *ssid, size_t ssid_len,
                       const uint8_t *password, size_t password_len,
                       const uint8_t *identifier, size_t identifier_len);
bool rf_2a4m1_sae_derive_pwe_from_pt(uint8_t pwe[RF_2A4M1_P256_POINT_LEN], const uint8_t pt[RF_2A4M1_P256_POINT_LEN],
                            const rf_2a4m1_mac_addr *mac_a, const rf_2a4m1_mac_addr *mac_b);
bool rf_2a4m1_sae_derive_pwe_hnp(uint8_t pwe[RF_2A4M1_P256_POINT_LEN],
                        const uint8_t *password, size_t password_len,
                        const uint8_t *identifier, size_t identifier_len,
                        const rf_2a4m1_mac_addr *mac_a, const rf_2a4m1_mac_addr *mac_b);
bool rf_2a4m1_sae_process_commit(struct rf_2a4m1_sae *s, const uint8_t peer_scalar[RF_2A4M1_SAE_KEY_LEN],
                        const uint8_t peer_element[RF_2A4M1_P256_POINT_LEN]);
enum rf_2a4m1_sae_pwe_method rf_2a4m1_sae_pwe_method_for_peer_ex(const uint8_t *rsnxe, size_t rsnxe_len,
                                               bool allow_hnp);
bool rf_2a4m1_sae_verify_confirm(const struct rf_2a4m1_sae *s, uint16_t send_confirm,
                        const uint8_t peer_confirm[RF_2A4M1_SAE_KEY_LEN]);
void rf_2a4m1_sae_wipe(struct rf_2a4m1_sae *s);
void rf_2a4m1_sha1(const uint8_t *data, size_t len, uint8_t out[RF_2A4M1_SHA1_DIGEST_LEN]);
void rf_2a4m1_sha1_final(struct rf_2a4m1_sha1_ctx *c, uint8_t out[RF_2A4M1_SHA1_DIGEST_LEN]);
void rf_2a4m1_sha1_init(struct rf_2a4m1_sha1_ctx *c);
void rf_2a4m1_sha1_sw(const uint8_t *data, size_t len, uint8_t out[RF_2A4M1_SHA1_DIGEST_LEN]);
void rf_2a4m1_sha1_update(struct rf_2a4m1_sha1_ctx *c, const uint8_t *d, size_t n);
void rf_2a4m1_sha256(const uint8_t *data, size_t len, uint8_t out[RF_2A4M1_SHA256_DIGEST_LEN]);
void rf_2a4m1_sha256_final(struct rf_2a4m1_sha256_ctx *c, uint8_t out[RF_2A4M1_SHA256_DIGEST_LEN]);
void rf_2a4m1_sha256_init(struct rf_2a4m1_sha256_ctx *c);
void rf_2a4m1_sha256_sw(const uint8_t *data, size_t len, uint8_t out[RF_2A4M1_SHA256_DIGEST_LEN]);
void rf_2a4m1_sha256_update(struct rf_2a4m1_sha256_ctx *c, const uint8_t *d, size_t n);
enum rf_2a4m1_pmf_bip_suite rf_2a4m1_sme_active_bip_suite(const struct rf_2a4m1_sme *s);
rf_2a4m1_s8021x_status rf_2a4m1_sme_addts_request(struct rf_2a4m1_sme *s, uint8_t tsid, uint8_t ac,
                                uint8_t direction, uint16_t medium_time);
void rf_2a4m1_sme_ap_on_g2(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len,
                  uint16_t rx_ki, uint64_t rx_replay,
                  const uint8_t *rx_kd, uint16_t rx_kdl);
void rf_2a4m1_sme_ap_on_m2(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len,
                  uint64_t rx_replay, const uint8_t rx_nonce[RF_2A4M1_SME_NONCE_LEN],
                  const uint8_t *rx_kd, uint16_t rx_kdl);
void rf_2a4m1_sme_ap_on_m4(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len, uint64_t rx_replay);
size_t rf_2a4m1_sme_assoc_rsne_ie(const struct rf_2a4m1_sme *s, uint8_t *out, size_t cap);
rf_2a4m1_s8021x_status rf_2a4m1_sme_ba_establish(struct rf_2a4m1_sme *s, uint8_t tid, uint16_t ssn);
rf_2a4m1_s8021x_status rf_2a4m1_sme_ba_rx_data(struct rf_2a4m1_sme *s, uint8_t tid, uint16_t sn);
void rf_2a4m1_sme_ba_rx_flush(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_ba_rx_flush_tid(struct rf_2a4m1_sme *s, uint8_t tid);
uint16_t rf_2a4m1_sme_ba_rx_pending(const struct rf_2a4m1_sme *s);
uint16_t rf_2a4m1_sme_ba_rx_pending_tid(const struct rf_2a4m1_sme *s, uint8_t tid);
uint16_t rf_2a4m1_sme_ba_rx_release_hole(struct rf_2a4m1_sme *s, uint8_t tid);
size_t rf_2a4m1_sme_ba_rx_released(const struct rf_2a4m1_sme *s, uint16_t *out, size_t cap);
rf_2a4m1_s8021x_status rf_2a4m1_sme_bind_hal(struct rf_2a4m1_sme *s, struct rf_2a4m1_hal *rf_2a4m1_hal);
size_t rf_2a4m1_sme_bip_key_len(enum rf_2a4m1_pmf_bip_suite suite);
void rf_2a4m1_sme_bip_mmie_shape(const struct rf_2a4m1_pmf_igtk *k, size_t *mmie_len, uint8_t *mmie_body);
uint16_t rf_2a4m1_sme_cap_info(void);
rf_2a4m1_s8021x_status rf_2a4m1_sme_connect_start(struct rf_2a4m1_sme *s);
extern const struct rf_2a4m1_sme_crypto rf_2a4m1_sme_crypto_real;
void rf_2a4m1_sme_data_keys_wipe(struct rf_2a4m1_sme *s);
rf_2a4m1_s8021x_status rf_2a4m1_sme_data_tx(struct rf_2a4m1_sme *s, const uint8_t *payload, uint16_t len);
rf_2a4m1_s8021x_status rf_2a4m1_sme_data_tx_qos(struct rf_2a4m1_sme *s, const uint8_t *payload, uint16_t len, uint8_t up);
rf_2a4m1_s8021x_status rf_2a4m1_sme_delts(struct rf_2a4m1_sme *s, uint8_t tsid);
bool rf_2a4m1_sme_eapol_key_decode(const uint8_t *in, size_t len, uint16_t *key_info,
                          uint64_t *replay, uint8_t nonce[RF_2A4M1_SME_NONCE_LEN],
                          uint8_t *key_data, uint16_t key_data_cap,
                          uint16_t *key_data_len);
size_t rf_2a4m1_sme_eapol_key_encode(uint8_t *out, size_t cap, uint16_t key_info,
                            uint16_t key_len, uint64_t replay,
                            const uint8_t nonce[RF_2A4M1_SME_NONCE_LEN],
                            const uint8_t *key_data, uint16_t key_data_len);
void rf_2a4m1_sme_eapol_restart(struct rf_2a4m1_sme *s);
bool rf_2a4m1_sme_entropy_gate(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_ft_attach(struct rf_2a4m1_sme *s, struct rf_2a4m1_sme_ft *ft);
void rf_2a4m1_sme_ft_drop_roam(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_ft_establish(struct rf_2a4m1_sme *s);
bool rf_2a4m1_sme_ft_is_enabled(const struct rf_2a4m1_sme *s);
bool rf_2a4m1_sme_ft_is_target(const struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src);
void rf_2a4m1_sme_ft_on_connected(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_ft_on_install_tk(struct rf_2a4m1_sme *s, const uint8_t *tk, size_t tkl);
rf_2a4m1_s8021x_status rf_2a4m1_sme_ft_roam(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *target);
rf_2a4m1_s8021x_status rf_2a4m1_sme_ft_roam_over_ds(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *target);
__attribute__((warn_unused_result))
bool rf_2a4m1_sme_gen_material(struct rf_2a4m1_sme *s, uint8_t *dst, size_t n, uint64_t salt);
void rf_2a4m1_sme_group_keys_wipe(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_init(struct rf_2a4m1_sme *s, enum rf_2a4m1_sme_role role, const rf_2a4m1_mac_addr *self,
              const uint8_t pmk[RF_2A4M1_SME_PMK_LEN], const struct rf_2a4m1_sme_crypto *crypto,
              uint64_t nonce_salt);
void rf_2a4m1_sme_install_data_key(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_install_mgmt_group_keys(struct rf_2a4m1_sme *s, const uint8_t *kde, size_t kl);
int rf_2a4m1_sme_mgmt_unwrap(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len, uint8_t *plain, size_t cap);
uint16_t rf_2a4m1_sme_next_seq(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_notify_timers(struct rf_2a4m1_sme *s);
size_t rf_2a4m1_sme_owe_dh_ie_build(uint8_t *out, size_t cap, const uint8_t pub_xy[RF_2A4M1_P256_POINT_LEN]);
bool rf_2a4m1_sme_owe_on_assoc_resp(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t ies_len);
void rf_2a4m1_sme_rekey_abort(struct rf_2a4m1_sme *s);
uint8_t rf_2a4m1_sme_rsn_akm(const struct rf_2a4m1_sme *s);
uint16_t rf_2a4m1_sme_rsn_caps(const struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_rx(struct rf_2a4m1_sme *s, const uint8_t *in, size_t len);
void rf_2a4m1_sme_rx_mgmt(struct rf_2a4m1_sme *s, const uint8_t *frame, size_t len);
void rf_2a4m1_sme_rx_spurious_reassoc(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src);
void rf_2a4m1_sme_sa_query_tick(struct rf_2a4m1_sme *s);
uint32_t rf_2a4m1_sme_sae_retx_interval_ms(void);
uint32_t rf_2a4m1_sme_sae_retx_max(void);
bool rf_2a4m1_sme_sae_retx_pending(const struct rf_2a4m1_sme *s);
bool rf_2a4m1_sme_sae_retx_tick(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_sae_rx_auth(struct rf_2a4m1_sme *s, const struct rf_2a4m1_mgmt_hdr *h);
bool rf_2a4m1_sme_sae_tx_commit(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_set_action_rx(struct rf_2a4m1_sme *s, sme_action_rx_fn fn, void *ctx);
void rf_2a4m1_sme_set_admission_limit(struct rf_2a4m1_sme *s, uint8_t ac, uint32_t limit);
void rf_2a4m1_sme_set_akm(struct rf_2a4m1_sme *s, enum rf_2a4m1_sme_akm akm);
void rf_2a4m1_sme_set_assoc_ies(struct rf_2a4m1_sme *s, const uint8_t *ies, size_t len);
void rf_2a4m1_sme_set_assoc_rsne(struct rf_2a4m1_sme *s, const uint8_t *ie, size_t len);
void rf_2a4m1_sme_set_beacon_protection(struct rf_2a4m1_sme *s, bool on);
void rf_2a4m1_sme_set_edca_advert(struct rf_2a4m1_sme *s, const struct rf_2a4m1_edca_param *p);
void rf_2a4m1_sme_set_ft(struct rf_2a4m1_sme *s, uint16_t mdid, const uint8_t *ssid, size_t ssid_len,
                const uint8_t *r0kh_id, size_t r0kh_len);
void rf_2a4m1_sme_set_ht_advertise(struct rf_2a4m1_sme *s, bool on);
void rf_2a4m1_sme_set_ht_oper(struct rf_2a4m1_sme *s, const struct rf_2a4m1_ht_oper *o);
void rf_2a4m1_sme_set_ocv(struct rf_2a4m1_sme *s, bool on, uint8_t op_class, uint8_t prim_chan, uint8_t seg1_freq);
void rf_2a4m1_sme_set_pairwise_cipher(struct rf_2a4m1_sme *s, uint8_t cipher);
void rf_2a4m1_sme_set_peer(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *peer);
void rf_2a4m1_sme_set_pmf(struct rf_2a4m1_sme *s, enum rf_2a4m1_pmf_mode mode);
void rf_2a4m1_sme_set_qos_advertise(struct rf_2a4m1_sme *s, bool on);
void rf_2a4m1_sme_set_ric_deny(struct rf_2a4m1_sme *s, bool deny);
void rf_2a4m1_sme_set_ric_request(struct rf_2a4m1_sme *s, const struct rf_2a4m1_tspec *t);
void rf_2a4m1_sme_set_ssid(struct rf_2a4m1_sme *s, const uint8_t *ssid, uint8_t len);
void rf_2a4m1_sme_set_time_ms(struct rf_2a4m1_sme *s, uint64_t now_ms);
void rf_2a4m1_sme_set_transition_disable(struct rf_2a4m1_sme *s, uint8_t bitmap);
void rf_2a4m1_sme_set_tx_pn(struct rf_2a4m1_sme *s, uint64_t (*fn)(void *ctx), void *ctx);
void rf_2a4m1_sme_sta_on_g1(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len,
                   uint16_t rx_ki, uint64_t rx_replay,
                   const uint8_t *rx_kd, uint16_t rx_kdl);
void rf_2a4m1_sme_sta_on_m1_frame(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len, uint16_t rx_ki);
void rf_2a4m1_sme_sta_on_m3(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len,
                   uint64_t rx_replay, const uint8_t rx_nonce[RF_2A4M1_SME_NONCE_LEN],
                   const uint8_t *rx_kd, uint16_t rx_kdl);
bool rf_2a4m1_sme_tdls_rx_data(struct rf_2a4m1_sme *s, const rf_2a4m1_mac_addr *src_mac,
                      const uint8_t *payload, size_t plen);
void rf_2a4m1_sme_timers_cancel_all(struct rf_2a4m1_sme_timers *st);
void rf_2a4m1_sme_timers_cancel_ps_doze(struct rf_2a4m1_sme_timers *st);
void rf_2a4m1_sme_timers_init(struct rf_2a4m1_sme_timers *st, struct rf_2a4m1_sme *s,
		     sme_sa_query_tick_fn sa_query_tick_cb);
int rf_2a4m1_sme_timers_next_ms(const struct rf_2a4m1_sme_timers *st, uint64_t *out_deadline_ms);
void rf_2a4m1_sme_timers_sync(struct rf_2a4m1_sme_timers *st, uint64_t now_ms);
uint32_t rf_2a4m1_sme_timers_tick(struct rf_2a4m1_sme_timers *st, uint64_t now_ms);
rf_2a4m1_s8021x_status rf_2a4m1_sme_tx_action_body(struct rf_2a4m1_sme *s, const uint8_t *body, size_t len);
void rf_2a4m1_sme_tx_action_dot11(struct rf_2a4m1_sme *s, const uint8_t *body, size_t body_len);
void rf_2a4m1_sme_tx_assoc_req(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_tx_ft_frame(struct rf_2a4m1_sme *s, uint8_t kind, const uint8_t *payload, size_t plen);
void rf_2a4m1_sme_tx_protected_data(struct rf_2a4m1_sme *s, const uint8_t *payload, size_t len);
rf_2a4m1_s8021x_status rf_2a4m1_sme_tx_protected_deauth(struct rf_2a4m1_sme *s, uint16_t reason);
rf_2a4m1_s8021x_status rf_2a4m1_sme_tx_protected_disassoc(struct rf_2a4m1_sme *s, uint16_t reason);
void rf_2a4m1_sme_tx_qos_frame(struct rf_2a4m1_sme *s, uint8_t kind, const uint8_t *payload, size_t plen);
void rf_2a4m1_sme_tx_raw(struct rf_2a4m1_sme *s, uint8_t *f, size_t len);
void rf_2a4m1_sme_tx_reassoc_comeback(struct rf_2a4m1_sme *s, const uint8_t *resp, size_t resp_len);
void rf_2a4m1_sme_wnm_sta_wipe(struct rf_2a4m1_sme *s);
void rf_2a4m1_sme_wnm_wipe_all(struct rf_2a4m1_sme *s);
void rf_2a4m1_sta_on_m1(struct rf_2a4m1_sme *s, const uint8_t *pdu, size_t pdu_len);
const struct rf_2a4m1_channel_survey *rf_2a4m1_survey_at(const struct rf_2a4m1_channel_survey_table *t,
                                       uint32_t idx);
uint32_t rf_2a4m1_survey_busy_pct(const struct rf_2a4m1_channel_survey *s);
const struct rf_2a4m1_channel_survey *rf_2a4m1_survey_get(const struct rf_2a4m1_channel_survey_table *t,
                                        uint16_t freq_mhz);
void rf_2a4m1_survey_init(struct rf_2a4m1_channel_survey_table *t);
int rf_2a4m1_survey_record_cca(struct rf_2a4m1_channel_survey_table *t, uint16_t freq_mhz,
                      uint32_t active_ms, uint32_t busy_ms, uint32_t tx_ms,
                      bool noise_valid, int8_t noise_dbm);
int rf_2a4m1_survey_record_rx(struct rf_2a4m1_channel_survey_table *t, uint16_t freq_mhz,
                     int8_t rssi_dbm, uint32_t air_us, bool is_beacon);
bool rf_2a4m1_tdls_derive_tpk_len(const uint8_t snonce[RF_2A4M1_TDLS_NONCE_LEN], const uint8_t anonce[RF_2A4M1_TDLS_NONCE_LEN],
                         const rf_2a4m1_mac_addr *mac_i, const rf_2a4m1_mac_addr *mac_r, const rf_2a4m1_mac_addr *bssid,
                         uint8_t *tpk, size_t tpk_len);
size_t rf_2a4m1_tdls_ftie_build(uint8_t *out, size_t cap, const struct rf_2a4m1_tdls_ftie *f);
void rf_2a4m1_tdls_ftie_mic(const uint8_t kck[RF_2A4M1_TDLS_TPK_KCK_LEN],
                   const rf_2a4m1_mac_addr *init, const rf_2a4m1_mac_addr *resp, uint8_t trans_seq,
                   const uint8_t *lid, size_t lid_len,
                   const uint8_t *tie, size_t tie_len,
                   const uint8_t *ftie, size_t ftie_len,
                   uint8_t mic[RF_2A4M1_TDLS_MIC_LEN]);
bool rf_2a4m1_tdls_ftie_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_tdls_ftie *f);
size_t rf_2a4m1_tdls_link_id_build(uint8_t *out, size_t cap, const struct rf_2a4m1_tdls_link_id *l);
bool rf_2a4m1_tdls_link_id_parse(const uint8_t *ie, size_t len, struct rf_2a4m1_tdls_link_id *l);
bool rf_2a4m1_tdls_on_setup_confirm(struct rf_2a4m1_tdls_peer *p, const uint8_t *in, size_t len);
size_t rf_2a4m1_tdls_on_setup_req(struct rf_2a4m1_tdls_peer *p, const uint8_t *in, size_t len,
                         const uint8_t anonce[RF_2A4M1_TDLS_NONCE_LEN], uint8_t *out, size_t cap);
size_t rf_2a4m1_tdls_on_setup_resp(struct rf_2a4m1_tdls_peer *p, const uint8_t *in, size_t len,
                          uint8_t *out, size_t cap);
bool rf_2a4m1_tdls_on_teardown(struct rf_2a4m1_tdls_peer *p, const uint8_t *in, size_t len);
void rf_2a4m1_tdls_peer_init(struct rf_2a4m1_tdls_peer *p, const rf_2a4m1_mac_addr *self, const rf_2a4m1_mac_addr *peer,
                    const rf_2a4m1_mac_addr *bssid, bool is_initiator,
                    uint8_t dialog_token, uint32_t key_lifetime);
bool rf_2a4m1_tdls_peer_set_tpk_len(struct rf_2a4m1_tdls_peer *p, size_t tpk_len);
size_t rf_2a4m1_tdls_setup_confirm_build(uint8_t *out, size_t cap, const struct rf_2a4m1_tdls_setup_confirm *r);
bool rf_2a4m1_tdls_setup_confirm_parse(const uint8_t *in, size_t len, struct rf_2a4m1_tdls_setup_confirm *r);
bool rf_2a4m1_tdls_setup_req_parse(const uint8_t *in, size_t len, struct rf_2a4m1_tdls_setup_req *r);
size_t rf_2a4m1_tdls_setup_resp_build(uint8_t *out, size_t cap, const struct rf_2a4m1_tdls_setup_resp *r);
bool rf_2a4m1_tdls_setup_resp_parse(const uint8_t *in, size_t len, struct rf_2a4m1_tdls_setup_resp *r);
bool rf_2a4m1_tdls_teardown_parse(const uint8_t *in, size_t len, struct rf_2a4m1_tdls_teardown *t);
size_t rf_2a4m1_tdls_tie_build(uint8_t *out, size_t cap, uint32_t key_lifetime);
bool rf_2a4m1_tdls_tie_parse(const uint8_t *ie, size_t len, uint32_t *key_lifetime);
bool rf_2a4m1_tim_bit_set(uint8_t *pvb, uint8_t pvb_len, uint16_t aid, bool set);
size_t rf_2a4m1_tim_build(uint8_t *out, size_t cap, uint8_t dtim_count, uint8_t dtim_period,
                 uint8_t bitmap_ctrl, const uint8_t *pvb, uint8_t pvb_len);
uint32_t rf_2a4m1_ts_info_pack(const struct rf_2a4m1_ts_info *i);
void rf_2a4m1_ts_info_unpack(uint32_t v, struct rf_2a4m1_ts_info *out);
size_t rf_2a4m1_tspec_build(uint8_t *out, size_t cap, const struct rf_2a4m1_tspec *t);
bool rf_2a4m1_tspec_parse(const uint8_t *body, uint8_t dlen, struct rf_2a4m1_tspec *out);
void rf_2a4m1_tx_eapol(struct rf_2a4m1_sme *s, uint16_t key_info, uint16_t key_len, uint64_t replay,
              const uint8_t *nonce, const uint8_t *key_data, uint16_t key_data_len);
void rf_2a4m1_tx_eapol_ptk(struct rf_2a4m1_sme *s, const uint8_t *mic_ptk, uint16_t key_info,
                  uint16_t key_len, uint64_t replay, const uint8_t *nonce,
                  const uint8_t *key_data, uint16_t key_data_len);
void rf_2a4m1_txpwr_init(struct rf_2a4m1_txpwr_ctx *t, int32_t chip_min_qdbm,
                int32_t chip_max_2g_qdbm, int32_t chip_max_5g_qdbm);
int32_t rf_2a4m1_txpwr_resolve_qdbm(const struct rf_2a4m1_txpwr_ctx *t, uint8_t ch,
                           int32_t rate_offset_qdbm);
bool rf_2a4m1_txpwr_set_reg_chan(struct rf_2a4m1_txpwr_ctx *t, uint8_t ch, int32_t reg_qdbm);
void rf_2a4m1_txpwr_set_sar(struct rf_2a4m1_txpwr_ctx *t, enum rf_2a4m1_txpwr_band_idx band,
                   bool enable, int32_t sar_qdbm);
void rf_2a4m1_txpwr_set_thermal_backoff(struct rf_2a4m1_txpwr_ctx *t, int32_t backoff_qdbm);
void rf_2a4m1_txpwr_set_user(struct rf_2a4m1_txpwr_ctx *t, enum rf_2a4m1_txpwr_user_mode mode,
                    int32_t user_qdbm);
int rf_2a4m1_wds_encap_eth(const uint8_t *eth, size_t eth_len,
		  const rf_2a4m1_mac_addr *ra, const rf_2a4m1_mac_addr *ta,
		  uint16_t seq_ctl, bool use_qos, uint16_t qos_ctl,
		  uint8_t *out, size_t cap);
int rf_2a4m1_wds_hdr_build(uint8_t *out, size_t cap, const struct rf_2a4m1_wds_hdr *h);
size_t rf_2a4m1_wmm_info_build(uint8_t *out, size_t cap, uint8_t qos_info);
bool rf_2a4m1_wmm_info_parse(const uint8_t *body, uint8_t dlen, uint8_t *qos_info_out);
size_t rf_2a4m1_wmm_param_build(uint8_t *out, size_t cap, const struct rf_2a4m1_edca_param *p);
bool rf_2a4m1_wmm_param_parse(const uint8_t *body, uint8_t dlen, struct rf_2a4m1_edca_param *out);
void rf_2a4m1_wnm_sleep_ap_wipe(struct rf_2a4m1_wnm_sleep_ap *a);
void rf_2a4m1_wnm_sleep_sta_wipe(struct rf_2a4m1_wnm_sleep_sta *s);
void rf_2a4m1_wpa_derive_ptk(const uint8_t pmk[RF_2A4M1_WPA_PMK_LEN],
                    const rf_2a4m1_mac_addr *aa, const rf_2a4m1_mac_addr *spa,
                    const uint8_t anonce[RF_2A4M1_WPA_NONCE_LEN],
                    const uint8_t snonce[RF_2A4M1_WPA_NONCE_LEN],
                    uint8_t ptk[RF_2A4M1_WPA_PTK_LEN]);
void rf_2a4m1_zero_mem(void *p, size_t n);

/* -- inline helpers (lifted from header static-inline) -- */
static inline uint16_t rf_2a4m1_get_le16(const uint8_t *p);
static inline uint32_t rf_2a4m1_get_le32(const uint8_t *p);
static inline void rf_2a4m1_put_le16(uint8_t *p, uint16_t v);
static inline void rf_2a4m1_put_le24(uint8_t *p, uint32_t v);
static inline void rf_2a4m1_put_le32(uint8_t *p, uint32_t v);
static inline uint16_t rf_2a4m1_get_be16(const uint8_t *p);
static inline uint32_t rf_2a4m1_get_be32(const uint8_t *p);
static inline void rf_2a4m1_put_be16(uint8_t *p, uint16_t v);
static inline void rf_2a4m1_put_be32(uint8_t *p, uint32_t v);
static inline uint64_t rf_2a4m1_get_le40(const uint8_t *p);
static inline uint64_t rf_2a4m1_get_le48(const uint8_t *p);
static inline void rf_2a4m1_put_le40(uint8_t *p, uint64_t v);
static inline void rf_2a4m1_put_le48(uint8_t *p, uint64_t v);
static inline void rf_2a4m1_put_le64(uint8_t *p, uint64_t v);
static inline uint64_t rf_2a4m1_get_be64(const uint8_t *p);
static inline void rf_2a4m1_put_be64(uint8_t *p, uint64_t v);
static inline void rf_2a4m1_rd_init(struct rf_2a4m1_rd *r, const uint8_t *p, size_t len);
static inline bool rf_2a4m1_rd_ok(const struct rf_2a4m1_rd *r);
static inline size_t rf_2a4m1_rd_remaining(const struct rf_2a4m1_rd *r);
static inline const uint8_t *rf_2a4m1_rd_bytes(struct rf_2a4m1_rd *r, size_t n);
static inline uint8_t rf_2a4m1_rd_u8(struct rf_2a4m1_rd *r);
static inline uint16_t rf_2a4m1_rd_le16(struct rf_2a4m1_rd *r);
static inline uint32_t rf_2a4m1_rd_le32(struct rf_2a4m1_rd *r);
static inline bool rf_2a4m1_rd_skip(struct rf_2a4m1_rd *r, size_t n);
static inline void rf_2a4m1_wr_init(struct rf_2a4m1_wr *w, uint8_t *p, size_t cap);
static inline size_t rf_2a4m1_wr_done(const struct rf_2a4m1_wr *w);
static inline void rf_2a4m1_wr_bytes(struct rf_2a4m1_wr *w, const uint8_t *src, size_t n);
static inline void rf_2a4m1_wr_u8(struct rf_2a4m1_wr *w, uint8_t v);
static inline void rf_2a4m1_wr_le16(struct rf_2a4m1_wr *w, uint16_t v);
static inline void rf_2a4m1_wr_le24(struct rf_2a4m1_wr *w, uint32_t v);
static inline void rf_2a4m1_wr_le32(struct rf_2a4m1_wr *w, uint32_t v);
static inline uint8_t *rf_2a4m1_wr_tail(struct rf_2a4m1_wr *w);
static inline size_t rf_2a4m1_wr_avail(const struct rf_2a4m1_wr *w);
static inline void rf_2a4m1_wr_advance(struct rf_2a4m1_wr *w, size_t n);
static inline void rf_2a4m1_crypto_wipe(void *p, size_t n);
static inline void rf_2a4m1_pn_replay_reset(struct rf_2a4m1_pn_replay *r);
static inline unsigned rf_2a4m1_pn_replay_tid(const uint8_t *hdr);
static inline bool rf_2a4m1_pn_replay_ok(const struct rf_2a4m1_pn_replay *r, unsigned tid, uint64_t pn);
static inline void rf_2a4m1_pn_replay_commit(struct rf_2a4m1_pn_replay *r, unsigned tid, uint64_t pn);
static inline void rf_2a4m1_ie_reader_init(struct rf_2a4m1_ie_reader *r, const uint8_t *buf, size_t len);
static inline void rf_2a4m1_ie_writer_init(struct rf_2a4m1_ie_writer *w, uint8_t *buf, size_t cap);
static inline size_t rf_2a4m1_ie_writer_len(const struct rf_2a4m1_ie_writer *w);
static const uint8_t rf_2a4m1_llc_snap_eapol[8];
static const uint8_t rf_2a4m1_supp_rates_11g[8];
static const uint8_t rf_2a4m1_supp_rates_11a[8];
static inline int rf_2a4m1_hal_start(struct rf_2a4m1_hal *h, const struct rf_2a4m1_hal_cfg *cfg);
static inline int rf_2a4m1_hal_tx(struct rf_2a4m1_hal *h, struct rf_2a4m1_mpdu *m, const struct rf_2a4m1_tx_params *tp);
static inline int rf_2a4m1_hal_set_lower_mac(struct rf_2a4m1_hal *h, const struct rf_2a4m1_lmac_cfg *cfg);
static inline void rf_2a4m1_hal_deliver_rx(struct rf_2a4m1_hal *h, const struct rf_2a4m1_rxinfo *rx);
static inline void rf_2a4m1_hal_deliver_tx_status(struct rf_2a4m1_hal *h, const struct rf_2a4m1_hal_tx_status *ts);
static inline bool rf_2a4m1_mesh_id_eq(const struct rf_2a4m1_mesh_id *a, const struct rf_2a4m1_mesh_id *b);
static inline bool rf_2a4m1_mesh_hwmp_sn_gt(uint32_t a, uint32_t b);
static inline bool rf_2a4m1_pmf_caps_mfpc(uint16_t caps);
static inline bool rf_2a4m1_pmf_caps_mfpr(uint16_t caps);
static inline bool rf_2a4m1_pmf_caps_ocvc(uint16_t caps);
static inline int rf_2a4m1_pmf_beacon_verify(struct rf_2a4m1_pmf_igtk *bigtk, const uint8_t *frame, size_t len);
static inline uint8_t rf_2a4m1_edca_ecwmin(uint8_t ecw);
static inline uint8_t rf_2a4m1_edca_ecwmax(uint8_t ecw);
static inline uint8_t rf_2a4m1_edca_ecw(uint8_t emin, uint8_t emax);
static inline uint16_t rf_2a4m1_edca_cw_from_ecw(uint8_t e);
static inline uint8_t rf_2a4m1_sme_tk_len(const struct rf_2a4m1_sme *s);
static inline uint8_t rf_2a4m1_sme_pairwise_cipher(const struct rf_2a4m1_sme *s);
static inline size_t rf_2a4m1_sme_ptk_len(const struct rf_2a4m1_sme *s);
static inline bool rf_2a4m1_sme_bytes_eq(const uint8_t *a, const uint8_t *b, size_t n);
static inline bool rf_2a4m1_sme_bytes_zero(const uint8_t *p, size_t n);
static inline void rf_2a4m1_sme_cancel_timers(struct rf_2a4m1_sme *s);
static inline bool rf_2a4m1_tdls_link_id_eq(const struct rf_2a4m1_tdls_link_id *a, const struct rf_2a4m1_tdls_link_id *b);
static inline bool rf_2a4m1_mac_eq(const rf_2a4m1_mac_addr *x, const rf_2a4m1_mac_addr *y);

static inline uint16_t rf_2a4m1_get_le16(const uint8_t *p)
{
	return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t rf_2a4m1_get_le32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
	       ((uint32_t)p[3] << 24);
}

static inline void rf_2a4m1_put_le16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v & 0xffu);
	p[1] = (uint8_t)((v >> 8) & 0xffu);
}

static inline void rf_2a4m1_put_le24(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
}

static inline void rf_2a4m1_put_le32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
}

static inline uint16_t rf_2a4m1_get_be16(const uint8_t *p)
{
	return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static inline uint32_t rf_2a4m1_get_be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
	       ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static inline void rf_2a4m1_put_be16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8);
	p[1] = (uint8_t)v;
}

static inline void rf_2a4m1_put_be32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24);
	p[1] = (uint8_t)(v >> 16);
	p[2] = (uint8_t)(v >> 8);
	p[3] = (uint8_t)v;
}

static inline uint64_t rf_2a4m1_get_le40(const uint8_t *p)
{
	return (uint64_t)p[0] | ((uint64_t)p[1] << 8) | ((uint64_t)p[2] << 16) |
	       ((uint64_t)p[3] << 24) | ((uint64_t)p[4] << 32);
}

static inline uint64_t rf_2a4m1_get_le48(const uint8_t *p)
{
	return rf_2a4m1_get_le40(p) | ((uint64_t)p[5] << 40);
}

static inline void rf_2a4m1_put_le40(uint8_t *p, uint64_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
	p[4] = (uint8_t)(v >> 32);
}

static inline void rf_2a4m1_put_le48(uint8_t *p, uint64_t v)
{
	rf_2a4m1_put_le40(p, v);
	p[5] = (uint8_t)(v >> 40);
}

static inline void rf_2a4m1_put_le64(uint8_t *p, uint64_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
	p[4] = (uint8_t)(v >> 32);
	p[5] = (uint8_t)(v >> 40);
	p[6] = (uint8_t)(v >> 48);
	p[7] = (uint8_t)(v >> 56);
}

static inline uint64_t rf_2a4m1_get_be64(const uint8_t *p)
{
	return ((uint64_t)rf_2a4m1_get_be32(p) << 32) | (uint64_t)rf_2a4m1_get_be32(p + 4);
}

static inline void rf_2a4m1_put_be64(uint8_t *p, uint64_t v)
{
	rf_2a4m1_put_be32(p, (uint32_t)(v >> 32));
	rf_2a4m1_put_be32(p + 4, (uint32_t)v);
}

static inline void rf_2a4m1_rd_init(struct rf_2a4m1_rd *r, const uint8_t *p, size_t len)
{
	r->p = p;
	r->len = len;
	r->pos = 0;
	r->err = false;
}

static inline bool rf_2a4m1_rd_ok(const struct rf_2a4m1_rd *r) { return !r->err; }

static inline size_t rf_2a4m1_rd_remaining(const struct rf_2a4m1_rd *r)
{
	return r->err ? 0 : r->len - r->pos;
}

static inline const uint8_t *rf_2a4m1_rd_bytes(struct rf_2a4m1_rd *r, size_t n)
{
	if (r->err || n > r->len - r->pos) {
		r->err = true;
		return (const uint8_t *)0;
	}
	const uint8_t *q = r->p + r->pos;
	r->pos += n;
	return q;
}

static inline uint8_t rf_2a4m1_rd_u8(struct rf_2a4m1_rd *r)
{
	const uint8_t *q = rf_2a4m1_rd_bytes(r, 1);
	return q ? q[0] : 0;
}

static inline uint16_t rf_2a4m1_rd_le16(struct rf_2a4m1_rd *r)
{
	const uint8_t *q = rf_2a4m1_rd_bytes(r, 2);
	return q ? rf_2a4m1_get_le16(q) : 0;
}

static inline uint32_t rf_2a4m1_rd_le32(struct rf_2a4m1_rd *r)
{
	const uint8_t *q = rf_2a4m1_rd_bytes(r, 4);
	return q ? rf_2a4m1_get_le32(q) : 0;
}

static inline bool rf_2a4m1_rd_skip(struct rf_2a4m1_rd *r, size_t n)
{
	return rf_2a4m1_rd_bytes(r, n) != (const uint8_t *)0;
}

static inline void rf_2a4m1_wr_init(struct rf_2a4m1_wr *w, uint8_t *p, size_t cap)
{
	w->p = p;
	w->cap = cap;
	w->pos = 0;
	w->err = false;
}

static inline size_t rf_2a4m1_wr_done(const struct rf_2a4m1_wr *w) { return w->err ? 0 : w->pos; }

static inline void rf_2a4m1_wr_bytes(struct rf_2a4m1_wr *w, const uint8_t *src, size_t n)
{
	if (w->err || n > w->cap - w->pos) {
		w->err = true;
		return;
	}
	for (size_t i = 0; i < n; i++)
		w->p[w->pos + i] = src[i];
	w->pos += n;
}

static inline void rf_2a4m1_wr_u8(struct rf_2a4m1_wr *w, uint8_t v)
{
	if (w->err || w->pos >= w->cap) {
		w->err = true;
		return;
	}
	w->p[w->pos++] = v;
}

static inline void rf_2a4m1_wr_le16(struct rf_2a4m1_wr *w, uint16_t v)
{
	uint8_t b[2];
	rf_2a4m1_put_le16(b, v);
	rf_2a4m1_wr_bytes(w, b, 2);
}

static inline void rf_2a4m1_wr_le24(struct rf_2a4m1_wr *w, uint32_t v)
{
	uint8_t b[3];
	rf_2a4m1_put_le24(b, v);
	rf_2a4m1_wr_bytes(w, b, 3);
}

static inline void rf_2a4m1_wr_le32(struct rf_2a4m1_wr *w, uint32_t v)
{
	uint8_t b[4];
	rf_2a4m1_put_le32(b, v);
	rf_2a4m1_wr_bytes(w, b, 4);
}

static inline uint8_t *rf_2a4m1_wr_tail(struct rf_2a4m1_wr *w) { return w->p + w->pos; }

static inline size_t rf_2a4m1_wr_avail(const struct rf_2a4m1_wr *w) { return w->err ? 0 : w->cap - w->pos; }

static inline void rf_2a4m1_wr_advance(struct rf_2a4m1_wr *w, size_t n)
{
	if (w->err || n > w->cap - w->pos) {
		w->err = true;
		return;
	}
	w->pos += n;
}

static inline void rf_2a4m1_crypto_wipe(void *p, size_t n)
{
	volatile uint8_t *v = (volatile uint8_t *)p;
	while (n--)
		*v++ = 0;
}

static inline void rf_2a4m1_pn_replay_reset(struct rf_2a4m1_pn_replay *r)
{
	for (unsigned i = 0; i < RF_2A4M1_PN_REPLAY_TIDS; i++) {
		r->highest[i] = 0;
		r->seen[i]    = false;
	}
}

static inline unsigned rf_2a4m1_pn_replay_tid(const uint8_t *hdr)
{
	bool qos = ((hdr[0] & 0x0c) == 0x08) && (hdr[0] & 0x80);  /* type=Data + QoS subtype bit */
	if (!qos)
		return RF_2A4M1_PN_REPLAY_NONQOS;
	bool a4 = (hdr[1] & 0x03) == 0x03;                        /* ToDS && FromDS */
	const uint8_t *qc = hdr + (a4 ? 30 : 24);
	return (unsigned)(qc[0] & 0x0f);
}

static inline bool rf_2a4m1_pn_replay_ok(const struct rf_2a4m1_pn_replay *r, unsigned tid, uint64_t pn)
{
	if (tid >= RF_2A4M1_PN_REPLAY_TIDS)
		return false;
	if (pn > RF_2A4M1_PN_REPLAY_PN_MAX)
		return false;
	if (!r->seen[tid])
		return true;
	return pn > r->highest[tid];
}

static inline void rf_2a4m1_pn_replay_commit(struct rf_2a4m1_pn_replay *r, unsigned tid, uint64_t pn)
{
	if (tid >= RF_2A4M1_PN_REPLAY_TIDS)
		return;
	r->highest[tid] = pn;
	r->seen[tid]    = true;
}

static inline void rf_2a4m1_ie_reader_init(struct rf_2a4m1_ie_reader *r, const uint8_t *buf, size_t len)
{
	r->buf = buf;
	r->len = len;
	r->pos = 0;
}

static inline void rf_2a4m1_ie_writer_init(struct rf_2a4m1_ie_writer *w, uint8_t *buf, size_t cap)
{
	w->buf = buf;
	w->cap = cap;
	w->pos = 0;
}

static inline size_t rf_2a4m1_ie_writer_len(const struct rf_2a4m1_ie_writer *w) { return w->pos; }

static const uint8_t rf_2a4m1_llc_snap_eapol[8] = { 0xaa, 0xaa, 0x03, 0x00, 0x00, 0x00, 0x88, 0x8e };

static const uint8_t rf_2a4m1_supp_rates_11g[8] = { 0x82, 0x84, 0x8b, 0x96, 0x0c, 0x12, 0x18, 0x24 };

static const uint8_t rf_2a4m1_supp_rates_11a[8] = { 0x8c, 0x12, 0x98, 0x24, 0xb0, 0x48, 0x60, 0x6c };

static inline int rf_2a4m1_hal_start(struct rf_2a4m1_hal *h, const struct rf_2a4m1_hal_cfg *cfg)
{
	if (!h || !h->ops || !h->ops->start || !cfg) return -1;
	h->rx_cb = cfg->rx_cb; h->rx_ctx = cfg->rx_ctx;   /* remember for hal_deliver_rx() */
	int rc = h->ops->start(h, cfg);
	if (rc != 0) {
		h->rx_cb = NULL;
		h->rx_ctx = NULL;
	}
	return rc;
}

static inline int rf_2a4m1_hal_tx(struct rf_2a4m1_hal *h, struct rf_2a4m1_mpdu *m, const struct rf_2a4m1_tx_params *tp)
{ return (h && h->ops && h->ops->tx && m && tp) ? h->ops->tx(h, m, tp) : -1; }

static inline int rf_2a4m1_hal_set_lower_mac(struct rf_2a4m1_hal *h, const struct rf_2a4m1_lmac_cfg *cfg)
{ return (h && h->ops && h->ops->set_lower_mac && cfg) ? h->ops->set_lower_mac(h, cfg) : -1; }

static inline void rf_2a4m1_hal_deliver_rx(struct rf_2a4m1_hal *h, const struct rf_2a4m1_rxinfo *rx)
{ if (h && h->rx_cb && rx) h->rx_cb(h, rx, h->rx_ctx); }

static inline void rf_2a4m1_hal_deliver_tx_status(struct rf_2a4m1_hal *h, const struct rf_2a4m1_hal_tx_status *ts)
{ if (h && h->tx_status_cb && ts) h->tx_status_cb(h, ts, h->tx_status_ctx); }

static inline bool rf_2a4m1_mesh_id_eq(const struct rf_2a4m1_mesh_id *a, const struct rf_2a4m1_mesh_id *b)
{
	if (a->len != b->len)
		return false;
	for (uint8_t i = 0; i < a->len; i++)
		if (a->id[i] != b->id[i])
			return false;
	return true;
}

static inline bool rf_2a4m1_mesh_hwmp_sn_gt(uint32_t a, uint32_t b) { return (int32_t)(a - b) > 0; }

static inline bool rf_2a4m1_pmf_caps_mfpc(uint16_t caps) { return (caps & RF_2A4M1_PMF_RSN_CAP_MFPC) != 0; }

static inline bool rf_2a4m1_pmf_caps_mfpr(uint16_t caps) { return (caps & RF_2A4M1_PMF_RSN_CAP_MFPR) != 0; }

static inline bool rf_2a4m1_pmf_caps_ocvc(uint16_t caps) { return (caps & RF_2A4M1_PMF_RSN_CAP_OCVC) != 0; }

static inline int rf_2a4m1_pmf_beacon_verify(struct rf_2a4m1_pmf_igtk *bigtk, const uint8_t *frame, size_t len)
{ return rf_2a4m1_pmf_group_verify(bigtk, frame, len); }

static inline uint8_t rf_2a4m1_edca_ecwmin(uint8_t ecw)   { return (uint8_t)(ecw & 0x0f); }

static inline uint8_t rf_2a4m1_edca_ecwmax(uint8_t ecw)   { return (uint8_t)(ecw >> 4); }

static inline uint8_t rf_2a4m1_edca_ecw(uint8_t emin, uint8_t emax)
{ return (uint8_t)(((emax & 0x0f) << 4) | (emin & 0x0f)); }

static inline uint16_t rf_2a4m1_edca_cw_from_ecw(uint8_t e) { return (uint16_t)((1u << e) - 1u); }

static inline uint8_t rf_2a4m1_sme_tk_len(const struct rf_2a4m1_sme *s)
{ return (s && s->tk_len == RF_2A4M1_SME_TK256_LEN) ? RF_2A4M1_SME_TK256_LEN : RF_2A4M1_SME_TK_LEN; }

static inline uint8_t rf_2a4m1_sme_pairwise_cipher(const struct rf_2a4m1_sme *s)
{ return (s && s->pairwise_cipher) ? s->pairwise_cipher : (uint8_t)4; /* PMF_CIPHER_CCMP128 */ }

static inline size_t rf_2a4m1_sme_ptk_len(const struct rf_2a4m1_sme *s)
{ return (rf_2a4m1_sme_tk_len(s) == RF_2A4M1_SME_TK256_LEN) ? RF_2A4M1_SME_PTK256_LEN : RF_2A4M1_SME_PTK_LEN; }

static inline bool rf_2a4m1_sme_bytes_eq(const uint8_t *a, const uint8_t *b, size_t n)
{
	uint8_t d = 0;
	for (size_t i = 0; i < n; i++)
		d |= (uint8_t)(a[i] ^ b[i]);
	return d == 0;
}

static inline bool rf_2a4m1_sme_bytes_zero(const uint8_t *p, size_t n)
{
	uint8_t o = 0;
	for (size_t i = 0; i < n; i++)
		o |= p[i];
	return o == 0;
}

static inline void rf_2a4m1_sme_cancel_timers(struct rf_2a4m1_sme *s)
{
	if (s && s->timers && s->timers_cancel_fn)
		s->timers_cancel_fn(s->timers);
}

static inline bool rf_2a4m1_tdls_link_id_eq(const struct rf_2a4m1_tdls_link_id *a, const struct rf_2a4m1_tdls_link_id *b)
{ return rf_2a4m1_mac_eq(&a->bssid, &b->bssid) && rf_2a4m1_mac_eq(&a->init_addr, &b->init_addr) &&
         rf_2a4m1_mac_eq(&a->resp_addr, &b->resp_addr); }

static inline bool rf_2a4m1_mac_eq(const rf_2a4m1_mac_addr *x, const rf_2a4m1_mac_addr *y)
{
	for (int i = 0; i < RF_2A4M1_ETH_ALEN; i++)
		if (x->a[i] != y->a[i])
			return false;
	return true;
}

#endif /* RF_2A4M1_CORE_H */
