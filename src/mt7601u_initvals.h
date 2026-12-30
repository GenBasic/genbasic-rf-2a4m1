/* SPDX-License-Identifier: GPL-2.0-only */
/* RF-2A4M1 power-on MAC/BBP/RF register sequences (X-macros). */
#ifndef RF_2A4M1_INITVALS_H
#define RF_2A4M1_INITVALS_H

/* MAC CSR addresses used by the MAC tables below. Guarded because
 * mt7601u_libusb.h defines a few of these too, with identical values. */
#ifndef MT_AUTO_RSP_CFG
#define MT_AUTO_RSP_CFG              0x1404
#endif
#ifndef MT_BCN_OFFSET_BASE
#define MT_BCN_OFFSET_BASE           0x041c
#endif
#ifndef MT_BKOFF_SLOT_CFG
#define MT_BKOFF_SLOT_CFG            0x1104
#endif
#ifndef MT_CCK_PROT_CFG
#define MT_CCK_PROT_CFG              0x1364
#endif
#ifndef MT_EXP_ACK_TIME
#define MT_EXP_ACK_TIME              0x1380
#endif
#ifndef MT_FCE_CSO
#define MT_FCE_CSO                   0x0808
#endif
#ifndef MT_FCE_PARAMETERS
#define MT_FCE_PARAMETERS            0x0804
#endif
#ifndef MT_FCE_PSE_CTRL
#define MT_FCE_PSE_CTRL              0x0800
#endif
#ifndef MT_GF20_PROT_CFG
#define MT_GF20_PROT_CFG             0x1374
#endif
#ifndef MT_GF40_PROT_CFG
#define MT_GF40_PROT_CFG             0x1378
#endif
#ifndef MT_HEADER_TRANS_CTRL_REG
#define MT_HEADER_TRANS_CTRL_REG     0x0260
#endif
#ifndef MT_HT_BASIC_RATE
#define MT_HT_BASIC_RATE             0x140c
#endif
#ifndef MT_LEGACY_BASIC_RATE
#define MT_LEGACY_BASIC_RATE         0x1408
#endif
#ifndef MT_MAC_SYS_CTRL
#define MT_MAC_SYS_CTRL              0x1004
#endif
#ifndef MT_MAX_LEN_CFG
#define MT_MAX_LEN_CFG               0x1018
#endif
#ifndef MT_MM20_PROT_CFG
#define MT_MM20_PROT_CFG             0x136c
#endif
#ifndef MT_MM40_PROT_CFG
#define MT_MM40_PROT_CFG             0x1370
#endif
#ifndef MT_OFDM_PROT_CFG
#define MT_OFDM_PROT_CFG             0x1368
#endif
#ifndef MT_PAUSE_ENABLE_CONTROL1
#define MT_PAUSE_ENABLE_CONTROL1     0x0a38
#endif
#ifndef MT_PBF_CFG
#define MT_PBF_CFG                   0x0404
#endif
#ifndef MT_PBF_RX_MAX_PCNT
#define MT_PBF_RX_MAX_PCNT           0x040c
#endif
#ifndef MT_PBF_SYS_CTRL
#define MT_PBF_SYS_CTRL              0x0400
#endif
#ifndef MT_PBF_TX_MAX_PCNT
#define MT_PBF_TX_MAX_PCNT           0x0408
#endif
#ifndef MT_PN_PAD_MODE
#define MT_PN_PAD_MODE               0x150c
#endif
#ifndef MT_PWR_PIN_CFG
#define MT_PWR_PIN_CFG               0x1204
#endif
#ifndef MT_RX_FILTR_CFG
#define MT_RX_FILTR_CFG              0x1400
#endif
#ifndef MT_TSO_CTRL
#define MT_TSO_CTRL                  0x0250
#endif
#ifndef MT_TX0_BB_GAIN_ATTEN
#define MT_TX0_BB_GAIN_ATTEN         0x13c0
#endif
#ifndef MT_TX0_RF_GAIN_ATTEN
#define MT_TX0_RF_GAIN_ATTEN         0x13a8
#endif
#ifndef MT_TX0_RF_GAIN_CORR
#define MT_TX0_RF_GAIN_CORR          0x13a0
#endif
#ifndef MT_TXOP_CTRL_CFG
#define MT_TXOP_CTRL_CFG             0x1340
#endif
#ifndef MT_TXOP_HLDR_ET
#define MT_TXOP_HLDR_ET              0x1608
#endif
#ifndef MT_TX_ALC_VGA3
#define MT_TX_ALC_VGA3               0x13c8
#endif
#ifndef MT_TX_LINK_CFG
#define MT_TX_LINK_CFG               0x1350
#endif
#ifndef MT_TX_RETRY_CFG
#define MT_TX_RETRY_CFG              0x134c
#endif
#ifndef MT_TX_RTS_CFG
#define MT_TX_RTS_CFG                0x1344
#endif
#ifndef MT_TX_SW_CFG0
#define MT_TX_SW_CFG0                0x1330
#endif
#ifndef MT_TX_SW_CFG1
#define MT_TX_SW_CFG1                0x1334
#endif
#ifndef MT_TX_SW_CFG2
#define MT_TX_SW_CFG2                0x1338
#endif
#ifndef MT_TX_TIMEOUT_CFG
#define MT_TX_TIMEOUT_CFG            0x1348
#endif
#ifndef MT_XIFS_TIME_CFG
#define MT_XIFS_TIME_CFG             0x1100
#endif

/* bbp_common_vals: 16 entries */
#define MT7601U_BBP_COMMON_VALS(E) \
	E(65, 0x2c) E(66, 0x38) E(68, 0x0b) E(69, 0x12) E(70, 0x0a) E(73, 0x10) E(81, 0x37) E(82, 0x62) \
	E(83, 0x6a) E(84, 0x99) E(86, 0x00) E(91, 0x04) E(92, 0x00) E(103, 0x00) E(105, 0x05) E(106, 0x35)

/* bbp_chip_vals: 150 entries */
#define MT7601U_BBP_CHIP_VALS(E) \
	E(1, 0x04) E(4, 0x40) E(20, 0x06) E(31, 0x08) E(178, 0xff) E(66, 0x14) E(68, 0x8b) E(69, 0x12) \
	E(70, 0x09) E(73, 0x11) E(75, 0x60) E(76, 0x44) E(84, 0x9a) E(86, 0x38) E(91, 0x07) E(92, 0x02) \
	E(99, 0x50) E(101, 0x00) E(103, 0xc0) E(104, 0x92) E(105, 0x3c) E(106, 0x03) E(128, 0x12) E(142, 0x04) \
	E(143, 0x37) E(142, 0x03) E(143, 0x99) E(160, 0xeb) E(161, 0xc4) E(162, 0x77) E(163, 0xf9) E(164, 0x88) \
	E(165, 0x80) E(166, 0xff) E(167, 0xe4) E(195, 0x00) E(196, 0x00) E(195, 0x01) E(196, 0x04) E(195, 0x02) \
	E(196, 0x20) E(195, 0x03) E(196, 0x0a) E(195, 0x06) E(196, 0x16) E(195, 0x07) E(196, 0x05) E(195, 0x08) \
	E(196, 0x37) E(195, 0x0a) E(196, 0x15) E(195, 0x0b) E(196, 0x17) E(195, 0x0c) E(196, 0x06) E(195, 0x0d) \
	E(196, 0x09) E(195, 0x0e) E(196, 0x05) E(195, 0x0f) E(196, 0x09) E(195, 0x10) E(196, 0x20) E(195, 0x20) \
	E(196, 0x17) E(195, 0x21) E(196, 0x06) E(195, 0x22) E(196, 0x09) E(195, 0x23) E(196, 0x17) E(195, 0x24) \
	E(196, 0x06) E(195, 0x25) E(196, 0x09) E(195, 0x26) E(196, 0x17) E(195, 0x27) E(196, 0x06) E(195, 0x28) \
	E(196, 0x09) E(195, 0x29) E(196, 0x05) E(195, 0x2a) E(196, 0x09) E(195, 0x80) E(196, 0x8b) E(195, 0x81) \
	E(196, 0x12) E(195, 0x82) E(196, 0x09) E(195, 0x83) E(196, 0x17) E(195, 0x84) E(196, 0x11) E(195, 0x85) \
	E(196, 0x00) E(195, 0x86) E(196, 0x00) E(195, 0x87) E(196, 0x18) E(195, 0x88) E(196, 0x60) E(195, 0x89) \
	E(196, 0x44) E(195, 0x8a) E(196, 0x8b) E(195, 0x8b) E(196, 0x8b) E(195, 0x8c) E(196, 0x8b) E(195, 0x8d) \
	E(196, 0x8b) E(195, 0x8e) E(196, 0x09) E(195, 0x8f) E(196, 0x09) E(195, 0x90) E(196, 0x09) E(195, 0x91) \
	E(196, 0x09) E(195, 0x92) E(196, 0x11) E(195, 0x93) E(196, 0x11) E(195, 0x94) E(196, 0x11) E(195, 0x95) \
	E(196, 0x11) E(47, 0x80) E(60, 0x80) E(150, 0xd2) E(151, 0x32) E(152, 0x23) E(153, 0x41) E(154, 0x00) \
	E(155, 0x4f) E(253, 0x7e) E(195, 0x30) E(196, 0x32) E(195, 0x31) E(196, 0x23) E(195, 0x32) E(196, 0x45) \
	E(195, 0x35) E(196, 0x4a) E(195, 0x36) E(196, 0x5a) E(195, 0x37) E(196, 0x5a)

/* mac_common_vals: 27 entries */
#define MT7601U_MAC_COMMON_VALS(E) \
	E(MT_LEGACY_BASIC_RATE, 0x0000013f) E(MT_HT_BASIC_RATE, 0x00008003) \
	E(MT_MAC_SYS_CTRL, 0x00000000) E(MT_RX_FILTR_CFG, 0x00017f97) \
	E(MT_BKOFF_SLOT_CFG, 0x00000209) E(MT_TX_SW_CFG0, 0x00000000) \
	E(MT_TX_SW_CFG1, 0x00080606) E(MT_TX_LINK_CFG, 0x00001020) \
	E(MT_TX_TIMEOUT_CFG, 0x000a2090) E(MT_MAX_LEN_CFG, 0x00003fff) \
	E(MT_PBF_TX_MAX_PCNT, 0x1fbf1f1f) E(MT_PBF_RX_MAX_PCNT, 0x0000009f) \
	E(MT_TX_RETRY_CFG, 0x47d01f0f) E(MT_AUTO_RSP_CFG, 0x00000013) \
	E(MT_CCK_PROT_CFG, 0x05740003) E(MT_OFDM_PROT_CFG, 0x05740003) \
	E(MT_MM40_PROT_CFG, 0x03f44084) E(MT_GF20_PROT_CFG, 0x01744004) \
	E(MT_GF40_PROT_CFG, 0x03f44084) E(MT_MM20_PROT_CFG, 0x01744004) \
	E(MT_TXOP_CTRL_CFG, 0x0000583f) E(MT_TX_RTS_CFG, 0x01092b20) \
	E(MT_EXP_ACK_TIME, 0x002400ca) E(MT_TXOP_HLDR_ET, 0x00000002) \
	E(MT_XIFS_TIME_CFG, 0x33a41010) E(MT_PWR_PIN_CFG, 0x00000000) \
	E(MT_PN_PAD_MODE, 0x00000001)

/* mac_chip_vals: 17 entries */
#define MT7601U_MAC_CHIP_VALS(E) \
	E(MT_TSO_CTRL, 0x00006050) E(MT_BCN_OFFSET_BASE+0, 0x18100800) \
	E(MT_BCN_OFFSET_BASE+4, 0x38302820) E(MT_PBF_SYS_CTRL, 0x00080c00) \
	E(MT_PBF_CFG, 0x7f723c1f) E(MT_FCE_PSE_CTRL, 0x00000001) \
	E(MT_PAUSE_ENABLE_CONTROL1, 0x00000000) E(MT_TX0_RF_GAIN_CORR, 0x003b0005) \
	E(MT_TX0_RF_GAIN_ATTEN, 0x00006900) E(MT_TX0_BB_GAIN_ATTEN, 0x00000400) \
	E(MT_TX_ALC_VGA3, 0x00060006) E(MT_TX_SW_CFG0, 0x00000402) \
	E(MT_TX_SW_CFG1, 0x00000000) E(MT_TX_SW_CFG2, 0x00000000) \
	E(MT_HEADER_TRANS_CTRL_REG, 0x00000000) E(MT_FCE_CSO, 0x0000030f) \
	E(MT_FCE_PARAMETERS, 0x00256f0f)

/* rf_central: 44 entries */
#define MT7601U_RF_CENTRAL(E) \
	E(0, 0, 0x02) E(0, 1, 0x01) E(0, 2, 0x11) E(0, 3, 0xff) \
	E(0, 4, 0x0a) E(0, 5, 0x20) E(0, 6, 0x00) E(0, 7, 0x00) \
	E(0, 8, 0x00) E(0, 9, 0x00) E(0, 10, 0x00) E(0, 11, 0x21) \
	E(0, 13, 0x00) E(0, 14, 0x7c) E(0, 15, 0x22) E(0, 16, 0x80) \
	E(0, 17, 0x99) E(0, 18, 0x99) E(0, 19, 0x09) E(0, 20, 0x50) \
	E(0, 21, 0xb0) E(0, 22, 0x00) E(0, 23, 0xc5) E(0, 24, 0xfc) \
	E(0, 25, 0x40) E(0, 26, 0x4d) E(0, 27, 0x02) E(0, 28, 0x72) \
	E(0, 29, 0x01) E(0, 30, 0x00) E(0, 31, 0x00) E(0, 32, 0x00) \
	E(0, 33, 0x00) E(0, 34, 0x23) E(0, 35, 0x01) E(0, 36, 0x00) \
	E(0, 37, 0x00) E(0, 38, 0x00) E(0, 39, 0x20) E(0, 40, 0x00) \
	E(0, 41, 0xd0) E(0, 42, 0x1b) E(0, 43, 0x02) E(0, 44, 0x00)

/* rf_channel: 60 entries */
#define MT7601U_RF_CHANNEL(E) \
	E(4, 0, 0x01) E(4, 1, 0x00) E(4, 2, 0x00) E(4, 3, 0x00) \
	E(4, 4, 0x00) E(4, 5, 0x08) E(4, 6, 0x00) E(4, 7, 0x5b) \
	E(4, 8, 0x52) E(4, 9, 0xb6) E(4, 10, 0x57) E(4, 11, 0x33) \
	E(4, 12, 0x22) E(4, 13, 0x3d) E(4, 14, 0x3e) E(4, 15, 0x13) \
	E(4, 16, 0x22) E(4, 17, 0x23) E(4, 18, 0x02) E(4, 19, 0xa4) \
	E(4, 20, 0x01) E(4, 21, 0x12) E(4, 22, 0x80) E(4, 23, 0xb3) \
	E(4, 24, 0x00) E(4, 25, 0x00) E(4, 26, 0x00) E(4, 27, 0x00) \
	E(4, 28, 0x18) E(4, 29, 0xee) E(4, 30, 0x6b) E(4, 31, 0x31) \
	E(4, 32, 0x5d) E(4, 33, 0x00) E(4, 34, 0x96) E(4, 35, 0x55) \
	E(4, 36, 0x08) E(4, 37, 0xbb) E(4, 38, 0xb3) E(4, 39, 0xb3) \
	E(4, 40, 0x03) E(4, 41, 0x00) E(4, 42, 0x00) E(4, 43, 0xc5) \
	E(4, 44, 0xc5) E(4, 45, 0xc5) E(4, 46, 0x07) E(4, 47, 0xa8) \
	E(4, 48, 0xef) E(4, 49, 0x1a) E(4, 54, 0x07) E(4, 55, 0xa7) \
	E(4, 56, 0xcc) E(4, 57, 0x14) E(4, 58, 0x07) E(4, 59, 0xa8) \
	E(4, 60, 0xd7) E(4, 61, 0x10) E(4, 62, 0x1c) E(4, 63, 0x00)

/* rf_vga: 59 entries */
#define MT7601U_RF_VGA(E) \
	E(5, 0, 0x47) E(5, 1, 0x00) E(5, 2, 0x00) E(5, 3, 0x08) \
	E(5, 4, 0x04) E(5, 5, 0x20) E(5, 6, 0x3a) E(5, 7, 0x3a) \
	E(5, 8, 0x00) E(5, 9, 0x00) E(5, 10, 0x10) E(5, 11, 0x10) \
	E(5, 12, 0x10) E(5, 13, 0x10) E(5, 14, 0x10) E(5, 15, 0x20) \
	E(5, 16, 0x22) E(5, 17, 0x7c) E(5, 18, 0x00) E(5, 19, 0x00) \
	E(5, 20, 0x00) E(5, 21, 0xf1) E(5, 22, 0x11) E(5, 23, 0x02) \
	E(5, 24, 0x41) E(5, 25, 0x20) E(5, 26, 0x00) E(5, 27, 0xd7) \
	E(5, 28, 0xa2) E(5, 29, 0x20) E(5, 30, 0x49) E(5, 31, 0x20) \
	E(5, 32, 0x04) E(5, 33, 0xf1) E(5, 34, 0xa1) E(5, 35, 0x01) \
	E(5, 41, 0x00) E(5, 42, 0x00) E(5, 43, 0x00) E(5, 44, 0x00) \
	E(5, 45, 0x00) E(5, 46, 0x00) E(5, 47, 0x00) E(5, 48, 0x00) \
	E(5, 49, 0x00) E(5, 50, 0x00) E(5, 51, 0x00) E(5, 52, 0x00) \
	E(5, 53, 0x00) E(5, 54, 0x00) E(5, 55, 0x00) E(5, 56, 0x00) \
	E(5, 57, 0x00) E(5, 58, 0x31) E(5, 59, 0x31) E(5, 60, 0x0a) \
	E(5, 61, 0x02) E(5, 62, 0x00) E(5, 63, 0x00)

#endif /* RF_2A4M1_INITVALS_H */
