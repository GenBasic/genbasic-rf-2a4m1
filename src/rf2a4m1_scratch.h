/* SPDX-License-Identifier: GPL-2.0-only */
/* RF-2A4M1 COM_REG3 firmware identity & boot-counter layout. */
#ifndef RF_2A4M1_SCRATCH_H
#define RF_2A4M1_SCRATCH_H

/*
 * THREE CONSUMERS, ONE HEADER -- and the third is why this is not a plain <stdint.h>.
 *
 * This is the COM_REG3 host/firmware ABI, and it is compiled by:
 *   1. the on-chip firmware      (nds32, -ffreestanding -- GCC's own stdint.h)
 *   2. the host unit tests       (hosted -- libc stdint.h)
 *   3. the KERNEL DRIVER         (rf-2a4m1.ko, which refuses firmware that is not ours)
 *
 * Kernel code has no libc, so <stdint.h> is a hard build failure there -- caught by actually
 * compiling the module rather than by reading it. The ABI is the reason all three must share this
 * file: a host/firmware contract with two definitions is a contract with two answers the first
 * time one is edited, so the fix is to make the header portable, never to vendor a copy into the
 * driver.
 */
#ifdef __KERNEL__
/* linux/types.h provides uint8_t/uint32_t for kernel code, so the field accessors below need no
 * per-context spelling -- the ABI stays written once, in one type vocabulary. */
#include <linux/types.h>
#else
#include <stdint.h>
#endif

/* ---- field positions ---- */
#define RF2A4M1_COM_REG3_MAGIC_SHIFT	24
#define RF2A4M1_COM_REG3_MAGIC_MASK	0xFFu
#define RF2A4M1_COM_REG3_MAGIC		0x47u	/* 'G' — the 8-bit identity */

#define RF2A4M1_COM_REG3_BOOT_SHIFT	20
#define RF2A4M1_COM_REG3_BOOT_MASK	0x0Fu

#define RF2A4M1_COM_REG3_STATE_SHIFT	16
#define RF2A4M1_COM_REG3_STATE_MASK	0x0Fu

/* The firmware-owned low half — read, preserved, NEVER written (see header). */
#define RF2A4M1_COM_REG3_LOW_MASK	0x0000FFFFu

/* What COM_REG3 reads on STOCK firmware: the fw-owned low half, high half zero.
 * The T0 check must reject exactly this value. */
#define RF2A4M1_COM_REG3_STOCK		0x00000A02u

/*
 * Coarse phase codes. The value of these is that they say WHERE the firmware
 * stopped, which is most of the debugging value when it stops: a host that
 * reads STATE=RUNTIME_INIT and never sees it advance knows the image booted and
 * died during bring-up, not that it failed to load.
 *
 * 0 is deliberately left meaning "nothing stamped" so that a stock/blank high
 * half is never mistaken for a real phase.
 */
enum rf2a4m1_fw_state {
	RF2A4M1_STATE_NONE		= 0,	/* no firmware of ours has stamped */
	RF2A4M1_STATE_RESET		= 1,	/* in the reset runtime, pre-init */
	RF2A4M1_STATE_RUNTIME_INIT	= 2,	/* intc / selftest / bring-up */
	RF2A4M1_STATE_READY		= 3,	/* run loop entered, serving */
	RF2A4M1_STATE_FAULT		= 4,	/* deliberate stop; see wdt path */
};

/* ---- unpack ---- */
static inline uint8_t rf2a4m1_com_reg3_magic(uint32_t v)
{
	return (uint8_t)((v >> RF2A4M1_COM_REG3_MAGIC_SHIFT) &
			 RF2A4M1_COM_REG3_MAGIC_MASK);
}

static inline uint8_t rf2a4m1_com_reg3_boot(uint32_t v)
{
	return (uint8_t)((v >> RF2A4M1_COM_REG3_BOOT_SHIFT) &
			 RF2A4M1_COM_REG3_BOOT_MASK);
}

static inline uint8_t rf2a4m1_com_reg3_state(uint32_t v)
{
	return (uint8_t)((v >> RF2A4M1_COM_REG3_STATE_SHIFT) &
			 RF2A4M1_COM_REG3_STATE_MASK);
}

/* The T0 discrimination test itself: is this our firmware? */
static inline int rf2a4m1_com_reg3_is_ours(uint32_t v)
{
	return rf2a4m1_com_reg3_magic(v) == RF2A4M1_COM_REG3_MAGIC;
}

/* ---- pack ----
 *
 * Build the value to store, given what COM_REG3 currently READS. `old`'s low
 * half is carried through untouched; everything above bit 15 is replaced. The
 * caller must have actually read `old` from the register — passing a
 * constructed `old` would defeat the preservation this exists for.
 */
static inline uint32_t rf2a4m1_com_reg3_pack(uint32_t old, uint8_t boot,
					     uint8_t state)
{
	return (old & RF2A4M1_COM_REG3_LOW_MASK) |
	       ((uint32_t)RF2A4M1_COM_REG3_MAGIC << RF2A4M1_COM_REG3_MAGIC_SHIFT) |
	       ((uint32_t)(boot & RF2A4M1_COM_REG3_BOOT_MASK) <<
			RF2A4M1_COM_REG3_BOOT_SHIFT) |
	       ((uint32_t)(state & RF2A4M1_COM_REG3_STATE_MASK) <<
			RF2A4M1_COM_REG3_STATE_SHIFT);
}

/*
 * The next boot-counter value, derived from what the register currently holds.
 *
 * Wraps 15 -> 0 by construction (4 bits). Wrapping is fine and intended: the
 * host cares that the counter MOVED, not what it reads, so a wrap is only
 * ambiguous if the host missed 16 consecutive restarts.
 */
static inline uint8_t rf2a4m1_com_reg3_boot_next(uint32_t old)
{
	return (uint8_t)((rf2a4m1_com_reg3_boot(old) + 1u) &
			 RF2A4M1_COM_REG3_BOOT_MASK);
}

/* ---- the controlled-reset entry point ----
 *
 * Declared here, beside the STATE codes it sets, so a command handler needs
 * exactly one include to reach both. Implemented in the per-target platform
 * shim (src/platform/platform_fw_nds32.c); see the commentary there for the
 * watchdog design and for the open question about whether the reset that
 * follows is survivable at all.
 */
void plat_fw_request_reset(void);

/* Stamp a new STATE code into COM_REG3, preserving MAGIC, BOOT, and the
 * firmware-owned low half. Implemented in the per-target platform shim. */
void plat_fw_state_set(uint8_t state);

#endif /* RF_2A4M1_SCRATCH_H */
