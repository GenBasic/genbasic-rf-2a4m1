/* SPDX-License-Identifier: GPL-2.0-only */
/* rf-2a4m1 — §5.3.3 firmware-container header exact-version gate, pure + freestanding.
 *
 * Single source for the expected mt76 container header (build_ver, fw_ver) pair that
 * this driver is paired with, and the accept predicate. The driver's firmware loader
 * (rf_2a4m1_usb_load_firmware() in usb.c) CALLS rf_2a4m1_fw_hdr_accept(), and
 * the host-sim identity test exercises the SAME predicate with literal values.
 *
 * §5.3.3: an EXACT compare on both build_ver (family tag) and fw_ver, not a >= floor —
 * a floor would silently admit a skewed or stock firmware blob.
 */
#ifndef RF_2A4M1_FW_HDR_H
#define RF_2A4M1_FW_HDR_H

#ifdef __KERNEL__
#include <linux/types.h>
#else
#include <stdint.h>
#endif

#define RF_2A4M1_FW_BUILD_VER	0x2A41u	/* RF-2A4M1 family tag */
#define RF_2A4M1_FW_VER		0x1000u	/* firmware version 1.0.0 (nibble-encoded) */

/* Accept iff both build_ver and fw_ver match the exact pair this driver was built for. */
static inline int rf_2a4m1_fw_hdr_accept(uint16_t build_ver, uint16_t fw_ver)
{
	return build_ver == RF_2A4M1_FW_BUILD_VER && fw_ver == RF_2A4M1_FW_VER;
}

#endif /* RF_2A4M1_FW_HDR_H */
