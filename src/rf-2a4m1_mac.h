/* SPDX-License-Identifier: GPL-2.0-only */
/* rf-2a4m1 — set_mac decision and cache update, pure freestanding for host-sim.
 *
 * PB2: the real ndo_set_mac_address op (cfg80211.c) wraps this core with kernel
 * netif_running()/eth_hw_addr_set(); test_rf2a4m1_mac runs the same core with a
 * mock reprogram callback so any dropped running check, invalid-address check,
 * missing reprogram, or missing rollback fails host-sim immediately.
 */
#ifndef RF_2A4M1_MAC_H
#define RF_2A4M1_MAC_H

#ifdef __KERNEL__
#include <linux/types.h>
#include <linux/errno.h>
#include <linux/string.h>
#else
#include <stdint.h>
#include <errno.h>
#include <string.h>
#endif

struct rf_2a4m1_mac_cb {
	int (*reprogram)(void *ctx, const uint8_t *mac);
	void *ctx;
};

static inline int rf_2a4m1_set_mac_core(uint8_t *cache, const uint8_t *nm,
					int running,
					const struct rf_2a4m1_mac_cb *cb)
{
	uint8_t old[6];
	int rc;

	if (!cache || !nm || !cb || !cb->reprogram)
		return -EINVAL;
	/* invalid: multicast (bit0 of byte0) or all-zero */
	if ((nm[0] & 0x01u) ||
	    !(nm[0] | nm[1] | nm[2] | nm[3] | nm[4] | nm[5]))
		return -EADDRNOTAVAIL;
	if (running)
		return -EBUSY;

	memcpy(old, cache, 6);
	memcpy(cache, nm, 6);
	rc = cb->reprogram(cb->ctx, cache);
	if (rc) {
		memcpy(cache, old, 6);	/* roll back; caller leaves netdev untouched */
		return rc;
	}
	return 0;
}

#endif /* RF_2A4M1_MAC_H */
