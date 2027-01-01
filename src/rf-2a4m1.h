/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * RF-2A4M1 (GenBasic) 2.4 GHz USB Wi-Fi driver - private header.
 *
 * A single, fully-GPL cfg80211 kernel module: the 802.11 MAC/MLME
 * core drives the MT7601U silicon through an in-module HAL vtable, and a
 * kernel USB HAL realizes that vtable over usbcore.  The MAC runs host-side in
 * the module's core (a FullMAC-from-host design that registers a wiphy and a
 * net_device with cfg80211 - the module carries its own MAC and touches no
 * mac80211 ABI).  The only proprietary artifact is the on-chip firmware
 * rf-2a4m1.bin, loaded at runtime via request_firmware().
 *
 * Copyright (C) GenBasic.
 */
#ifndef RF_2A4M1_H
#define RF_2A4M1_H

#include <linux/types.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/usb.h>
#include <linux/workqueue.h>
#include <net/cfg80211.h>

struct dentry;

/* The MAC/MLME/crypto core (compiled from GPL source into this same .ko).
 * It reaches the kernel only through the HAL vtable declared here. */
#include "rf_2a4m1_core.h"

#define RF_2A4M1_VERSION	"1.0.0"

/* Firmware image, loaded at runtime from /lib/firmware/. */
#define RF_2A4M1_FIRMWARE	"rf-2a4m1/rf-2a4m1.bin"

/* USB bulk endpoints, in enumeration order (6 OUT / 2 IN on the MT7601U USB
 * interface).  Index 0 OUT is the in-band MCU command endpoint; OUT 1..4 are
 * the EDCA access-category queues; IN 0 is the packet-RX endpoint. */
#define RF_2A4M1_N_EP_OUT	6
#define RF_2A4M1_N_EP_IN	2
#define RF_2A4M1_EP_OUT_CMD	0	/* in-band command / firmware DMA */
#define RF_2A4M1_EP_OUT_AC_BK	1	/* AC_BK data queue */
#define RF_2A4M1_EP_OUT_DATA	2	/* AC_BE data queue */
#define RF_2A4M1_EP_OUT_AC_VI	3	/* AC_VI data queue */
#define RF_2A4M1_EP_OUT_AC_VO	4	/* AC_VO data queue */
#define RF_2A4M1_EP_OUT_MGMT	5	/* HCCA; TXINFO qsel MT_QSEL_MGMT */
#define RF_2A4M1_EP_IN_RX	0	/* packet RX */
#define RF_2A4M1_EP_IN_CMD	1	/* MCU command-response */

/* Connect-completion poll (glue-side up-call driver; see cfg80211.c). */
#define RF_2A4M1_CONNECT_POLL_MS	50

/* TX-status FIFO drain interval (glue-side, see src/usb.c stat_work). Fast
 * enough that the 16-deep MAC report FIFO cannot overflow between drains at the
 * handful-of-frames-per-second data-plane rate this measurement produces. */
#define RF_2A4M1_STAT_POLL_MS		50
/*
 * ~10 s. The window must outlast the WHOLE ladder -- scan, auth, assoc, then
 * the AP's own M1 (which some APs delay well past association) and the 4-way.
 * At 3 s a real AP's association alone could consume the budget, so a timeout
 * reported "stalled at ASSOCED" when the exchange had simply not finished.
 */
#define RF_2A4M1_CONNECT_MAX_POLLS	200

/*
 * Scan (.scan) channel-hop dwell.  120 ms outlasts a 100-TU (~102 ms) beacon
 * interval, so every channel yields at least one beacon from each AP camped on
 * it (a shorter dwell can silently miss an AP whose beacon we just missed).
 */
#define RF_2A4M1_SCAN_DWELL_MS	120
/*
 * Probe-request scratch bound: 802.11 hdr(24) + SSID(2+32) + supported-rates
 * (2+8) + the scan request's extra IEs.  The extra-IE span is capped at
 * RF_2A4M1_SCAN_IE_MAX (also advertised as wiphy->max_scan_ie_len) so the whole
 * probe MPDU -- once wrapped with the TXWI + DMA framing -- stays well under
 * RF_2A4M1_TX_BUF_SZ.
 */
#define RF_2A4M1_SCAN_IE_MAX	512
#define RF_2A4M1_SCAN_PROBE_MAX	(24 + 2 + IEEE80211_MAX_SSID_LEN + 2 + 8 + \
				 RF_2A4M1_SCAN_IE_MAX)

/* RX URB ring depth (bulk-IN pipeline, matches mainline mt7601u). */
#define RF_2A4M1_RX_URBS	16
#define RF_2A4M1_RX_UP_BATCH	64	/* frames handed to NAPI at once */
#define RF_2A4M1_RX_CCMP_SCRATCH_SZ 4096 /* pre-allocated RX CCMP decrypt scratch */
/* TX URB in-flight watermarks for netdev queue backpressure. */
#define RF_2A4M1_TX_INFLIGHT_HI	64
#define RF_2A4M1_TX_INFLIGHT_LO	32
/* TXWI pktid for encrypted data frames (shared between usb.c TXS and ethtool). */
#define RF_2A4M1_PID_ENCRYPTED	2
/*
 * One bulk-IN buffer must hold a WHOLE aggregate, not one frame: the chip is
 * programmed to pack up to MT_USB_AGGR_SIZE_LIMIT (28) * 1024 B into a single
 * transfer. A buffer smaller than that aggregate overflows the URB (-EOVERFLOW)
 * and loses the transfer, so size it to the limit with headroom, matching the
 * in-tree driver's 32 KB (PAGE_SIZE << MT_RX_ORDER) RX buffers.
 */
#define RF_2A4M1_RX_BUF_SZ	32768
/*
 * TX is sized SEPARATELY from RX and must stay well under KMALLOC_MAX_CACHE_SIZE:
 * rf_2a4m1_op_tx() allocates per-frame in ATOMIC context, where the large-kmalloc
 * path (which forwards to alloc_pages) sleeps and panics. One TX frame is only
 * TXWI + MPDU + DMA framing, so borrowing the RX aggregate size here would not be
 * merely wasteful -- it is unsafe. (The MCU path keeps the RX size deliberately:
 * it also drains the packet-RX endpoint, and it runs at probe in process context.)
 */
#define RF_2A4M1_TX_BUF_SZ	2048

/* Device lifecycle. */
enum rf_2a4m1_state {
	RF_2A4M1_STATE_INIT = 0,
	RF_2A4M1_STATE_FW_LOADED,
	RF_2A4M1_STATE_RUNNING,
	RF_2A4M1_STATE_REMOVING,
};

/* One RX URB + its coherent buffer. */
struct rf_2a4m1_rx_urb {
	struct urb		*urb;
	u8			*buf;
	struct rf_2a4m1_dev	*dev;
};

/* Cached silicon parameters read from the chip EEPROM (efuse) at bring-up:
 * the MAC address plus the per-channel PHY parameters the channel program
 * needs.  Populated by rf_2a4m1_chip_init(); see src/usb.c. */
struct rf_2a4m1_eeprom {
	u8	mac[6];
	u8	rf_freq_off;
	s8	lna_gain;
	s8	rssi_offset[2];	/* EEPROM 0x46, mainline mt7601u_phy_get_rssi */
	s8	ref_temp;
	/* U-Boot struct tssi_data. offset[] is u8, as eeprom.h stores it. */
	bool	tssi_enabled;
	u8	tssi_slope;
	u8	tssi_offset[3];
	u8	chan_pwr[14];		/* per-channel target TX power */
	u8	txpwr_ch_raw[14];	/* EEPROM 0x52, one byte per channel */
	u8	txpwr_byrate[20];	/* EEPROM 0xde, five rate-power words */
	s8	cck_bw20[2];
	s8	ofdm_bw20[4];
	bool	valid;
};

#define RF_2A4M1_AP_STA_MAX	8
/* Buffered-unicast delivery attempts, one per beacon interval (§11.2.3.1 delivery at
 * the TIM). Eight is ~820 ms — still inside the second the peer is waiting for its
 * ping; past that another attempt is airtime, not help, and the queue plus the TIM bit
 * stay in place so the station's own wake can still collect the frames. */
#define RF_2A4M1_AP_PS_RETRY_MAX	8
#define RF_2A4M1_AP_WCID_BASE	2
#define RF_2A4M1_AP_GROUP_WCID	0	/* GTK TX slot; stations use 2..9 */

/* What the power-save ring knows about a frame it is handing to the radio. Passed to
 * rf_2a4m1_ap_data_tx_send() on the release path and NULL everywhere else — a direct send
 * to an awake station, a multicast, an EAPOL frame has no ring behind it, and the
 * distinction is what keeps the PS-off arm of a measurement a control: only a frame the
 * ring released is ever offered a driver-side retransmission. */
struct rf_2a4m1_ap_ps_txinfo {
	struct rf_2a4m1_ap_ps_sta *ps;
	uint8_t			retries;	/* attempts already spent on it */
	uint16_t		seq11;		/* the Sequence Control to reuse */
	/* When this frame first went out (the caller's ms), read off the ring frame before
	 * it is released. Carried into the in-flight copy so the core's age bound measures
	 * from the FIRST submit rather than from the re-release that is happening now. */
	uint32_t		first_ms;
};

/* AP unicast-data TX status (worklist C15's instrument).
 *
 * MT_TX_STAT_FIFO only posts a report for a frame whose TXWI pktid is NONZERO, and the
 * report's pid field is 4 bits (GENMASK(4,1)), so the AP's unicast data cannot ride
 * RF_2A4M1_PID_ENCRYPTED: that is the station leg's bucket, and an AP report filed there
 * is indistinguishable from a client-side one — which is why the AP leg had no per-frame
 * verdict at all. These tags are the AP data class's own window. */
#define RF_2A4M1_PID_APDATA_BASE	8
#define RF_2A4M1_AP_TXREC_N		8	/* pktids 8..15, one in flight each */
/* The "allocate a new Sequence Control" value passed in struct rf_2a4m1_ap_ps_txinfo:
 * 0xffff is not an 11-bit number, so it cannot be mistaken for a real seq. */
#define RF_2A4M1_AP_SEQ_NONE		0xffff

/* Who is asking the driver to release a dozing station's unicast ring (§11.2.3.1). The
 * core owns the answer (ap_ps_may_release_*), and the driver only says who asked — but
 * the four are NOT interchangeable and the difference is this feature:
 *   PM0     a frame arrived FROM the station with PwrMgt clear: it is up, send what we hold
 *   PSPOLL  a PS-Poll: one frame, with More Data set if others follow
 *   RETRY   the driver's own cadence, which may re-issue ONLY a frame already attempted
 *   BEACON  the beacon tick. A beacon is the AP's own transmission and proves nothing
 *
 * It is kept as a driver-side enum passed as a small integer rather than an enum shared
 * with the core because the driver meets the core through the emitted namespace, and a
 * type shared across that boundary is a second naming scheme to keep in sync. */
enum rf_2a4m1_ap_ps_rel {
	RF_2A4M1_AP_REL_PM0 = 0,
	RF_2A4M1_AP_REL_PSPOLL,
	RF_2A4M1_AP_REL_RETRY,
	RF_2A4M1_AP_REL_BEACON
};

/* A submit older than this with no report is "never transmitted", not "still in flight".
 * Four beacon intervals: long enough that the MAC has finished (and any retransmit
 * attempt) on a frame that was radiated at all, short enough that a 30-ping run finishes
 * with every verdict already decided rather than pending. */
#define RF_2A4M1_AP_TXSTAT_AGE_MS	400
/* How often the aging/drain work runs while the AP is up. Half the age-out window, so a
 * record is never left unjudged by more than 50% of its own deadline. */
#define RF_2A4M1_AP_TXSTAT_POLL_MS	(RF_2A4M1_AP_TXSTAT_AGE_MS / 2)
#define RF_2A4M1_AP_TXSTAT_WCID_N	(RF_2A4M1_AP_WCID_BASE + RF_2A4M1_AP_STA_MAX)

/* One submitted AP→station data frame, waiting for the MAC's opinion of it. The whole
 * point is that a row of these maps to exactly ONE frame, so a lost ping in the ping
 * output can be answered with "its report said fail" or "it never got a report" instead
 * of a aggregate counter. */
struct rf_2a4m1_ap_txrec {
	bool			in_use;
	bool			folded;	/* a verdict already counted; further reports are dups */
	u8			pktid;		/* RF_2A4M1_PID_APDATA_BASE + slot */
	u8			wcid;		/* the WCID we tagged — the report must agree */
	u16			seq11;		/* the 802.11 Sequence Control we stamped */
	u16			ethertype;
	u16			len;
	bool			icmp_echo;
	u16			icmp_id;	/* so a row maps to a numbered ping, not just a seq */
	u16			icmp_seq;
	/* True when this submit came out of the station's power-save ring. Only those are
	 * offered a driver-side retransmission: a frame that went straight out to a
	 * station we believed awake has a different problem, and the PS-off control arm of
	 * a measurement must stay a control. */
	bool			ps_frame;
	/* The C15 d2 ordering instrument (2026-11-03). The chip assigns the CCMP PN at
	 * submit — a frame whose TXWI.wcid is its key slot is encrypted by the MAC with
	 * DMA WIV=0 — so the 48-bit PN is not a value the driver ever holds, and the only
	 * shadow it casts in software is the order the frames were handed over. `path` says
	 * which of the two producers made this submit (0 = straight out to a station we
	 * believed awake, 1 = a release from its power-save ring) and `dseq` puts both
	 * producers on one clock, so "the ring's frame went out after a newer direct one"
	 * is a reading rather than a story. */
	u8			path;
	u32			dseq;
	/* Set when this slot's last occupant was retired by the aging pass WITHOUT a report.
	 * The next frame tagged into the same pktid can then receive a late report that
	 * belongs to the frame that was aged out, and nothing but this marker says so. */
	bool			aged_fold;
	unsigned long		t_fold;
	unsigned long		t_sub;
	u8			reports;
	bool			success;
	bool			ackreq;
	bool			aggr;
	u16			rate;
};
#define RF_2A4M1_AP_MGMT_PEND		4
#define RF_2A4M1_AP_MGMT_TIMEOUT_MS	500
/* Subtypes hostapd registers on an AP: auth, (re)assoc req, probe req,
 * disassoc, deauth, action. cfg80211_mlme_register_mgmt rejects the
 * command when wiphy->mgmt_stypes is NULL. */
#define RF_2A4M1_AP_RX_STYPE_MASK (					\
	(1u << (IEEE80211_STYPE_ASSOC_REQ >> 4)) |			\
	(1u << (IEEE80211_STYPE_REASSOC_REQ >> 4)) |			\
	(1u << (IEEE80211_STYPE_PROBE_REQ >> 4)) |			\
	(1u << (IEEE80211_STYPE_DISASSOC >> 4)) |			\
	(1u << (IEEE80211_STYPE_AUTH >> 4)) |				\
	(1u << (IEEE80211_STYPE_DEAUTH >> 4)) |				\
	(1u << (IEEE80211_STYPE_ACTION >> 4)))

/* Action frames from an associated station, plus any protected action.
 * cat 0xff means the body was still encrypted. how: 0 clear, 1 decrypted,
 * 2 drop, 3 still encrypted. */
#define RF_2A4M1_AP_RXACT_N	24
struct rf_2a4m1_ap_rxact {
	u8	cat;
	u8	action;
	u8	prot;
	u8	how;
	u8	cfg;
	u8	delivered;
	u8	tid_ok;
	u8	tid0;
	u8	tid1;
};

struct rf_2a4m1_ap_mgmt_pend {
	bool		used;
	bool		expect_fifo;	/* unicast: wait for TX_STAT_FIFO */
	u64		cookie;
	u8		*buf;
	u16		len;
	unsigned long	submitted_jiffies;
};

struct rf_2a4m1_dev {
	struct usb_device	*udev;
	struct usb_interface	*intf;
	struct wiphy		*wiphy;
	struct net_device	*ndev;		/* FullMAC: MAC in the core */
	struct wireless_dev	wdev;
	struct device		*dev;
	enum rf_2a4m1_state	state;
	struct mutex		lock;
	struct dentry		*dbg_dir;	/* /sys/kernel/debug/rf-2a4m1, or NULL */
	struct workqueue_struct	*wq;

	/* Discovered bulk-endpoint addresses (bEndpointAddress). */
	u8			out_eps[RF_2A4M1_N_EP_OUT];
	u8			in_eps[RF_2A4M1_N_EP_IN];
	int			n_out, n_in;

	/* The in-module HAL: the core calls hal.ops->* (installed by src/usb.c);
	 * the kernel USB HAL implements them over usbcore. */
	struct rf_2a4m1_hal	hal;

	/* The SME/MLME instance the cfg80211 ops drive (the MAC runs
	 * host-side in this module's core) + its D.1/R1.1 protocol timer plane. */
	struct rf_2a4m1_sme		sme;
	struct rf_2a4m1_sme_timers	sme_timers;

	/* ---- The EP0-silence window (rf-2a4m1 §14.8) ----
	 * POWER_SAVING_OP's ADVANCE mode halts the MCU, so the firmware stops
	 * answering EP0 deliberately. Nothing observable about the device
	 * distinguishes that from the enumeration wedge that has eaten dongles in
	 * this arc -- the ONLY discriminator is that we commanded it, which is
	 * knowledge that exists here and nowhere else. Hence this state is not an
	 * optimisation; it is the whole basis on which a -110 gets classified. */
	bool			ps_window;      /* a silence window we opened is open */
	bool			ps_wake_failed; /* the device never came back (terminal) */
	unsigned long		ps_deadline;    /* jiffies; -110 past this = wake failure */

	/* RX URB ring. */
	struct rf_2a4m1_rx_urb	rx[RF_2A4M1_RX_URBS];
	/*
	 * In-flight async TX URBs. Data TX is submitted from the core's RX
	 * handler, so it cannot use the synchronous usb_bulk_msg(); the anchor
	 * is what lets teardown wait for the fire-and-forget URBs, without which
	 * one completing after the module unloads would call into freed code.
	 */
	struct usb_anchor	tx_anchor;
	/*
	 * RX hand-off to PROCESS context.
	 *
	 * A URB completes in softirq, but the core answers a received frame by
	 * calling straight back down into the HAL (set_lower_mac, reg_read, tx
	 * ...), and those do synchronous USB control/bulk transfers that SLEEP.
	 * Delivering from the completion handler is therefore a "sleeping
	 * function called from invalid context" BUG -- one that only fires once
	 * a real AP answers, because that is the first time the core has any
	 * reason to talk back. Queue the segments here and let a work item
	 * deliver them where sleeping is legal.
	 */
	struct sk_buff_head	rx_queue;
	struct work_struct	rx_work;
	struct sk_buff_head	rx_up;		/* decrypted frames awaiting NAPI flush */
	struct sk_buff_head	napi_queue;	/* frames draining in NAPI poll (GRO) */
	struct napi_struct	napi;
	bool			napi_started;
	u8			*rx_ccmp_scratch;
	unsigned int		rx_ccmp_scratch_sz;
	/* Recipient A-MPDU Block Ack reorder payload store (8 TIDs x 64 SN slots),
	 * guarded by sme_lock. The core owns the scoreboard; the glue holds skbs. */
#define RF_2A4M1_BA_TIDS	8
#define RF_2A4M1_BA_HOLD	64
#define RF_2A4M1_BA_TIMEOUT_MS	100
	struct sk_buff		*ba_hold[RF_2A4M1_BA_TIDS][RF_2A4M1_BA_HOLD];
	unsigned long		ba_hold_at[RF_2A4M1_BA_TIDS][RF_2A4M1_BA_HOLD];
	struct delayed_work	ba_ro_work;
	atomic_t		rx_ba_in;
	atomic_t		rx_ba_dup;
	atomic_t		rx_ba_timeout;
	atomic_t		rx_ba_evict;

	rf_2a4m1_mac_addr	macaddr;

	/* Chip bring-up state (src/usb.c). */
	struct rf_2a4m1_eeprom	ee;
	bool			hw_inited;
	/* BBP access census for one chip-init plus its channel set.
	 * Armed after wait_bbp_ready, cleared before the post-scan dump. */
	bool			bbp_acct;
	u16			bbp_wr_n;
	u16			bbp_rd_n;
	u16			bbp_wr_err;
	u16			bbp_rd_err;
	u8			bbp_err_logged;
	int			cur_channel;
	u8			cur_bw;
	bool			cur_ext_below;
	/* PB1: active regulatory domain and per-channel TX power cap (dBm, ch 1..14). */
	char			reg_alpha2[3];
	u32			reg_updates;
	u8			reg_pwr_dbm[14];
	/* PB7: USB power management state. */
	bool			suspended;
	bool			ap_up;
	bool			ap_protected;	/* the BSS advertises Privacy: no cleartext data */
	u8			ap_dtim;
	u16			ap_beacon_len;
	u8			ap_sta_addr[RF_2A4M1_AP_STA_MAX][RF_2A4M1_ETH_ALEN];
	bool			ap_sta_used[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_key[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_wme[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_ht[RF_2A4M1_AP_STA_MAX];
	u8			ap_sta_ht_mcs[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_ht40[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_sgi[RF_2A4M1_AP_STA_MAX];
	s8			ap_sta_rssi[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_rssi_valid[RF_2A4M1_AP_STA_MAX];
	u64			ap_sta_rx_packets[RF_2A4M1_AP_STA_MAX];
	u64			ap_sta_rx_bytes[RF_2A4M1_AP_STA_MAX];
	u64			ap_sta_tx_packets[RF_2A4M1_AP_STA_MAX];
	u64			ap_sta_tx_bytes[RF_2A4M1_AP_STA_MAX];
	u8			ap_sta_rx_phy[RF_2A4M1_AP_STA_MAX];
	u8			ap_sta_rx_mcs[RF_2A4M1_AP_STA_MAX];
	u8			ap_sta_rx_bw[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_rx_sgi[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_rxrate_valid[RF_2A4M1_AP_STA_MAX];
	u8			ap_sta_tx_phy[RF_2A4M1_AP_STA_MAX];
	u8			ap_sta_tx_mcs[RF_2A4M1_AP_STA_MAX];
	u8			ap_sta_tx_bw[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_tx_sgi[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_txrate_valid[RF_2A4M1_AP_STA_MAX];
	struct rf_2a4m1_ht_rc	ap_sta_rc[RF_2A4M1_AP_STA_MAX];
	/* Last frame from this STA. hostapd's inactivity check reads it. */
	unsigned long		ap_sta_last_rx[RF_2A4M1_AP_STA_MAX];
	/* When this station associated, so the PS log can say HOW LONG after the
	 * association each PwrMgt transition happened: an announcement that arrives 40 ms
	 * after assoc and one that arrives after the ping round are different facts, and
	 * "we never saw PwrMgt=1" without a clock next to it cannot tell a late frame
	 * from an absent one. ap_sta_pm_logged bounds the transition log to the first 10
	 * per station — enough to see the pattern, small enough to survive dmesg. */
	unsigned long		ap_sta_assoc_jif[RF_2A4M1_AP_STA_MAX];
	u32			ap_sta_pm_logged[RF_2A4M1_AP_STA_MAX];
	/* Power save (worklist C15 m1, unicast). The AID hostapd gave this station
	 * (0 = not yet known): the TIM's buffered-traffic bit is indexed by AID, NOT by
	 * our slot index, so inferring one from the other would advertise a bit for the
	 * wrong station — and a station whose bit is never set sleeps through its own
	 * traffic with no error anywhere. ap_sta_ps is that station's buffer, allocated
	 * the first time it is actually SEEN dozing: an always-awake station pays
	 * nothing for this, and the depth is bounded by the core's type (64 frames,
	 * drop-oldest, counted), not by a promise. */
	u16			ap_sta_aid[RF_2A4M1_AP_STA_MAX];
	struct rf_2a4m1_ap_ps_sta *ap_sta_ps[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_aid_warned[RF_2A4M1_AP_STA_MAX];
	/* The beacon frame last written to the HW slot, kept so a TIM change rewrites
	 * the SAME frame with only the bitmap differing (and so the debugfs dump and
	 * the air agree). ap_ps_tim_writes counts those rewrites: a TIM update is a
	 * bracketed USB burst write into beacon RAM, so this number is how you notice
	 * that a hold/release edge is firing per frame instead of per transition. */
	struct mutex		ap_beacon_lock;	/* the template below and its write to beacon RAM */
	bool			ap_beacon_ready;
	u8			ap_beacon_head[400];
	size_t			ap_beacon_head_len;
	u8			ap_beacon_tail[400];
	size_t			ap_beacon_tail_len;
	u32			ap_ps_tim_writes;
	/* Beacon interval in TU, as armed at start_ap: the retry cadence below is
	 * measured in beacons, not in milliseconds chosen by feel, because the window it
	 * has to land in is the station's wake-up at TBTT. */
	int			ap_beacon_int_tu;
	u32			ap_ps_retries;
	/* Attempts left in the CURRENT hold episode, not a lifetime budget: see
	 * RF_2A4M1_AP_PS_RETRY_MAX. */
	u8			ap_ps_retry_left;
	/* The TIM rewrite is a bracketed burst write into beacon RAM (beacon gen off,
	 * bypass mask, write, restore) and the hold decision is taken in ndo_start_xmit,
	 * which may be softirq. Beacon RAM is therefore never touched from there: the
	 * edge schedules this work and the worker does the sleeping write. One work item
	 * coalesces any number of hold/release edges, so a burst of queued frames rewrites
	 * the beacon once. */
	struct work_struct	ap_tim_work;
	/* Buffered unicast is not delivered when the peer happens to transmit — §11.2.3.1
	 * makes that the AP's job at the TIM. This fires one beacon interval after a hold,
	 * which is just after a beacon the station woke for and read its bit in, and
	 * re-arms while anything is still pending. */
	struct delayed_work	ap_ps_retry_work;
	/* ---- AP power save, milestone 2: group-addressed buffering (worklist C15) ----
	 * ONE queue for the whole BSS, not one per station: a broadcast frame has one copy
	 * on the air for every listener, so N dozing stations must cost one buffered frame
	 * and one radiated frame, not N of each. Allocated at start_ap rather than embedded
	 * here — the ring is RF_2A4M1_AP_GRP_Q_MAX frames (~100 KB) and struct rf_2a4m1_dev
	 * is kzalloc'd at probe. NULL reads as "no group buffering", which the TX path turns
	 * into send-now: an AP that cannot afford the ring degrades to milestone 1's
	 * behaviour instead of dropping broadcast, which is the failure direction that keeps
	 * the network working. Every counter the /proc line prints for this feature
	 * (gq_queued / gq_released / gq_dropped / dtim_beacons) lives in the CORE's struct,
	 * so there is no second copy here that can drift from the queue it describes.
	 */
	struct rf_2a4m1_ap_ps_group	*ap_grp;
	/* §11.2.3.1: buffered group traffic goes out IMMEDIATELY AFTER a DTIM beacon. The
	 * chip emits beacons out of beacon RAM without the host and raises the driver no
	 * TBTT event, so this work IS the driver's beacon tick: armed whenever anything is
	 * buffered, it counts the DTIM beacon and drains at the beacon cadence. That phase
	 * gap — a tick up to one interval off TBTT — is precisely why the DTIM Period is
	 * pinned to 1 in rf_2a4m1_ap_start(): when every beacon is a DTIM beacon, any tick
	 * lands in a window clients were told to be awake for, whereas advertising a period
	 * the driver cannot keep would have them sleeping through the very frames the AID-0
	 * bit had just advertised. No group frame is ever re-radiated: a group frame gets no
	 * ACK, so nothing reports whether it landed, and re-radiating one with a fresh group
	 * PN would deliver a duplicate that the receiver's replay window cannot recognise as
	 * the same frame. The queue is drained once, in the window, and the counters count
	 * frames handed to the radio — never frames heard.
	 */
	struct delayed_work		ap_grp_dtim_work;
	/* The last TIM element written into beacon RAM, kept verbatim so dmesg and /proc
	 * can show what the air actually carries. A bitmap nobody can dump is a claim, and
	 * the AID-0 bit plus the DTIM fields are the whole of this feature's promise.
	 */
	u8				ap_beacon_tim[2 + 3 + RF_2A4M1_AP_PS_TIM_OCTETS];
	u8				ap_beacon_tim_len;
	u32				ap_grp_tim_logged;	/* bounded TIM dumps */
	/* ---- AP unicast TX status (see RF_2A4M1_PID_APDATA_BASE) ----
	 * The tag table is written from ndo_start_xmit (softirq) and read from the stat
	 * worker / aging work (process context), hence the spinlock; nothing sleeping is
	 * taken under it. ap_txstat[] is the per-WCID tally the /proc line prints, and it
	 * is the core's struct (rf_2a4m1_ap_txstat_note/classify), so the judgement that
	 * decides the verdict is the one the host suite pins at 55/55 — not a second
	 * opinion written in the driver. */
	struct rf_2a4m1_ap_txrec	ap_txrec[RF_2A4M1_AP_TXREC_N];
	spinlock_t			ap_txrec_lock;
	u8				ap_txrec_next;
	u32				ap_txrec_full;	/* submits that found no free tag */
	u32				ap_txrec_stray;	/* reports for a slot we hold nothing in */
	u32				ap_txstat_folded;	/* submits with a terminal verdict */
	u32				ap_txstat_logged;	/* bounded per-frame lines */
	/* The PN-ordering question, measured rather than assumed. The MAC takes the PN from
	 * submit order, so `ap_pn_backwards` — a unicast data submit to a WCID whose Sequence
	 * Control is BELOW the highest one already submitted to that WCID — is the only form
	 * in which a replay-producing PN regression can appear in the driver at all, and it is
	 * the arm that decides between the two explanations for a frame the MAC called
	 * successful: the peer ACKed and then dropped it as a replay, or the report was
	 * attributed to a frame that is not the one the ring is waiting for. */
	u32				ap_pn_submits;
	u32				ap_pn_backwards;
	u32				ap_pn_repeat;	/* the seq did not advance: a retry of the frame in flight */
	u32				ap_fold_mismatch;	/* a ring fold whose seq the ring does not hold in flight */
	u32				ap_fold_reattrib;	/* a tag taken on a slot the aging pass retired unreported */
	u32				ap_pn_logged;
	u16				ap_pn_max_seq[RF_2A4M1_AP_TXSTAT_WCID_N];
	bool				ap_pn_have[RF_2A4M1_AP_TXSTAT_WCID_N];
	struct rf_2a4m1_ap_txstat	ap_txstat[RF_2A4M1_AP_TXSTAT_WCID_N];
	struct delayed_work		ap_txstat_work;
	/* The retry-enabling MAC registers, read back after AP start. The init table writes
	 * MT_TX_RETRY_CFG (0x134c) = 0x47d01f0f (usb.c init table; same value as upstream
	 * mt7601u_initvals.h) and MT_TX_RTS_CFG (0x1344) = 0x01092b20, and the claim that the
	 * AP makes no second attempt at an unACKed frame is only evidence about the hardware
	 * if those words are actually in the registers at runtime — so read them, do not
	 * assume them. `ap_reg_read` says whether the reads themselves succeeded. */
	bool				ap_reg_read;
	u32				ap_reg_tx_retry_cfg;
	u32				ap_reg_tx_rts_cfg;
	u32				ap_reg_auto_rsp;
	u32				ap_reg_ext_last;
	unsigned long			ap_t_tim_write;	/* last TIM rewrite into beacon RAM */
	bool			ap_gtk_valid;
	u8			ap_gtk_id;
	u8			ap_gtk_cipher;
	u8			ap_gtk[32];
	u64			ap_gtk_tx_pn;
	/* Last key op. slot < 0 and reg 0 means that op wrote no hw key.
	 * ap_group_iv_key is the group WCID IV key id read back after the op
	 * (0xff if the read failed). ap_bcast_logged gates one TX line. */
	int			ap_keyop_slot;
	u32			ap_keyop_reg;
	u8			ap_group_iv_key;
	bool			ap_bcast_logged;
	/* Associated-station RX, plus any PS-Poll or null. ap_ps_pm is the
	 * subset whose frame control has the PM bit set. */
	u32			ap_ps_rx;
	u32			ap_ps_pm;
	u32			ap_ps_pspoll;
	u32			ap_ps_null;
	/* Frames that reached the PS hook and were turned away before any station's PS
	 * state saw them, BY REASON. A boot that buffered nothing has three possible
	 * shapes and these three counters are what separates "the announcement was never
	 * addressed to us" from "it was, and we ignored it" (the third shape is the core's
	 * own pm1_rx vs doze_set). short= too short to carry a Frame Control + addresses;
	 * nostation= from an address this AP has no slot for; pm1_nostation= the same but
	 * carrying PwrMgt=1, which is the one that indicts the AP's station table. */
	u32			ap_ps_drop_short;
	u32			ap_ps_drop_nostation;
	u32			ap_ps_drop_pm1_nostation;
	/* The ARP arithmetic of a dozing client, as a quantity of its own. C15's cold gate
	 * was shown to be measuring ARP resolution rather than power save (three boots
	 * ranked 30/30, 14/30, 2/30 by the neighbour entry's probe count while the AP's
	 * unicast submit count fell 32/15/2), and nothing in the driver could say how many
	 * ARP requests the AP emitted or how many replies came back — only `probes` on the
	 * neighbour entry, which is one number for the whole association. These four are
	 * counted where the IP stack hands the frame to us and where the station's frame
	 * reaches the PS hook, so "resolved in N seconds" has a sender-side count next to
	 * the receiver-side one. */
	u32			ap_arp_req_tx;
	u32			ap_arp_rep_tx;
	u32			ap_arp_req_rx;
	u32			ap_arp_rep_rx;
	/* C21: the ARP multicast-to-unicast copies (the QoS core decides; this
	 * driver pays for them). `ap_arp_m2u` counts unicast copies handed to the per-station
	 * path — one broadcast ARP to three stations is three copies, while the ARP TX counters
	 * above still say ONE request, which is the distinction that keeps the gate honest
	 * (a conversion that re-counted the request would make `req_tx` a measure of copies).
	 * `ap_arp_m2u_held` is the subset that entered a dozing station's ring: the copies the
	 * wake path will deliver, i.e. the number that says the conversion is doing the work
	 * C21 was opened for. `ap_arp_m2u_fail` is a copy that could not be built at all (the
	 * scratch frame would not allocate) — a degraded round, not a loss, because the group
	 * frame goes out regardless. */
	u32			ap_arp_m2u;
	u32			ap_arp_m2u_held;
	u32			ap_arp_m2u_fail;
	struct rf_2a4m1_ap_rxact ap_rxact[RF_2A4M1_AP_RXACT_N];
	u8			ap_rxact_pos;
	u8			ap_rxact_len;
	u32			ap_rxact_total;
	spinlock_t		ap_rxact_lock;
	/* Pairwise TK copied for software CCMP of unicast robust management.
	 * The MAC cipher engine covers data, not these frames. */
	u8			ap_ptk[RF_2A4M1_AP_STA_MAX][32];
	u8			ap_ptk_cipher[RF_2A4M1_AP_STA_MAX];
	u8			ap_ptk_id[RF_2A4M1_AP_STA_MAX];
	bool			ap_sta_mfp[RF_2A4M1_AP_STA_MAX];	/* negotiated 802.11w */
	bool			ap_sta_auth[RF_2A4M1_AP_STA_MAX];	/* hostapd opened its port */
	bool			ap_isolate;	/* stations may not reach each other */
	u64			ap_ptk_tx_pn[RF_2A4M1_AP_STA_MAX];	/* management, CCMP */
	u64			ap_ptk_rx_pn[RF_2A4M1_AP_STA_MAX];
	u64			ap_ptk_data_tx_pn[RF_2A4M1_AP_STA_MAX];	/* everything sent, GCMP */
	struct rf_2a4m1_pn_replay ap_data_replay[RF_2A4M1_AP_STA_MAX];	/* per traffic class */
	u64			ap_ptk_old_pn[RF_2A4M1_AP_STA_MAX];	/* highest under the key before */
	unsigned long		ap_ptk_at[RF_2A4M1_AP_STA_MAX];		/* when this one came */
	/* IGTK slots 4 and 5 (BIP-CMAC-128/256, BIP-GMAC-128/256; software offload). */
	u8			ap_igtk[2][32];
	u8			ap_igtk_cipher[2];
	bool			ap_igtk_valid[2];
	u8			ap_igtk_tx;	/* 4 or 5 when a default mgmt key is set */
	u64			ap_igtk_ipn;
	u64			ap_igtk_rx_ipn[2];
	u32			ap_mgmt_stypes;	/* interface_stypes from cfg80211 */
	u64			ap_mgmt_cookie;
	spinlock_t		ap_mgmt_lock;
	struct rf_2a4m1_ap_mgmt_pend ap_mgmt_pend[RF_2A4M1_AP_MGMT_PEND];
	/* The unicast software-CCMP robust management frame last handed to the
	 * radio, still waiting for its MT_TX_STAT_FIFO report (pktid
	 * RF_2A4M1_PID_APMGMT). Armed by rf_2a4m1_ap_pmf_tx_prepare(), the WCID
	 * is filled by rf_2a4m1_ap_mgmt_submit() (which is what decides the key
	 * slot), completed by the stat-FIFO drain. ap_pmf_reports counts the
	 * reports seen for this submit. */
	bool			ap_pmf_pending;
	u8			ap_pmf_sub;
	u8			ap_pmf_wcid;
	u64			ap_pmf_pn;
	u32			ap_pmf_reports;
	/* One .probe_client QoS-null. The TX-status FIFO completes it. */
	bool			probe_pending;
	u64			probe_cookie;
	u8			probe_addr[RF_2A4M1_ETH_ALEN];
	/* Core-backed CQM RSSI monitor, multi-constraint TX power resolver,
	 * HT MCS bitrate mask, 1T1R antenna mask, and monitor stealth state. */
	struct rf_2a4m1_cqm_ctx   cqm;
	struct rf_2a4m1_txpwr_ctx txpwr;
	struct mutex		txpwr_lock;
	struct rf_2a4m1_pno_ctx   pno;
	spinlock_t		pno_lock;
	struct delayed_work	pno_work;
	struct cfg80211_sched_scan_request *pno_req;	/* cfg80211's, while pno.active */
	bool			pno_hit;	/* the running sweep found a match */
	struct rf_2a4m1_fw_wow_pat_ctx wow;
	u8			wow_kek[16];
	u8			wow_kck[16];
	u64			wow_replay_ctr;
	bool			wow_rekey_valid;
	u8			wow_cfg_buf[96];
	u32			wow_cfg_len;
	spinlock_t		wow_lock;
	struct rf_2a4m1_ibss_state ibss;
	struct mutex		ibss_lock;
	struct delayed_work	ibss_bcn_work;
#define RF_2A4M1_MESH_MAX_PEERS	8
	bool			mesh_joined;
	struct rf_2a4m1_mesh_id	mesh_id;
	struct rf_2a4m1_mesh_config mesh_cfg;
	struct mesh_config	mesh_kcfg;
	u8			mesh_channel;
	u16			mesh_beacon_int;
	u64			mesh_tsf_us;
	u32			mesh_seq;
	u16			mesh_link_id_next;
	struct rf_2a4m1_mesh_peer mesh_peers[RF_2A4M1_MESH_MAX_PEERS];
	bool			mesh_peer_used[RF_2A4M1_MESH_MAX_PEERS];
	struct rf_2a4m1_mesh_hwmp mesh_hwmp;
	u32			mesh_disc_id;
	int			mesh_path_gen;
	u8			mesh_preq_dst[RF_2A4M1_ETH_ALEN];
	unsigned long		mesh_preq_jiffies;
	bool			mesh_preq_pending;
	spinlock_t		mesh_path_lock;
	struct mutex		mesh_lock;
	struct delayed_work	mesh_bcn_work;
	struct work_struct	mesh_preq_work;
	/* Core-backed 802.11r Fast Transition (FT) plane */
	struct rf_2a4m1_sme_ft	sme_ft;
	u16			ft_mdid;
	u8			ft_ies[256];
	size_t			ft_ies_len;
	bool			ft_ies_valid;
	/* 802.11z TDLS direct-link peer table (per-peer CCMP-128 TPK) */
#define RF_2A4M1_TDLS_MAX_PEERS	4
	struct {
		bool			used;
		bool			enabled;
		bool			tpk_valid;
		u8			mac[RF_2A4M1_ETH_ALEN];
		u8			tpk[16];
		u64			tx_pn;
		struct rf_2a4m1_pn_replay rx_replay;
	} tdls_peers[RF_2A4M1_TDLS_MAX_PEERS];
	spinlock_t		tdls_lock;
	struct rf_2a4m1_rf_freq_cal freq_cal;
	struct rf_2a4m1_rf_tssi_loop tssi_loop;
	struct rf_2a4m1_airtime_sched ap_airtime;
	spinlock_t		ap_airtime_lock;
	struct rf_2a4m1_lmac_cfg ap_lmac;
	/* IEEE 802.11u QoS Map Set (RFC 8325 DSCP -> UP precomputed LUT) */
	u8			qos_map_lut[64];
	bool			qos_map_valid;
	spinlock_t		qos_map_lock;
	/* Core-backed STA QoS-Data TX A-MSDU micro-coalescer */
#define RF_2A4M1_TX_AMSDU_MAX		1880
#define RF_2A4M1_TX_AMSDU_MSDU_CAP	768
	spinlock_t		tx_amsdu_lock;
	struct rf_2a4m1_amsdu_builder tx_amsdu_b;
	u8			tx_amsdu_buf[RF_2A4M1_TX_AMSDU_MAX];
	u8			tx_amsdu_snap[RF_2A4M1_TX_AMSDU_MSDU_CAP + 8];
	u8			tx_amsdu_first_eth[RF_2A4M1_TX_AMSDU_MSDU_CAP];
	u16			tx_amsdu_first_len;
	u8			tx_amsdu_up;
	bool			tx_amsdu_active;
	struct delayed_work	tx_amsdu_work;
	atomic_t		tx_amsdu_mpdus;
	atomic_t		tx_amsdu_subframes;
	/* Core-backed concurrent multi-VIF (primary + secondary monitor VIF) */
	struct rf_2a4m1_multivif_sched mvif;
	int			mvif_primary_id;
	int			mvif_mon_id;
	spinlock_t		aux_mon_lock;
	struct net_device	*aux_mon_ndev;
	bool			aux_mon_up;
	struct rf_2a4m1_channel_survey_table survey;
	spinlock_t		survey_lock;
	u32			cal_tick_div;
	u8			tx_mcs_mask;
	u32			tx_legacy_mask;
	u32			tx_ant_mask;
	u32			rx_ant_mask;
	u32			saved_auto_rsp;
	bool			auto_rsp_saved;
	/* Data skbs that asked for SO_WIFI_STATUS. Completed from the FIFO. */
	struct sk_buff_head	wifi_ack_q;
	/* One MCU exchange at a time: a command empties the reply endpoint before it sends, so a
	 * second sender would throw away the first one's reply. Innermost lock. */
	struct mutex		mcu_lock;
	/* Serialises indirect BBP (MT_BBP_CSR_CFG) and RF (MT_RF_CSR_CFG) CSR transactions
	 * between stat_work, scan_work, and connect/init paths. Lock order: bbp_rf_lock -> mcu_lock. */
	struct mutex		bbp_rf_lock;
	u8			mcu_seq;	/* MCU command-response sequence; mcu_lock */
	int			mcu_oneshot_ms;	/* debugfs one-shot budget, 0 = none; mcu_lock */

	/* Connect-completion up-call driver (src/cfg80211.c). */
	struct delayed_work	connect_work;
	u8			connect_bssid[RF_2A4M1_ETH_ALEN];
	unsigned int		connect_polls;
	bool			connect_pending;
	/* C22 §12.4.8.6 -- when the SAE frame we last sent is due to go out again, in jiffies;
	 * 0 means the core says nothing of ours is outstanding. The core owns the decision (it is
	 * sme_sae_retx_tick()'s), this field only holds the clock, because the core has none.
	 * connect_last_retx_* make the counter row print once per change instead of never (a
	 * retransmission is not a state transition). */
	unsigned long		sae_retx_deadline;
	unsigned int		connect_last_retx_commit;
	unsigned int		connect_last_retx_confirm;
	unsigned int		connect_last_retx_giveup;
	/* C2 station side: the last printed value of each BIP / BIGTK / OCV counter, so the row
	 * below fires when one MOVES rather than when a state happens to transition. A group-key
	 * refusal changes no state at all — that is the whole point of refusing it — so a row that
	 * only printed on a transition would tell the gate "nothing happened" about a station that
	 * just turned down a forged Deauth. */
	unsigned int		connect_last_bip_ok;
	unsigned int		connect_last_bip_mic;
	unsigned int		connect_last_bip_replay;
	unsigned int		connect_last_bip_malformed;
	unsigned int		connect_last_unprot_dropped;
	unsigned int		connect_last_honored;
	unsigned int		connect_last_bigtk_installed;
	unsigned int		connect_last_bigtk_ok;
	unsigned int		connect_last_bigtk_fail;
	unsigned int		connect_last_bigtk_replay;
	unsigned int		connect_last_bigtk_no_mmie;
	unsigned int		connect_last_ocv_ok;
	unsigned int		connect_last_ocv_missing;
	unsigned int		connect_last_ocv_fail;

	/*
	 * Connect target's SSID + channel, captured from the connect request so
	 * the connect worker can publish the AP's BSS to cfg80211 BEFORE it
	 * reports a successful result. cfg80211 warns on a successful connect
	 * for a BSS it was never told about (net/wireless/sme.c), and it matches
	 * that BSS on BSSID + SSID -- so both must be on hand at completion time.
	 */
	u8			connect_ssid[IEEE80211_MAX_SSID_LEN];
	u8			connect_ssid_len;
	struct ieee80211_channel *connect_chan;
	bool			ps_enabled;
	int			ps_timeout;
	bool			sta_in_ps;
	unsigned long		sta_last_act_jiffies;
	bool			tx_power_limited;
	int			tx_power_limit_dbm;
	u32			rts_threshold;
	u32			frag_threshold;
	/* Off-channel Remain-on-Channel (ROC) for P2P / DPP / GAS Action frames. */
	struct delayed_work	roc_work;
	struct ieee80211_channel *roc_chan;
	u64			roc_cookie;
	int			roc_saved_ch;
	u8			roc_saved_bw;
	bool			roc_saved_ext_below;
	bool			roc_active;
	bool			roc_offchan_sta;

	/*
	 * Scan (cfg80211 .scan): a glue-driven channel-hop sweep TXes
	 * probe-requests and harvests beacons / probe-responses into cfg80211's
	 * BSS table, so userspace (wpa_supplicant / NetworkManager) can drive the
	 * radio by SSID -- not only by a handed BSSID.  scan_lock guards scan_req +
	 * scan_cur_freq: the RX worker reads scan_cur_freq to attribute a harvested
	 * BSS to the channel the sweep is dwelling on, while the scan worker writes
	 * both -- two work items that can run on different CPUs.
	 */
	struct delayed_work	scan_work;
	spinlock_t		scan_lock;
	struct cfg80211_scan_request *scan_req;	/* non-NULL while a scan runs */
	struct cfg80211_sched_scan_request *scan_sched;	/* or while the scheduled scan sweeps */
	unsigned int		scan_chan_idx;	/* next channel in scan_req->channels */
	u16			scan_cur_freq;	/* MHz the sweep dwells on (0 = idle) */

	/* §9 IT-210: running index of RF init-table pairs written this phy_init, counted
	 * GLOBALLY across rf_central -> rf_channel -> rf_vga in replay order. Drives the
	 * rf_mcu_n bisect; reset at phy_init entry. Per-dev rather than file-static so two
	 * dongles bringing up concurrently cannot interleave into one counter. */
	u32			rf_mcu_idx;
	bool			scan_aborted;	/* teardown asked the sweep to stop */
	/* U-Boot MT7601U_STATE_SCANNING. HOP_AGC writes BBP R66 only while set. */
	bool			scanning;

	/*
	 * RX-ring liveness.  The bulk-IN ring + MAC RX are armed once -- by a scan
	 * or a connect, whichever comes first (a standalone `iw scan` before any
	 * connect must still hear beacons) -- and torn down at unload.  Guards
	 * rf_2a4m1_usb_rx_start() against a double-arm (it is not idempotent).
	 */
	bool			rx_running;

	/*
	 * Latest beacon / probe-response overheard FROM the connect target, so
	 * the completion can inform cfg80211 with the AP's own IEs (the faithful
	 * cfg80211_inform_bss_frame path) instead of a constructed stub. Written
	 * by the RX worker, read by the connect worker -- two work items that can
	 * run on different CPUs, so the spinlock makes the hand-off race-free.
	 * A fixed buffer (no allocation lifecycle to leak): a frame that does not
	 * fit is simply not captured and the worker builds a minimal BSS.
	 */
	spinlock_t		bss_frame_lock;
	u16			bss_frame_len;	/* 0 = none captured */
	s8			bss_frame_rssi;	/* dBm, as the RXWI delivered it */
	u8			bss_frame[512];

	/*
	 * RX instrumentation. ndev->stats.rx_packets only counts DATA frames
	 * bridged to the stack, so it is 0 before association and cannot tell
	 * "the chip hears nothing" apart from "frames arrive but the SME
	 * rejects them" -- which are opposite root causes for a SCANNING stall.
	 */
	atomic_t		rx_urbs;	/* RX URB completions (status==0) */
	atomic_t		rx_urb_sub;	/* usb_submit_urb returned 0        */
	atomic_t		rx_urb_sub_fail;/* usb_submit_urb returned nonzero  */
	atomic_t		rx_frames;	/* frames parsed + delivered up   */
	/*
	 * A bulk-IN transfer carries an AGGREGATE of DMA segments, not one frame
	 * (the chip is told to aggregate; see MT_USB_DMA_CFG_RX_BULK_AGG_EN).
	 * rx_frames alone therefore cannot tell "the air is quiet" apart from
	 * "the air is busy and we are dropping all but the first frame of every
	 * transfer" -- opposite root causes for a starved ring. Count the
	 * segments the chip actually delivered against the frames we consumed.
	 */
	atomic_t		rx_segs;	/* DMA segments present in the ring */
	atomic_t		rx_seg_max;	/* most segments in one transfer    */
	/*
	 * A URB that completes with an error is NOT resubmitted, so each one
	 * permanently shrinks the ring: RF_2A4M1_RX_URBS such errors and RX is
	 * dead for good. That is invisible in rx_urbs (which only counts
	 * successes), so count the failures and keep the last status.
	 */
	/* RX stage counters -- where a sustained stream is lost. Each names ONE
	 * transition, so a collapse between two adjacent counts localises the
	 * defect instead of leaving "8 MB served, 11 packets delivered". The two
	 * silent drops in the segment walk are the reason this exists: an
	 * alloc_skb(GFP_ATOMIC) that returns NULL, and a `break` on a malformed
	 * length that discards the REST of the transfer -- neither was counted,
	 * and both look exactly like dead air from outside. */
	atomic_t		rx_skb_fail;	/* alloc_skb() NULL -> segment dropped */
	atomic_t		rx_seg_break;	/* seg walk aborted -> tail discarded  */
	/*
	 * ...and WHY it aborted. The single counter above conflates three
	 * conditions with three different meanings, which is why "2.6% of
	 * aggregated transfers lose their tail" has never been explainable:
	 *
	 *   zlen  dlen == 0            -- a zero-length descriptor. Plausibly the
	 *                                 chip's own end-of-aggregate marker, i.e.
	 *                                 NOT a loss at all.
	 *   align dlen & 3             -- a length that is not 4-byte aligned.
	 *                                 Real corruption; the descriptor is wrong.
	 *   over  off + slen > actual  -- the segment claims to run past the end of
	 *                                 the transfer. A truncated tail.
	 *
	 * Only the last two are losses, and only the middle one is corruption.
	 * Attributing the aggregate number to "spread evenly, therefore not the
	 * stall" was reasoning about a quantity that does not have one meaning.
	 */
	atomic_t		rx_seg_zlen;	/* dlen == 0 -- likely end-of-aggregate */
	atomic_t		rx_seg_align;	/* dlen & 3  -- misaligned descriptor   */
	atomic_t		rx_seg_over;	/* segment overruns the transfer        */
	atomic_t		rx_unwrap_fail;	/* usb_rx_unwrap() refused the segment */
	atomic_t		rx_rxwi_fail;	/* parse_rxwi() refused the segment    */
	/* ⚠️ rx_netdev_ok counts rx_to_netdev() RETURNING TRUE, at the CALL SITE.
	 * That is NOT "the frame reached the stack": three of the four true-exits
	 * are marked "consumed (dropped)". Measured, RX phase: this said 430 while
	 * the net_device's own rx_packets advanced 15. A counter on the wrong side
	 * of a boundary, and it agreed with rx_type[2] because both were mine --
	 * which is why the exits below are counted individually and checked against
	 * the netdev's own counters, which nobody here added.
	 * It is printed as `consumed=` on both census rows (`rx ladder tick:`,
	 * `rx stage ladder:`) -- NEVER as a name that claims delivery. `dl=` (and
	 * `delivered=` on the disconnect row) is `rx_nd_delivered`, the only exit
	 * that reaches netif_rx(). Reading the consumed total as a delivery count is
	 * what made an IT-253 phase with dl=9 delivered and mic=316 rejected look
	 * like "325 frames delivered at 95 % loss". */
	atomic_t		rx_netdev_ok;	/* rx_to_netdev() returned true (call site) */
	/* The four true-exits, so sum(exits) == rx_netdev_ok is checkable and the
	 * exit that eats ~415 frames per RX phase names itself. */
	atomic_t		rx_nd_drop_kmalloc; /* CCMP scratch alloc failed      */
	atomic_t		rx_nd_drop_ccmp;    /* ccmp_decrypt_rx() rejected it  */
	atomic_t		rx_nd_drop_skb;     /* netdev_alloc_skb() failed      */
	atomic_t		rx_nd_delivered;    /* reached netif_rx()             */
	atomic_t		rx_nd_ccmp_replay;  /* ... of those, replay/old-PN    */
	atomic_t		rx_nd_ccmp_mic;     /* ... of those, MIC/malformed    */
	atomic_t		rx_mic_dumped;      /* bounds the MIC-reject dump     */
	/* IT-249: the L2 pad strip's verdicts, one per case the portable HAL can return.
	 * The strip itself follows the descriptor's flag, as upstream's own mt7601u does
	 * (dma.c:43-49); what separates here is the cases where the descriptor and the buffer
	 * DISAGREE -- an already-aligned header, or a "pad" that isn't zeros. Both are still
	 * stripped (refusing would leave 2 pad octets in front of the payload and drop the frame),
	 * and both are counted and dumped, because neither is observable from the stack's counters. */
	atomic_t		rx_l2pad_removed;        /* slid 2 over a confirmed pad      */
	atomic_t		rx_l2pad_odd_align;        /* stripped, header already 4-aligned */
	atomic_t		rx_l2pad_odd_nozero;       /* stripped, pad octets not zero    */
	atomic_t		rx_l2pad_refuse_short;   /* no room for pad + LLC/SNAP       */
	atomic_t		rx_l2pad_dumped;         /* bounds the raw l2pad dump to 8   */
	/* RSSI + PHY-rate census, split by TRANSMITTER: our AP versus everyone else.
	 * The populations we are MISSING are our AP's beacons and its bulk data --
	 * from the one transmitter inches away in the same enclosure -- while we
	 * receive distant foreign networks well enough to run 262 of their frames
	 * through our CCMP. That inversion is what receiver overload or a
	 * mis-programmed AGC would look like: the strongest transmitter is the one
	 * you fail on. Rate matters for the same reason -- if the AP has adapted
	 * upward for a close station and we only receive low-rate traffic, that
	 * names it instead. Signed sums: RSSI is negative dBm. */
	atomic_t		rx_ours_cnt;
	atomic_t		rx_ours_rssi_sum;
	atomic_t		rx_frn_cnt;
	atomic_t		rx_frn_rssi_sum;
	s8			rx_ours_rssi_min, rx_ours_rssi_max;
	s8			rx_frn_rssi_min,  rx_frn_rssi_max;
	atomic_t		rx_ours_phy[4];	/* CCK/OFDM/HT by phy_mode        */
	atomic_t		rx_frn_phy[4];
	atomic_t		rx_ours_mcs[8];	/* MCS histogram for our AP       */
	/* WHY does the chip decrypt some frames and not others, on ONE link with ONE
	 * key and ONE peer? If it declines exactly the QoS frames that is a second
	 * signal about the hardware's key-table/BSS configuration; if the split is
	 * arbitrary it is a separate question. Counted on both branches so the
	 * answer is read rather than assumed. */
	atomic_t		rx_hwdec_qos;
	atomic_t		rx_hwdec_nonqos;
	atomic_t		rx_swdec_qos;
	atomic_t		rx_swdec_nonqos;
	atomic_t		rx_urb_errs;	/* completions with status != 0     */
	atomic_t		rx_urb_last_err;/* the last such status (-errno)    */
	atomic_t		rx_bcn_logged;	/* bounds the per-beacon source log */
	/*
	 * EAPOL-Key frames seen on the wire. The 4-way rides DATA frames, so the
	 * mgmt-subtype histogram is blind to it: without this, "the AP never sent
	 * M1" and "M1 arrived and the core ignored it" look identical.
	 */
	atomic_t		rx_eapol;
	atomic_t		rx_type[4];	/* 0=mgmt 1=ctrl 2=data 3=ext  */
	atomic_t		rx_data_to_us;	/* data frames with RA == our MAC */
	atomic_t		rx_d2u_logged;	/* bounds the data-to-us dump      */
	u8			connect_last_state;	/* FSM step tracing */
	unsigned int		connect_last_ann;	/* last-printed sme.bss_ann_total (announce tracing) */
	/* The SAME frame's length as the TWO consumers see it: the scan path is handed flen,
	 * the SME path reads info.len. They are separate spans by construction, and the two
	 * paths disagree about our AP's beacon, so record both at the one call site. */
	u16			dbg_ap_bcn_flen;	/* flen given to the scan path */
	u16			dbg_ap_bcn_infolen;	/* info.len handed to the SME path */
	unsigned int		dbg_ap_bcn_count;	/* beacons/probe-resps from our target BSSID */
	/* Every mgmt subtype our TARGET BSSID sends us, counted at the DRIVER -- the last
	 * point before the core. The SME reports what it ACCEPTED; this reports what
	 * ARRIVED, and the gap between them is the difference between a frame lost in the
	 * air (an RX-window problem) and one lost in our own software (a delivery problem).
	 * Indexed by 802.11 mgmt subtype: 5=probe-resp 8=beacon 11=auth 1=assoc-resp. */
	unsigned int		dbg_ap_sub[16];
	unsigned int		dbg_ap_sub_scan[16];	/* ... of those, arriving while a scan is in flight */
	/* C17 per-hop RX provenance for the station connect, indexed by 802.11 mgmt
	 * subtype (1 = Assoc-Resp, 11 = Authentication). A silent on-air connect has four
	 * places the frame can die -- classified here, consumed by the netdev path instead
	 * of us, delivered but dropped by a core gate, or never answered by the AP -- and
	 * the fixes at those hops are different, so they must be counted separately.
	 * The core's own counters (dbg_fail_reason, dbg_*_failed, dbg_peer_drop) sit
	 * beside these in the `connect: rx hops:` breadcrumb. */
	unsigned int		dbg_rx_hop_seen[16];		/* hop 1: mgmt frames classified */
	unsigned int		dbg_rx_hop_short[16];		/* ... too short to carry the body we read */
	unsigned int		dbg_rx_hop_delivered[16];	/* hop 2: handed to the core via hal_deliver_rx */
	unsigned int		dbg_rx_hop_netdev[16];		/* ... consumed by the netdev path instead */
	/* Is the trailing FCS actually THERE? The strip fires on "RXINFO.DECRYPT clear", which
	 * is read as "FCS present" -- an assumption, not a measurement. An Open-System
	 * auth-response is exactly 24 + 6 = 30 bytes of 802.11, so the descriptor's MPDU_LEN
	 * settles it outright: 34 means an FCS is appended, 30 means it is not and the strip is
	 * eating real payload. Captured on our target's auth frames, where it would be fatal. */
	u16			dbg_auth_mpdu_len;	/* RXWI MPDU_LEN, before any adjustment */
	u16			dbg_auth_payload_len;	/* unwrapped (4-aligned) payload span */
	u16			dbg_auth_flen;		/* flen after the FCS strip -- what the SME gets */
	u8			dbg_auth_decrypt;	/* RXINFO.DECRYPT, the strip's own condition */
	/* Mgmt frames by 802.11 subtype: 8=beacon 5=probe-resp 11=auth
	 * 1=assoc-resp. The SME leaves SCANNING only on a PROBE_RESP and has no
	 * beacon frame type at all, so this separates "the AP never answered our
	 * probe" from "it answered and the SME rejected it". */
	atomic_t		rx_mgmt_sub[16];
	/* Probe-responses whose SA is the BSSID we were asked to connect to.
	 * rx_mgmt_sub[5] counts probe-responses from EVERY AP in the cell, so it
	 * cannot answer "did the TARGET answer us?" -- which is the question when
	 * a connect stalls in scan amid neighbouring APs. */
	atomic_t		rx_proberesp_target;
	atomic_t		rx_auth_target;
	/*
	 * TX instrumentation. Deliberately NOT an 802.11-subtype histogram: the
	 * SME hands the HAL its own short internal frame, so decoding byte 0 as a
	 * Frame Control field yields a plausible but meaningless subtype. Count
	 * frames and record the length instead -- a valid 802.11 management frame
	 * is >= 24 B of header alone, so a short MPDU here means we are radiating
	 * something no AP can parse.
	 */
	atomic_t		tx_calls;	/* every frame handed to the radio */
	atomic_t		tx_last_len;	/* length of the last MPDU radiated */
	atomic_t		tx_bulk_sub;	/* data-EP usb_submit_urb returned 0 */
	atomic_t		tx_bulk_sub_fail; /* data-EP submit or alloc failed */
	atomic_t		tx_bulk_done;	/* data-EP completion status 0 */
	atomic_t		tx_bulk_err;	/* data-EP completion status != 0 */
	atomic_t		tx_bulk_last_status;
	atomic_t		tx_inflight;	/* currently in-flight async TX URBs */
	atomic_t		tx_q_stops;	/* netif_stop_queue() backpressure events */

	/*
	 * HW CCMP data plane. Once the 4-way completes, the pairwise TK is
	 * programmed into the MT7601U per-WCID key table + the GTK into the
	 * shared-key table, so the chip HW-encrypts TX and HW-decrypts RX. The
	 * in-driver SME runs the 4-way itself (no wpa_supplicant add_key), so
	 * these are programmed at connect completion from dev->sme.
	 */
	bool			hw_key_installed;
	/* What the key tables hold now. The core replaces its keys on a rekey and makes no
	 * HAL call, so rf_2a4m1_sta_after_rx() compares these after every frame it delivers. */
	u8			hw_tk[RF_2A4M1_SME_TK256_LEN];
	u8			hw_gtk[RF_2A4M1_SME_GTK256_LEN];
	u8			hw_gtk_keyid;
	u8			sta_group_cipher;
	atomic64_t		sw_tx_pn;
	/* The SME is handling an EAPOL frame that came in encrypted (a rekey), so its answer
	 * goes out encrypted too. Written under sme_lock. */
	bool			eapol_prot;
	/*
	 * dev->sme is one state machine driven from the RX worker, the connect worker and the
	 * cfg80211 ops. sme_lock serialises them. It is a sleeping lock: never take it in the
	 * TX path or a URB completion, and never wait for rx_work or connect_work under it.
	 */
	struct mutex		sme_lock;
	bool			sta_linked;	/* cfg80211 was told we are connected */
	unsigned int		link_lost_seq;	/* sme.link_lost_seq when sta_linked was set */
	bool			sta_protected;	/* this connect negotiates pairwise keys */
	u8			hw_wcid;	/* pairwise HW key slot (WCID) */
	u8			hw_peer[RF_2A4M1_ETH_ALEN];	/* AP BSSID (RA) */
	u16			data_seq;	/* 802.11 seqno for data TX */
	atomic_t		tx_data_ccmp;	/* data frames HW-encrypted + TX'd */
	atomic_t		rx_data_protected;	/* Protected data frames RX'd */
	atomic_t		rx_data_decrypt_ok;	/* HW-decrypted OK (DECRYPT set) */
	atomic_t		rx_mic_err;		/* RXWI ICV/MIC decrypt errors */

	/*
	 * TX-status (MT_TX_STAT_FIFO) measurement.  A glue-side delayed work
	 * drains the MAC report FIFO in process context (the reg read sleeps) and
	 * buckets each report by the TXWI pktid we stamped, so ACK success can be
	 * split per frame class: cleartext connect frames (pktid 1) vs HW-encrypted
	 * data frames to the AP (pktid 2) vs a bogus-BSSID control (pktid 3).  The
	 * decisive datum is txs_success[RF_2A4M1_PID_ENCRYPTED].  Indexed by pktid
	 * (0..15); see src/usb.c.
	 */
	struct delayed_work	stat_work;
	unsigned int		stat_tick;	/* stat_worker invocations, for the 1 Hz RX ladder */
	bool			stat_polling;
	unsigned long		rx_resub_mask;	/* bitmask of dev->rx[] slots awaiting resubmit retry */
	atomic_t		txs_reports;		/* total valid reports drained */
	atomic_t		txs_valid[16];		/* valid reports, by pktid */
	atomic_t		txs_success[16];	/* ACK'd (SUCCESS), by pktid */
	atomic_t		txs_ackreq[16];		/* ACK requested, by pktid */
	atomic_t		txs_logged;		/* bounds the per-report log */
	/* How many reports we paid the extra MT_TX_STAT_FIFO_EXT read for. This is what
	 * makes `mac_hist=[0 0 ...]` mean "the chip reported no retry" instead of "we never
	 * looked" — the two must never read the same (txstat_ext=0 leaves it at 0). */
	atomic_t		txs_ext_read;
	atomic_t		bogus_probe_done;	/* one-shot bogus-BSSID probe */
	atomic_t		rx_dhcp_reply;		/* inbound DHCP OFFER/ACK frames */

	/*
	 * Link statistics for cfg80211 .get_station (`iw dev <if> station dump`).
	 * The peer of a managed-STA link is the AP, so every frame whose
	 * transmitter address (addr2) is the connected BSSID carries a fresh
	 * signal reading in its RXWI -- stash it here for get_station to report.
	 * The RXWI rate (RX) + the MAC TX-status FIFO rate (TX) give the real
	 * negotiated bitrates.  Written by the RX worker + the TX-status drain
	 * (both process context, and either can run on a different CPU than the
	 * get_station caller), read under link_lock.
	 */
	spinlock_t		link_lock;
	bool			peer_rssi_valid;	/* seen >=1 frame from the AP */
	s8			peer_rssi;		/* last RXWI RSSI from the AP, dBm */
	bool			peer_rxrate_valid;	/* captured a DATA-frame RX rate */
	u16			peer_rx_mcs;		/* raw RXWI MCS field */
	u8			peer_rx_phy_mode;	/* HAL_PHY_CCK / OFDM / HT */
	u16			peer_rx_bw_mhz;		/* 20 or 40 */
	bool			peer_rx_sgi;		/* short guard interval */
	bool			peer_txrate_valid;	/* drained a data TX-status report */
	struct rf_2a4m1_ht_rc	tx_rc;			/* adaptive HT MCS0-7 TX rate ctrl (link_lock) */
	u16			peer_tx_rate_word;	/* last MT_RATE word, data class */
	unsigned long		connected_jiffies;	/* set when the 4-way completes */

	/* PMKSA cache for cfg80211 .set_pmksa / .del_pmksa / .flush_pmksa. */
	struct mutex		pmksa_lock;
	struct rf_2a4m1_pmksa_cache pmksa;
};

/*
 * Device lookup from a wiphy / net_device.
 *
 * Both objects are allocated with priv_size = sizeof(struct rf_2a4m1_dev *), so
 * their priv slot holds a POINTER to the separately-allocated device rather than
 * the device itself (see rf_2a4m1_wiphy_alloc() + rf_2a4m1_cfg80211_register()).
 *
 * ALWAYS use these accessors and never open-code the conversion: wiphy_priv() and
 * netdev_priv() return void *, so omitting the extra dereference is type-legal C
 * that silently yields a pointer to the priv slot itself -- every subsequent
 * dev->... then reads past the allocation. No compiler or static checker can
 * catch that; keeping the indirection in these four helpers is what prevents it.
 */
static inline struct rf_2a4m1_dev *rf_2a4m1_from_wiphy(struct wiphy *wiphy)
{
	return *(struct rf_2a4m1_dev **)wiphy_priv(wiphy);
}

static inline struct rf_2a4m1_dev *rf_2a4m1_from_ndev(struct net_device *ndev)
{
	return *(struct rf_2a4m1_dev **)netdev_priv(ndev);
}

/* Secondary virtual interface netdev private data; dev stays at offset 0 so
 * rf_2a4m1_from_ndev() works uniformly on primary and auxiliary netdevs. */
struct rf_2a4m1_aux_priv {
	struct rf_2a4m1_dev	*dev;
	struct wireless_dev	wdev;
};

static inline struct rf_2a4m1_aux_priv *rf_2a4m1_aux_from_ndev(struct net_device *ndev)
{
	return netdev_priv(ndev);
}

static inline void rf_2a4m1_set_wiphy_dev(struct wiphy *wiphy,
					  struct rf_2a4m1_dev *dev)
{
	*(struct rf_2a4m1_dev **)wiphy_priv(wiphy) = dev;
}

static inline void rf_2a4m1_set_ndev_dev(struct net_device *ndev,
					 struct rf_2a4m1_dev *dev)
{
	*(struct rf_2a4m1_dev **)netdev_priv(ndev) = dev;
}

static inline bool rf_2a4m1_iftype_is_sta(enum nl80211_iftype type)
{
	return type == NL80211_IFTYPE_STATION ||
	       type == NL80211_IFTYPE_P2P_CLIENT;
}

static inline bool rf_2a4m1_iftype_is_ap(enum nl80211_iftype type)
{
	return type == NL80211_IFTYPE_AP ||
	       type == NL80211_IFTYPE_P2P_GO;
}

/* --- src/usb.c (kernel USB HAL) --- */
int rf_2a4m1_usb_probe_setup(struct rf_2a4m1_dev *dev);
int rf_2a4m1_usb_set_hw_mac(struct rf_2a4m1_dev *dev, const u8 *mac);
int rf_2a4m1_usb_load_firmware(struct rf_2a4m1_dev *dev,
			       const u8 *fw, size_t fw_len);
void rf_2a4m1_usb_hal_init(struct rf_2a4m1_dev *dev);
int rf_2a4m1_usb_rx_start(struct rf_2a4m1_dev *dev);
void rf_2a4m1_usb_stop_hardware(struct rf_2a4m1_dev *dev);
void rf_2a4m1_usb_rx_stop(struct rf_2a4m1_dev *dev);
/*
 * Idempotent RX bring-up: enable MAC RX + arm the bulk-IN ring iff not already
 * running.  A scan needs RX live before any connect has started it; a later
 * connect-time start then no-ops the ring (the SME rx_cb is still registered by
 * the core's hal_start, so connect's RX delivery stays wired).
 */
int rf_2a4m1_usb_rx_ensure(struct rf_2a4m1_dev *dev);
void rf_2a4m1_napi_start(struct rf_2a4m1_dev *dev);
void rf_2a4m1_napi_stop(struct rf_2a4m1_dev *dev);
void rf_2a4m1_ba_hold_flush(struct rf_2a4m1_dev *dev);
void rf_2a4m1_usb_quiesce(struct rf_2a4m1_dev *dev);
void rf_2a4m1_usb_suspend_quiesce(struct rf_2a4m1_dev *dev);
void rf_2a4m1_usb_proc_exit(void);
extern bool rf_2a4m1_rx_gro;
extern bool rf_2a4m1_rx_ba_reorder;
extern bool rf_2a4m1_tx_rate_adapt;

/*
 * The FCE CPU-port ring state, printed read-only: `rxfce ring: why=… tx0=… tx1=… cmd=… frame=…
 * pdma_conf=… len_clamp_0810=… reg_080c=…`. Called from the healthy RX-enable path, when a station reaches
 * CONNECTED, and on the connect stall -- the caller names which, because the IT-278 C arm is adjudicated on
 * whether the FRAME block still holds what the chip has at reset, and on the TX1 ring's hardware-index
 * PROGRESSION, neither of which a single snapshot can show. Defined in usb.c next to the register defines it
 * reads.
 */
void rf_2a4m1_print_rxfce(struct rf_2a4m1_dev *dev, const char *why);
/* BBP/RF/MAC snapshot. park retunes to chan first. arm_rx sets ENABLE_RX
 * only when it was clear, then clear-on-reads the MIB and dwells 200 ms. */
void rf_2a4m1_front_snapshot(struct rf_2a4m1_dev *dev, const char *when,
			     int chan, bool park, bool arm_rx);
/* Full MAC 0x0000-0x17fc (skipping clear-on-read 0x1700-0x171c), BBP 0-255,
 * RF banks 0/4/5 r0-r63. Body is /proc/rf2a4m1-regdump; dmesg gets the
 * begin/end markers only, because the ksmoke log ring is 128 KiB. */
void rf_2a4m1_regdump(struct rf_2a4m1_dev *dev);

/* Program the MT7601U HW crypto key table (pairwise TK + GTK + BSSID) from the
 * completed 4-way's derived keys in dev->sme, so the chip does CCMP TX/RX. */
int rf_2a4m1_usb_install_hw_keys(struct rf_2a4m1_dev *dev);
void rf_2a4m1_usb_install_hw_gtk(struct rf_2a4m1_dev *dev);
/* Wait until the frames queued so far have left the chip. The netdev queue must be stopped. */
void rf_2a4m1_usb_tx_settle(struct rf_2a4m1_dev *dev);
/* cfg80211.c: link loss and rekey, checked after each frame the SME consumed */
void rf_2a4m1_sta_after_rx(struct rf_2a4m1_dev *dev);
/* Encapsulate an 802.3 frame as an HW-CCMP-encrypted 802.11 data frame + DMA it
 * out (ndo_start_xmit data path). Atomic-context safe. */
int rf_2a4m1_usb_hw_data_tx(struct rf_2a4m1_dev *dev, const u8 *eth,
			    unsigned int eth_len);
/* Monitor injection: raw 802.11 (radiotap stripped when present) on the mgmt
 * endpoint. tx_packets moves in the URB completion, not here. */
int rf_2a4m1_usb_monitor_tx(struct rf_2a4m1_dev *dev, const u8 *data,
			    unsigned int len);
int rf_2a4m1_do_set_channel(struct rf_2a4m1_dev *dev, int channel);
int rf_2a4m1_do_set_channel_bw(struct rf_2a4m1_dev *dev, int channel,
			       u8 bw_mhz, bool ext_below);
extern char *rf_2a4m1_country;
int rf_2a4m1_ap_start(struct rf_2a4m1_dev *dev, struct net_device *ndev,
		      struct cfg80211_ap_settings *settings);
int rf_2a4m1_ap_change_beacon(struct rf_2a4m1_dev *dev,
			      struct cfg80211_beacon_data *beacon);
int rf_2a4m1_ap_stop(struct rf_2a4m1_dev *dev);
/* Drop the station power-save proc before the device is freed. */
void rf_2a4m1_ap_ps_unbind(void);
/* The station's group-key counters (/proc/rf2a4m1-stabip) name a device to read; bind it when
 * this dongle is actually asked to be a station, and drop it before the device is freed. */
void rf_2a4m1_stabip_bind(struct rf_2a4m1_dev *dev);
void rf_2a4m1_stabip_unbind(void);

/* The station's group-key event row (connect: sta bip:), edge-triggered on the core's own counters.
 * Called from the RX path as well as the connect worker: a forged group Deauth refused an hour into
 * a session is the event worth reading, and the worker is long gone by then. Counters only. */
void rf_2a4m1_sta_bip_note(struct rf_2a4m1_dev *dev);
int rf_2a4m1_ap_add_sta(struct rf_2a4m1_dev *dev, const u8 *mac);
void rf_2a4m1_ap_sta_mfp(struct rf_2a4m1_dev *dev, const u8 *mac, bool mfp);
void rf_2a4m1_ap_sta_auth(struct rf_2a4m1_dev *dev, const u8 *mac, bool authorized);
bool rf_2a4m1_mesh_is_peer(struct rf_2a4m1_dev *dev, const u8 *mac);
/* Record the AID hostapd assigned this station (cfg80211 sta_add's params->aid).
 * It is the ONLY thing that ties our slot to the bit the TIM must set, and it is
 * not derivable from anything the driver already knew. */
int rf_2a4m1_ap_sta_aid(struct rf_2a4m1_dev *dev, const u8 *mac, u16 aid);
void rf_2a4m1_ap_sta_airtime_weight(struct rf_2a4m1_dev *dev, const u8 *mac,
				    u16 weight);
void rf_2a4m1_ap_sta_caps(struct rf_2a4m1_dev *dev, const u8 *mac,
			  bool set_wme, bool wme,
			  const struct ieee80211_ht_cap *ht_capa);
void rf_2a4m1_usb_apply_rts_threshold(struct rf_2a4m1_dev *dev, u32 rts);
void rf_2a4m1_sta_tx_null_pm(struct rf_2a4m1_dev *dev, bool ps);
/* Rewrite the HW beacon slot with today's buffered-traffic bitmap. Cheap and
 * deliberate: called on a hold/release EDGE, not per frame. */
void rf_2a4m1_ap_beacon_tim_update(struct rf_2a4m1_dev *dev);
int rf_2a4m1_ap_del_sta(struct rf_2a4m1_dev *dev, const u8 *mac);
/* Record that this transmitter is still present. Unknown addresses are ignored. */
void rf_2a4m1_ap_note_rx(struct rf_2a4m1_dev *dev, const u8 *sa);
/* True when addr is an associated station. */
bool rf_2a4m1_ap_sta_known(struct rf_2a4m1_dev *dev, const u8 *sa);
/* hostapd 2.10 follows NEW_KEY for an IGTK with NL80211_KEY_DEFAULT_MGMT. */
int rf_2a4m1_ap_set_default_mgmt_key(struct rf_2a4m1_dev *dev, u8 key_index);
/* Clear, then record, the hw slot and register a key op wrote. */
void rf_2a4m1_ap_keyop_reset(struct rf_2a4m1_dev *dev);
void rf_2a4m1_ap_keyop_wrote(struct rf_2a4m1_dev *dev, int slot, u32 reg);
/* One line: op, key index, slot, register, group WCID TX key id after it. */
void rf_2a4m1_ap_keyop_log(struct rf_2a4m1_dev *dev, const char *op, u8 key_idx);
/* 0: send buf unchanged (*out stays NULL). 1: send *out (caller kfree's).
 * Negative: do not transmit. */
int rf_2a4m1_ap_pmf_tx_prepare(struct rf_2a4m1_dev *dev, const u8 *buf,
			       size_t len, u8 **out, size_t *out_len);
/* 0: deliver frame as given. 1: deliver *out (caller kfree's). -1: drop. */
int rf_2a4m1_ap_pmf_rx_open(struct rf_2a4m1_dev *dev, const u8 *frame, u16 len,
			    u8 **out, u16 *out_len);
void rf_2a4m1_roc_work(struct work_struct *w);
void rf_2a4m1_pno_work(struct work_struct *w);
static inline bool rf_2a4m1_sweeping(struct rf_2a4m1_dev *dev)
{
	return READ_ONCE(dev->scan_req) || READ_ONCE(dev->scan_sched);
}
void rf_2a4m1_usb_apply_tx_power_locked(struct rf_2a4m1_dev *dev);
void rf_2a4m1_wow_wakeup_fire(struct rf_2a4m1_dev *dev,
			      const struct rf_2a4m1_fw_wow_wakeup *wu);
void rf_2a4m1_ibss_bcn_work(struct work_struct *w);
void rf_2a4m1_mesh_bcn_work(struct work_struct *w);
void rf_2a4m1_mesh_rx_action(struct rf_2a4m1_dev *dev, const u8 *frame,
			     size_t len);
int rf_2a4m1_usb_mesh_data_tx(struct rf_2a4m1_dev *dev, const u8 *eth,
			      unsigned int eth_len);
void rf_2a4m1_usb_set_bssid(struct rf_2a4m1_dev *dev, const u8 *bssid);
int rf_2a4m1_usb_ibss_data_tx(struct rf_2a4m1_dev *dev, const u8 *eth,
			      unsigned int eth_len);
void rf_2a4m1_sta_rx_mgmt(struct rf_2a4m1_dev *dev, const u8 *frame, u16 len,
			  int rssi_dbm);
u64 rf_2a4m1_sme_tx_pn_cb(void *ctx);
void rf_2a4m1_sme_action_rx_cb(void *ctx, const u8 *hdr, const u8 *body,
			       size_t len);
/* AP management TX through op_tx. no_ack is multicast or dont_wait_for_ack. */
int rf_2a4m1_ap_mgmt_submit(struct rf_2a4m1_dev *dev, const u8 *buf,
			    size_t len, bool no_ack);
/* AP 802.3 -> fromDS 802.11. EAPOL stays cleartext; pairwise/GTK use CCMP.
 * status_pktid nonzero stamps that TXWI pktid so the FIFO can complete the
 * matching socket TX-status skb. 0 keeps the class pktid. */
int rf_2a4m1_ap_data_tx(struct rf_2a4m1_dev *dev, const u8 *eth,
			unsigned int eth_len, u8 status_pktid);
/* FromDS QoS-null to an associated STA, ACK requested, via op_tx. */
int rf_2a4m1_ap_qos_null_tx(struct rf_2a4m1_dev *dev, const u8 *peer);
/* FIFO saw the QoS-null. Reports cfg80211_probe_status once. */
void rf_2a4m1_ap_probe_done(struct rf_2a4m1_dev *dev, bool acked);
/* Hold a cloned skb until its pktid's TX-status report arrives. */
void rf_2a4m1_wifi_ack_queue(struct rf_2a4m1_dev *dev, struct sk_buff *skb);
void rf_2a4m1_wifi_ack_flush(struct rf_2a4m1_dev *dev);
/* TXWI pktid values the FIFO drain turns into socket or probe status.
 * 1..5 stay the class ids in the USB HAL. */
#define RF_2A4M1_PID_WIFIACK	6
#define RF_2A4M1_PID_PROBE	7
/* Rewrite MT_RX_FILTR_CFG to the AP value while ap_up. */
void rf_2a4m1_ap_open_rx_filter(struct rf_2a4m1_dev *dev, u32 stypes);
void rf_2a4m1_tx_status_poll(struct rf_2a4m1_dev *dev);
/* Deliver one AP management frame to hostapd. Process context. */
void rf_2a4m1_ap_rx_mgmt(struct rf_2a4m1_dev *dev, const u8 *frame, u16 len,
			 int sig_dbm);
/* cookie 0 completes the oldest FIFO-waiting frame. */
void rf_2a4m1_ap_mgmt_tx_done(struct rf_2a4m1_dev *dev, u64 cookie, bool ack);
bool rf_2a4m1_ap_mgmt_pending(struct rf_2a4m1_dev *dev, u64 cookie);
int rf_2a4m1_ap_mgmt_track(struct rf_2a4m1_dev *dev, const u8 *buf, u16 len,
			   bool expect_fifo, u64 cookie);
void rf_2a4m1_ap_mgmt_tx_flush(struct rf_2a4m1_dev *dev);
bool rf_2a4m1_ap_mgmt_tx_age(struct rf_2a4m1_dev *dev);

/* TX-status (MT_TX_STAT_FIFO) measurement: init the drain work at register
 * time, start/stop the periodic drain around the data-plane window, emit the
 * per-class ACK-success summary, and send the bogus-BSSID falsifiable control. */
void rf_2a4m1_usb_stat_init(struct rf_2a4m1_dev *dev);
void rf_2a4m1_usb_stat_start(struct rf_2a4m1_dev *dev);
void rf_2a4m1_usb_stat_stop(struct rf_2a4m1_dev *dev);
void rf_2a4m1_usb_stat_report(struct rf_2a4m1_dev *dev);
void rf_2a4m1_usb_bogus_bssid_probe(struct rf_2a4m1_dev *dev);

/* MAC/BBP/RF chip bring-up (the register init sequence run once after the MCU
 * firmware boots; reads the EEPROM MAC into dev->macaddr + dev->ee). */
int rf_2a4m1_chip_init(struct rf_2a4m1_dev *dev, int channel);

/* IT-266 arm proof, part 1. Reads the region-A bank from probe, BEFORE the image is handed to the
 * MCU. Needed because rf_2a4m1_chip_init() runs after rf_2a4m1_usb_load_firmware() (main.c:145 then
 * :152), and the MCU's own FCE bring-up -- where the region-A writes live -- executes the moment the
 * image starts. A pair of reads that both sit downstream of the writes cannot show movement for ANY
 * arm; see rf_2a4m1_fce4_pre_fwload() in src/usb.c and src/usb.c's instrument comment. */
void rf_2a4m1_fce4_pre_fwload(struct rf_2a4m1_dev *dev);

/* IT-267: the same early read for the five words of region B union C (0x0238 0x0504 0x050c 0x1328
 * 0x13b0). Called from probe immediately before rf_2a4m1_usb_load_firmware(), because a sample taken
 * after the MCU has run says nothing about who wrote the value (IT-266). */
void rf_2a4m1_fce5_pre_fwload(struct rf_2a4m1_dev *dev);

/* Debugfs one-shot. The file exists only while debugfs is mounted.
 * A write of one command id (0..31) issues that MCU command with a
 * 1000 ms deadline. Nothing here runs at probe. */
int rf_2a4m1_debugfs_add(struct rf_2a4m1_dev *dev);
void rf_2a4m1_debugfs_remove(struct rf_2a4m1_dev *dev);

/* register access (over usb_control_msg) - exposed for the fw-load path. */
/* ---- EP0-silence window control (§14.8 H1/H3/H4) ----
 * Margin added to the commanded wake delay before a still-silent device is
 * declared a WAKE FAILURE. Additive rather than proportional on purpose: a
 * percentage margin on a long sleep would push the failure verdict out as far as
 * the sleep itself, which is precisely when you most want it prompt. */
#define RF_2A4M1_PS_WAKE_MARGIN_MS	250u

void rf_2a4m1_ps_window_open(struct rf_2a4m1_dev *dev, u32 wake_delay_ms);
void rf_2a4m1_ps_window_close(struct rf_2a4m1_dev *dev);
bool rf_2a4m1_ps_wake_failed(struct rf_2a4m1_dev *dev);

u32 rf_2a4m1_reg_read(struct rf_2a4m1_dev *dev, u16 offset);
int rf_2a4m1_reg_write(struct rf_2a4m1_dev *dev, u16 offset, u32 val);

/* IT-294: one home for this register, because two TUs need it -- usb.c writes it (the pwr_pin_cfg
 * arm at the end of the MAC init sequence) and main.c reads it back unconditionally at bind.
 * usb.c keeps its own local MT_* block for everything else; this is the only register shared by
 * both sides of that split. Value and provenance are in the param's comment in usb.c. */
#define MT_PWR_PIN_CFG			0x1204	/* MT7601U PWR_PIN_CFG, WLAN page (blob 0x411204) */
void rf_2a4m1_apply_rx_filter(struct rf_2a4m1_dev *dev, bool monitor);

/* --- src/cfg80211.c --- */
int rf_2a4m1_cfg80211_register(struct rf_2a4m1_dev *dev);
void rf_2a4m1_cfg80211_unregister(struct rf_2a4m1_dev *dev);
void rf_2a4m1_cfg80211_suspend_quiesce(struct rf_2a4m1_dev *dev);
void rf_2a4m1_cfg80211_resume_works(struct rf_2a4m1_dev *dev);
struct wiphy *rf_2a4m1_wiphy_alloc(struct device *dev);
/*
 * Scan-mode RX harvest: while a scan dwells on a channel, publish a received
 * beacon / probe-response to cfg80211's BSS table.  Called from the USB HAL's
 * RX worker (process context); a no-op when no scan is active.
 */
void rf_2a4m1_scan_rx_bss(struct rf_2a4m1_dev *dev, const u8 *frame, u16 len,
			  s8 rssi);
void rf_2a4m1_mesh_preq_work(struct work_struct *work);
void rf_2a4m1_tdls_clear_all(struct rf_2a4m1_dev *dev);
void rf_2a4m1_tx_amsdu_flush(struct rf_2a4m1_dev *dev, bool drop);
int rf_2a4m1_usb_send_wow_config(struct rf_2a4m1_dev *dev, const u8 *buf, u32 len);

#endif /* RF_2A4M1_H */
