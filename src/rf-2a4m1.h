/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * rf-2a4m1 — GenBasic RF-2A4M1 (MT7601U) Wi-Fi driver.
 *
 * The adapter runs the GenBasic firmware image rf-2a4m1.bin; the driver operates it and nothing
 * else. It is made of the protocol core in src/core/ (identity/WoWLAN/MODULE wire builders, the
 * MLME) plus the kernel-facing code here (USB HAL + cfg80211 + module lifecycle).
 *
 * The firmware exposes a programmable command interface, which is what this driver drives:
 *   - the RULE engine         (FW_CMD_RULE_LOAD)  — match/action offloads pushed at runtime
 *   - the MODULE engine       (FW_CMD_MOD_*)      — hot load/unload behaviour at fixed hook points
 *   - the bytecode VM         (module BYTECODE)   — eBPF-authored programs, verified + run on-chip
 *   - the WPA3-R3 WoWLAN rekey (FW_CMD_WOW_CONFIG) — host-asleep group-key rekey
 *
 * Operation on absent or third-party firmware is refused: the device is accepted only after
 * rf2a4m1_fw_load_and_identify() confirms the GenBasic image via the identity handshake below.
 */
#ifndef RF_2A4M1_H
#define RF_2A4M1_H

#include <linux/types.h>
#include <linux/usb.h>
#include <net/cfg80211.h>	/* struct wireless_dev (embedded below) + the cfg80211 face */

/* The protocol core (src/core/): the identity/WoWLAN/MODULE wire builders + the
 * RF_2A4M1_FW_IDENTITY_* contract. Included WITHOUT RF_2A4M1_FREESTANDING, so the header pulls
 * <linux/types.h>. The code in this directory calls into the core; it never re-implements what the
 * core already provides (identity gate, WoWLAN->RULE lowering, MOD/WOW_CONFIG builders). */
#include "rf_2a4m1_core.h"

/* ==== The firmware command ABI — MUST stay in lockstep with the firmware's command dispatcher ==== *
 * The command id rides bits [26:20] of the mt76 TXINFO word, the seq bits [19:16]. */
enum rf2a4m1_fw_cmd {
	RF2A4M1_CMD_IDENTITY   = 0x07, /* our-firmware identity / capability report (the gate). In-range
					* (< the vendor's cmd-dequeue drop threshold) + unused by the vendor:
					* cmd 0x40 was DROPPED before the dispatcher on silicon (2026-08-01). */
	RF2A4M1_CMD_WOW_CONFIG = 0x48, /* install the WPA3-R3 WoWLAN rekey context */
	RF2A4M1_CMD_RULE_LOAD  = 0x49, /* push a match/action RULE set */
	RF2A4M1_CMD_MOD_LOAD   = 0x4a, /* verify + stage a behaviour MODULE */
	RF2A4M1_CMD_MOD_ACTIVATE = 0x4b,
	RF2A4M1_CMD_MOD_UNLOAD = 0x4c, /* mod_id 0 = unload all -> bare parity floor */
	RF2A4M1_CMD_MOD_STATUS = 0x4d,
};

/* The identity response contract (RF_2A4M1_FW_IDENTITY_MAGIC / _ABI / _NWORDS) + the check itself
 * (rf_2a4m1_fw_ctrl_identity_ok) live in src/core/. Other firmware answers an unknown command with a
 * BARE CMD_DONE (zero payload words), so the check requires nwords >= RF_2A4M1_FW_IDENTITY_NWORDS
 * AND w0 == magic|abi — a response alone is not proof (the payload is checked, not merely the ack).
 * This header does not re-derive the check.
 *
 * The command ids (below) + the capability bits are the transport/policy face: the core's fw_ctrl
 * builders produce PAYLOADS, and the code here frames them with the command id and gates features on
 * the caps bits. */

/* Capability bits the driver gates A1 features on (w2 = lo). Grow, never renumber. */
#define RF2A4M1_CAP_WOW_REKEY   (1u << 1)
#define RF2A4M1_CAP_WOW_WPA3    (1u << 2)
#define RF2A4M1_CAP_RULE_ENGINE (1u << 8)
#define RF2A4M1_CAP_MODULES     (1u << 9)
#define RF2A4M1_CAP_PROGRAM_VM  (1u << 10)  /* module BYTECODE (FBC) interpreter present */

/* The GenBasic firmware image, DMA-loaded into on-chip ILM at every probe. */
#define RF2A4M1_FW_NAME "rf-2a4m1/rf-2a4m1.bin"

/* ==== Driver-private state ==== */
struct rf2a4m1_dev {
	struct usb_device   *udev;
	struct usb_interface *intf;

	/* filled by the identity handshake (rf_2a4m1_fw_ctrl_identity_ok); the driver refuses to
	 * continue without it. caps carries {fw_version, caps_lo, caps_hi} — the core's struct, so
	 * this driver and the firmware agree on the shape by construction. */
	bool     fw_ours;       /* GenBasic firmware confirmed (magic|abi matched) */
	struct rf_2a4m1_fw_ctrl_caps caps;

	/* USB bulk endpoint addresses, discovered from interface 0 in probe order (mt76 assigns them
	 * the same way): ep_out[0] = inband-command / firmware-DMA, ep_in[1] = command-response. */
	u8       ep_out[8]; u8 n_ep_out;
	u8       ep_in[4];  u8 n_ep_in;

	/* cfg80211 face (src/cfg80211.c): the wiphy + the single managed-STA netdev. */
	struct wiphy       *wiphy;
	struct net_device  *ndev;
	struct wireless_dev wdev;

	/* the protocol core's state (opaque here) hangs off this */
	void    *core;
};

/* ---- USB HAL / firmware plane (src/usb.c) ---- *
 * Load the firmware image, then run the identity handshake. Returns 0 only if the GenBasic image is
 * confirmed (dev->fw_ours set, caps populated); a negative errno on absent, foreign or unresponsive
 * firmware — in which case probe() MUST fail and release the device. */
int  rf2a4m1_fw_load_and_identify(struct rf2a4m1_dev *dev);

/* USB transport HAL (src/usb_hal.c overrides the __weak stubs in usb.c): the mt76 FCE-DMA firmware
 * upload, and the TXINFO/DMA_COMMAND command path. Prototypes here so the weak + strong definitions
 * agree. */
int  rf2a4m1_hal_fw_upload(struct rf2a4m1_dev *dev, const u8 *img, size_t len);
int  rf2a4m1_hal_cmd(struct rf2a4m1_dev *dev, u32 txinfo, const void *payload, u32 len,
		     u32 *resp, u32 resp_max);

/* Send a command, optionally collecting the response words. Returns the number of response words on
 * success, or a negative errno. */
int  rf2a4m1_fw_cmd(struct rf2a4m1_dev *dev, u8 cmd, const void *payload, u32 len,
		    u32 *resp, u32 resp_max);

/* ---- cfg80211 plane (src/cfg80211.c) — NEXT increment ---- *
 * Registers the wiphy (2.4 GHz 1T1R 802.11n) + the WoWLAN support (wiphy_wowlan_support) whose
 * .suspend lowers cfg80211_pkt_pattern into RF2A4M1_CMD_RULE_LOAD WAKE rules. Declared here; the
 * body lands with the core wired in. */
int  rf2a4m1_cfg80211_register(struct rf2a4m1_dev *dev);
void rf2a4m1_cfg80211_unregister(struct rf2a4m1_dev *dev);

#endif /* RF_2A4M1_H */
