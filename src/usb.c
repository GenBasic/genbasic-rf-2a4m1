// SPDX-License-Identifier: GPL-2.0-only
/*
 * RF-2A4M1 - kernel USB HAL.
 *
 * Realizes the core's HAL vtable (struct rf_2a4m1_hal_ops) over
 * usbcore: the MT7601U vendor control-transfer register plane, the FCE bulk
 * DMA firmware upload, and the bulk TX/RX data path.  The byte-exact TXWI /
 * RXWI descriptor build+parse and the USB DMA framing are the core's
 * pure functions (rf_2a4m1_mt7601u_build_txwi / _usb_tx_wrap / _usb_rx_unwrap /
 * _parse_rxwi); this file supplies only the real kernel transport under them.
 *
 * The MT7601U register offsets, vendor requests, and firmware-container layout
 * are the public MediaTek MT7601U hardware map (as documented by the mainline
 * in-kernel mt7601u driver: usb.c / mcu.c / regs.h / dma.h).
 *
 * Copyright (C) GenBasic.
 */
#include <linux/module.h>
#include <linux/usb.h>
#include <crypto/algapi.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/ktime.h>
#include <linux/kernel.h>
#include <linux/build_bug.h>	/* BUILD_BUG_ON: the IT-319 sysdump alignment gate (usb.c, chip_init) */
#include <linux/string.h>
#include <linux/fs.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/vmalloc.h>
#include <linux/etherdevice.h>
#include <linux/netdevice.h>
#include <linux/ieee80211.h>
#include <linux/debugfs.h>
#include <linux/jiffies.h>
#include <linux/preempt.h>
#include <linux/uaccess.h>
#include <net/cfg80211.h>
#include <net/ieee80211_radiotap.h>

#include "rf-2a4m1.h"
#include "rf-2a4m1_fw_hdr.h"
/* SHARED SOURCE with the on-chip firmware: the COM_REG3 identity ABI (magic/boot/state) that
 * rf_2a4m1_chip_init() uses to refuse firmware that is not ours. Included rather than copied so
 * the two halves of the pair cannot drift. */
#include "rf2a4m1_scratch.h"
#include "mt7601u_initvals.h"
/*
 * ================== R4-ARMED: DOES THE LED DEADLINE KILL EP0? (§9 IT-180) ==================
 *
 * The LED deadline is serviced from the head of fw_cmd_poll(), which the run loop already calls
 * every pass. That placement was chosen for a measured safety reason -- the loop's other
 * per-pass consumers have been killers before (fw_cal_maint_tick was killer 3, §9 IT-103) -- but
 * "adds no new sibling" is an argument, not a measurement. R4 measures it.
 *
 * ⚠️ THE WHOLE RISK IS A PER-PASS LOOP CONSUMER, so the observable is EP0 LIVENESS OVER TIME,
 * not whether the LED command returns. A command that returns and then quietly stops the servicer
 * answering EP0 is exactly the failure this rung exists to catch, and it would look like success
 * at the moment of the command.
 *
 * ONE BUILD SERVES BOTH LEGS, switched by a module parameter, so the armed and control legs are
 * bit-identical images and differ only in whether the deadline was armed. A second build would
 * reintroduce the thing the control is meant to exclude.
 *
 *   r4_arm=0 (CONTROL) -- soak without arming. EP0 must survive. If it does not, the rig or the
 *                         firmware is sick independently and the armed leg proves nothing.
 *   r4_arm=1 (ARMED)   -- arm modes 17/18, then the same soak.
 *
 * PRE-COMMITTED VERDICT (§9 R4, unchanged from when it was written):
 *   EP0 survives the soak with 17/18 armed                       -> PASS
 *   EP0 lost with the deadline armed and NOT lost without it     -> the consumer is the cause,
 *                                                                   REVERT
 *   EP0 lost in BOTH legs                                        -> not attributable to the
 *                                                                   deadline; the control is sick
 */
/*
 * ============ D1 (§9 IT-205/206): PROGRAM THE PHY TABLES THROUGH THE MCU ============
 *
 * §9 IT-203 exonerated the PHY VALUES -- 329 entries across five tables, byte-identical to
 * mainline, ordered, self-tested differ. §9 IT-205 then diffed the replay SEQUENCE and found
 * that the largest difference is not order but TRANSPORT:
 *
 *   mainline   all five init tables -> MCU, as CMD_RANDOM_WRITE in-band commands
 *              (mt7601u_write_reg_pairs), address space carried in the address:
 *              MT_MCU_MEMMAP_BBP | reg  and  MT_MCU_MEMMAP_RF | bank << 16 | reg.
 *              The MCU performs the RF/BBP writes.
 *   ours       all five tables -> host-side indirect CSR bridge, one register at a time
 *              (MT_BBP_CSR_CFG / MT_RF_CSR_CFG), each a busy-poll plus an EP0 vendor request.
 *
 * Mainline has BOTH paths and chooses: its own bbp_wr/rf_wr are CSR-bridge writers identical
 * in mechanism to ours, used for SINGLE registers and never for a table. And this is not a
 * capability gap here -- rf_2a4m1_init_wcid_mem already drives rf_2a4m1_mcu_burst_write at
 * exactly the point the tables are written. Measured on the bus (§9 IT-203, matched capture):
 * stock issues 72 RANDOM_WRITE in-band commands during init; we issue 0.
 *
 * 🔴 THIS IS PREPARED, NOT PROPOSED, AND IT IS NOT A CLAIM. A built fix is not evidence. The
 * deferral fix that was ranked first and the cal-binding scan hypothesis both looked at least
 * this compelling and both were REFUTED on silicon. Default OFF.
 *
 * ============ RUN (§9 IT-207): HALF CONFIRMED, HALF FATAL. STAYS DEFAULT-OFF. ============
 *
 * 🎯 THE TRANSPORT IS THE MECHANISM FOR THE BBP TABLES, and the census measured it directly:
 *
 *     CSR_BRIDGE(default)     BBP checked=44 match= 2 mismatch=36 rderr=6 distinct_values= 4
 *     MCU_RANDOM_WRITE(D1)    BBP checked=44 match=37 mismatch= 0 rderr=7 distinct_values=35
 *
 * Our BBP writes through the host CSR bridge DO NOT LAND; the same values through the MCU
 * land completely. The read bridge was proven live twice before this was believed -- by this
 * census's own controls (bbp0 = 0x69, distinct_values > 1) and independently on a WORKING
 * stock dongle driven through the same bridge protocol, which read back 18 of 20 comparable
 * registers matching this very table.
 *
 * 🔴 AND D1 KILLS EP0, so the pre-committed REVERT row fires and this stays default-off.
 * `chip init failed (-71)` at t=4.856 s -- 0.13 s AFTER the BBP census succeeded, with ZERO
 * RF census lines emitted, which places the death inside phy_init's RF table writes rather
 * than the BBP ones. EP0 survival outranks any scan result in the same run; that was written
 * down before the run and it is what the run produced.
 *
 * ⚠️ SO THIS IS NOT "D1 IS THE FIX". Two halves, and they must not be merged: the BBP leg is
 * confirmed and survivable, the RF leg is fatal as implemented. The scan result from that run
 * (`SCAN_BSS_COUNT=0`) asserts NOTHING about transport -- chip init had already failed, so the
 * device was not in a state where scan could test anything.
 *
 * ⚪ NOT established: whether landing the BBP writes correctly changes the deafness (the run
 * never reached a healthy scan), which part of the RF-via-MCU path kills EP0, and the status
 * of the RF WRITE path at all -- the RF census legs VOIDed (distinct_values = 1 on channel and
 * vga; their "matches" are zero-vs-zero coincidences, exactly what the VOID row was for).
 *
 * ⚠️ RUN ORDER IS PART OF THE DESIGN, not a preference: the §9 IT-204 readback census runs
 * FIRST when the rig returns. Running D1 first would confound it -- it would change the very
 * write path the census exists to test, and a census taken through the new transport could
 * not distinguish "the bridge was fine all along" from "the MCU path fixed it".
 *
 * ⚠️ A RUNTIME PARAM RATHER THAN A -D PROBE, DELIBERATELY. §6: "a C-level A/B is only an A/B
 * if it survives the optimiser". One binary carries both legs, so the control and the test
 * share identical code, identical register allocation and identical layout; the only variable
 * is a branch on this int. A compile-time probe would have to be argued; this does not.
 *
 * PRE-COMMITTED VERDICTS, written now, BEFORE either rung runs (§6: the ORDER prediction was
 * only worth anything because it was written before the run):
 *
 *   census PASSES (bridge writes read back correct, distinct_values > 1, bbp0 live)
 *       -> D1 is a difference WITHOUT EFFECT on the programmed values. It is NOT the cause of
 *          the deafness, running it is not expected to change scan, and the hunt moves to the
 *          §9 IT-205 ordering differences D2 (wait_asic_ready absent) and D3 (no MAC-idle poll
 *          before BBP programming). D1 stays default-off and stays documented.
 *   census FAILS (readbacks mismatch WITH the read bridge proven live)
 *       -> the CSR-bridge write path is implicated and D1 is the mechanism to try. Then, and
 *          only then, D1 is a candidate fix rather than a prepared branch.
 *   census VOID (distinct_values == 1, or bbp0 dead)
 *       -> the read bridge is not proven and the census asserts NOTHING. D1 is not promoted,
 *          and the next rung is a readable readout channel, not a transport change.
 *   D1 run, EP0 lost
 *       -> REVERT. This adds MCU in-band traffic during chip_init, which is loop-resident
 *          work on the path §9 IT-94/95/96 found three independent EP0 killers on. EP0
 *          survival outranks any scan result in the same run.
 *   D1 run, scan still harvests 0 BSS with rx_urbs == 0
 *       -> transport is REFUTED as the cause; keep or revert on the §6 inert-value rule
 *          (it holds no resource and arms no hardware, so it is a KEEP candidate for parity
 *          with the reference implementation, not a hazard).
 */
/*
 * ============ D1-SPLIT (§9 IT-208): THE MODE, AND WHY IT IS A MODE ============
 *
 * §9 IT-207 split D1's result in half and the halves must not be merged: BBP-via-MCU is
 * CONFIRMED (match 2 -> 37, mismatch 36 -> 0) and SURVIVABLE (the BBP census completed and
 * EP0 was alive 0.13 s later); RF-via-MCU is FATAL (`chip init failed (-71)` inside phy_init,
 * zero RF census lines emitted). Mode 2 is exactly that split, and it exists to ask the one
 * question the fatal leg prevented: DOES LANDING THE BBP WRITES CHANGE THE DEAFNESS?
 *
 * That question has never been asked on a healthy chip init. It is the whole point of the
 * census result, and it is one variable from the leg that worked.
 *
 *   0  both tables on the host CSR bridge          -- the control leg. NO LONGER THE DEFAULT:
 *                                                     it leaves 36 of 44 BBP registers
 *                                                     misprogrammed (§9 IT-207)
 *   1  both tables via MCU RANDOM_WRITE            -- D1 full. MEASURED FATAL (§9 IT-207)
 *   2  BBP via MCU, RF left on the CSR bridge      -- ⭐ THE DEFAULT since §9 IT-208
 *
 * ⚠️ A MODE RATHER THAN A SECOND FLAG, so the legs stay mutually exclusive by construction.
 * Two independent booleans would admit a fourth combination nobody reasoned about, and the
 * one thing this arc cannot afford is a leg whose meaning is inferred at read time.
 *
 * ⚠️ VALUE 1 KEEPS ITS MEANING. §9 IT-207's fatal result is recorded against `phy_via_mcu=1`
 * and stays reproducible with that exact invocation; the split is additive.
 *
 * 🔴 THE RF LEG STAYS A SEPARATE QUESTION. A passing mode 2 is NOT licence to re-try the RF
 * half in the same rung. "Which part of the RF-via-MCU path kills EP0" is its own rung, and a
 * fatal write on the RF path is interesting independently of transport.
 *
 * PRE-COMMITTED VERDICTS for mode 2, written and committed BEFORE the run:
 *
 *   BBP mismatch=0, chip init COMPLETES, EP0 alive, scan BSS > 0
 *       -> the BBP transport defect WAS the cause of the deafness. The largest result of the
 *          arc; mode 2 becomes the default BBP transport.
 *   BBP mismatch=0, chip init COMPLETES, EP0 alive, scan still 0 with rx_urbs == 0
 *       -> ⚠️ THE CASE THAT MATTERS MOST. The BBP transport was a REAL DEFECT and NOT the
 *          cause. KEEP on CORRECTNESS grounds -- writes that do not reach the hardware are
 *          wrong whatever the symptom, and this is the §6 inert-value rule's keep side: it
 *          holds no resource and arms nothing beyond what stock already does. The hunt then
 *          moves to the RF path, which is DOUBLY implicated: its write status is unknown (its
 *          census legs VOIDed) and routing it through the MCU is fatal.
 *   EP0 lost again
 *       -> REVERT. The fatal element is NOT exclusive to the RF leg, which would contradict
 *          §9 IT-207's surviving BBP census and indicate an interaction rather than a leg.
 *          The next question becomes which BBP-via-MCU write kills it.
 *   BBP still mismatches under mode 2
 *       -> VOID, not a transport result. The split did not apply; check the mode plumbing
 *          before believing anything else in the run.
 *   RF census this leg: distinct_values > 1 on a healthy chip init
 *       -> the RF readout is LIVE and the RF write path becomes readable for the first time.
 *          Still 1 -> RF readout stays VOID, and that is NOT evidence that RF writes fail.
 *
 * ============ RUN (§9 IT-208): THE CASE THAT MATTERS MOST FIRED ============
 *
 * BBP `match=36 mismatch=1 rderr=7 distinct_values=34 transport=MCU_RANDOM_WRITE mode=2`,
 * `chip init complete`, ZERO `vendor req … failed`, sanitizers NONE, and **`SCAN_BSS_COUNT=0`
 * with `rx_urbs=0 rx_urb_errs=0`**. Reproduced on a SECOND physical dongle.
 *
 * ⛔ SO THE BBP TRANSPORT WAS A REAL DEFECT AND IS NOT THE CAUSE OF THE DEAFNESS. That is the
 * pre-committed row, and it is a genuine result rather than a disappointment: it removes the
 * arc's only named defect from the deafness chain and moves the hunt to the RF path.
 *
 * ⚪ The residual mismatch is r60 and it is VOLATILE, not a failed write -- read 0x49 (mode 0),
 * 0xbf and 0xcf (two mode-2 runs), and `EIO` on a WORKING stock dongle: four readings, four
 * outcomes, on a register mainline's AGC drives at runtime.
 *
 * ⚪ AND THE RF CENSUS DID NOT CHANGE ON A HEALTHY CHIP INIT -- `channel` and `vga` still return
 * `distinct_values = 1`. The RF readout stays VOID, so the RF WRITE path's status remains
 * UNKNOWN. Per the pre-commitment that is NOT evidence that RF writes fail.
 */
/*
 * ⭐ DEFAULT 2 SINCE §9 IT-208 -- a CORRECTNESS fix, flipped on its criteria, not a scan fix.
 *
 * Mode 0 leaves 36 of 44 BBP registers holding something other than what we wrote; mode 2
 * lands them (match 2 -> 36, the single residual being the volatile r60). Every criterion the
 * project requires for enabling a gated feature was met and measured in one engagement:
 * correctness gate PASS (writes land, chip init completes, EP0 survives, sanitizers clean, no
 * regression -- scan reads 0 either way), a measured win against a PAIRED control (mode 0 vs
 * mode 2, same rig, same blob, same session), and a clean stream gate. Reproduced across TWO
 * DIFFERENT PHYSICAL DONGLES.
 *
 * ⚠️ IT DOES NOT FIX THE DEAFNESS, and the default is not being flipped as though it did.
 * It is flipped because continuing to hunt the deafness on a substrate whose BBP programming
 * is KNOWN broken would make every future rung a measurement of a defective configuration.
 * Mode 0 remains available and is still the control leg for any A/B.
 */
/*
 * ⭐ DEFAULT 3 SINCE §9 IT-214 -- and this one DID fix the deafness.
 *
 * Modes 0 and 2 leave the RUNTIME RF/BBP writes on the host CSR bridge, which lands nothing, so
 * the channel is never tuned: `do_set_channel`'s four writes to bank 0 registers 17..20 -- the
 * PLL frequency plan -- were discarded on every channel of every scan in this arc.
 * Mode 3 routes them through the MCU, and the paired measurement in one session is:
 *
 *     mode 2   chanverify: ch=1 want 99 99 09 50  got 01 01 01 01   BSS=0   rx_urbs=0
 *     mode 3   chanverify: ch=1 want 99 99 09 50  got 99 99 09 50   BSS=22  rx_urbs=100
 *
 * with false_cca going from 0 on all thirteen channels to 36..180, peaking on ch6 and ch11 --
 * the same two channels the stock-dongle survey peaks on.
 */
static int rf2a4m1_phy_via_mcu = 3;
#ifdef CONFIG_RF_2A4M1_DEV_DIAG
module_param_named(phy_via_mcu, rf2a4m1_phy_via_mcu, int, 0644);
MODULE_PARM_DESC(phy_via_mcu,
		 "PHY table transport (default 3 = tables and runtime RF/BBP writes via MCU).");
#endif

/* Mode decode, named rather than open-coded at the four call sites: an `== 1` buried in a
 * table writer is exactly the kind of thing that gets edited to `!= 0` by someone tidying up,
 * which would silently re-arm the fatal RF leg. */
static bool rf2a4m1_bbp_via_mcu(void)
{
	return rf2a4m1_phy_via_mcu == 1 || rf2a4m1_phy_via_mcu == 2;
}

static bool rf2a4m1_rf_via_mcu(void)
{
	return rf2a4m1_phy_via_mcu == 1 || rf2a4m1_phy_via_mcu == 3;
}

/*
 * ============ MODE 3 (§9 IT-214): THE RUNTIME WRITES TOO, NOT JUST THE TABLES ============
 *
 * §9 IT-213 found that `phy_via_mcu` gates the two TABLE writers and nothing else, so every
 * RUNTIME RF/BBP write in this driver still took the host CSR bridge -- the path §9 IT-209
 * measured landing nothing. That is the channel itself (`do_set_channel` writes bank 0
 * registers 17..20, the PLL frequency plan), the post-phy_init BBP fixups, and the
 * cal paths. The static programming was routed onto a working transport and everything dynamic
 * was left on the broken one.
 *
 * Mode 3 routes BOTH. It is not a candidate explanation for the deafness so much as a defect
 * that must be fixed before any deafness measurement means anything -- the same reasoning that
 * made the table fix the default in §9 IT-208.
 *
 * ⚠️ READS STAY ON THE BRIDGE, deliberately. The read side is measured working (§9 IT-209's
 * stock control, and the census reading bank 4 at 60/60 with 38 distinct values through the
 * bridge in the same run). Moving reads too would change two things at once.
 *
 * 🔴 EP0 SURVIVAL IS PRIMARY, and its safety here is a PREDICTION, NOT A MEASUREMENT: the last
 * MCU-RF path killed EP0 (§9 IT-207) and the §9 IT-211 bank-decode fix is *why* it should not
 * now -- but "should not" is exactly what this rung exists to test.
 */
static bool rf2a4m1_runtime_via_mcu(void)
{
	return rf2a4m1_phy_via_mcu == 3;
}

/* §9 IT-216 D2/D3 sampler. Defined beside mac_start_rx, but first used from load_firmware,
 * which is earlier in the file -- hence the forward declaration here. */
static void rf_2a4m1_d2d3_probe(struct rf_2a4m1_dev *dev, const char *where);

/*
 * ============ §9 IT-210: WHICH RF WRITE KILLS EP0? A BISECT BY COUNT ============
 *
 * §9 IT-207 measured RF-via-MCU fatal: `chip init failed (-71)` inside phy_init, 0.13 s after
 * the BBP census had passed, with zero RF census lines emitted. §9 IT-209 then made that the
 * critical path -- the MCU is the only route that lands PHY writes at all, and RF is
 * programmed correctly in no configuration we have.
 *
 * 🟢 THE CHEAPEST EXPLANATION IS ALREADY ELIMINATED, STATICALLY AND FOR FREE (§9 IT-210).
 * The RF address composition was compared field by field against mainline and is IDENTICAL:
 *
 *     mainline  initvals_phy.h:11   { MT_MCU_MEMMAP_RF | (bank) << 16 | (reg), value }
 *     ours      fw table writer     MT_MCU_MEMMAP_RF | ((u32)bank << 16) | reg
 *
 * same memmap constant (0x80000000), same shift, same width, bank taken from the table row on
 * both sides, register unmasked on both. `INBAND_PACKET_MAX_LEN` is 192 on both, so the
 * 24-pairs-per-command chunking matches too. This arc has found a wrong field in a composed
 * word three times (QSEL hardcoded 0, PORT/TYPE where 0 is not "unset", the opcode read from
 * the wrong word); it is not that, this time, and it cost one read to know.
 *
 * So: bisect by COUNT. `rf_mcu_n` sends the first N RF pairs via the MCU and the remainder via
 * the CSR bridge, N counted GLOBALLY across rf_central (44) -> rf_channel (60) -> rf_vga (59),
 * 163 total, in replay order. The BBP leg stays on the MCU throughout as the known-good
 * in-build control, so a run that dies before the BBP census is void rather than informative.
 *
 *   rf_mcu_n = 0     all RF on the bridge      == mode 2, MEASURED SURVIVABLE (§9 IT-208)
 *   rf_mcu_n >= 163  all RF via MCU            == mode 1's RF leg, MEASURED FATAL (§9 IT-207)
 *
 * Table boundaries are 44 and 104, so those two points localise to a table in one run each
 * before any within-table search.
 *
 * PRE-COMMITTED VERDICTS, written before the first bisect point runs:
 *
 *   chip init completes + EP0 alive + BBP census present
 *       -> N is SURVIVABLE. Raise N.
 *   chip init fails / EP0 lost, WITH the BBP census present
 *       -> N is FATAL, and the fatal write is in (previous survivable N, N]. Lower N.
 *   BBP census ABSENT
 *       -> VOID, not a bisect point. The run died before the control, so it says nothing
 *          about the RF leg; re-run before interpreting.
 *   the FIRST fatal N
 *       -> names the write: entry N-1 in the global replay order. Report it as a NAMED WRITE
 *          (table, bank, register, value), not as a cause -- why that write is fatal is a
 *          separate question from which one it is.
 *   no N is fatal up to 163
 *       -> the §9 IT-207 result does not reproduce by count, which would mean the fatality is
 *          not a single write but an interaction (volume, timing, or the BBP+RF combination).
 *          That is a real outcome and must not be reported as "fixed".
 *
 * ⚠️ EP0 SURVIVAL IS THE PRIMARY CRITERION on every point, and this leg is EXPECTED to kill
 * the endpoint at least once. The rig recycle procedure (port `disable` 1 then 0 on both the
 * HS and SS paths, only-if-missing guard held) is the recovery and it is cheap while
 * `usb_hub_wq` is healthy -- seconds, per §9 IT-208.
 */
static int rf2a4m1_rf_mcu_n;
static int rf2a4m1_r4_arm;
static int rf2a4m1_r4_soak_s;
#ifdef CONFIG_RF_2A4M1_DEV_DIAG
module_param_named(rf_mcu_n, rf2a4m1_rf_mcu_n, int, 0644);
MODULE_PARM_DESC(rf_mcu_n, "Send first N RF init-table pairs via MCU RANDOM_WRITE (0 = default)");
module_param_named(r4_arm, rf2a4m1_r4_arm, int, 0644);
MODULE_PARM_DESC(r4_arm, "1 = arm LED deadline before EP0 soak");
module_param_named(r4_soak_s, rf2a4m1_r4_soak_s, int, 0644);
MODULE_PARM_DESC(r4_soak_s, "EP0 soak duration in seconds");
#endif

/* IT-294: MT_PWR_PIN_CFG (0x1204, the WLAN page; the blob calls it 0x411204).
 *
 * Our driver gives this register 0: the row { 0x1204, 0x00000000 } sits in
 * rf_2a4m1_mac_common[], which rf_2a4m1_write_mac_initvals() pushes first. The vendor blob puts
 * 3 there, and it does NOT do it from boot or from a per-transaction path -- it does it from a
 * HOST-COMMAND handler. Decoded this round from the blob's own instructions: the command
 * dispatcher at 0x2040 unpacks a record (`lwi333 $r0, [$r6 + #8]` at 0x2188 = payload, and the
 * arm that follows builds a handler address and calls it: `sethi $r15, #9` / `ori $r15, $r15,
 * #0xbfc` then `jral5 $r15` at 0x2194, i.e. 0x9bfc), and 0x9bfc selects on the record's sub-code
 * (`movi55 $r5, #3` at 0x9c16, `beqs38 $r1, 0x9c46` at 0x9c18) -- the 0x9c46 arm sets $r15 to
 * 0x60d0 (`sethi $r15, #6` at 0x9c46) and calls it at 0x9c4e (`jral5 $r15`). Inside 0x60d0 the value
 * is a literal and the base is built in the same block: `sethi $r10, #0x411` / `ori $r10, $r10,
 * #0x204` at 0x6152/0x6158, the old value saved to the stack by `lwi450 $r3, [$r10]` at 0x615c, 
 * `movi55 $r2, #3` at 0x617e, and the store `swi450 $r2, [$r10]` at 0x6190 -- between two further
 * stores whose bases the block sets earlier (`swi $fp, [$r0 + #0]` at 0x618a, `swi450 $r8, [$r1]`
 * at 0x618e) and a register-indirect `jral5 $fp` at 0x619c whose callee this round did not resolve.
 * What is not in doubt: the value is the literal at 0x617e, the base is the literal pair at
 * 0x6152/0x6158, and the store is 0x6190.
 *
 * So the matching point is a command the host sends, and the class value that selects arm 0x2188
 * is not named yet -- static reachability only got this far. Per the round's fallback the write is
 * therefore anchored at the LAST write of the init sequence, which is where nothing else in this
 * function can clobber it, and that choice is stated in the pre-registration rather than hidden.
 *
 * DEFAULT -1: this arm writes nothing, and every boot the round does not make is byte-identical to
 * today's. It is not a diagnostic that can be left on by accident: 0 is a valid value, so -1 is
 * the only token that means "do not touch". */
static int rf2a4m1_pwr_pin_cfg = -1;
#ifdef CONFIG_RF_2A4M1_DEV_DIAG
module_param_named(pwr_pin_cfg, rf2a4m1_pwr_pin_cfg, int, 0644);
MODULE_PARM_DESC(pwr_pin_cfg, "Override MT_PWR_PIN_CFG (0x1204) after MAC init (-1 = default)");
#endif

/* IT-321 INSTRUMENT -- separates the dump's TRAFFIC from the dump's CONTENT, on ONE module.
 *
 * WHY A PARAM AND NOT THREE BUILDS. IT-319/IT-320 measured that the 17-read sys-page dump LOWERS the
 * segment-break rate it exists to explain: instrumented 6.140 % (232) and 5.304 % (234) against a
 * 8.020 % family control, 71.3 % of it pooled. Two explanations survive and they are different kinds
 * of finding -- (a) ~17 control transfers and ~1.3 ms of EP0 traffic inside rf_2a4m1_chip_init() shift
 * the RX ring's timing, which would make this a TIMING lever acting on the wall, or (b) one specific
 * register's READ has a side effect on the receiver, which would be a register-behaviour finding.
 * Three builds cannot separate them, because each build is a different artifact hash, a different
 * attestation and a different initrd, and the round would be comparing boots that differ by more than
 * the thing under test. One module with a mode parameter does: every boot in the round loads the SAME
 * MODULE_SHA, and the leg's own `PARAM_READBACK` row is the proof the mode was in effect.
 *
 *   0 = skip the dump entirely (the control for "this module, this boot, no dump burst")
 *   1 = the 17 aligned addresses (the default, byte-identical behaviour to IT-319/IT-320)
 *   2 = 17 reads of 0x0004 only -- the SAME number of transfers, the SAME lifecycle point, the SAME
 *       per-read print pattern, but a CONSTANT value (ASIC_VERSION). If mode 2 reproduces the low rate,
 *       it is the traffic, not the content: the register nobody wrote is not needed to change the wall.
 *   3 = IT-326, the 12 RX-path CSRs the UPSTREAM mt7601u driver reads at runtime. Different addresses on
 *       purpose: mode 1 is a census of the sys page we chose, mode 3 is a set the mainline driver already
 *       touches on a live interface, so the two legs of the round differ in nothing the host cannot see
 *       already being read. Entry requires a citation (see the list below); no address, no mode.
 *
 * READ-ONLY IN EVERY MODE. `sysdump_mode` never selects a write -- the guard at
 * it270-round-run.sh (`LEG_HAS_A_WRITE_PARAMETER`) still refuses any leg carrying a write parameter, and
 * the alignment BUILD_BUG_ON below stays compiled in for all four modes, so a half-word offset cannot
 * re-enter the instrument in any mode. Out-of-range is refused loudly and falls back to 1: a mode that
 * silently meant something else would put the whole round's arithmetic on a configuration nobody asked
 * for, which is the failure the readback row exists to catch. */
static int rf2a4m1_sysdump_mode = 1;
#ifdef CONFIG_RF_2A4M1_DEV_DIAG
module_param_named(sysdump_mode, rf2a4m1_sysdump_mode, int, 0644);
MODULE_PARM_DESC(sysdump_mode, "Sys-page CSR read mode at init (0=skip, 1=default, 2=const, 3=rx-path)");
#endif

/*
 * §9 IT-183: MCU address of the firmware's g_led_fire_count, read from nm at BUILD time and
 * passed in at insmod rather than hardcoded here. A relink moves .bss objects, and a stale
 * hardcoded address would not error -- it would read a DIFFERENT word and report a confident
 * number, which is this arc's signature failure. 0 disables the read.
 */
/*
 * §9 R5 knobs. Default 0 = the leg does not run, so an ordinary build never issues the one
 * command that deliberately stops the device answering.
 */
/*
 * RX_FILTR_CFG value. U-Boot mt7601u_mac_start_rx writes 0x00017f92 (PHY err,
 * version err, dup, CF-Ack/End, ACK, CTS, RTS, PS-Poll, BA, ctrl-reserved).
 * Beacons are not in that drop set. 0x03 drops CRC and PHY errors only.
 */
/* rxdc on-chip (issue MCU_CAL_DCOC, id 2) instead of host-side. Default 0 =
 * host-side, the shape mainline uses and what this driver has always done.
 * Setting it satisfies the firmware chain's third link and thereby unblocks BW,
 * LOFT, TXIQ, RXIQ and DPD -- five steps that have never executed on this
 * silicon -- so it is NOT a one-variable change and is opt-in per leg. */
/* How far past DCOC the driver walks the chain: 0 = stop after DCOC, 1 = +BW,
 * 2 = +LOFT, 3 = +TXIQ, 4 = +RXIQ (the default, i.e. what this driver has always
 * issued). Exists so enabling never-executed steps is one variable per leg. */
static int rf2a4m1_cal_max_step = 4;
static int rf2a4m1_cal_dcoc_onchip;
#ifdef CONFIG_RF_2A4M1_DEV_DIAG
module_param_named(cal_max_step, rf2a4m1_cal_max_step, int, 0644);
MODULE_PARM_DESC(cal_max_step,
	"chain steps issued past DCOC: 0=none 1=BW 2=+LOFT 3=+TXIQ 4=+RXIQ (default 4)");
module_param_named(cal_dcoc_onchip, rf2a4m1_cal_dcoc_onchip, int, 0644);
MODULE_PARM_DESC(cal_dcoc_onchip,
	"rxdc via MCU_CAL_DCOC on-chip (1) instead of host-side (0, default)");
#endif

/* The R6 sweep no longer has a module param. It used to run inside probe,
 * holding the USB device lock across a series of synchronous bulk waits, and
 * that insmod wedged the board. One A1 command is a debugfs write after bind
 * (rf_2a4m1_debugfs_add). The sweep body below is uncalled. */

/*
 * BRIDGEFIT -- test §9 IT-259's candidate for the IT-218 bridge-write
 * corruption: that a bridge write delivers `value >> 5`, i.e. only the top 3
 * bits survive, right-aligned.
 *
 * IT-218 recorded three pairs (0x99->0x04, 0x46->0x02, 0x37->0x02) and
 * preferred no candidate. A brute-force over simple bit transforms finds
 * exactly one family scoring above 1/3, and `v >> 5` fits 0x99 and 0x46
 * EXACTLY. The miss is 0x37, measured on BBP r66 -- the AGC/VGA register, the
 * one register in the set the chip's own AGC loop also drives, so its readback
 * was never purely the bridge's delivery.
 *
 * The shift also PREDICTS the symptom nothing had explained: half this driver's
 * own initval bytes are < 0x20 and would read back 0x00, which is IT-209's
 * "0x00 across 119 registers". And it explains why the IT-218 census passed --
 * that census asserted `distinct_values > 1`, and `v >> 5` still yields 8
 * distinct values while destroying 94% of the value space.
 *
 * This probe is deliberately NOT r66: the AGC contamination is the whole reason
 * that pair is the outlier. Pass the register to probe.
 *
 * SAFETY, and it is why this is not the deleted IT-249 probe again: the write
 * goes RAW through the bridge (bypassing mode 3, since the bridge is the thing
 * under test) but the RESTORE goes through the MCU path, which is known-good.
 * Restoring through the bridge would itself deliver `orig >> 5` and leave the
 * register wrong -- which is precisely how the old r66 probe damaged the AGC on
 * every scan step. Runs ONCE, at init, default off.
 */
static int rf2a4m1_bridgefit;
static int rf2a4m1_rx_filter = 0x00017f92;
static int rf2a4m1_debug_trace;
static int rf2a4m1_txstat_ext = 1;
static int rf2a4m1_ap_txwi_dump;
static int rf2a4m1_rx_frame_log;
static int rf2a4m1_stat_log;
#ifdef CONFIG_RF_2A4M1_DEV_DIAG
module_param_named(bridgefit, rf2a4m1_bridgefit, int, 0644);
MODULE_PARM_DESC(bridgefit, "BBP register to probe bridge writes at init; 0 = off");
module_param_named(rx_filter, rf2a4m1_rx_filter, int, 0644);
MODULE_PARM_DESC(rx_filter, "MT_RX_FILTR_CFG value (default 0x00017f92)");
module_param_named(debug_trace, rf2a4m1_debug_trace, int, 0644);
MODULE_PARM_DESC(debug_trace, "1 = seqtrace, regdump, front snapshot, txdesc log; default 0");
module_param_named(txstat_ext, rf2a4m1_txstat_ext, int, 0644);
MODULE_PARM_DESC(txstat_ext, "1 = read MT_TX_STAT_FIFO_EXT per TX report; default 1");
module_param_named(ap_txwi_dump, rf2a4m1_ap_txwi_dump, int, 0644);
MODULE_PARM_DESC(ap_txwi_dump, "N = dump first N data-frame TXWIs; default 0");
module_param_named(rx_frame_log, rf2a4m1_rx_frame_log, int, 0644);
MODULE_PARM_DESC(rx_frame_log, "1 = rate-limited pre-filter RX log; default 0");
module_param_named(stat_log, rf2a4m1_stat_log, int, 0644);
MODULE_PARM_DESC(stat_log, "1 = emit 1 Hz rx ladder / agc / rssi tick logs; default 0");
#endif

/*
 * IT-263: the FCE RX-segment register instrument. DEFAULT OFF.
 *
 * The stock MCU image stores to eight FCE-block registers that our firmware image
 * never writes -- 0x41086c, 0x410874, 0x410900, 0x410904, 0x410908, 0x41090c, 0x410910,
 * 0x410914.
 * They are NOT constants: fce-values.py over the vendor disassembly classifies every one
 * as derived from a live chip read (0x410888, 0x410900, 0x41090c, 0x410a44), so a
 * compile-time table here would be a fabrication. The pass arm therefore replays values
 * captured from the SAME silicon under the stock blob in the same cold boot:
 *
 *   fce_cap=1                  print "fce: cap reg=0x… val=0x… src=0x…=0x…" per register
 *   fce_init=<mask> fce_vals=… write fce_vals[i] into register i for each set bit,
 *                              printing old / new / read-back; REFUSES without 8 values
 *
 * Both legs print an INSTRUMENT row: a run that uses them is a diagnostic, not a product
 * configuration, and its result is NOT a pass.
 */
static int rf2a4m1_fce_cap;
static int rf2a4m1_fce_init;
static uint rf2a4m1_fce_vals[8];
static int rf2a4m1_fce_vals_n;
static int rf2a4m1_fce2_cap;
static int rf2a4m1_fce4_cap;
static int rf2a4m1_fce5_cap;
static int rf2a4m1_fce2_init;
static uint rf2a4m1_fce2_vals[3];
static int rf2a4m1_fce2_vals_n;
static int rf2a4m1_rxcap;
#ifdef CONFIG_RF_2A4M1_DEV_DIAG
module_param_named(fce_cap, rf2a4m1_fce_cap, int, 0644);
module_param_named(fce_init, rf2a4m1_fce_init, int, 0644);
module_param_array_named(fce_vals, rf2a4m1_fce_vals, uint, &rf2a4m1_fce_vals_n, 0644);
module_param_named(fce2_cap, rf2a4m1_fce2_cap, int, 0644);
module_param_named(fce4_cap, rf2a4m1_fce4_cap, int, 0644);
module_param_named(fce5_cap, rf2a4m1_fce5_cap, int, 0644);
module_param_named(fce2_init, rf2a4m1_fce2_init, int, 0644);
module_param_array_named(fce2_vals, rf2a4m1_fce2_vals, uint, &rf2a4m1_fce2_vals_n, 0644);
module_param_named(rxcap, rf2a4m1_rxcap, int, 0644);
MODULE_PARM_DESC(rxcap, "Print first N accepted RX segments and seg_break events (0=off)");
#endif
static atomic_t rf2a4m1_rxcap_ok_seen = ATOMIC_INIT(0);
static atomic_t rf2a4m1_rxcap_brk_seen = ATOMIC_INIT(0);

/* The instrument body sits with the RX walk, below the RXWI/RXINFO field defines it uses. */
static void rf_2a4m1_rxcap_seg(struct rf_2a4m1_dev *dev, const char *cls, const u8 *seg,
			       u32 urb_actual, u32 off, u16 dlen, u32 avail,
			       const char *why);

/* Defined below with the rest of the instrument, first used inside rf_2a4m1_mcu_cmd() -- an
 * implicit declaration there would then collide with the static definition further down. */
static void rf_2a4m1_fce_census(struct rf_2a4m1_dev *dev, const char *why);

static int __maybe_unused rf2a4m1_r5_mode;
static int __maybe_unused rf2a4m1_r5_wake = 1;
static int __maybe_unused rf2a4m1_r5_deadline_ms = 30000;
static uint __maybe_unused rf2a4m1_r4_fire_addr;
#ifdef CONFIG_RF_2A4M1_DEV_DIAG
module_param_named(r5_mode, rf2a4m1_r5_mode, int, 0644);
MODULE_PARM_DESC(r5_mode, "POWER_SAVING_OP mode (0 = off)");
module_param_named(r5_wake, rf2a4m1_r5_wake, int, 0644);
MODULE_PARM_DESC(r5_wake, "Device-side wake tick count (default 1)");
module_param_named(r5_deadline_ms, rf2a4m1_r5_deadline_ms, int, 0644);
MODULE_PARM_DESC(r5_deadline_ms, "Host-side window deadline in ms (default 30000)");
module_param_named(r4_fire_addr, rf2a4m1_r4_fire_addr, uint, 0644);
MODULE_PARM_DESC(r4_fire_addr, "MCU address of fire counter (0 = skip)");
#define RF2A4M1_PROBE_R6 1
#endif

#ifdef RF2A4M1_PROBE_R6
/*
 * §9 IT-179 -- THE R6 PROBE'S COMMAND IDS, AND WHY THEY ARE STILL DUPLICATED HERE.
 *
 * These MUST equal fw_abi.h's enum fw_mcu_cmd. They are named rather than spelled as literals
 * at the call sites, so a renumbering is one edit in one place instead of nine scattered hex
 * constants -- which is what the 0x40..0x4d literals were before this change, and exactly the
 * two-halves-disagree shape as the defect this thread chased: had the firmware renumbered and
 * these not, the probe would have exercised the WRONG ids and reported a device result about
 * commands nobody sent.
 *
 * ⚠️ THE PROPER FIX IS NOT DONE HERE, AND IT IS NOT A STYLE POINT. fw_abi.h says the firmware
 * and driver "build against it so they can never drift" -- but the driver CANNOT include it
 * today: <stdint.h> does not exist in a kernel build (fixed in this change), and once that was
 * fixed the emitted core header turned out to define `enum fw_wow_akm` / `enum fw_wow_cipher`
 * already, so including fw_abi.h is a redeclaration error. Core headers carry
 * FW_CMD_IDENTITY; the remaining dev-only probe IDs stay local here.
 *
 * The coupling that DOES exist meanwhile: IDENTITY's reply is checked below, so a drift between
 * these ids and the firmware's shows up as an IDENTITY failure rather than silently.
 */
#define R6_CMD_IDENTITY      7u
#define R6_CMD_REPORT        13u
#define R6_CMD_CAL_REPORT    15u
#define R6_CMD_RULE_LOAD     18u
#define R6_CMD_MOD_LOAD      26u
#define R6_CMD_MOD_ACTIVATE  27u
#define R6_CMD_MOD_UNLOAD    28u
#define R6_CMD_MOD_STATUS    29u
#endif

/* ---- vendor requests (MT7601U bRequest values) ---- */
#define MT_VEND_DEV_MODE	1
#define MT_VEND_WRITE		2
#define MT_VEND_MULTI_READ	7
#define MT_VEND_WRITE_FCE	0x42
#define MT_VEND_DEV_MODE_RESET	1
#define MT_VEND_REQ_MAX_RETRY	10
#define MT_VEND_REQ_TOUT_MS	300

/* ---- registers used by the firmware-load path ---- */
#define MT_USB_DMA_CFG			0x0238
#define MT_USB_DMA_CFG_TX_CLR		(1u << 19)
#define MT_USB_DMA_CFG_RX_BULK_EN	(1u << 22)
#define MT_USB_DMA_CFG_TX_BULK_EN	(1u << 23)
#define MT_FCE_DMA_ADDR			0x0230
#define MT_FCE_DMA_LEN			0x0234
#define MT_PBF_CFG			0x0404
#define MT_PBF_CFG_TXQ_EN		0x0f	/* TX0..3 queue enable */
#define MT_MCU_COM_REG0			0x0730
#define MT_MCU_COM_REG1			0x0734
/* Same stride. usb.c's dcsweep reads 0x0738 and names it COM_REG2. */
#define MT_MCU_COM_REG2			0x0738
/* COM_REG3 carries our firmware's identity stamp -- MAGIC/BOOT/STATE, packed by
 * plat_fw_identity_stamp(). The LAYOUT is not redeclared here: it is shared source with the
 * firmware in rf2a4m1_scratch.h, because a host/firmware ABI with two definitions is an ABI
 * with two answers the first time one of them is edited. */
#define MT_MCU_COM_REG3			0x073c
#define MT_FCE_PSE_CTRL			0x0800
#define MT_TX_CPU_FROM_FCE_BASE_PTR	0x09a0
#define MT_TX_CPU_FROM_FCE_MAX_COUNT	0x09a4
#define MT_TX_CPU_FROM_FCE_CPU_DESC_IDX	0x09a8
#define MT_FCE_PDMA_GLOBAL_CONF		0x09c4
#define MT_FCE_SKIP_FS			0x0a6c

/*
 * THE OTHER THREE CPU-PORT RING BLOCKS, NAMED HERE BECAUSE NO HEADER NAMES THEM.
 *
 * The inherited numbering covers only the command block (regs.h:228-230 calls 0x09a0
 * MT_TX_CPU_FROM_FCE_BASE_PTR, which is the FCE's COMMAND ring, not a TX base pointer -- the
 * name is wrong for this silicon). The block layout is
 * +0 base / +4 max_count / +8 cpu_idx / +0xc hw_idx, byte-verified against the vendor image's
 * own accesses, and the four blocks are TX0 0x0980, TX1 0x0990, CMD 0x09a0, FRAME 0x09b0.
 * FRAME is the one that matters for RX: fw_fce.h calls it "802.11 frame RX to the MCU".
 *
 * 0x0810 and 0x080c are named by what the record established about them, not by a datasheet:
 * the banked stock/ours register comparison (mediatek section 9, the `0x810` line) reads
 * stock 0x80c=0x03ff0233 0x810=0x00000000 against ours 0x80c=0x03ff0233 0x810=0x00001fff,
 * and that pair has always been compared as a unit, so both are read back together.
 */
#define MT_FCE_RING_TX0_BASE		0x0980
#define MT_FCE_RING_TX0_MAX_COUNT	0x0984
#define MT_FCE_RING_TX0_CPU_IDX		0x0988
#define MT_FCE_RING_TX0_HW_IDX		0x098c
#define MT_FCE_RING_TX1_BASE		0x0990
#define MT_FCE_RING_TX1_MAX_COUNT	0x0994
#define MT_FCE_RING_TX1_CPU_IDX		0x0998
#define MT_FCE_RING_TX1_HW_IDX		0x099c
#define MT_FCE_RING_CMD_HW_IDX		0x09ac
#define MT_FCE_RING_FRAME_BASE		0x09b0
#define MT_FCE_RING_FRAME_MAX_COUNT	0x09b4
#define MT_FCE_RING_FRAME_CPU_IDX	0x09b8
#define MT_FCE_RING_FRAME_HW_IDX	0x09bc
#define MT_FCE_REG_080C			0x080c
#define MT_FCE_LEN_CLAMP_0810		0x0810

/* ---- MCU firmware container ---- */
#define MT_MCU_IVB_SIZE			0x40
#define MT_MCU_DLM_OFFSET		0x80000
#define MCU_FW_URB_MAX_PAYLOAD		0x3800

/* DMA TXINFO: D_PORT = CPU_TX_PORT(2). */
#define MT_TXD_INFO_D_PORT_CPU_TX	(2u << 27)

/* EDCA qsel. Station probes and monitor injection both submit with this. */
#define MT_QSEL_EDCA			2
#define MT_QSEL_MGMT			0
/* Filled by a process-context MAC_SYS_CTRL read. See rf_2a4m1_txdesc_log. */
static u32 rf_2a4m1_txdesc_mac;
/* Nonzero while monitor injection is inside op_tx, so that call logs as mon. */
static atomic_t rf_2a4m1_txdesc_mon_depth = ATOMIC_INIT(0);
/* Nonzero while an AP management frame is inside op_tx. */
static atomic_t rf_2a4m1_txdesc_ap_depth = ATOMIC_INIT(0);
/* Antenna byte is not in the emitted RXWI offset set. Mainline mac.h
 * MT_RXWI_ANT_AUX_LNA is bit 7; mt7601u_hal.h puts the byte at offset 17. */
#define RF2A4M1_RXWI_OFF_ANT		17
#define RF2A4M1_RXWI_ANT_AUX_LNA	0x80u

static inline u32 rf_2a4m1_roundup4(u32 x) { return (x + 3u) & ~3u; }

/* ------------------------------------------------------------------ */
/* The EP0-silence window (rf-2a4m1 §14.8).
 *
 * POWER_SAVING_OP's ADVANCE mode halts the MCU, and EP0 is firmware-serviced, so
 * the device stops answering BY DESIGN. At the USB layer that is INDISTINGUISHABLE
 * from the enumeration wedge that has consumed dongles in this arc -- there is no
 * observable property of the device that separates them. The only thing that does
 * is that WE commanded this one, and that knowledge exists nowhere but here.
 *
 * H1: a window is opened explicitly by the code that sends the command, never
 *     inferred. Silence is legal ONLY inside a window we opened.
 * H3: -110 inside the window  = commanded silence (expected)
 *     -110 after the deadline = WAKE FAILED (fault)
 *     -110 with NO window open = fault, always
 * H4: on wake failure we do NOT retry into it. Retrying is how a driver
 *     MANUFACTURES the wedge while trying to diagnose it.
 */
void rf_2a4m1_ps_window_open(struct rf_2a4m1_dev *dev, u32 wake_delay_ms)
{
	/* The margin covers the firmware-side settle before `standby` plus wake
	 * jitter. It is deliberately additive, not a multiplier: a proportional
	 * margin on a long sleep would make "wake failed" undetectable for as long
	 * as the sleep itself. */
	dev->ps_deadline = jiffies +
			   msecs_to_jiffies(wake_delay_ms + RF_2A4M1_PS_WAKE_MARGIN_MS);
	dev->ps_window = true;
	dev->ps_wake_failed = false;
	dev_info(dev->dev,
		 "EP0-silence window OPEN for %u ms (+%u margin) -- -110 is expected until it closes\n",
		 wake_delay_ms, RF_2A4M1_PS_WAKE_MARGIN_MS);
}

/* Close on any evidence the device is answering again (H3 row 2: it may wake
 * early, and that is fine). */
void rf_2a4m1_ps_window_close(struct rf_2a4m1_dev *dev)
{
	if (dev->ps_window) {
		dev->ps_window = false;
		dev_info(dev->dev, "EP0-silence window CLOSED -- device answering\n");
	}
}

bool rf_2a4m1_ps_wake_failed(struct rf_2a4m1_dev *dev)
{
	return dev->ps_wake_failed;
}

/* Vendor control transfer (mirrors the mt7601u vendor_request retry loop). */
static int rf_2a4m1_vendor_request(struct rf_2a4m1_dev *dev, u8 req, u8 dir,
				   u16 val, u16 offset, void *buf, u16 len)
{
	struct usb_device *udev = dev->udev;
	unsigned int pipe = (dir & USB_DIR_IN) ? usb_rcvctrlpipe(udev, 0)
					       : usb_sndctrlpipe(udev, 0);
	u8 reqtype = dir | USB_TYPE_VENDOR | USB_RECIP_DEVICE;
	int ret = -ENODEV;
	int i;

	/* H4: once a wake has failed, the device is gone until an out-of-band
	 * power cycle. Never issue into it again -- this is the clause that stops
	 * the driver turning a wake failure into a hub-lock wedge. */
	if (dev->ps_wake_failed)
		return -ENODEV;

	/* H2: inside a window we opened, do not touch EP0 AT ALL. Not one attempt,
	 * let alone MT_VEND_REQ_MAX_RETRY of them 5 ms apart -- that retry storm
	 * against a non-answering device is what takes the hub's enumeration lock. */
	if (dev->ps_window) {
		if (time_before(jiffies, dev->ps_deadline))
			return -EBUSY;      /* commanded silence, not a fault */

		/* Past the deadline with the window still open: the device never
		 * came back. H3 row 3 -- this is a WAKE FAILURE, and it is a fault,
		 * but a DIFFERENT fault from a wedge, and we can say so only
		 * because we opened the window. */
		dev->ps_window = false;
		dev->ps_wake_failed = true;
		dev_err(dev->dev,
			"EP0-silence WAKE FAILED: no response by deadline. The device is "
			"unresponsive exactly as a wedge would be, but this silence was "
			"COMMANDED -- recovery is an out-of-band port power cycle, not a "
			"reset or re-probe. Not retrying.\n");
		return -ENODEV;
	}

	for (i = 0; i < MT_VEND_REQ_MAX_RETRY; i++) {
		ret = usb_control_msg(udev, pipe, req, reqtype, val, offset,
				      buf, len, MT_VEND_REQ_TOUT_MS);
		if (ret >= 0 || ret == -ENODEV)
			return ret;
		usleep_range(5000, 6000);
	}
	dev_err(dev->dev, "vendor req %02x off %04x failed: %d\n",
		req, offset, ret);
	return ret;
}

/* Register read over MT_VEND_MULTI_READ (IN, 4 bytes), with a status: 0, or a negative
 * errno and *val = ~0. For the callers where ~0 could pass for a value. */
static int rf_2a4m1_reg_read_st(struct rf_2a4m1_dev *dev, u16 offset, u32 *val)
{
	__le32 *buf;
	int ret;

	*val = ~0u;
	buf = kzalloc(sizeof(*buf), GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	ret = rf_2a4m1_vendor_request(dev, MT_VEND_MULTI_READ, USB_DIR_IN,
				      0, offset, buf, sizeof(*buf));
	if (ret == sizeof(*buf)) {
		*val = le32_to_cpu(*buf);
		ret = 0;
	} else if (ret >= 0) {
		ret = -EIO;
	}
	kfree(buf);
	return ret;
}

/* The same without the status: ~0 on error. */
u32 rf_2a4m1_reg_read(struct rf_2a4m1_dev *dev, u16 offset)
{
	u32 val;

	(void)rf_2a4m1_reg_read_st(dev, offset, &val);
	return val;
}

/* A 32-bit register write is two 16-bit control writes (no data stage). */
static int rf_2a4m1_single_wr(struct rf_2a4m1_dev *dev, u8 req,
			      u16 offset, u32 val)
{
	int ret = rf_2a4m1_vendor_request(dev, req, USB_DIR_OUT,
					  val & 0xffff, offset, NULL, 0);
	if (ret >= 0)
		ret = rf_2a4m1_vendor_request(dev, req, USB_DIR_OUT,
					      val >> 16, offset + 2, NULL, 0);
	return ret;
}

static void rf_2a4m1_seq_mac(struct rf_2a4m1_dev *dev, u32 offset, u32 val);
static void rf_2a4m1_seq_arm(struct rf_2a4m1_dev *dev);

int rf_2a4m1_reg_write(struct rf_2a4m1_dev *dev, u16 offset, u32 val)
{
	rf_2a4m1_seq_mac(dev, offset, val);
	return rf_2a4m1_single_wr(dev, MT_VEND_WRITE, offset, val);
}

static int rf_2a4m1_reg_write_fce(struct rf_2a4m1_dev *dev, u16 offset, u32 val)
{
	rf_2a4m1_seq_mac(dev, offset, val);
	return rf_2a4m1_single_wr(dev, MT_VEND_WRITE_FCE, offset, val);
}

static u32 rf_2a4m1_reg_rmw(struct rf_2a4m1_dev *dev, u16 offset,
			    u32 mask, u32 val)
{
	val |= rf_2a4m1_reg_read(dev, offset) & ~mask;
	rf_2a4m1_reg_write(dev, offset, val);
	return val;
}

static void rf_2a4m1_vendor_reset(struct rf_2a4m1_dev *dev)
{
	rf_2a4m1_vendor_request(dev, MT_VEND_DEV_MODE, USB_DIR_OUT,
				MT_VEND_DEV_MODE_RESET, 0, NULL, 0);
}

static int rf_2a4m1_poll(struct rf_2a4m1_dev *dev, u16 reg,
			 u32 mask, u32 val, int timeout_ms)
{
	int i, r, bad = 0;
	u32 v;

	for (i = 0; i < timeout_ms; i++) {
		r = rf_2a4m1_reg_read_st(dev, reg, &v);
		if (!r && (v & mask) == val)
			return 1;
		/* A failed read has already used up its own 3 s of retries. */
		if (r == -ENODEV || (r && ++bad == 3))
			return 0;
		usleep_range(1000, 1500);
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Bulk transfers. */
/* Synchronous bulk-OUT. SLEEPS -- process context only (the MCU command path).
 * timeout_ms is the usb_bulk_msg deadline. The chip-init path passes 1000.
 * The debugfs one-shot passes whatever wall-clock budget it has left, and
 * never zero: a zero timeout waits forever. */
static int rf_2a4m1_bulk_out_ms(struct rf_2a4m1_dev *dev, int ep_idx,
				const void *data, int len, int *sent,
				int timeout_ms)
{
	unsigned int pipe;

	if (timeout_ms < 1)
		return -ETIMEDOUT;
	if (ep_idx >= dev->n_out)
		return -EINVAL;
	pipe = usb_sndbulkpipe(dev->udev, dev->out_eps[ep_idx] & USB_ENDPOINT_NUMBER_MASK);
	return usb_bulk_msg(dev->udev, pipe, (void *)data, len, sent, timeout_ms);
}

static int rf_2a4m1_bulk_out(struct rf_2a4m1_dev *dev, int ep_idx,
			     const void *data, int len, int *sent)
{
	return rf_2a4m1_bulk_out_ms(dev, ep_idx, data, len, sent, 1000);
}

/* Per-URB completion context. account_len > 0 is a monitor injection: the
 * netdev tx_packets counter moves here, on status 0, not at submit. */
struct rf_2a4m1_tx_ctx {
	struct rf_2a4m1_dev	*dev;
	unsigned int		account_len;
};

/* Async TX URB completion: the transfer buffer, the context, and the URB are ours. */
static void rf_2a4m1_tx_complete(struct urb *urb)
{
	struct rf_2a4m1_tx_ctx *ctx = urb->context;
	struct rf_2a4m1_dev *dev = ctx->dev;

	if (urb->status) {
		atomic_inc(&dev->tx_bulk_err);
		atomic_set(&dev->tx_bulk_last_status, urb->status);
		dev_err_ratelimited(dev->dev,
			"txbulk error status=%d submit=%d complete=%d error=%d\n",
			urb->status, atomic_read(&dev->tx_bulk_sub),
			atomic_read(&dev->tx_bulk_done),
			atomic_read(&dev->tx_bulk_err));
		if (ctx->account_len && dev->ndev) {
			dev->ndev->stats.tx_dropped++;
			dev_info_ratelimited(dev->dev, "monitor tx drop: urb status %d\n",
				 urb->status);
		}
	} else {
		atomic_inc(&dev->tx_bulk_done);
		if (ctx->account_len && dev->ndev) {
			dev->ndev->stats.tx_packets++;
			dev->ndev->stats.tx_bytes += ctx->account_len;
		}
	}
	if (atomic_dec_return(&dev->tx_inflight) <= RF_2A4M1_TX_INFLIGHT_LO &&
	    dev->ndev && dev->state != RF_2A4M1_STATE_REMOVING &&
	    netif_queue_stopped(dev->ndev))
		netif_wake_queue(dev->ndev);
	kfree(ctx);
	kfree(urb->transfer_buffer);
	usb_free_urb(urb);
}

/*
 * Asynchronous bulk-OUT -- ATOMIC-SAFE, and the only legal way to radiate a
 * frame from the RX completion path.
 *
 * The core drives TX from its RX handler (an AP's probe-response provokes the
 * auth frame, its auth response the assoc, and so on), which runs in softirq.
 * usb_bulk_msg() allocates a URB and SLEEPS until it completes, so calling it
 * from there is a "sleeping function called from invalid context" BUG that
 * cascades into a panic. Hand the frame to usbcore and return instead; @data
 * must be heap-allocated and is owned by the completion handler on success.
 */
static int rf_2a4m1_bulk_out_async(struct rf_2a4m1_dev *dev, int ep_idx,
				   void *data, int len, unsigned int account_len)
{
	struct rf_2a4m1_tx_ctx *ctx;
	struct urb *urb;
	unsigned int pipe;
	int ret;

	if (ep_idx >= dev->n_out)
		return -EINVAL;
	ctx = kmalloc(sizeof(*ctx), GFP_ATOMIC);
	if (!ctx) {
		atomic_inc(&dev->tx_bulk_sub_fail);
		return -ENOMEM;
	}
	ctx->dev = dev;
	ctx->account_len = account_len;
	urb = usb_alloc_urb(0, GFP_ATOMIC);
	if (!urb) {
		kfree(ctx);
		atomic_inc(&dev->tx_bulk_sub_fail);
		return -ENOMEM;
	}
	pipe = usb_sndbulkpipe(dev->udev,
			       dev->out_eps[ep_idx] & USB_ENDPOINT_NUMBER_MASK);
	usb_fill_bulk_urb(urb, dev->udev, pipe, data, len,
			  rf_2a4m1_tx_complete, ctx);
	usb_anchor_urb(urb, &dev->tx_anchor);
	ret = usb_submit_urb(urb, GFP_ATOMIC);
	if (ret) {
		atomic_inc(&dev->tx_bulk_sub_fail);
		usb_unanchor_urb(urb);
		usb_free_urb(urb);	/* caller still owns @data */
		kfree(ctx);
		return ret;
	}
	atomic_inc(&dev->tx_bulk_sub);
	if (atomic_inc_return(&dev->tx_inflight) >= RF_2A4M1_TX_INFLIGHT_HI &&
	    dev->ndev && !netif_queue_stopped(dev->ndev)) {
		netif_stop_queue(dev->ndev);
		atomic_inc(&dev->tx_q_stops);
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Endpoint discovery: record the bulk IN/OUT addresses in enumeration order. */
/*
 * EVERY work item the driver queues is initialised HERE, in probe, before
 * rf_2a4m1_chip_init() runs. That is not tidiness, it is a bug fix with a name:
 * rf_2a4m1_usb_stat_start() is reached from chip_init -> rf_2a4m1_usb_rx_ensure(), and
 * dev->stat_work's INIT_DELAYED_WORK used to live in rf_2a4m1_usb_stat_init(), called only
 * from rf_2a4m1_cfg80211_register() -- which probe reaches AFTER chip_init. The kernel said so
 * at every insmod:
 *
 *   WARNING: CPU: 0 PID: 210 at kernel/workqueue.c:2530 __queue_delayed_work+0x130/0x168
 *   rf_2a4m1_usb_rx_ensure -> rf_2a4m1_chip_init -> rf_2a4m1_probe
 *
 * (kernel/workqueue.c:2530 in linux-6.18.y-lc is WARN_ON_ONCE(timer->function !=
 * delayed_work_timer_fn): the delayed work was queued before anyone initialised it). The
 * visible cost was not only the warning -- stat_work is what prints the periodic
 * `rx ladder tick:' RX census and what calls rf_2a4m1_drain_tx_status(), and on the boots
 * measured under it that worker never ran at all (IT-250: grep -c 'rx ladder tick' -> 0).
 *
 * So the rule is now: a work item is initialised once, in the probe-early set, and never
 * re-initialised from a runtime path -- INIT_DELAYED_WORK on a work that may be pending is its
 * own bug, which is what the start_ap path used to do on every AP start.
 *
 * The two exceptions, both checked rather than waved: connect_work and scan_work are initialised
 * in rf_2a4m1_cfg80211_register() BEFORE wiphy_register(), and every path that queues them is a
 * cfg80211 op, which cannot run against an unregistered wiphy. That is why the checker names
 * that function instead of banning it.
 */
static void rf_2a4m1_rx_work(struct work_struct *work);
static void rf_2a4m1_ap_tim_work_fn(struct work_struct *work);
static void rf_2a4m1_ap_ps_retry_fn(struct work_struct *work);
static void rf_2a4m1_ap_grp_dtim_fn(struct work_struct *work);
static void rf_2a4m1_ap_txstat_work_fn(struct work_struct *work);
static void rf_2a4m1_ba_ro_work(struct work_struct *work);
static void rf_2a4m1_tx_amsdu_work_fn(struct work_struct *work);
static int rf_2a4m1_usb_hw_data_tx_raw(struct rf_2a4m1_dev *dev, const u8 *eth,
				       unsigned int eth_len);

static bool rf_2a4m1_tx_amsdu = true;
module_param_named(tx_amsdu, rf_2a4m1_tx_amsdu, bool, 0644);
MODULE_PARM_DESC(tx_amsdu,
		 "Enable STA QoS-Data TX A-MSDU aggregation for small frames (default: 1)");

static void rf_2a4m1_ap_lmac_init_defaults(struct rf_2a4m1_lmac_cfg *lmac)
{
	memset(lmac, 0, sizeof(*lmac));
	lmac->slot_us = 9;
	/* Core order: BK(0), BE(1), VI(2), VO(3) */
	lmac->ac[0].aifsn = 7; lmac->ac[0].cw_min = 15; lmac->ac[0].cw_max = 1023; lmac->ac[0].txop = 0;
	lmac->ac[1].aifsn = 3; lmac->ac[1].cw_min = 15; lmac->ac[1].cw_max = 1023; lmac->ac[1].txop = 0;
	lmac->ac[2].aifsn = 2; lmac->ac[2].cw_min = 7;  lmac->ac[2].cw_max = 15;   lmac->ac[2].txop = 94;
	lmac->ac[3].aifsn = 2; lmac->ac[3].cw_min = 3;  lmac->ac[3].cw_max = 7;    lmac->ac[3].txop = 47;
}

int rf_2a4m1_usb_probe_setup(struct rf_2a4m1_dev *dev)
{
	struct usb_host_interface *alt = dev->intf->cur_altsetting;
	int i;

	init_usb_anchor(&dev->tx_anchor);
	skb_queue_head_init(&dev->rx_queue);
	__skb_queue_head_init(&dev->rx_up);
	skb_queue_head_init(&dev->napi_queue);
	INIT_WORK(&dev->rx_work, rf_2a4m1_rx_work);
	INIT_DELAYED_WORK(&dev->ba_ro_work, rf_2a4m1_ba_ro_work);
	INIT_DELAYED_WORK(&dev->roc_work, rf_2a4m1_roc_work);
	spin_lock_init(&dev->pno_lock);
	INIT_DELAYED_WORK(&dev->pno_work, rf_2a4m1_pno_work);
	spin_lock_init(&dev->wow_lock);
	mutex_init(&dev->ibss_lock);
	INIT_DELAYED_WORK(&dev->ibss_bcn_work, rf_2a4m1_ibss_bcn_work);
	mutex_init(&dev->mesh_lock);
	spin_lock_init(&dev->mesh_path_lock);
	spin_lock_init(&dev->tdls_lock);
	spin_lock_init(&dev->qos_map_lock);
	spin_lock_init(&dev->tx_amsdu_lock);
	spin_lock_init(&dev->aux_mon_lock);
	rf_2a4m1_multivif_init(&dev->mvif);
	dev->mvif_primary_id = -1;
	dev->mvif_mon_id = -1;
	INIT_DELAYED_WORK(&dev->tx_amsdu_work, rf_2a4m1_tx_amsdu_work_fn);
	INIT_DELAYED_WORK(&dev->mesh_bcn_work, rf_2a4m1_mesh_bcn_work);
	INIT_WORK(&dev->mesh_preq_work, rf_2a4m1_mesh_preq_work);
	dev->rx_ccmp_scratch = kmalloc(RF_2A4M1_RX_CCMP_SCRATCH_SZ, GFP_KERNEL);
	if (dev->rx_ccmp_scratch)
		dev->rx_ccmp_scratch_sz = RF_2A4M1_RX_CCMP_SCRATCH_SZ;
	rf_2a4m1_ht_rc_init(&dev->tx_rc, 7);
	rf_2a4m1_cqm_init(&dev->cqm);
	mutex_init(&dev->txpwr_lock);
	rf_2a4m1_txpwr_init(&dev->txpwr, 0, 20 * 4, 20 * 4);
	rf_2a4m1_pno_init(&dev->pno);
	rf_2a4m1_fw_wow_pat_init(&dev->wow, dev->macaddr.a);
	rf_2a4m1_ibss_init(&dev->ibss);
	rf_2a4m1_ap_lmac_init_defaults(&dev->ap_lmac);
	rf_2a4m1_rf_freq_cal_init(&dev->freq_cal, 0x20, 0, 0x5f, 2, 2);
	rf_2a4m1_rf_tssi_init(&dev->tssi_loop, 0, 256, -24, 0, 2, 0);
	spin_lock_init(&dev->ap_airtime_lock);
	rf_2a4m1_airtime_sched_init(&dev->ap_airtime, 0);
	spin_lock_init(&dev->survey_lock);
	rf_2a4m1_survey_init(&dev->survey);
	dev->tx_mcs_mask = 0xffu;
	dev->tx_legacy_mask = 0xfffu;
	dev->rts_threshold = 2347u;
	dev->sta_last_act_jiffies = jiffies;
	/* The AP-side items live here too, not in start_ap: they are queued from TX and
	 * PS paths (rf_2a4m1_ap_beacon_tim_update, the txrec drain, the PS retry) whose
	 * guards are data, not code, so "it can only happen once the AP is up" was a
	 * belief about a race, not an ordering. State that IS per-start (the txrec table,
	 * the tallies, the per-STA histograms) stays in start_ap, where it was. */
	INIT_WORK(&dev->ap_tim_work, rf_2a4m1_ap_tim_work_fn);
	INIT_DELAYED_WORK(&dev->ap_ps_retry_work, rf_2a4m1_ap_ps_retry_fn);
	INIT_DELAYED_WORK(&dev->ap_grp_dtim_work, rf_2a4m1_ap_grp_dtim_fn);
	INIT_DELAYED_WORK(&dev->ap_txstat_work, rf_2a4m1_ap_txstat_work_fn);
	/* Before anything that can queue it: chip_init reaches usb_rx_ensure ->
	 * usb_stat_start -> schedule_delayed_work(&dev->stat_work). */
	rf_2a4m1_usb_stat_init(dev);
	dev->n_in = dev->n_out = 0;
	for (i = 0; i < alt->desc.bNumEndpoints; i++) {
		struct usb_endpoint_descriptor *ep = &alt->endpoint[i].desc;

		if (!usb_endpoint_xfer_bulk(ep))
			continue;
		if (usb_endpoint_dir_in(ep)) {
			if (dev->n_in < RF_2A4M1_N_EP_IN)
				dev->in_eps[dev->n_in++] = ep->bEndpointAddress;
		} else {
			if (dev->n_out < RF_2A4M1_N_EP_OUT)
				dev->out_eps[dev->n_out++] = ep->bEndpointAddress;
		}
	}
	if (dev->n_in < 1 || dev->n_out < 1) {
		dev_err(dev->dev, "missing bulk endpoints (in=%d out=%d)\n",
			dev->n_in, dev->n_out);
		return -ENODEV;
	}
	dev_info(dev->dev, "endpoints: %d bulk-OUT, %d bulk-IN\n",
		 dev->n_out, dev->n_in);
	return 0;
}

/* ------------------------------------------------------------------ */
/* Firmware upload: FCE-DMA one <= MCU_FW_URB_MAX_PAYLOAD chunk to dst_addr. */
static int rf_2a4m1_dma_fw_chunk(struct rf_2a4m1_dev *dev, u8 *dbuf,
				 const u8 *data, u32 len, u32 dst_addr)
{
	u32 info = MT_TXD_INFO_D_PORT_CPU_TX | (len & 0xffffu);
	u32 rlen = rf_2a4m1_roundup4(len);
	int total = 4 + (int)rlen + 4;
	int sent = 0, ret;
	u32 idx;

	put_unaligned_le32(info, dbuf);
	memcpy(dbuf + 4, data, len);
	memset(dbuf + 4 + len, 0, 8);

	ret = rf_2a4m1_reg_write_fce(dev, MT_FCE_DMA_ADDR, dst_addr);
	if (ret < 0)
		return ret;
	ret = rf_2a4m1_reg_write_fce(dev, MT_FCE_DMA_LEN, rlen << 16);
	if (ret < 0)
		return ret;

	ret = rf_2a4m1_bulk_out(dev, RF_2A4M1_EP_OUT_CMD, dbuf, total, &sent);
	if (ret < 0) {
		dev_err(dev->dev, "fw dma bulk-out failed: %d\n", ret);
		return ret;
	}
	if (sent != total)
		dev_warn(dev->dev, "fw dma short xfer: %d != %d\n", sent, total);

	idx = rf_2a4m1_reg_read(dev, MT_TX_CPU_FROM_FCE_CPU_DESC_IDX) + 1;
	rf_2a4m1_reg_write(dev, MT_TX_CPU_FROM_FCE_CPU_DESC_IDX, idx);
	return 0;
}

static int rf_2a4m1_dma_fw(struct rf_2a4m1_dev *dev, u8 *dbuf,
			   const u8 *data, int len, u32 dst)
{
	while (len > 0) {
		int n = min(len, MCU_FW_URB_MAX_PAYLOAD);
		int ret = rf_2a4m1_dma_fw_chunk(dev, dbuf, data, n, dst);

		if (ret < 0)
			return ret;
		if (!rf_2a4m1_poll(dev, MT_MCU_COM_REG1, BIT(31), BIT(31), 500)) {
			dev_err(dev->dev, "fw dma COM_REG1 bit31 timeout @0x%x\n", dst);
			return -ETIMEDOUT;
		}
		data += n;
		len -= n;
		dst += n;
	}
	return 0;
}

/* ---- WLAN-core power-on / clock / PLL lock (init.c mt7601u_chip_onoff) ---- */
#define MT_CMB_CTRL			0x0020
#define MT_CMB_CTRL_XTAL_RDY		(1u << 22)
#define MT_CMB_CTRL_PLL_LD		(1u << 23)
#define MT_WLAN_FUN_CTRL		0x0080
#define MT_WLAN_FUN_CTRL_WLAN_EN	(1u << 0)
#define MT_WLAN_FUN_CTRL_WLAN_CLK_EN	(1u << 1)
#define MT_WLAN_FUN_CTRL_WLAN_RESET_RF	(1u << 2)
#define MT_WLAN_FUN_CTRL_WLAN_RESET	(1u << 3)
#define MT_WLAN_FUN_CTRL_FRC_WL_ANT_SEL	(1u << 5)
#define MT_WLAN_FUN_CTRL_GPIO_OUT_EN	0xff000000u

/*
 * Power on + reset-pulse + clock the WLAN core, then wait for the PLL/XTAL to
 * lock.  MUST run before firmware load and any MCU command: the MCU boots from
 * ILM (COM_REG0 == 1) without the WLAN clock, but a command that writes the
 * unclocked WLAN register/memory space (the first is BURST_WRITE to WCID mem)
 * stalls in the MCU and never emits CMD_DONE (the -110 cmd-resp silence).
 * Mainline keeps WLAN_CLK on for exactly this reason.
 */
static void rf_2a4m1_wlan_onoff_reset(struct rf_2a4m1_dev *dev)
{
	u32 v = rf_2a4m1_reg_read(dev, MT_WLAN_FUN_CTRL);
	int i, bad = 0, ok = 0;

	/* Force WLAN_EN + GPIO out-enable, then pulse RESET | RESET_RF. */
	v |= MT_WLAN_FUN_CTRL_GPIO_OUT_EN;
	v &= ~MT_WLAN_FUN_CTRL_FRC_WL_ANT_SEL;
	v |= MT_WLAN_FUN_CTRL_WLAN_EN;
	v |= MT_WLAN_FUN_CTRL_WLAN_RESET | MT_WLAN_FUN_CTRL_WLAN_RESET_RF;
	rf_2a4m1_reg_write(dev, MT_WLAN_FUN_CTRL, v);
	usleep_range(1000, 1500);
	v &= ~(MT_WLAN_FUN_CTRL_WLAN_RESET | MT_WLAN_FUN_CTRL_WLAN_RESET_RF);
	rf_2a4m1_reg_write(dev, MT_WLAN_FUN_CTRL, v);
	usleep_range(1000, 1500);

	/* Enable the WLAN clock, then poll CMB_CTRL for PLL/XTAL lock. */
	v |= MT_WLAN_FUN_CTRL_WLAN_EN | MT_WLAN_FUN_CTRL_WLAN_CLK_EN;
	rf_2a4m1_reg_write(dev, MT_WLAN_FUN_CTRL, v);
	usleep_range(1000, 1500);

	for (i = 0; i < 200; i++) {
		u32 c;

		if (rf_2a4m1_reg_read_st(dev, MT_CMB_CTRL, &c)) {
			if (++bad == 3)
				break;
		} else if ((c & MT_CMB_CTRL_XTAL_RDY) && (c & MT_CMB_CTRL_PLL_LD)) {
			ok = 1;
			break;
		}
		usleep_range(1000, 1500);
	}
	if (!ok)
		dev_warn(dev->dev, "WLAN PLL/XTAL not ready (CMB_CTRL=0x%08x)\n",
			 rf_2a4m1_reg_read(dev, MT_CMB_CTRL));
	else
		dev_info(dev->dev, "WLAN core enabled + clocked (PLL/XTAL locked)\n");
}

/*
 * Reimplements mt_load_firmware over kernel USB: the register setup, the
 * ILM/DLM FCE-DMA upload, the IVB push (DEV_MODE req 0x12 - starts the MCU),
 * and the COM_REG0==1 boot confirm.  fw is the mt76-container image
 * (32-B header + IVB + ILM[+DLM]).
 */
int rf_2a4m1_usb_load_firmware(struct rf_2a4m1_dev *dev,
			       const u8 *fw, size_t fw_len)
{
	u32 ilm_len_hdr, dlm_len, ilm_len;
	u16 build_ver, fw_ver;
	const u8 *ivb, *ilm;
	u8 *dbuf, *ivb_copy;
	int ret, i;

	if (fw_len < 32) {
		dev_err(dev->dev, "firmware too small (%zu)\n", fw_len);
		return -EINVAL;
	}
	ilm_len_hdr = get_unaligned_le32(fw + 0);
	dlm_len     = get_unaligned_le32(fw + 4);
	build_ver   = get_unaligned_le16(fw + 8);
	fw_ver      = get_unaligned_le16(fw + 10);
	if (ilm_len_hdr <= MT_MCU_IVB_SIZE) {
		dev_err(dev->dev, "bad ilm_len %u\n", ilm_len_hdr);
		return -EINVAL;
	}
	if (fw_len != 32u + ilm_len_hdr + dlm_len) {
		dev_err(dev->dev, "fw size %zu != 32+ilm(%u)+dlm(%u)\n",
			fw_len, ilm_len_hdr, dlm_len);
		return -EINVAL;
	}
	if (!rf_2a4m1_fw_hdr_accept(build_ver, fw_ver)) {
		dev_err(dev->dev,
			"refusing: firmware header mismatch (build_ver=0x%04x fw_ver=0x%04x, expected 0x%04x/0x%04x)\n",
			build_ver, fw_ver,
			RF_2A4M1_FW_BUILD_VER, RF_2A4M1_FW_VER);
		return -EKEYREJECTED;
	}
	ivb     = fw + 32;
	ilm     = fw + 32 + MT_MCU_IVB_SIZE;
	ilm_len = ilm_len_hdr - MT_MCU_IVB_SIZE;

	/* Power on + clock the WLAN core (PLL/XTAL lock) before any register setup
	 * or firmware upload -- without it the MCU boots from ILM but cannot execute
	 * commands touching the unclocked WLAN memory (the first BURST_WRITE stalls
	 * with no CMD_DONE).  Mirrors init.c mt7601u_chip_onoff (done as step 1). */
	rf_2a4m1_wlan_onoff_reset(dev);

	/* D2's FIRST call site: mainline checks ASIC-ready before it touches anything, including
	 * before mcu_init. This sample is taken pre-upload, so it says whether the register bus
	 * was answering at the moment we started trusting it. */
	rf_2a4m1_d2d3_probe(dev, "pre-fw-upload");

	/* ---- register setup ---- */
	rf_2a4m1_reg_write(dev, MT_USB_DMA_CFG,
			   MT_USB_DMA_CFG_RX_BULK_EN | MT_USB_DMA_CFG_TX_BULK_EN);

	if (rf_2a4m1_reg_read(dev, MT_MCU_COM_REG0) == 1) {
		dev_info(dev->dev, "MCU already running (warm) - reset + reload\n");
		rf_2a4m1_vendor_reset(dev);
		usleep_range(5000, 6000);
		rf_2a4m1_reg_write(dev, MT_MCU_COM_REG0, 0);
	}

	rf_2a4m1_reg_write(dev, 0x94c, 0);
	rf_2a4m1_reg_write(dev, MT_FCE_PSE_CTRL, 0);

	rf_2a4m1_vendor_reset(dev);
	usleep_range(5000, 6000);

	rf_2a4m1_reg_write(dev, 0xa44, 0);
	rf_2a4m1_reg_write(dev, 0x230, 0x84210);
	rf_2a4m1_reg_write(dev, 0x400, 0x80c00);
	rf_2a4m1_reg_write(dev, 0x800, 1);

	rf_2a4m1_reg_rmw(dev, MT_PBF_CFG, 0, MT_PBF_CFG_TXQ_EN);
	rf_2a4m1_reg_write(dev, MT_FCE_PSE_CTRL, 1);

	rf_2a4m1_reg_write(dev, MT_USB_DMA_CFG,
			   MT_USB_DMA_CFG_RX_BULK_EN | MT_USB_DMA_CFG_TX_BULK_EN);
	{
		u32 v = rf_2a4m1_reg_rmw(dev, MT_USB_DMA_CFG, 0,
					 MT_USB_DMA_CFG_TX_CLR);
		v &= ~MT_USB_DMA_CFG_TX_CLR;
		rf_2a4m1_reg_write(dev, MT_USB_DMA_CFG, v);
	}

	rf_2a4m1_reg_write(dev, MT_TX_CPU_FROM_FCE_BASE_PTR, 0x400230);
	rf_2a4m1_reg_write(dev, MT_TX_CPU_FROM_FCE_MAX_COUNT, 1);
	rf_2a4m1_reg_write(dev, MT_FCE_PDMA_GLOBAL_CONF, 0x44);
	rf_2a4m1_reg_write(dev, MT_FCE_SKIP_FS, 3);

	/* ---- upload ---- */
	dbuf = kmalloc(MCU_FW_URB_MAX_PAYLOAD + 12, GFP_KERNEL);
	if (!dbuf)
		return -ENOMEM;

	dev_info(dev->dev, "uploading ILM %u B -> 0x%x\n", ilm_len, MT_MCU_IVB_SIZE);
	ret = rf_2a4m1_dma_fw(dev, dbuf, ilm, (int)ilm_len, MT_MCU_IVB_SIZE);
	if (ret < 0)
		goto out;

	if (dlm_len) {
		dev_info(dev->dev, "uploading DLM %u B -> 0x%x\n",
			 dlm_len, MT_MCU_DLM_OFFSET);
		ret = rf_2a4m1_dma_fw(dev, dbuf, ilm + ilm_len, (int)dlm_len,
				      MT_MCU_DLM_OFFSET);
		if (ret < 0)
			goto out;
	}

	/* IVB last, via DEV_MODE req 0x12 - this starts the MCU. */
	ivb_copy = kmemdup(ivb, MT_MCU_IVB_SIZE, GFP_KERNEL);
	if (!ivb_copy) {
		ret = -ENOMEM;
		goto out;
	}
	ret = rf_2a4m1_vendor_request(dev, MT_VEND_DEV_MODE, USB_DIR_OUT,
				      0x12, 0, ivb_copy, MT_MCU_IVB_SIZE);
	kfree(ivb_copy);
	if (ret < 0) {
		dev_err(dev->dev, "IVB DEV_MODE failed: %d\n", ret);
		goto out;
	}

	/* Boot confirm: poll COM_REG0 == 1. */
	ret = -ETIMEDOUT;
	for (i = 100; i; i--) {
		if (rf_2a4m1_reg_read(dev, MT_MCU_COM_REG0) == 1) {
			ret = 0;
			break;
		}
		usleep_range(10000, 11000);
	}
	if (ret == 0) {
		dev_info(dev->dev, "MCU running - COM_REG0 == 1\n");
		dev->state = RF_2A4M1_STATE_FW_LOADED;
		rf_2a4m1_seq_arm(dev);
	} else {
		dev_err(dev->dev, "MCU boot timeout (COM_REG0=0x%x)\n",
			rf_2a4m1_reg_read(dev, MT_MCU_COM_REG0));
	}
out:
	kfree(dbuf);
	return ret;
}

/* ================================================================== */
/* MAC/BBP/RF chip bring-up.                                          */
/*                                                                    */
/* The register init sequence run once after the on-chip MCU firmware */
/* boots, so RX/TX carry real frames: the MAC CSR init-vals, the BBP  */
/* and RF register tables, the efuse (EEPROM) read, the per-channel RF */
/* program, and the MCU-run RF calibrations.  Register offsets, the    */
/* register-value tables, and the MCU command framing are the public   */
/* MediaTek MT7601U hardware map (as documented by the mainline        */
/* in-kernel mt7601u driver: init.c / phy.c / mcu.c / eeprom.c /       */
/* initvals.h / initvals_phy.h / regs.h).                             */
/*                                                                    */
/* The BBP and RF register files are reached through their direct CSR  */
/* bridges (MT_BBP_CSR_CFG / MT_RF_CSR_CFG); the initval tables that   */
/* mainline batches over the MCU RANDOM_WRITE command are written one  */
/* register at a time through those bridges here, for the same end     */
/* register state without the batched-command path.  The MCU command   */
/* path is used only where the operation is MCU-performed (Q_SELECT,   */
/* the RF calibrations, the BW filter, the WCID-table clear); it runs  */
/* synchronously at bring-up, before the async RX ring is armed, so    */
/* the command-response endpoint is quiescent.                        */
/* ================================================================== */

/* MAC CSRs. */
/*
 * ============ D2 / D3 (§9 IT-216): THE TWO ORDERING CHECKS MAINLINE HAS AND WE DO NOT ============
 *
 * §9 IT-205 recorded both as membership differences against mainline and neither has ever been
 * tested, because both were recorded while the PHY was known-broken. With the radio working
 * (§9 IT-214) the question is no longer "does this explain the deafness" -- it is whether either
 * check would ever have FIRED.
 *
 * ⚠️ SO THIS PROBE IS A READING, NOT A CHANGE. It adds neither check; it samples the registers
 * they test, at the points mainline tests them, and reports whether they would have passed. A
 * null result then MEANS something, which it would not if the purpose of each check were not
 * written down first:
 *
 *   D2  mt7601u_wait_asic_ready() polls MT_MAC_CSR0 until `val && ~val` -- i.e. until the value
 *       is neither 0x00000000 nor 0xffffffff -- 100 times at 10 us. It asserts THE MAC REGISTER
 *       BUS IS ANSWERING WITH REAL DATA; those two values are the classic dead-bus readings.
 *       Mainline calls it at probe, again before mcu_init, and a third time explicitly "after FW
 *       load". Our COM_REG0 == 1 poll is NOT this: it asserts the FIRMWARE BOOTED and wrote its
 *       liveness flag, which says nothing about whether the MAC register file responds.
 *
 *   D3  mt76_poll_msec(MT_MAC_STATUS, TX|RX, 0, 100) waits up to 100 ms for the MAC's TX and RX
 *       engines to report idle, between write_mac_initvals and init_bbp. It asserts THE MAC IS
 *       QUIESCED before BBP programming begins.
 *
 * Reported as raw values plus the verdict each check would have returned, so the reader is not
 * asked to apply the predicate by eye.
 */
#define MT_MAC_CSR0			0x1000
#define MT_MAC_STATUS			0x1200
#define MT_MAC_STATUS_TX		BIT(0)
#define MT_MAC_STATUS_RX		BIT(1)

#define MT_RF_BYPASS_0			0x0504
#define MT_RF_SETTING_0			0x050c
#define MT_MAC_SYS_CTRL			0x1004
#define MT_MAC_SYS_CTRL_RESET_CSR	BIT(0)
#define MT_MAC_SYS_CTRL_RESET_BBP	BIT(1)
#define MT_MAC_SYS_CTRL_ENABLE_TX	BIT(2)
#define MT_MAC_SYS_CTRL_ENABLE_RX	BIT(3)
#define MT_MAC_ADDR_DW0			0x1008
#define MT_MAC_ADDR_DW1			0x100c

/* Program MT_MAC_ADDR_DW0/DW1 and verify readback (PB2). */
int rf_2a4m1_usb_set_hw_mac(struct rf_2a4m1_dev *dev, const u8 *mac)
{
	u32 dw0, dw1, rb0, rb1;

	if (!dev || !mac)
		return -EINVAL;
	dw0 = get_unaligned_le32(mac);
	dw1 = (u32)mac[4] | ((u32)mac[5] << 8) | (0xffu << 16);
	rf_2a4m1_reg_write(dev, MT_MAC_ADDR_DW0, dw0);
	rf_2a4m1_reg_write(dev, MT_MAC_ADDR_DW1, dw1);
	rb0 = rf_2a4m1_reg_read(dev, MT_MAC_ADDR_DW0);
	rb1 = rf_2a4m1_reg_read(dev, MT_MAC_ADDR_DW1);
	if (rb0 != dw0 || (rb1 & 0xffffu) != (dw1 & 0xffffu)) {
		dev_err(dev->dev,
			"hw mac verify failed: wrote %08x/%04x read %08x/%04x\n",
			dw0, dw1 & 0xffffu, rb0, rb1 & 0xffffu);
		return -EIO;
	}
	return 0;
}
#define MT_WPDMA_GLO_CFG		0x0208
#define MT_WPDMA_GLO_CFG_TX_DMA_BUSY	BIT(1)
#define MT_WPDMA_GLO_CFG_RX_DMA_BUSY	BIT(3)
#define MT_USB_DMA_CFG_RX_BULK_AGG_EN	BIT(21)
#define MT_USB_DMA_CFG_UDMA_RX_WL_DROP	BIT(25)
#define MT_USB_AGGR_SIZE_LIMIT		28
#define MT_USB_AGGR_TIMEOUT		0x80
#define MT_BCN_OFFSET_BASE		0x041c
#define MT_BCN_BYPASS_MASK		0x108c
#define MT_AUX_CLK_CFG			0x120c
#define MT_US_CYC_CFG			0x02a4
#define MT_US_CYC_CNT			0x000000ffu
#define MT_TXOP_CTRL_CFG		0x1340
#define MT_BEACON_TIME_CFG		0x1114
#define MT_BEACON_TIME_CFG_MASK		0x001f0000u	/* TIMER_EN|SYNC|TBTT|BEACON_TX */
#define MT_BEACON_BASE			0xc000
#define MT_BEACON_SLOT_SIZE		512
#define MT_TXWI_FLAGS_NO_RATE_FALLBACK	BIT(13)
#define MT_TXWI_FLAGS_TS		BIT(3)	/* mt76x02_mac_write_txwi, beacon */
#define MT_BEACON_TIME_CFG_BEACON_TX	BIT(20)
#define MT_TBTT_SYNC_CFG		0x1118
#define MT_INT_TIMER_EN			0x112c
/* mt76x02_mac_setaddr: MBSS_MODE 3, MBEACON_N 7, MBSS_LOCAL_BIT. */
#define MT_MAC_BSSID_DW1_AP_MODE	((3u << 16) | (7u << 18) | BIT(21))
/* mt76x02u_pre_tbtt_work, beacon_data_count == 1. Clears bit 7, not bit 0. */
#define MT_BCN_BYPASS_ONE		(0xff00u | ~(0xff00u >> 1))
#define RF2A4M1_RX_FILTR_AP		0x00017f97u
#define MT_RX_STA_CNT0			0x1700
#define MT_RX_STA_CNT1			0x1704
#define MT_RX_STA_CNT2			0x1708
#define MT_TX_STA_CNT0			0x170c
#define MT_TX_STA_CNT1			0x1710
#define MT_TX_STA_CNT2			0x1714
/*
 * MAC TX-status report FIFO (MT_TX_STAT_FIFO @ 0x1718): a 32-bit MMIO register
 * that pops one TX-status report per read.  The MAC posts a report for every TX
 * frame whose TXWI carries a nonzero pktid (pktid 0 => no report); reading the
 * register returns the oldest report and consumes it, VALID clears when empty.
 * The decisive field is SUCCESS (BIT5): the frame's unicast RA (A1) ACK'd it.
 * Layout is the public MediaTek MT7601U hardware map (the mainline in-kernel
 * mt7601u driver: regs.h MT_TX_STAT_FIFO_* + mac.c mt7601u_mac_fetch_tx_status).
 */
#define MT_TX_STAT_FIFO			0x1718
#ifndef MT_TXS_FIFO_VALID
#define MT_TXS_FIFO_VALID		BIT(0)		/* slot carries a report */
#endif
#define MT_TXS_FIFO_PID_SHIFT		1		/* GENMASK(4,1): pktid cookie */
#define MT_TXS_FIFO_PID_MASK		0x0000001eu
#ifndef MT_TXS_FIFO_SUCCESS
#define MT_TXS_FIFO_SUCCESS		BIT(5)		/* frame was ACK'd */
#endif
#ifndef MT_TXS_FIFO_AGGR
#define MT_TXS_FIFO_AGGR		BIT(6)		/* reported aggregated */
#endif
#ifndef MT_TXS_FIFO_ACKREQ
#define MT_TXS_FIFO_ACKREQ		BIT(7)		/* an ACK was requested */
#endif
#define MT_TXS_FIFO_WCID_SHIFT		8		/* GENMASK(15,8): peer/WCID slot */
#define MT_TXS_FIFO_WCID_MASK		0x0000ff00u
#define MT_TXS_FIFO_RATE_SHIFT		16		/* GENMASK(31,16): rate word */

/*
 * The retry counter the report word does NOT carry (worklist C15, the hardware-retry
 * round). MT_TX_STAT_FIFO_EXT @ 0x1798 bits 7:0 is the MAC's own attempt count for the
 * frame the last MT_TX_STAT_FIFO pop returned (mainline regs.h MT_TX_STAT_FIFO_EXT /
 * MT_TX_STAT_FIFO_EXT_RETRY). Mainline never reads it and says why in tx.c: "Not having
 * to read EXT_FIFO has a nice effect of doubling the number of reports which can be
 * fetched. Also the vendor driver never uses the EXT_FIFO register so it may be
 * undertested." It then GUESSES the count by diffing a rate-encoded pktid against the
 * reported rate (mt7601u_tx_pktid_dec) — a trick this driver cannot copy, because our
 * pktid is a correlation cookie (0 disables reporting), not a rate.
 *
 * Consequence of "doubling the reports fetched": the EXT FIFO is popped by its own read,
 * so the two registers pair up BY ORDER. Reading EXT only for some of the reports would
 * desynchronise the pairing and attribute one frame's retry count to another. So when
 * txstat_ext is on, EVERY popped report gets its EXT read — no partial pairing.
 */
#define MT_TX_STAT_FIFO_EXT		0x1798
#define MT_TXS_EXT_RETRY_MASK		0xffu

/*
 * The retry-enabling MAC words. The init table writes these three ({0x134c,0x47d01f0f},
 * {0x1344,0x01092b20}, {0x1404,0x00000013} — usb.c init table, same values as upstream
 * mt7601u_initvals.h), and nothing else in this tree writes them. Reading them back is the
 * only way to know the retry limits were in force while a run was judged: a hardware
 * retransmission is a property of these words, not of our intent. Guarded because the
 * core's initvals.h defines the same names (#ifndef-guarded there too).
 */
#ifndef MT_TX_RETRY_CFG
#define MT_TX_RETRY_CFG			0x134c	/* retry limits (short/long) + RTS retry */
#endif
#ifndef MT_TX_RTS_CFG
#define MT_TX_RTS_CFG			0x1344	/* RTS enable/retry + protection rate */
#endif
#define MT_TX_RTS_CFG_THRESH_SHIFT	8u
#define MT_TX_RTS_CFG_THRESH_MASK	0x00ffff00u
#ifndef MT_AUTO_RSP_CFG
#define MT_AUTO_RSP_CFG			0x1404	/* auto-ACK reply enable per AC */
#endif

/*
 * TXWI len_ctl (__le16 @ offset 6): a 12-bit MPDU byte count + a 4-bit pktid in
 * bits 15:12.  Stamping a nonzero pktid is what makes the MAC post a TX-status
 * report for the frame (mainline mt7601u_tx_pktid_enc).  build_txwi already
 * stamps tp->pktid from the mt7601u len_ctl layout; the
 * cleartext class is tagged in op_tx via rf_2a4m1_txwi_set_pktid().
 */
#define MT_TXWI_OFF_LEN			6
#define MT_TXWI_LEN_PKTID_SHIFT		12
#ifndef MT_TXWI_LEN_PKTID_MASK
#define MT_TXWI_LEN_PKTID_MASK		0xf000u
#endif

/*
 * TX-status correlation pktids, one per frame class, so the FIFO drain can split
 * ACK success by class (4-bit field; 0 = no report).  CLEARTEXT is stamped in
 * op_tx onto the WIV=1 connect mgmt/EAPOL frames; ENCRYPTED and BOGUS are set by
 * their callers via tp->pktid.
 */
#define RF_2A4M1_PID_CLEARTEXT		1	/* WIV=1 connect mgmt / EAPOL       */
/* RF_2A4M1_PID_ENCRYPTED (2) is defined in rf-2a4m1.h */
#define RF_2A4M1_PID_BOGUS		3	/* WIV=0 frame to a bogus BSSID     */
#define RF_2A4M1_PID_INJECT		4	/* monitor injection; TX status     */
#define RF_2A4M1_PID_APMGMT		5	/* AP mgmt that waits for an ACK    */

/*
 * RXWI rxinfo status word (the first word of the RXWI). BIT(14) flags the 2
 * bytes of L2 padding the MAC inserts between a non-4-byte-aligned 802.11
 * header and the payload.
 */
#ifndef MT_RXINFO_L2PAD
#define MT_RXINFO_L2PAD			BIT(14)
#endif

#define MT_RX_FILTR_CFG			0x1400
#define MT_RX_FILTR_CFG_CRC_ERR		BIT(0)
#define MT_RX_FILTR_CFG_PHY_ERR		BIT(1)
#define MT_TX_BAND_CFG			0x132c
#define MT_TX_ALC_CFG_0			0x13b0
#define MT_TX_ALC_CFG_1			0x13b4
#define MT_TX_PWR_CFG_0			0x1314
#define MT_TX_PWR_CFG_1			0x1318
#define MT_TX_PWR_CFG_2			0x131c
#define MT_TX_PWR_CFG_3			0x1320
#define MT_TX_PWR_CFG_4			0x1324
#define MT_TX_PWR_CFG_7			0x13d4
#define MT_TX_PWR_CFG_9			0x13dc
#define MT_RF_PA_MODE_CFG0		0x121c
#define MT_RF_PA_MODE_CFG1		0x1220
#define MT_BKOFF_SLOT_CFG		0x1104
#define MT_XIFS_TIME_CFG		0x1100

/* efuse (EEPROM). */
#define MT_EFUSE_CTRL			0x0024
#define MT_EFUSE_CTRL_AOUT		0x0000003fu
#define MT_EFUSE_CTRL_MODE		0x000000c0u
#define MT_EFUSE_CTRL_AIN		0x03ff0000u
#define MT_EFUSE_CTRL_KICK		BIT(30)
#define MT_EFUSE_DATA_BASE		0x0028
#define MT_EE_MAC_ADDR			0x04
#define MT_EE_FREQ_OFFSET		0x3a
#define MT_EE_LNA_GAIN			0x44
#define MT_EE_RSSI_OFFSET		0x46
#define MT_EE_NIC_CONF_1		0x36
#define MT_EE_NIC_CONF_1_TEMP_TX_ALC	BIT(1)
#define MT_EE_NIC_CONF_1_TX_ALC_EN	BIT(13)
#define MT_EE_TX_TSSI_SLOPE		0x6e
#define MT_EE_TX_TSSI_OFFSET_GROUP	0x6f
#define MT_EE_REF_TEMP			0xd1
#define MT_TX_ALC_CFG_1_TEMP_COMP	0x3fu		/* GENMASK(5, 0) */
#define MT_EE_TX_POWER_OFFSET		0x52
#define MT_EE_TX_POWER_BYRATE_BASE	0xde
#define MT_EEPROM_SIZE			256
#define MT_DEFAULT_TX_POWER		6

/* BBP / RF direct CSR bridges. */
#define MT_RF_CSR_CFG			0x0500
#define MT_RF_CSR_CFG_KICK		BIT(31)
#define MT_RF_CSR_CFG_WR		BIT(30)
#define MT_BBP_CSR_CFG			0x101c
#define MT_BBP_CSR_CFG_BUSY		BIT(17)
#define MT_BBP_CSR_CFG_READ		BIT(16)
#define MT_BBP_CSR_CFG_RW		BIT(19)

/* WCID address CAM (per-peer TA match). */
#define MT_WCID_ADDR_BASE		0x1800
#define MT_WCID_ADDR(i)			(MT_WCID_ADDR_BASE + (i) * 8)
#define MT_SKEY_MODE_BASE_0		0xb000
#define MT_WCID_ATTR_BASE		0xa800

/*
 * HW crypto key table (mainline mt7601u regs.h / mac.c). The MT7601U CCMP engine
 * is keyed per-WCID: with a pairwise key in slot n + the peer MAC in the address
 * CAM, the chip auto-inserts the CCMP header (IV/EIV from its own PN) + encrypts
 * on TX (TXWI.wcid == n, DMA WIV=0), and auto-decrypts + strips IV/MIC on RX for
 * a Protected frame whose TA matches (RXINFO.DECRYPT). Group-addressed frames use
 * the shared key table (MT_SKEY) indexed by (BSS, KeyID). The BSSID (MYBSS)
 * filter is the gate the RX crypto engine needs before it does the key lookup.
 */
#define MT_WCID_KEY_BASE		0x8000
#define MT_WCID_KEY(i)			(MT_WCID_KEY_BASE + (i) * 32)
#define MT_WCID_IV_BASE			0xa000
#define MT_WCID_IV(i)			(MT_WCID_IV_BASE + (i) * 8)
#define MT_WCID_ATTR(i)			(MT_WCID_ATTR_BASE + (i) * 4)
#define MT_WCID_ATTR_PAIRWISE		BIT(0)
#define MT_WCID_ATTR_PKEY_MODE_SHIFT	1		/* GENMASK(3,1): cipher */
#define MT_WCID_DROP_BASE		0x106c
#define MT_WCID_DROP(i)			(MT_WCID_DROP_BASE + ((i) >> 5) * 4)
#define MT_WCID_DROP_MASK(i)		(1u << ((i) % 32))
#define MT_CIPHER_AES_CCMP		4
#define MT_CIPHER_BIP_CMAC		6	/* 00-0f-ac:6, AES-128-CMAC */
#define MT_CIPHER_GCMP			8	/* 00-0f-ac:8, AES-128-GCMP (host SW) */
#define MT_CIPHER_GCMP_256		9	/* 00-0f-ac:9, AES-256-GCMP (host SW) */
#define MT_CIPHER_BIP_GMAC_128		11	/* 00-0f-ac:11, AES-128-GMAC */
#define MT_CIPHER_BIP_GMAC_256		12	/* 00-0f-ac:12, AES-256-GMAC */
#define MT_CIPHER_BIP_CMAC_256		13	/* 00-0f-ac:13, AES-256-CMAC */
#define MT_MAC_BSSID_DW0		0x1010
#define MT_MAC_BSSID_DW1		0x1014
#define MT_SKEY_BASE_0			0xac00
#define MT_SKEY(bss, idx)		(MT_SKEY_BASE_0 + (4 * (bss) + (idx)) * 32)
#define MT_SKEY_MODE_0(bss)		(MT_SKEY_MODE_BASE_0 + (((bss) / 2) << 2))
#define MT_SKEY_MODE_MASK		0xfu
#define MT_SKEY_MODE_SHIFT(bss, idx)	(4 * ((idx) + 4 * ((bss) & 1)))
#define RF_2A4M1_HW_WCID		1	/* STA pairwise/data WCID slot */

/* RXWI rxinfo (first le32) HW-decrypt status bits (mainline mt7601u mac.h). */
#ifndef MT_RXINFO_ICVERR
#define MT_RXINFO_ICVERR		BIT(9)
#endif
#ifndef MT_RXINFO_MICERR
#define MT_RXINFO_MICERR		BIT(10)
#endif
#ifndef MT_RXINFO_DECRYPT
#define MT_RXINFO_DECRYPT		BIT(16)
#endif
#define MT_RXINFO_PN_LEN		GENMASK(21, 19)

/* MCU inband command framing. */
#define MT_MCU_MEMMAP_WLAN		0x00410000u
/* D1: the two other MCU address spaces, from mainline mcu.h. The MCU decodes the space from
 * the top bits of the address, which is why a RANDOM_WRITE can reach BBP and RF at all. */
#define MT_MCU_MEMMAP_BBP		0x40000000u
#define MT_MCU_MEMMAP_RF		0x80000000u

/*
 * ---- THE CANONICAL BBP/RF ADDRESS COMPOSERS (host side), 2026-09-05 ----
 *
 * These MIRROR the firmware's FW_BBP_ADDR_COMPOSE / FW_RF_ADDR_COMPOSE. A GPL kernel module
 * cannot include that proprietary firmware header, so the wire format is written down twice --
 * which is the exact condition that produced §9 IT-211 (host composed the RF bank at bit 16,
 * firmware decoded it at bit 6, every RF write landed in bank 0 and the bank-4 reg-13 write
 * killed the chip) and §9 IT-251 (a THIRD copy inside the firmware's own cal plane, created by
 * IT-211's fix). What changes is that the two copies are now each a single named macro with a
 * build-time value gate, and a source-level audit (in `make -C
 * tests check`) parses BOTH files and fails if they ever compose different words. Duplication
 * that is CHECKED is a different thing from duplication that is agreed by eye.
 *
 * BBP: the register number is the low byte and there is nothing above it -- MT_BBP_CSR_CFG's
 * REG_NUM field is GENMASK(15,8), 8 bits, so registers >= 0x100 do not exist. Composed WITHOUT a
 * mask deliberately: the firmware refuses an out-of-range address, and a mask here would fold it
 * into a different, legal register before the refusal could ever happen.
 *
 * RF: bank at [19:16], reg at [5:0] -- mainline initvals_phy.h:11.
 */
#define MT_MCU_BBP_ADDR(reg)		(MT_MCU_MEMMAP_BBP | (u32)(reg))
#define MT_MCU_RF_ADDR(bank, reg)	(MT_MCU_MEMMAP_RF | ((u32)(bank) << 16) | (u32)(reg))

/* 🔒 Value-identity gate, the same arms as fw_fce.h's. A round-trip assert cannot live here
 * (the host never decodes) and could not see the defect anyway: the firmware's decoder masks
 * 0xff, so a masking and a non-masking composer round-trip identically. The composed WORD is
 * the only thing that distinguishes them, so that is what is asserted. */
static_assert(MT_MCU_BBP_ADDR(66)     == 0x40000042u, "BBP addr composition drifted");
static_assert(MT_MCU_BBP_ADDR(0xff)   == 0x400000ffu, "BBP addr composition drifted");
static_assert(MT_MCU_BBP_ADDR(0x100)  == 0x40000100u, "BBP composer must not mask to 8 bits");
static_assert(MT_MCU_BBP_ADDR(0x142)  == 0x40000142u, "BBP composer must not mask to 8 bits");
static_assert(MT_MCU_RF_ADDR(4, 13)   == 0x8004000du, "RF addr composition drifted");
static_assert(MT_MCU_RF_ADDR(15, 63)  == 0x800f003fu, "RF addr composition drifted");
static_assert(MT_MCU_RF_ADDR(0, 0)    == 0x80000000u, "RF addr composition drifted");

#define MT_MCU_INBAND_MAX_LEN		192
#define MT_TXD_CMD_INFO_SEQ_SHIFT	16
#define MT_TXD_CMD_INFO_TYPE_SHIFT	20
#define MT_TXD_INFO_TYPE_SHIFT		30
#define MT_INFO_DMA_COMMAND		1
#define MT_RXD_CMD_INFO_CMD_SEQ_SHIFT	16
#define MT_RXD_CMD_INFO_EVT_TYPE_SHIFT	20
#define MT_EVT_CMD_DONE			0
#define MT_CMD_FUN_SET_OP		1
#define MT_CMD_BURST_WRITE		8
#define MT_CMD_RANDOM_WRITE		12	/* 0x0c -- D1; the command stock issues 72 of */
#define MT_CMD_CALIBRATION_OP		31

/* MCU calibration ids. */
enum { MCU_CAL_R = 1, MCU_CAL_DCOC, MCU_CAL_LC, MCU_CAL_LOFT, MCU_CAL_TXIQ,
       MCU_CAL_BW, MCU_CAL_DPD, MCU_CAL_RXIQ, MCU_CAL_TXDCOC };

/*
 * Ordered host→chip trace. Same line grammar as the U-Boot seqtrace.
 * Armed when the MCU is running. Stops at the first MAC_SYS_CTRL write
 * that enables RX after the first channel program returns. CSR-bridge
 * and in-band DMA doorbell writes that implement a logged BBP, RF, or
 * MCU access are not logged a second time.
 */
#define RF_2A4M1_SEQ_N		2048
#define RF_2A4M1_SEQ_SZ		(128 * 1024)

enum {
	RF_2A4M1_SEQ_MAC = 1,
	RF_2A4M1_SEQ_BBP,
	RF_2A4M1_SEQ_RF,
	RF_2A4M1_SEQ_MCU,
	RF_2A4M1_SEQ_BURST,
	RF_2A4M1_SEQ_MARK,
};

enum {
	RF_2A4M1_SEQ_MARK_MCU = 1,
	RF_2A4M1_SEQ_MARK_CH,
	RF_2A4M1_SEQ_MARK_CH_END,
	RF_2A4M1_SEQ_MARK_RX,
};

struct rf_2a4m1_seqev {
	u32 dt_us;
	u8 kind;
	u8 a;
	u8 pad[2];
	u32 v0;
	u32 v1;
};

static struct rf_2a4m1_seqev rf_2a4m1_seq_ev[RF_2A4M1_SEQ_N];
static unsigned int rf_2a4m1_seq_n;
static int rf_2a4m1_seq_nest;
static bool rf_2a4m1_seq_on, rf_2a4m1_seq_past_ch, rf_2a4m1_seq_ch_begun;
static bool rf_2a4m1_seq_dumped, rf_2a4m1_seq_trunc, rf_2a4m1_seq_ready;
static u64 rf_2a4m1_seq_last_us;
static char *rf_2a4m1_seq_buf;
static size_t rf_2a4m1_seq_len;
static struct proc_dir_entry *rf_2a4m1_seq_pde;
static const char rf_2a4m1_seq_open_msg[] = "seqtrace open\n";

static void rf_2a4m1_seq_publish(struct rf_2a4m1_dev *dev);

static void rf_2a4m1_seq_push(u8 kind, u8 a, u32 v0, u32 v1, bool stamp)
{
	struct rf_2a4m1_seqev *e;
	u32 dt = 0;

	if (!rf_2a4m1_seq_on)
		return;
	if (stamp) {
		u64 now = div_u64(ktime_get_ns(), NSEC_PER_USEC);

		if (rf_2a4m1_seq_last_us) {
			u64 d = now > rf_2a4m1_seq_last_us ?
				now - rf_2a4m1_seq_last_us : 0;

			dt = d > 0xffffffffull ? 0xffffffffu : (u32)d;
		}
		rf_2a4m1_seq_last_us = now;
	}
	if (rf_2a4m1_seq_n >= RF_2A4M1_SEQ_N) {
		rf_2a4m1_seq_trunc = true;
		return;
	}
	e = &rf_2a4m1_seq_ev[rf_2a4m1_seq_n++];
	e->dt_us = dt;
	e->kind = kind;
	e->a = a;
	e->v0 = v0;
	e->v1 = v1;
}

static char *rf_2a4m1_seq_put(char *p, char *end, const char *fmt, ...)
{
	va_list ap;
	int n;

	if (p >= end)
		return end;
	va_start(ap, fmt);
	n = vsnprintf(p, end - p, fmt, ap);
	va_end(ap);
	if (n < 0 || (size_t)n >= (size_t)(end - p))
		return end;
	return p + n;
}

static char *rf_2a4m1_seq_line(char *p, char *end, const struct rf_2a4m1_seqev *e)
{
	static const char * const marks[] = {
		"?", "mcu", "ch", "ch-end", "rx",
	};

	switch (e->kind) {
	case RF_2A4M1_SEQ_MAC:
		return rf_2a4m1_seq_put(p, end, "%u mac %08x %08x\n",
					e->dt_us, e->v0, e->v1);
	case RF_2A4M1_SEQ_BBP:
		return rf_2a4m1_seq_put(p, end, "%u bbp %u %u\n",
					e->dt_us, e->v0, e->v1);
	case RF_2A4M1_SEQ_RF:
		return rf_2a4m1_seq_put(p, end, "%u rf %u %u %u\n",
					e->dt_us, e->a, e->v0, e->v1);
	case RF_2A4M1_SEQ_MCU:
		return rf_2a4m1_seq_put(p, end, "%u mcu %u %08x %08x\n",
					e->dt_us, e->a, e->v0, e->v1);
	case RF_2A4M1_SEQ_BURST:
		return rf_2a4m1_seq_put(p, end, "%u burst %08x %u\n",
					e->dt_us, e->v0, e->v1);
	case RF_2A4M1_SEQ_MARK:
		return rf_2a4m1_seq_put(p, end, "%u mark %s\n", e->dt_us,
					e->a < ARRAY_SIZE(marks) ? marks[e->a] : "?");
	default:
		return p;
	}
}

static ssize_t rf_2a4m1_seq_read(struct file *file, char __user *buf,
				 size_t count, loff_t *ppos)
{
	if (!rf_2a4m1_seq_ready || !rf_2a4m1_seq_buf)
		return simple_read_from_buffer(buf, count, ppos,
					       rf_2a4m1_seq_open_msg,
					       sizeof(rf_2a4m1_seq_open_msg) - 1);
	return simple_read_from_buffer(buf, count, ppos, rf_2a4m1_seq_buf,
				       rf_2a4m1_seq_len);
}

RF_2A4M1_PROC_READ(rf_2a4m1_seq_ops, rf_2a4m1_seq_read);

static void rf_2a4m1_seq_publish(struct rf_2a4m1_dev *dev)
{
	char *p, *end;
	unsigned int i;

	if (rf_2a4m1_seq_dumped)
		return;
	rf_2a4m1_seq_dumped = true;
	rf_2a4m1_seq_on = false;
	dev_info(dev->dev, "seqtrace end n=%u trunc=%u\n",
		 rf_2a4m1_seq_n, rf_2a4m1_seq_trunc ? 1 : 0);
	if (!rf_2a4m1_seq_buf)
		rf_2a4m1_seq_buf = vmalloc(RF_2A4M1_SEQ_SZ);
	if (!rf_2a4m1_seq_buf) {
		dev_err(dev->dev, "seqtrace alloc failed\n");
		return;
	}
	p = rf_2a4m1_seq_buf;
	end = p + RF_2A4M1_SEQ_SZ;
	p = rf_2a4m1_seq_put(p, end, "seqtrace begin\n");
	for (i = 0; i < rf_2a4m1_seq_n && p < end; i++)
		p = rf_2a4m1_seq_line(p, end, &rf_2a4m1_seq_ev[i]);
	p = rf_2a4m1_seq_put(p, end, "seqtrace end n=%u trunc=%u\n",
			     rf_2a4m1_seq_n, rf_2a4m1_seq_trunc ? 1 : 0);
	if (p >= end) {
		rf_2a4m1_seq_len = 0;
		dev_err(dev->dev, "seqtrace text truncated\n");
		return;
	}
	rf_2a4m1_seq_len = p - rf_2a4m1_seq_buf;
	if (!rf_2a4m1_seq_pde)
		rf_2a4m1_seq_pde = proc_create("rf2a4m1-seq", 0444, NULL,
					       &rf_2a4m1_seq_ops);
	if (!rf_2a4m1_seq_pde) {
		dev_err(dev->dev, "seqtrace proc create failed\n");
		return;
	}
	rf_2a4m1_seq_ready = true;
}

static void rf_2a4m1_seq_arm(struct rf_2a4m1_dev *dev)
{
	if (!rf2a4m1_debug_trace)
		return;
	rf_2a4m1_seq_n = 0;
	rf_2a4m1_seq_nest = 0;
	rf_2a4m1_seq_on = true;
	rf_2a4m1_seq_past_ch = false;
	rf_2a4m1_seq_ch_begun = false;
	rf_2a4m1_seq_dumped = false;
	rf_2a4m1_seq_trunc = false;
	rf_2a4m1_seq_ready = false;
	rf_2a4m1_seq_last_us = 0;
	rf_2a4m1_seq_push(RF_2A4M1_SEQ_MARK, RF_2A4M1_SEQ_MARK_MCU, 0, 0, false);
	rf_2a4m1_seq_last_us = div_u64(ktime_get_ns(), NSEC_PER_USEC);
	if (!rf_2a4m1_seq_pde)
		rf_2a4m1_seq_pde = proc_create("rf2a4m1-seq", 0444, NULL,
					       &rf_2a4m1_seq_ops);
	(void)dev;
}

static void rf_2a4m1_seq_nest_add(int delta)
{
	rf_2a4m1_seq_nest += delta;
}

static void rf_2a4m1_seq_nest_cleanup(int *held)
{
	if (held && *held)
		rf_2a4m1_seq_nest_add(-*held);
}

static void rf_2a4m1_seq_ch_begin(void)
{
	if (!rf_2a4m1_seq_on || rf_2a4m1_seq_ch_begun)
		return;
	rf_2a4m1_seq_ch_begun = true;
	rf_2a4m1_seq_push(RF_2A4M1_SEQ_MARK, RF_2A4M1_SEQ_MARK_CH, 0, 0, false);
}

static void rf_2a4m1_seq_ch_end(void)
{
	if (!rf_2a4m1_seq_on || rf_2a4m1_seq_past_ch || !rf_2a4m1_seq_ch_begun)
		return;
	rf_2a4m1_seq_past_ch = true;
	rf_2a4m1_seq_push(RF_2A4M1_SEQ_MARK, RF_2A4M1_SEQ_MARK_CH_END, 0, 0,
			  false);
}

static void rf_2a4m1_seq_mac(struct rf_2a4m1_dev *dev, u32 offset, u32 val)
{
	if (!rf_2a4m1_seq_on || rf_2a4m1_seq_nest)
		return;
	if (offset == MT_BBP_CSR_CFG || offset == MT_RF_CSR_CFG)
		return;
	rf_2a4m1_seq_push(RF_2A4M1_SEQ_MAC, 0, offset, val, true);
	if (rf_2a4m1_seq_past_ch && offset == MT_MAC_SYS_CTRL &&
	    (val & MT_MAC_SYS_CTRL_ENABLE_RX)) {
		rf_2a4m1_seq_push(RF_2A4M1_SEQ_MARK, RF_2A4M1_SEQ_MARK_RX,
				  0, 0, false);
		rf_2a4m1_seq_on = false;
		rf_2a4m1_seq_publish(dev);
	}
}

static void rf_2a4m1_seq_bbp(struct rf_2a4m1_dev *dev, u32 reg, u32 val)
{
	(void)dev;
	if (!rf_2a4m1_seq_on || rf_2a4m1_seq_nest)
		return;
	rf_2a4m1_seq_push(RF_2A4M1_SEQ_BBP, 0, reg, val, true);
}

static void rf_2a4m1_seq_rf(struct rf_2a4m1_dev *dev, u8 bank, u8 reg, u32 val)
{
	(void)dev;
	if (!rf_2a4m1_seq_on || rf_2a4m1_seq_nest)
		return;
	rf_2a4m1_seq_push(RF_2A4M1_SEQ_RF, bank, reg, val, true);
}

static void rf_2a4m1_seq_mcu(struct rf_2a4m1_dev *dev, u8 cmd,
			     const void *data, int len)
{
	const u8 *p = data;
	int i, n;

	if (!rf_2a4m1_seq_on || rf_2a4m1_seq_nest)
		return;
	if (!p || len < 0)
		len = 0;
	if (cmd == MT_CMD_RANDOM_WRITE) {
		n = len / 8;
		for (i = 0; i < n; i++) {
			u32 addr = get_unaligned_le32(p + i * 8);
			u32 val = get_unaligned_le32(p + i * 8 + 4);
			u32 top = addr & 0xf0000000u;

			if (top == MT_MCU_MEMMAP_RF)
				rf_2a4m1_seq_rf(dev, (addr >> 16) & 0xf,
						addr & 0xff, val);
			else if (top == MT_MCU_MEMMAP_BBP)
				rf_2a4m1_seq_bbp(dev, addr & 0xffffu, val);
			else {
				u32 off = addr;

				if (off >= MT_MCU_MEMMAP_WLAN &&
				    off < MT_MCU_MEMMAP_WLAN + 0x10000u)
					off -= MT_MCU_MEMMAP_WLAN;
				rf_2a4m1_seq_mac(dev, off, val);
			}
		}
		return;
	}
	if (cmd == MT_CMD_BURST_WRITE) {
		u32 addr = len >= 4 ? get_unaligned_le32(p) : 0;
		u32 nwords = len >= 4 ? (u32)(len / 4 - 1) : 0;

		rf_2a4m1_seq_push(RF_2A4M1_SEQ_BURST, 0, addr, nwords, true);
		return;
	}
	rf_2a4m1_seq_push(RF_2A4M1_SEQ_MCU, cmd,
			  len >= 4 ? get_unaligned_le32(p) : 0,
			  len >= 8 ? get_unaligned_le32(p + 4) : 0, true);
}

/* Register-pair table element types. */
struct rf_2a4m1_mac_rp { u16 reg; u32 val; };
struct rf_2a4m1_bbp_rp { u8 reg; u8 val; };
struct rf_2a4m1_rf_rp  { u8 bank, reg, val; };

/* Power-on MAC/BBP/RF register sequences expanded from shared mt7601u_initvals.h. */
#define RF_2A4M1_IV2(r, v)    { (r), (v) },
#define RF_2A4M1_IV3(b, r, v) { (b), (r), (v) },
static const struct rf_2a4m1_mac_rp rf_2a4m1_mac_common[] = {
	MT7601U_MAC_COMMON_VALS(RF_2A4M1_IV2)
};
static const struct rf_2a4m1_mac_rp rf_2a4m1_mac_chip[] = {
	MT7601U_MAC_CHIP_VALS(RF_2A4M1_IV2)
};
static const struct rf_2a4m1_bbp_rp rf_2a4m1_bbp_common[] = {
	MT7601U_BBP_COMMON_VALS(RF_2A4M1_IV2)
};
static const struct rf_2a4m1_bbp_rp rf_2a4m1_bbp_chip[] = {
	MT7601U_BBP_CHIP_VALS(RF_2A4M1_IV2)
};
static const struct rf_2a4m1_rf_rp rf_2a4m1_rf_central[] = {
	MT7601U_RF_CENTRAL(RF_2A4M1_IV3)
};
static const struct rf_2a4m1_rf_rp rf_2a4m1_rf_channel[] = {
	MT7601U_RF_CHANNEL(RF_2A4M1_IV3)
};
static const struct rf_2a4m1_rf_rp rf_2a4m1_rf_vga[] = {
	MT7601U_RF_VGA(RF_2A4M1_IV3)
};
#undef RF_2A4M1_IV2
#undef RF_2A4M1_IV3

/* ---- bulk-IN (used only for MCU command-response at bring-up) ---- */
static int rf_2a4m1_bulk_in(struct rf_2a4m1_dev *dev, int ep_idx,
			    void *buf, int len, int *got, int timeout_ms)
{
	unsigned int pipe;

	if (ep_idx >= dev->n_in)
		return -EINVAL;
	pipe = usb_rcvbulkpipe(dev->udev,
			       dev->in_eps[ep_idx] & USB_ENDPOINT_NUMBER_MASK);
	return usb_bulk_msg(dev->udev, pipe, buf, len, got, timeout_ms);
}

/* ---- small transforms ---- */
static int rf_2a4m1_s6_to_int(u32 reg)
{ int s6 = reg & 0x3f; if (s6 & 0x20) s6 -= 0x40; return s6; }
static u32 rf_2a4m1_int_to_s6(int val)
{ if (val < -0x20) return 0x20; if (val > 0x1f) return 0x1f; return (u32)val & 0x3f; }
static s8 rf_2a4m1_ee_field(u8 v) { return v == 0xff ? 0 : (s8)v; }

/* ---- BBP / RF direct CSR access (mirrors mt7601u_{bbp,rf}_{rr,wr}) ---- */

/* §9 IT-214 mode 3: the MCU single-pair writers, defined beside the table writers below.
 * Forward-declared so the runtime primitives here can route through them. */
static int rf_2a4m1_mcu_wr_bbp_one(struct rf_2a4m1_dev *dev, u8 reg, u8 val);
static int rf_2a4m1_mcu_wr_rf_one(struct rf_2a4m1_dev *dev, u8 bank, u8 reg, u8 val);

/* Counts one BBP op while bbp_acct is armed. A negative rc is a failed
 * write, a busy-poll timeout, or a CSR echo mismatch. The first five
 * failures are printed; the rest only move the counters. */
static void rf_2a4m1_bbp_note(struct rf_2a4m1_dev *dev, bool wr, u8 reg, int rc)
{
	if (!dev->bbp_acct)
		return;
	if (wr)
		dev->bbp_wr_n++;
	else
		dev->bbp_rd_n++;
	if (rc >= 0)
		return;
	if (wr)
		dev->bbp_wr_err++;
	else
		dev->bbp_rd_err++;
	if (dev->bbp_err_logged >= 5)
		return;
	dev->bbp_err_logged++;
	dev_err(dev->dev, "bbperr n=%u op=%s reg=%u rc=%d\n",
		dev->bbp_err_logged, wr ? "wr" : "rd", reg, rc);
}

static int __rf_2a4m1_bbp_wr_locked(struct rf_2a4m1_dev *dev, u8 reg, u8 val)
{
	int rc;

	rf_2a4m1_seq_bbp(dev, reg, val);
	rf_2a4m1_seq_nest_add(1);
	if (rf2a4m1_runtime_via_mcu())			/* mode 3: MCU RANDOM_WRITE */
		rc = rf_2a4m1_mcu_wr_bbp_one(dev, reg, val);
	else if (!rf_2a4m1_poll(dev, MT_BBP_CSR_CFG, MT_BBP_CSR_CFG_BUSY, 0, 1000))
		rc = -ETIMEDOUT;
	else
		rc = rf_2a4m1_reg_write(dev, MT_BBP_CSR_CFG,
			(u32)val | ((u32)reg << 8) | MT_BBP_CSR_CFG_RW |
			MT_BBP_CSR_CFG_BUSY);
	rf_2a4m1_seq_nest_add(-1);
	rf_2a4m1_bbp_note(dev, true, reg, rc);
	return rc;
}

static int rf_2a4m1_bbp_wr(struct rf_2a4m1_dev *dev, u8 reg, u8 val)
{
	int rc;

	mutex_lock(&dev->bbp_rf_lock);
	rc = __rf_2a4m1_bbp_wr_locked(dev, reg, val);
	mutex_unlock(&dev->bbp_rf_lock);
	return rc;
}

static int __rf_2a4m1_bbp_rr_locked(struct rf_2a4m1_dev *dev, u8 reg)
{
	u32 r;
	int rc;

	if (!rf_2a4m1_poll(dev, MT_BBP_CSR_CFG, MT_BBP_CSR_CFG_BUSY, 0, 1000))
		rc = -ETIMEDOUT;
	else {
		rf_2a4m1_reg_write(dev, MT_BBP_CSR_CFG, ((u32)reg << 8) |
			MT_BBP_CSR_CFG_RW | MT_BBP_CSR_CFG_BUSY | MT_BBP_CSR_CFG_READ);
		if (!rf_2a4m1_poll(dev, MT_BBP_CSR_CFG, MT_BBP_CSR_CFG_BUSY, 0, 1000))
			rc = -ETIMEDOUT;
		else {
			r = rf_2a4m1_reg_read(dev, MT_BBP_CSR_CFG);
			if (((r >> 8) & 0xff) == reg)
				rc = (int)(r & 0xff);
			else
				rc = -EIO;
		}
	}
	rf_2a4m1_bbp_note(dev, false, reg, rc);
	return rc;
}

static int rf_2a4m1_bbp_rr(struct rf_2a4m1_dev *dev, u8 reg)
{
	int rc;

	mutex_lock(&dev->bbp_rf_lock);
	rc = __rf_2a4m1_bbp_rr_locked(dev, reg);
	mutex_unlock(&dev->bbp_rf_lock);
	return rc;
}

static int rf_2a4m1_bbp_rmw(struct rf_2a4m1_dev *dev, u8 reg, u8 mask, u8 val)
{
	int r;

	mutex_lock(&dev->bbp_rf_lock);
	r = __rf_2a4m1_bbp_rr_locked(dev, reg);
	if (r >= 0)
		r = __rf_2a4m1_bbp_wr_locked(dev, reg, (u8)(val | ((u8)r & ~mask)));
	mutex_unlock(&dev->bbp_rf_lock);
	return r;
}

/*
 * §9 IT-259's experiment. See the bridgefit module-param comment for the
 * candidate and why r66 must not be the target.
 *
 * The two threshold values are the point: 0x20 is the smallest value with any
 * surviving bit under `v >> 5`, and 0x1f the largest with none. If 0x1f reads
 * back 0x00 and 0x20 reads back 0x01, the shift is established and IT-209's
 * 119 zero registers are explained outright. 0x99 and 0x46 replicate IT-218's
 * own pairs on a register the AGC does not drive, which is the control that
 * measurement never had.
 */
static void rf_2a4m1_bridgefit_probe(struct rf_2a4m1_dev *dev, u8 reg)
{
	static const u8 tv[] = { 0xe0, 0x20, 0x1f, 0x99, 0x46 };
	int orig, got, i, agree = 0;

	orig = rf_2a4m1_bbp_rr(dev, reg);
	if (orig < 0) {
		dev_err(dev->dev,
			"  BRIDGEFIT r%u: ABORT -- pre-read failed (%d). Reads of "
			"un-bridge-written registers are supposed to be correct "
			"(§9 IT-218); a failure here means the probe cannot "
			"interpret anything and is NOT evidence about the write path.\n",
			reg, orig);
		return;
	}
	dev_err(dev->dev, "  BRIDGEFIT r%u: orig=0x%02x, %zu test values\n",
		reg, orig, ARRAY_SIZE(tv));

	for (i = 0; i < (int)ARRAY_SIZE(tv); i++) {
		/* RAW bridge write: the bridge is what is under test, so this must
		 * not take mode 3's MCU routing the way rf_2a4m1_bbp_wr() would. */
		if (!rf_2a4m1_poll(dev, MT_BBP_CSR_CFG, MT_BBP_CSR_CFG_BUSY, 0, 50)) {
			dev_err(dev->dev, "  BRIDGEFIT r%u: busy-poll timeout before 0x%02x\n",
				reg, tv[i]);
			continue;
		}
		rf_2a4m1_reg_write(dev, MT_BBP_CSR_CFG, (u32)tv[i] |
				   ((u32)reg << 8) | MT_BBP_CSR_CFG_RW |
				   MT_BBP_CSR_CFG_BUSY);
		got = rf_2a4m1_bbp_rr(dev, reg);
		if (got < 0) {
			dev_err(dev->dev, "  BRIDGEFIT r%u: wrote 0x%02x, readback FAILED (%d)\n",
				reg, tv[i], got);
			continue;
		}
		if (got == (tv[i] >> 5))
			agree++;
		dev_err(dev->dev,
			"  BRIDGEFIT r%u: wrote 0x%02x read 0x%02x | v>>5 predicts 0x%02x %s | identity %s\n",
			reg, tv[i], got, tv[i] >> 5,
			got == (tv[i] >> 5) ? "MATCH" : "no",
			got == tv[i] ? "MATCH" : "no");
	}

	/* Restore through the MCU, NOT the bridge -- a bridge restore would itself
	 * deliver orig>>5 and leave the register wrong, which is how the deleted
	 * §9 IT-249 probe damaged the AGC on every scan step. */
	rf_2a4m1_mcu_wr_bbp_one(dev, reg, (u8)orig);
	got = rf_2a4m1_bbp_rr(dev, reg);
	dev_err(dev->dev,
		"  BRIDGEFIT r%u: VERDICT v>>5 %d/%zu | restored via MCU to 0x%02x, reads 0x%02x %s\n",
		reg, agree, ARRAY_SIZE(tv), orig, got,
		got == orig ? "OK" : "RESTORE FAILED");
}

static int rf_2a4m1_rf_wr(struct rf_2a4m1_dev *dev, u8 bank, u8 reg, u8 val)
{
	int rc;

	mutex_lock(&dev->bbp_rf_lock);
	rf_2a4m1_seq_rf(dev, bank, reg, val);
	rf_2a4m1_seq_nest_add(1);
	if (rf2a4m1_runtime_via_mcu())			/* mode 3 */
		rc = rf_2a4m1_mcu_wr_rf_one(dev, bank, reg, val);
	else if (!rf_2a4m1_poll(dev, MT_RF_CSR_CFG, MT_RF_CSR_CFG_KICK, 0, 5))
		rc = -ETIMEDOUT;
	else
		rc = rf_2a4m1_reg_write(dev, MT_RF_CSR_CFG, (u32)val |
			((u32)(reg & 0x3f) << 8) | ((u32)(bank & 0xf) << 14) |
			MT_RF_CSR_CFG_WR | MT_RF_CSR_CFG_KICK);
	rf_2a4m1_seq_nest_add(-1);
	mutex_unlock(&dev->bbp_rf_lock);
	return rc;
}

static int rf_2a4m1_rf_rr(struct rf_2a4m1_dev *dev, u8 bank, u8 reg)
{
	u32 r;
	int rc;

	mutex_lock(&dev->bbp_rf_lock);
	if (!rf_2a4m1_poll(dev, MT_RF_CSR_CFG, MT_RF_CSR_CFG_KICK, 0, 5)) {
		rc = -ETIMEDOUT;
		goto out;
	}
	rf_2a4m1_reg_write(dev, MT_RF_CSR_CFG, ((u32)(reg & 0x3f) << 8) |
		((u32)(bank & 0xf) << 14) | MT_RF_CSR_CFG_KICK);
	if (!rf_2a4m1_poll(dev, MT_RF_CSR_CFG, MT_RF_CSR_CFG_KICK, 0, 5)) {
		rc = -ETIMEDOUT;
		goto out;
	}
	r = rf_2a4m1_reg_read(dev, MT_RF_CSR_CFG);
	if (((r >> 8) & 0x3f) == (reg & 0x3f) && ((r >> 14) & 0xf) == (bank & 0xf))
		rc = (int)(r & 0xff);
	else
		rc = -EIO;
out:
	mutex_unlock(&dev->bbp_rf_lock);
	return rc;
}

/* CMD_DONE-wait hardening for the MT7601U cmd-response path.
 * The chip's cmd-resp path shares the FCE with packet-RX: if the packet-RX FIFO
 * fills (a nearby AP beaconing once MAC-RX briefly comes up mid-calibration, or a
 * stray aggregated read), the PSE back-pressures and the shared cmd-resp path
 * stalls, wedging the MCU command engine.  A synchronous reader also can't catch a
 * response that lands in the gap between commands (a slow calibration finishing
 * after we gave up), which desyncs the seq stream.  Close both, all idempotent for
 * the commands we issue (register writes re-apply; calibrations re-run):
 *   1. before each attempt, drain stale cmd-resp + empty packet-RX (resync);
 *   2. poll several times per attempt so a slow response isn't missed;
 *   3. on no CMD_DONE, re-issue the whole command with a fresh seq, bounded. */
#define RF_2A4M1_MCU_RESP_TOUT_MS	300	/* per cmd-resp poll */
#define RF_2A4M1_MCU_RESP_TRIES		10	/* polls per attempt */
#define RF_2A4M1_MCU_CMD_ATTEMPTS	3	/* whole-command re-issues on timeout */
#define RF_2A4M1_MCU_DRAIN_TOUT_MS	5	/* short poll used to flush a FIFO */
#define RF_2A4M1_MCU_DRAIN_MAX		8	/* cap so a chatty FIFO can't spin forever */

/* True once the async RX ring is armed (interface up): it then continuously drains
 * packet-RX, so the synchronous pkt-RX drain below is both unnecessary and unsafe
 * (it would split the byte stream with the async URBs).  During probe-time chip_init
 * -- where every wait_resp MCU command runs -- the ring is not yet armed. */
static inline bool rf_2a4m1_rx_ring_armed(struct rf_2a4m1_dev *dev)
{
	return dev->rx[0].urb != NULL;
}

/* Drain a bulk-IN FIFO (cmd-resp resync, or packet-RX to relieve FCE back-pressure).
 * Bounded + short-timeout: an empty FIFO returns -ETIMEDOUT (~5 ms) and we stop.
 * buf must be DMA-mappable (kmalloc'd) and sized for one aggregated RX read. */
#ifdef RF2A4M1_PROBE_TX0
/*
 * (PROBE) DID *ANY* CPU-ORIGINATED FRAME REACH THE HOST? (§9 IT-158)
 *
 * The firmware pushes one frame on TX ring 0x980 -- the ring this arc has never used -- aimed
 * at PKT_RX rather than CMD_RESP, carrying a recognisable magic. This reads that endpoint and
 * says whether the magic arrived.
 *
 * ⚠️ IDENTIFY THE PAYLOAD, DO NOT JUST COUNT BYTES. "Something arrived on PKT_RX" and "OUR
 * frame arrived" are different claims: that endpoint carries 802.11 RX traffic, so a non-empty
 * read is not by itself evidence. The magic is what makes it evidence, and the report prints
 * the first words either way so a near-miss is visible rather than rounded to a verdict.
 *
 * usbmon would have been the other way to watch this, but it is not loaded on the rig and
 * loading a kernel module is a system-state change that stays the operator's call. Reading the
 * endpoint from the driver is strictly better anyway -- it can recognise the payload, which a
 * bus capture would only let us do by eye.
 */
static u32 rf2a4m1_win_seen;   /* bit0=P1, bit1=P2, bit2=P3 (§9 IT-161) */
/*
 * §9 IT-171 -- WHERE leg T1 landed, not merely whether. Kept as two flags because a TX1 frame
 * appearing on PKT_RX would contradict §9 IT-159's ring-routes-endpoint finding, and collapsing
 * them into one bit would hide that.
 */
static bool rf2a4m1_t1_cmd;    /* T1 seen on CMD_RESP -- where TX1 is supposed to land */
static bool rf2a4m1_t1_rx;     /* T1 seen on PKT_RX   -- would be a finding in itself  */

static void rf_2a4m1_probe_tx0_ep(struct rf_2a4m1_dev *dev, int ep_idx,
				  const char *name, bool *saw_a, bool *saw_b,
				  bool *saw_c, int depth, int tout_ms, bool persist)
{
	u8 *buf = kzalloc(RF_2A4M1_RX_BUF_SZ, GFP_KERNEL);
	int i, j, got, r;

	if (!buf)
		return;
	for (i = 0; i < depth; i++) {
		u32 w0, w1;

		got = 0;
		r = rf_2a4m1_bulk_in(dev, ep_idx, buf, RF_2A4M1_RX_BUF_SZ, &got, tout_ms);
		/*
		 * ⚠️ PERSIST THROUGH EMPTY READS WHEN WE ARE WAITING FOR A LATE FRAME (§9 IT-166).
		 *
		 * This loop used to `break` on the first empty read, which silently defeated the
		 * whole point of a long window: the late pass asked for 40 reads at 250 ms and
		 * returned in half a second, because the first timeout ended it. A frame arriving
		 * after ANY gap could never have been seen -- the instrument built to answer "did
		 * it happen or did I stop looking" was itself still not looking.
		 *
		 * The drain passes still stop at the first empty read, which is what makes them
		 * drains. Only the persistent pass keeps polling.
		 */
		/*
		 * ⚠️ AND A TIMEOUT IS AN ERROR RETURN, NOT got == 0 -- which defeated the persist
		 * flag on its first attempt exactly as the `break` had defeated the long window
		 * before it. An empty bulk-IN comes back as -ETIMEDOUT, so `if (r < 0) break`
		 * ended the pass at the first quiet 250 ms just as surely.
		 *
		 * Three iterations of the same instrument, each stopping early for a different
		 * reason, and each time the tell was the same: the pass finished in milliseconds
		 * when it had been told to take seconds. A duration visibly inconsistent with the
		 * parameters is the cheapest possible check that a wait actually waited.
		 */
		if (r < 0 && !(persist && r == -ETIMEDOUT))
			break;
		if (got == 0) {
			if (persist)
				continue;
			break;
		}
		w0 = got >= 4 ? get_unaligned_le32(buf)     : 0;
		w1 = got >= 8 ? get_unaligned_le32(buf + 4) : 0;
		dev_err(dev->dev,
			"  tx0probe: %s read %d: got=%d  %08x %08x %08x %08x\n",
			name, i, got, w0, w1,
			got >= 12 ? get_unaligned_le32(buf + 8)  : 0,
			got >= 16 ? get_unaligned_le32(buf + 12) : 0);
		/*
		 * SCAN THE WHOLE TRANSFER, not the first two words (§9 IT-161).
		 *
		 * ⚠️ THIS WAS A REAL DEFECT AND IT NEARLY PRODUCED THE ROUND'S HEADLINE. The first
		 * version inspected only bytes 0-7, and a read came back with `got=32` -- TWO
		 * 16-byte frames coalesced into one URB. The second frame's magic sits at byte 16
		 * and was never examined, so a leg that HAD arrived would have been reported
		 * missing, and the bisection would have named the wrong operation with a
		 * perfectly plausible-looking log behind it.
		 *
		 * Recognise, do not merely count: this endpoint also carries 802.11 traffic, so a
		 * non-empty read is not by itself evidence of anything.
		 */
		for (j = 0; j + 4 <= got; j += 4) {
			u32 w = get_unaligned_le32(buf + j);

			switch (w) {
			case 0xa5a5a5a5u: *saw_a = true;          break;
			case 0xc3c3c3c3u: *saw_b = true;          break;
			case 0x69696969u: *saw_c = true;          break;
			case 0x11111111u: rf2a4m1_win_seen |= 1u; break;  /* P1 idle poll        */
			case 0x22222222u: rf2a4m1_win_seen |= 2u; break;  /* P2 pre-publish      */
			case 0x33333333u: rf2a4m1_win_seen |= 4u; break;  /* P3 post-publish     */
			case 0x44444444u: rf2a4m1_win_seen |= 8u; break;  /* P4 pre-handler      */
			case 0x55555555u: rf2a4m1_win_seen |= 16u; break; /* P5 post-handler     */
			/* 0x77777777 (C1, respond entry) retired in §9 IT-173 -- the leg is gone
			 * from the firmware; see fw_fce_respond(). Bit 32 is now unused. */
			case 0x99999999u: rf2a4m1_win_seen |= 64u; break;  /* D1 pre TX1 kick    */
			case 0x00abababu: rf2a4m1_win_seen |= 128u; break; /* D2 post kick       */
			case 0x00efefefu: rf2a4m1_win_seen |= 256u; break; /* D3 post W1C ack    */
			case 0x0e0e0e0eu: rf2a4m1_win_seen |= 512u; break; /* E direct call      */
			case 0x0f0f0f0fu: rf2a4m1_win_seen |= 1024u; break; /* F via pointer     */
			case 0x1a1a1a1au: rf2a4m1_win_seen |= 2048u; break; /* G true indirect   */
			case 0x2b2b2b2bu: rf2a4m1_win_seen |= 4096u; break; /* H dispatch entry  */
			case 0x3c3c3c3du: rf2a4m1_win_seen |= 8192u; break; /* I pre-switch      */
			/*
			 * §9 IT-171 -- leg T1, the first leg in this arc that rides TX1
			 * (0x990), the ring the REPLY uses. Recorded per-endpoint rather
			 * than as one bit, because §9 IT-159 established that the ring
			 * routes the endpoint: T1 is expected on CMD_RESP, and seeing it
			 * on PKT_RX instead would be a finding in its own right.
			 */
			case 0x71717171u:
				rf2a4m1_win_seen |= 16384u;
				if (ep_idx == RF_2A4M1_EP_IN_CMD)
					rf2a4m1_t1_cmd = true;
				else
					rf2a4m1_t1_rx = true;
				/*
				 * PRINT THE FRAME THAT SET THE FLAG (§9 IT-171).
				 *
				 * The read dump above prints only the first four words, so a
				 * magic deeper in the transfer sets a verdict flag while
				 * appearing NOWHERE in the log -- a conclusion with no
				 * quotable evidence behind it. That is not good enough for
				 * the headline reading of a round, so the matching frame
				 * prints its offset and the eight words around the hit.
				 */
				dev_err(dev->dev,
					"  tx0probe: T1 HIT on %s at byte %d of %d: %08x %08x %08x %08x %08x %08x %08x %08x\n",
					name, j, got,
					j >= 8 ? get_unaligned_le32(buf + j - 8) : 0,
					j >= 4 ? get_unaligned_le32(buf + j - 4) : 0,
					w,
					j + 8  <= got ? get_unaligned_le32(buf + j + 4)  : 0,
					j + 12 <= got ? get_unaligned_le32(buf + j + 8)  : 0,
					j + 16 <= got ? get_unaligned_le32(buf + j + 12) : 0,
					j + 20 <= got ? get_unaligned_le32(buf + j + 16) : 0,
					j + 24 <= got ? get_unaligned_le32(buf + j + 20) : 0);
				break;
			default:                                  break;
			}
		}
	}
	kfree(buf);
}

/*
 * (PROBE) WHERE DOES EACH LEG LAND? (§9 IT-159)
 *
 * Two frames leave on ring 0x980 in the same instant, differing ONLY in the info word's TYPE
 * field: leg A is DMA_PACKET (the control §9 IT-158 proved arrives) and leg B is DMA_COMMAND.
 * Both IN endpoints are read, because the question is not only whether each arrives but WHERE
 * -- which is what decides whether the endpoint is a free variable at all.
 *
 *   B on CMD_RESP -> TYPE routes; endpoint is NOT free; the bisection is three-way
 *   B on PKT_RX   -> the RING routes; TYPE does not
 *   B nowhere     -> TYPE is the cause of the failure
 *
 * Leg A is present in the SAME BOOT rather than remembered from last round: a control that
 * runs beside the test is worth more than one recalled from a previous build.
 */
static void rf_2a4m1_probe_tx0_check(struct rf_2a4m1_dev *dev, const char *when,
				     bool *any_ctrl, bool *any_c,
				     int depth, int tout_ms, bool persist)
{
	bool a_rx = false, b_rx = false, c_rx = false;
	bool a_cmd = false, b_cmd = false, c_cmd = false;

	/*
	 * DEPTH AND TIMEOUT ARE PARAMETERS NOW (§9 IT-166). The original 8 reads at 200 ms give a
	 * 1.6 s window, which cannot tell a LATE frame from an ABSENT one -- the same "did it
	 * happen, or did I stop looking" question the byte-range recogniser answered wrongly in
	 * §9 IT-161. The late pass below uses a window measured in seconds.
	 */
	rf_2a4m1_probe_tx0_ep(dev, RF_2A4M1_EP_IN_RX,  "PKT_RX",   &a_rx,  &b_rx,  &c_rx,
			      depth, tout_ms, persist);
	rf_2a4m1_probe_tx0_ep(dev, RF_2A4M1_EP_IN_CMD, "CMD_RESP", &a_cmd, &b_cmd, &c_cmd,
			      depth, tout_ms, persist);

	dev_err(dev->dev,
		"  tx0probe[%s]: legA(boot,PACKET) rx=%d cmd=%d | legB(boot,COMMAND) rx=%d cmd=%d | legC(handler,COMMAND) rx=%d cmd=%d\n",
		when, a_rx, a_cmd, b_rx, b_cmd, c_rx, c_cmd);
	if (any_ctrl && (a_rx || a_cmd || b_rx || b_cmd))
		*any_ctrl = true;
	if (any_c && (c_rx || c_cmd))
		*any_c = true;
}

/*
 * (PROBE) THE TIMING VERDICT (§9 IT-160), stated once from the post-command read.
 *
 * Legs A and B are posted at end of bring-up and are the CONTROLS; leg C is byte-identical to B
 * but posted from inside the command handler. All three go out on ring 0x980 through one helper,
 * so the only thing that differs between B and C is WHEN.
 */
static void rf_2a4m1_probe_tx0_verdict(struct rf_2a4m1_dev *dev, bool ctrl_seen, bool c_seen)
{
	/*
	 * THE WINDOW SWEEP (§9 IT-161). Legs A/B are bring-up (known good); P1/P2/P3 walk the
	 * operations between bring-up and the reply, in order; leg C is inside fw_fce_respond().
	 * The FIRST leg that fails names the operation before it.
	 */
	dev_err(dev->dev,
		"  tx0probe: WINDOW  A/B(boot)=%d  P1(idle)=%d  P2(pre-publish)=%d  P3(post-publish)=%d  P4(pre-handler)=%d  C2(respond-mid)=%d  P5(post-handler)=%d\n",
		ctrl_seen, !!(rf2a4m1_win_seen & 1u), !!(rf2a4m1_win_seen & 2u),
		!!(rf2a4m1_win_seen & 4u), !!(rf2a4m1_win_seen & 8u),
		c_seen, !!(rf2a4m1_win_seen & 16u));
	/*
	 * The handler verdict (§9 IT-162), stated only when the bracket is unambiguous: P4
	 * arriving and P5 not names fw_cmd_dispatch_one() outright.
	 */
	/*
	 * THE SUBMISSION LOG (§9 IT-163) -- whether each leg was actually POSTED, and the ring
	 * state it saw. Without this, "posted and lost" and "never posted" are the same
	 * observation, and the §9 IT-162 "one specific call site" reading is unearned: legs P4,
	 * C and P5 go out in rapid succession through one ring, so C may simply have found the
	 * slot still owned by the engine and been dropped.
	 *
	 * The log's address is carried in the descriptor one PAST the ring's MAX_COUNT, which the
	 * engine never walks: read the TX0 base from 0x0980, step to it, read buf0, then read the
	 * log through the MCU-RAM window.
	 */
	{
		u32 tx0base = rf_2a4m1_reg_read(dev, 0x0980);
		u32 logdesc = tx0base + 20u * 16u;   /* == FW_FCE_TX0_SLOTS, one past MAX_COUNT */
		u32 logaddr, k;

/*
 * THREE MCU-RAM PAGES (§9 IT-163): 0xf800 -> 0xc000-0xcffc, 0xfd00 -> 0xd000-0xd3fc,
 * 0xfe00 -> 0xd400-0xd7fc. A read above a page's top does NOT fail -- the firmware
 * masks the index to the page width and returns a DIFFERENT address -- so EVERY read
 * must be bounds-checked by the caller, including the descriptor read itself, which
 * is the one this round got wrong.
 */
#define RF2A4M1_OK2(a) ((a) >= 0xc000u && (a) <= 0xd7f0u)
#define RF2A4M1_MEM2(a) rf_2a4m1_reg_read(dev, \
		((a) >= 0xd400u) ? (0xfe00u | (((a) - 0xd400u) >> 2)) : \
		((a) >= 0xd000u) ? (0xfd00u | (((a) - 0xd000u) >> 2)) \
				 : (0xf800u | (((a) - 0xc000u) >> 2)))
		if (!RF2A4M1_OK2(logdesc)) {
			dev_err(dev->dev,
				"  tx0log: logdesc 0x%04x (base 0x%04x) outside 0xc000-0xd7fc -- NOT READ\n",
				logdesc, tx0base);
			goto tx0log_done;
		}
		logaddr = RF2A4M1_MEM2(logdesc);
		dev_err(dev->dev, "  tx0log: base=0x%04x logdesc=0x%04x logaddr=0x%04x\n",
			tx0base, logdesc, logaddr);
		if (RF2A4M1_OK2(logaddr)) {
			/*
			 * The ack characterisation (§9 IT-165): 0x4109e0 read immediately BEFORE
			 * the W1C write and immediately AFTER it, in the same run. If the bit being
			 * cleared belongs to a frame still in flight, that is visible here rather
			 * than inferred from which legs arrived.
			 */
			dev_err(dev->dev,
				"  tx0log: evt_status before_ack=0x%08x after_ack=0x%08x\n",
				RF2A4M1_MEM2(logaddr + 30u * 4u),
				RF2A4M1_MEM2(logaddr + 31u * 4u));
			for (k = 0; k < 18u; k++) {
				u32 w = RF2A4M1_MEM2(logaddr + k * 4u);

				dev_err(dev->dev,
					"  tx0log[%u]: attempt=%u cpu=%u hw=%u submitted=%u dma_done=%u\n",
					k, w & 0xffu, (w >> 8) & 0xffu, (w >> 16) & 0xffu,
					(w >> 24) & 1u, ((w >> 24) >> 1) & 1u);
			}
		} else {
			dev_err(dev->dev,
				"  tx0log: logaddr 0x%04x outside 0xc000-0xd7fc -- NOT READ\n",
				logaddr);
		}
tx0log_done:
#undef RF2A4M1_MEM2
#undef RF2A4M1_OK2
		;
	}
	/*
	 * THE POSITION VERDICT (§9 IT-164). C1 fires at the first line of fw_fce_respond(), C2 at
	 * the position leg C has held since §9 IT-160. They take consecutive slots, so the slot
	 * index cannot explain both failing.
	 */
	/*
	 * THE DISCARD BISECTION (§9 IT-165). D1/D2/D3 split the span between C2 and respond()'s
	 * return: before the TX1 kick, between kick and W1C ack, after the ack. The first that
	 * arrives names the operation that discards already-accepted work.
	 */
	dev_err(dev->dev,
		"  tx0probe: DISCARD  C2(pre-kick-region)=%d  D1(pre-kick)=%d  D2(post-kick)=%d  D3(post-ack)=%d  P5(post-return)=%d\n",
		c_seen, !!(rf2a4m1_win_seen & 64u), !!(rf2a4m1_win_seen & 128u),
		!!(rf2a4m1_win_seen & 256u), !!(rf2a4m1_win_seen & 16u));
	/*
	 * THE INDIRECTION A/B (§9 IT-167). E and F post from the same instruction in
	 * fw_cmd_dispatch_one(), immediately before ops->respond(); E directly, F through a
	 * function pointer. Identical bodies, so only the call mechanism differs.
	 */
	/*
	 * THE DISPATCH BISECTION (§9 IT-169). H is the first statement of fw_cmd_dispatch_one(),
	 * I is after the T1 trace and before the handler switch, E/F/G are just before
	 * ops->respond. G is the only leg that emits a real indirect call -- E and F both compile
	 * to jal (§9 IT-168), which is why F's earlier verdict was withdrawn.
	 */
	/*
	 * §9 IT-171/172 -- THE RING CHECK, NOW A REGRESSION GUARD RATHER THAN A BISECTION.
	 *
	 * This is the one verdict in this harness that survives the fix, because it does not
	 * assert a cause -- it asserts an OBSERVABLE that must stay true: a reply-shaped frame,
	 * composed and submitted by the real reply path, has to land on CMD_RESP.
	 *
	 * That is exactly what QSEL=1 bought (§9 IT-172). With QSEL=0 the identical frame landed
	 * on PKT_RX, the driver waited on an endpoint nothing arrived at, and the whole command
	 * plane timed out. Anything that flips it back -- a re-hardcoded QSEL, a composer rewrite,
	 * an FCE reconfiguration -- reproduces the arc's original bug, so it is worth one bring-up
	 * frame to catch it at the moment it happens.
	 *
	 * The TX0 controls stay printed beside it: an absence claim against silent controls says
	 * nothing, and that has been true in every round here.
	 */
	dev_err(dev->dev,
		"  tx0probe: RING  TX0 controls(A|B,boot)=%d  ||  T1(TX1,boot) on CMD_RESP=%d  on PKT_RX=%d\n",
		ctrl_seen, rf2a4m1_t1_cmd, rf2a4m1_t1_rx);
	if (!ctrl_seen)
		dev_err(dev->dev,
			"  tx0probe: RING VERDICT -- UNREADABLE: the TX0 controls did not arrive either, so a T1 absence proves nothing this boot\n");
	else if (rf2a4m1_t1_cmd)
		dev_err(dev->dev,
			"  tx0probe: RING OK -- the reply path lands on CMD_RESP, as it must (§9 IT-172 QSEL=1)\n");
	else if (rf2a4m1_t1_rx)
		dev_err(dev->dev,
			"  tx0probe: RING REGRESSION -- the reply landed on PKT_RX, not CMD_RESP. This is the §9 IT-172 bug returning: check QSEL in the composed info word (stock 1, ours was 0)\n");
	else
		dev_err(dev->dev,
			"  tx0probe: RING REGRESSION -- the reply path delivered NOTHING while the TX0 controls arrived in this same boot\n");

	dev_err(dev->dev,
		"  tx0probe: DISPATCH  H(entry)=%d  I(pre-switch)=%d  E(direct)=%d  F(const-ptr,folded)=%d  G(volatile-ptr)=%d\n",
		!!(rf2a4m1_win_seen & 4096u), !!(rf2a4m1_win_seen & 8192u),
		!!(rf2a4m1_win_seen & 512u), !!(rf2a4m1_win_seen & 1024u),
		!!(rf2a4m1_win_seen & 2048u));
	/*
	 * ⛔ THE DISPATCH / INDIRECT / DISCARD / POSITION / TIMING VERDICTS WERE DELETED HERE
	 * (§9 IT-173), and deleting them is the point rather than a tidy-up.
	 *
	 * Every one of them asserted a CAUSE -- "something dispatch_one DOES is responsible",
	 * "the cause is BETWEEN them, inside fw_fce_respond()", "TIMING IS THE CAUSE" -- for a
	 * failure whose real cause turned out to be a hardcoded QSEL=0 in the reply's info word
	 * (§9 IT-172). They were derived from legs that all ride TX0, a ring the reply does not
	 * use, so they were confident statements about the wrong object.
	 *
	 * With the bug fixed every one of them now prints a conclusion that is simply FALSE:
	 * the last run emitted "TIMING IS THE CAUSE" and "the cause is BETWEEN them" in a boot
	 * where chip init COMPLETED. A future round reading this log would be handed a
	 * confident, wrong diagnosis by its own instrument -- the most expensive failure mode
	 * this arc has, and the one that cost it nineteen rounds.
	 *
	 * The raw leg rows above are KEPT: they are data (which legs arrived), not claims about
	 * why. A verdict is a claim, and a claim whose premise is dead has to go, not be
	 * annotated. History is in git.
	 */
}
#endif

static int rf_2a4m1_mcu_drain(struct rf_2a4m1_dev *dev, int ep_idx, u8 *buf, int buf_sz)
{
	int drained = 0, i;

	for (i = 0; i < RF_2A4M1_MCU_DRAIN_MAX; i++) {
		int got = 0, r;

		r = rf_2a4m1_bulk_in(dev, ep_idx, buf, buf_sz, &got,
				     RF_2A4M1_MCU_DRAIN_TOUT_MS);
		if (r < 0 || got == 0)	/* timeout/error/empty => FIFO drained */
			break;
		drained++;
	}
	return drained;
}

/* 0: chip-init budget (300 ms x 10 polls x 3 attempts).
 * >0: the debugfs one-shot. One attempt, and every usb_bulk_msg timeout is
 * the time left on a deadline of this many milliseconds, capped at 1000.
 * dev->mcu_oneshot_ms, set and cleared by the writer under mcu_lock. */

/* Remaining milliseconds on a one-shot deadline, capped. 0 means the
 * deadline has already passed: the caller must not start another wait. */
static int rf_2a4m1_mcu_budget_ms(int oneshot_ms, unsigned long deadline, int cap)
{
	long rem;

	if (oneshot_ms <= 0)
		return cap;
	/* An unsigned subtract wraps once the deadline has passed. */
	if (time_after(jiffies, deadline))
		return 0;
	rem = (long)jiffies_to_msecs(deadline - jiffies);
	if (rem < 1)
		return 0;
	if (rem > cap)
		rem = cap;
	return (int)rem;
}

/* One-shot bulk-IN bytes. a1cmd's decoded words are a claim about the
 * frame; this is the frame. magic_off is the first byte of 0x47420001,
 * or -1. The hex print is capped; the scan covers every received byte.
 * A negative rc does not print the buffer: a timed-out URB leaves it stale. */
#define RF2A4M1_A1RAW_CAP 128

static int rf_2a4m1_a1raw_magic(const u8 *buf, int got)
{
	int i;

	if (!buf || got < 4)
		return -1;
	for (i = 0; i <= got - 4; i++) {
		if (get_unaligned_le32(buf + i) == 0x47420001u)
			return i;
	}
	return -1;
}

static void rf_2a4m1_a1raw_dump(struct rf_2a4m1_dev *dev, u8 cmd,
				const char *tag, int rc, int got, const u8 *buf)
{
	int magic = -1, nprint = 0, off, scan;

	if (dev->mcu_oneshot_ms <= 0)
		return;
	scan = got;
	if (rc == 0 && got > 0 && buf) {
		if (scan > RF_2A4M1_RX_BUF_SZ)
			scan = RF_2A4M1_RX_BUF_SZ;
		magic = rf_2a4m1_a1raw_magic(buf, scan);
		nprint = scan;
		if (nprint > RF2A4M1_A1RAW_CAP)
			nprint = RF2A4M1_A1RAW_CAP;
	}
	dev_err(dev->dev,
		"a1raw: id=%u tag=%s rc=%d got=%d magic_off=%d nprint=%d%s\n",
		cmd, tag, rc, got, magic, nprint,
		(rc == 0 && nprint > 0 && scan > nprint) ? " CAPPED" : "");
	for (off = 0; buf && off < nprint; off += 16) {
		char line[96];
		int n = 0, j, chunk = nprint - off;

		if (chunk > 16)
			chunk = 16;
		n = scnprintf(line, sizeof(line), "a1raw: id=%u tag=%s +%03x",
			      cmd, tag, off);
		for (j = 0; j < chunk && n < (int)sizeof(line) - 4; j++)
			n += scnprintf(line + n, sizeof(line) - (size_t)n,
				       " %02x", buf[off + j]);
		dev_err(dev->dev, "%s\n", line);
	}
	if (magic >= nprint && buf) {
		char line[96];
		int n = 0, j, end = magic + 16;

		if (end > scan)
			end = scan;
		n = scnprintf(line, sizeof(line),
			      "a1raw: id=%u tag=%s magic +%03x",
			      cmd, tag, magic);
		for (j = magic; j < end && n < (int)sizeof(line) - 4; j++)
			n += scnprintf(line + n, sizeof(line) - (size_t)n,
				       " %02x", buf[j]);
		dev_err(dev->dev, "%s\n", line);
	}
}

/* ---- MCU inband command (CMD-out ep, optional CMD-resp poll) ---- */
#ifdef RF2A4M1_PROBE_FCE_SWEEP
/*
 * THE CHANGE-SET SWEEP -- the instrument this arc has never built (§9 IT-150).
 *
 * Thirteen rungs read descriptors and indices; every register comparison was VALUES AT REST,
 * and at rest ours and stock agree on everything readable. But the arc already proved once
 * that the CHANGE carries information where the resting value does not -- that is how TX-DONE
 * was found (§9 IT-138: bit1 of 0x4109e0 went 0 -> 1 across a submit and stuck). Nothing has
 * applied that at scale.
 *
 * So: sweep the WHOLE FCE/PSE window immediately before a reply-expecting command and again
 * after it resolves, on OUR firmware and on STOCK under the same driver, and diff the
 * CHANGE-SETS rather than the values. A register that moves on stock when it replies and does
 * not move on ours is the egress stage's own bookkeeping -- the first thing in this arc that
 * would point between retirement and the endpoint rather than at the ring.
 *
 * 0x0800-0x0ffc is chosen because it is the WLAN window: host-readable on stock, unlike
 * 0x400xxx / 0x401xxx which only our firmware's probe windows can reach. Read-only, 512 words
 * either side.
 *
 * ⚠️ ONE-SHOT, on the FIRST reply-expecting command only, so the two firmwares are bracketed
 * at the same point in the same sequence. A per-command sweep would compare stock's Nth
 * command against our 1st, which is not a comparison.
 */
#define RF2A4M1_SWEEP_BASE   0x0800u
#define RF2A4M1_SWEEP_WORDS  512u

static void rf_2a4m1_fce_sweep(struct rf_2a4m1_dev *dev, u32 *out)
{
	u32 i;

	for (i = 0; i < RF2A4M1_SWEEP_WORDS; i++)
		out[i] = rf_2a4m1_reg_read(dev, RF2A4M1_SWEEP_BASE + i * 4u);
}

static void rf_2a4m1_fce_sweep_report(struct rf_2a4m1_dev *dev,
				      const u32 *before, const u32 *after)
{
	u32 i, changed = 0;

	for (i = 0; i < RF2A4M1_SWEEP_WORDS; i++) {
		if (before[i] == after[i])
			continue;
		changed++;
		dev_err(dev->dev, "  sweep: 0x%04x  %08x -> %08x\n",
			RF2A4M1_SWEEP_BASE + i * 4u, before[i], after[i]);
	}
	/* Print the count even when zero: a sweep that reports nothing and a sweep that did not
	 * run are indistinguishable otherwise, which is the null-probe failure this arc keeps
	 * catching. */
	dev_err(dev->dev, "  sweep: %u of %u registers changed across the command\n",
		changed, RF2A4M1_SWEEP_WORDS);
}
#endif /* RF2A4M1_PROBE_FCE_SWEEP */

#ifdef RF2A4M1_PROBE_USBDC_SWEEP
/*
 * THE USB DEVICE-CONTROLLER SWEEP -- ours-vs-ours, because there is no other option
 * (§9 IT-151). §9 IT-150 showed the FCE's observable state machine behaves IDENTICALLY for a
 * frame that reaches the host and one that does not, which puts the residue downstream of
 * 0x410800-0x410fff and leaves the USB DC as the last block available. But 0x401xxx has NO
 * host path on stock -- only our own firmware's probe window reaches it -- so the comparison
 * cannot be at rest and cannot be against stock. It has to be our own before/after across the
 * one event that matters.
 *
 * ⚠️ THE INSTRUMENT PERTURBS THE BLOCK IT MEASURES, and this is the whole design constraint.
 * Each sweep is 1024 EP0 vendor reads -- EP0 traffic, through the very controller under
 * observation. A DC register that moves across a submit may have moved because of the
 * READING, not the submit. None of the FCE sweeps had this hazard: reading the WLAN window
 * over EP0 does not touch the WLAN window.
 *
 * So the baseline pair is REQUIRED, not optional:
 *
 *   sweep1 -> sweep2   nothing between            = what moves from sweeping ALONE
 *   sweep2 -> sweep3   one bulk-IN submit between = sweeping + the submit
 *   (2->3) MINUS (1->2)                           = attributable to the submit
 *
 * 🟢 AND THE BASELINE PAIR *IS* THE EP0 CONTROL LEG, rather than something extra to build:
 * the ~1024 EP0 transactions the sweep performs between snapshot 1 and 2 are a known-good
 * transfer through this controller. So the two legs are "EP0 traffic only" and "EP0 traffic
 * plus a bulk-IN submit that vanishes", with the endpoint as the only variable -- exactly the
 * ours-vs-ours control the missing stock leg would have provided.
 *
 * Anything in the baseline set is UNINTERPRETABLE and is excluded OUT LOUD, named rather than
 * quietly dropped.
 *
 * Full range, not the census's ten addresses: §9 IT-150 found 0x09f0/0x09f4 -- live on every
 * submit, never read by any targeted diff -- precisely because it read everything.
 */
#define RF2A4M1_DC_WORDS  1024u          /* 0x401000..0x401ffc, the whole block */

static void rf_2a4m1_dc_sweep(struct rf_2a4m1_dev *dev, u32 *out)
{
	u32 i;

	for (i = 0; i < RF2A4M1_DC_WORDS; i++)
		out[i] = rf_2a4m1_reg_read(dev, 0xf400u | i);
}

/* Membership, printed before any interpretation. Returns the number that moved. */
static u32 rf_2a4m1_dc_report(struct rf_2a4m1_dev *dev, const char *tag,
			      const u32 *a, const u32 *b, const u32 *exclude_a,
			      const u32 *exclude_b)
{
	u32 i, changed = 0;

	for (i = 0; i < RF2A4M1_DC_WORDS; i++) {
		if (a[i] == b[i])
			continue;
		/* Excluded == it also moved in the baseline pair, so it cannot be attributed. */
		if (exclude_a && exclude_a[i] != exclude_b[i]) {
			dev_err(dev->dev,
				"  dcsweep[%s]: 0x%06x  %08x -> %08x  (EXCLUDED -- moves in baseline too)\n",
				tag, 0x401000u + i * 4u, a[i], b[i]);
			continue;
		}
		changed++;
		dev_err(dev->dev, "  dcsweep[%s]: 0x%06x  %08x -> %08x\n",
			tag, 0x401000u + i * 4u, a[i], b[i]);
	}
	dev_err(dev->dev, "  dcsweep[%s]: %u of %u registers moved%s\n",
		tag, changed, RF2A4M1_DC_WORDS,
		exclude_a ? " (after excluding the baseline set)" : "");
	return changed;
}
#endif /* RF2A4M1_PROBE_USBDC_SWEEP */

/*
 * §9 IT-175 (R6) -- the last reply payload mcu_cmd() received, so a caller can assert on WHAT
 * came back rather than only THAT something did. Valid only when mcu_cmd() returned 0.
 */
#define RF2A4M1_RESP_MAX 24          /* FW_MAX_RESP_WORDS -- INBAND_PACKET_MAX_LEN/8 */
static u32 rf2a4m1_resp_words[RF2A4M1_RESP_MAX];
static u32 rf2a4m1_resp_nwords;
#define RF2A4M1_RAW_MAX 8
static u32 rf2a4m1_resp_raw[RF2A4M1_RAW_MAX];
static u32 rf2a4m1_resp_nraw, rf2a4m1_resp_got, rf2a4m1_resp_rxfce;

#ifdef RF2A4M1_PROBE_R6
static void rf_2a4m1_probe_r6(struct rf_2a4m1_dev *dev);
#endif
static void rf_2a4m1_probe_r4(struct rf_2a4m1_dev *dev);

/* The caller holds dev->mcu_lock from the first command of an exchange to its reply. */
static int __rf_2a4m1_mcu_cmd(struct rf_2a4m1_dev *dev, u8 cmd,
			      const u8 *payload, int len, bool wait_resp)
{
#ifdef RF2A4M1_PROBE_FCE_SWEEP
	static bool sweep_done;
	u32 *sweep_before = NULL, *sweep_after = NULL;
	bool sweeping = false;
#endif
#ifdef RF2A4M1_PROBE_TX0
	static bool tx0_checked, tx0_ctrl_seen;
	bool tx0_probing = false, tx0_c_seen = false;
#endif
#ifdef RF2A4M1_PROBE_USBDC_SWEEP
	static bool dc_done;
	u32 *dc1 = NULL, *dc2 = NULL, *dc3 = NULL, *dcm = NULL, *dca = NULL;
	bool dc_sweeping = false, dc_mid_taken = false, dc_drn_taken = false;
#endif
	u32 rlen = rf_2a4m1_roundup4(len);
	int total = 4 + (int)rlen + 4;
	int sent = 0, ret, attempt;
	int resp_seen = 0, last_rc = -ETIMEDOUT;	/* -110 diagnosis */
	u32 info, last_rxfce = 0;
	u8 *buf, *drain, seq = 0;   /* seq initialised: the sweep report at `out:` may be
				     * reached from the fire-and-forget path, and -Werror
				     * would otherwise flag it as maybe-uninitialized */
	int __attribute__((cleanup(rf_2a4m1_seq_nest_cleanup))) seq_held = 0;

	/*
	 * §9 IT-175: clear the reply capture up front, so a FAILED command cannot be read as
	 * carrying the PREVIOUS command's payload. A per-command R6 table walks straight into
	 * that trap otherwise -- it is the stale-value class this arc has already been bitten by.
	 */
	lockdep_assert_held(&dev->mcu_lock);
	rf2a4m1_resp_nwords = 0;
	rf2a4m1_resp_nraw = 0;
	rf2a4m1_resp_got = 0;
	rf2a4m1_resp_rxfce = 0;

	if (len < 0 || (len & 3) || len > MT_MCU_INBAND_MAX_LEN)
		return -EINVAL;

	/* Log the command, then hide the DMA doorbell writes that carry it. */
	rf_2a4m1_seq_mcu(dev, cmd, payload, len);
	rf_2a4m1_seq_nest_add(1);
	seq_held = 1;

	buf = kzalloc(total, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

#ifdef RF2A4M1_PROBE_TX0
	/* Once, before any command is issued: the firmware fired its TX0 frames at the end of
	 * bring-up, so they are already waiting if they ever left the device (§9 IT-158). */
	if (wait_resp && !tx0_checked) {
		tx0_checked = true;
		tx0_probing = true;
		/* PRE: drains the two bring-up legs, so anything seen POST is leg C. */
		rf_2a4m1_probe_tx0_check(dev, "pre", &tx0_ctrl_seen, NULL, 8, 200, false);
	}
#endif

#ifdef RF2A4M1_PROBE_USBDC_SWEEP
	if (wait_resp && !dc_done) {
		dc1 = kmalloc_array(RF2A4M1_DC_WORDS, sizeof(u32), GFP_KERNEL);
		dc2 = kmalloc_array(RF2A4M1_DC_WORDS, sizeof(u32), GFP_KERNEL);
		dc3 = kmalloc_array(RF2A4M1_DC_WORDS, sizeof(u32), GFP_KERNEL);
		dcm = kmalloc_array(RF2A4M1_DC_WORDS, sizeof(u32), GFP_KERNEL);
		dca = kmalloc_array(RF2A4M1_DC_WORDS, sizeof(u32), GFP_KERNEL);
		if (dc1 && dc2 && dc3 && dcm && dca) {
			dc_sweeping = true;
			dc_done     = true;
			/* The baseline pair: two sweeps back to back, nothing between. */
			rf_2a4m1_dc_sweep(dev, dc1);
			rf_2a4m1_dc_sweep(dev, dc2);
			/*
			 * ANCHOR, read out of the first snapshot so an absence claim below means
			 * something. We write 0x401628 = 0xff and 0x401660 = 0x39 at boot
			 * (§9 IT-136), and the vendor writes 0x8b into the per-endpoint config
			 * registers (the eight-address list at the USBDC probe below -- NOT
			 * a formula, see §9 IT-151). If these do not read back, the
			 * window is returning plausible garbage and nothing else here is
			 * interpretable.
			 */
			dev_err(dev->dev,
				"  dcsweep[anchor]: 0x401628=%08x (want 000000ff) 0x401660=%08x (want 00000039) 0x4010a8=%08x\n",
				dc1[0x628 / 4], dc1[0x660 / 4], dc1[0xa8 / 4]);
			/*
			 * The firmware's own three read-backs of 0x401628, packed into COM_REG2
			 * (§9 IT-152). Byte2 is the value IMMEDIATELY after the store, byte1 the
			 * value at the end of ring_bind_default, byte0 a control read of 0x401660
			 * (must be 0x39). This distinguishes "the store never takes" from "something
			 * clears it afterwards" -- which a host-side read at t~6 s cannot.
			 */
			dev_err(dev->dev,
				"  dcsweep[628probe]: COM_REG2=%08x  (byte2=immediate, byte1=end-of-bind, byte0=0x660 control want 39)\n",
				rf_2a4m1_reg_read(dev, 0x0738));
			/*
			 * ALL EIGHT per-endpoint config registers, not just the one §9 IT-151
			 * happened to print. The rung that follows writes 0x8b to this set, and a
			 * one-variable rung needs every BEFORE value banked rather than a sample --
			 * otherwise "ours read 0x89" is a claim about one register generalised to
			 * eight. Addresses are the measured list from the stores at 0x4fd8..0x500c;
			 * there is no formula (§9 IT-151).
			 */
			{
				static const u32 epcfg_off[8] = {
					0x088u, 0x098u, 0x0a8u, 0x0b8u,
					0x0c8u, 0x0e8u, 0x108u, 0x128u
				};
				u32 k;

				for (k = 0; k < 8; k++)
					dev_err(dev->dev,
						"  dcsweep[epcfg]: 0x401%03x = %08x  (vendor writes 0000008b)\n",
						epcfg_off[k], dc1[epcfg_off[k] / 4]);
			}
			rf_2a4m1_dc_report(dev, "baseline", dc1, dc2, NULL, NULL);
		} else {
			kfree(dc1); kfree(dc2); kfree(dc3); kfree(dcm); kfree(dca);
			dc1 = dc2 = dc3 = dcm = dca = NULL;
		}
	}
#endif
#ifdef RF2A4M1_PROBE_FCE_SWEEP
	/* Bracket the FIRST reply-expecting command, on whichever firmware is loaded. */
	if (wait_resp && !sweep_done) {
		sweep_before = kmalloc_array(RF2A4M1_SWEEP_WORDS, sizeof(u32), GFP_KERNEL);
		sweep_after  = kmalloc_array(RF2A4M1_SWEEP_WORDS, sizeof(u32), GFP_KERNEL);
		if (sweep_before && sweep_after) {
			sweeping   = true;
			sweep_done = true;
			rf_2a4m1_fce_sweep(dev, sweep_before);
		} else {
			kfree(sweep_before);
			kfree(sweep_after);
			sweep_before = sweep_after = NULL;
		}
	}
#endif

	/* Fire-and-forget (seq 0): the firmware queues no response. */
	if (!wait_resp) {
		info = (rlen & 0xffffu)
		     | ((u32)cmd << MT_TXD_CMD_INFO_TYPE_SHIFT)
		     | MT_TXD_INFO_D_PORT_CPU_TX
		     | ((u32)MT_INFO_DMA_COMMAND << MT_TXD_INFO_TYPE_SHIFT);
		put_unaligned_le32(info, buf);
		if (len)
			memcpy(buf + 4, payload, len);
		ret = rf_2a4m1_bulk_out(dev, RF_2A4M1_EP_OUT_CMD, buf, total, &sent);
		kfree(buf);
		return ret < 0 ? ret : 0;
	}

	/* wait_resp: one DMA-mappable buffer serves the FIFO drains and the cmd-resp
	 * read (an on-stack buffer trips usb_hcd_map_urb_for_dma's "on stack" WARN). */
	drain = kmalloc(RF_2A4M1_RX_BUF_SZ, GFP_KERNEL);
	if (!drain) {
		kfree(buf);
		return -ENOMEM;
	}

	ret = -ETIMEDOUT;
	{
	int oneshot_ms = dev->mcu_oneshot_ms;
	unsigned long deadline = jiffies +
		msecs_to_jiffies(oneshot_ms > 0 ? oneshot_ms : 0);
	int attempts = oneshot_ms > 0 ? 1 : RF_2A4M1_MCU_CMD_ATTEMPTS;

	for (attempt = 0; attempt < attempts; attempt++) {
		int tries;

		if (oneshot_ms > 0 &&
		    rf_2a4m1_mcu_budget_ms(oneshot_ms, deadline, 1000) <= 0) {
			ret = -ETIMEDOUT;
			goto out;
		}
		/* Resync: flush stale cmd-resp, then (while the async ring is off)
		 * empty packet-RX so it can't back-pressure the shared FCE cmd path. */
		rf_2a4m1_mcu_drain(dev, RF_2A4M1_EP_IN_CMD, drain, RF_2A4M1_RX_BUF_SZ);
		if (!rf_2a4m1_rx_ring_armed(dev))
			rf_2a4m1_mcu_drain(dev, RF_2A4M1_EP_IN_RX, drain,
					   RF_2A4M1_RX_BUF_SZ);

#ifdef RF2A4M1_PROBE_USBDC_SWEEP
		/*
		 * AFTER THE DRAINS, BEFORE THE OUT SEND (§9 IT-157) -- the window §9 IT-156 got
		 * wrong. That iteration called its first interval "cmd-out" and concluded that
		 * 0x401100's +0 moves on the command arriving. But the interval STARTED before
		 * this attempt loop, so it contained rf_2a4m1_mcu_drain() on EP_IN_CMD -- and
		 * conditionally on EP_IN_RX -- i.e. IN traffic on the very endpoints in question,
		 * ahead of any OUT transfer. The conclusion was drawn from a window that was never
		 * clean.
		 *
		 * Three intervals instead of two now separate all of it:
		 *   dc2 -> dca   the IN DRAINS only, no OUT traffic at all
		 *   dca -> dcm   the OUT send only
		 *   dcm -> dc3   the IN polling, our reply's window
		 */
		if (dc_sweeping && !dc_drn_taken) {
			dc_drn_taken = true;
			rf_2a4m1_dc_sweep(dev, dca);
		}
#endif
		seq = (dev->mcu_seq = (dev->mcu_seq % 15) + 1);
		info = (rlen & 0xffffu)
		     | ((u32)seq << MT_TXD_CMD_INFO_SEQ_SHIFT)
		     | ((u32)cmd << MT_TXD_CMD_INFO_TYPE_SHIFT)
		     | MT_TXD_INFO_D_PORT_CPU_TX
		     | ((u32)MT_INFO_DMA_COMMAND << MT_TXD_INFO_TYPE_SHIFT);
		put_unaligned_le32(info, buf);
		if (len)
			memcpy(buf + 4, payload, len);

		{
			int out_ms = rf_2a4m1_mcu_budget_ms(oneshot_ms, deadline, 1000);

			if (oneshot_ms > 0 && out_ms <= 0) {
				ret = -ETIMEDOUT;
				goto out;
			}
			ret = rf_2a4m1_bulk_out_ms(dev, RF_2A4M1_EP_OUT_CMD, buf, total,
						   &sent, out_ms);
		}
		if (ret < 0) {
			if (ret == -ETIMEDOUT && oneshot_ms <= 0)
				continue;	/* transient bulk-out; re-issue */
			goto out;		/* real USB error, or one-shot deadline */
		}
#ifdef RF2A4M1_PROBE_USBDC_SWEEP
		/*
		 * THE MID SWEEP -- taken after the command has LANDED on the bulk-OUT endpoint
		 * and before a single byte is polled on the bulk-IN one (§9 IT-156).
		 *
		 * ⚠️ THIS SETTLES THE ARC'S LOAD-BEARING INFERENCE. §9 IT-154 read 0x401100 as the
		 * bulk-IN endpoint's block because it moved across the submit -- but the submit
		 * bracket contained BOTH events: our command going OUT and the reply expected IN.
		 * If 0x401100 is actually the OUT endpoint that just received the command, then
		 * `+0`/`+0xc` moving is fully explained by the command it took, its `+0x4` reading
		 * zero says nothing about our reply, and the real bulk-IN block is one of the other
		 * seven -- showing nothing, which would put the residue back outside the controller.
		 *
		 * Splitting the interval separates them with no new instrument:
		 *   dc2 -> dcm   the OUT endpoint taking the command
		 *   dcm -> dc3   the IN side, our reply
		 * A block that moves only in the first is OUT; only in the second is IN.
		 *
		 * Taken on the FIRST attempt only, so a retry cannot blur the two intervals.
		 */
		if (dc_sweeping && !dc_mid_taken) {
			dc_mid_taken = true;
			rf_2a4m1_dc_sweep(dev, dcm);
		}
#endif

		/* Poll the cmd-resp endpoint for the matching seq + CMD_DONE.
		 * The one-shot uses the wall deadline instead of 10 x 300 ms,
		 * and does not start a wait after that deadline has passed. */
		for (tries = oneshot_ms > 0 ? 64 : RF_2A4M1_MCU_RESP_TRIES; tries; tries--) {
			int got = 0, r, slice;

			slice = RF_2A4M1_MCU_RESP_TOUT_MS;
			if (oneshot_ms > 0) {
				slice = rf_2a4m1_mcu_budget_ms(oneshot_ms, deadline,
							       RF_2A4M1_MCU_RESP_TOUT_MS);
				if (slice <= 0) {
					ret = -ETIMEDOUT;
					goto out;
				}
			}
			r = rf_2a4m1_bulk_in(dev, RF_2A4M1_EP_IN_CMD, drain,
					     RF_2A4M1_RX_BUF_SZ, &got, slice);
			last_rc = r;
			rf_2a4m1_a1raw_dump(dev, cmd, "in", r, got, drain);
			if (r < 0) {
				if (r == -ETIMEDOUT) {
					/* Likely pkt-RX back-pressure on the shared
					 * FCE -- drain it (ring off) and keep polling.
					 * The one-shot skips that drain: it is another
					 * wait, and the deadline check above is the cap. */
					if (oneshot_ms <= 0 && !rf_2a4m1_rx_ring_armed(dev))
						rf_2a4m1_mcu_drain(dev,
							RF_2A4M1_EP_IN_RX, drain,
							RF_2A4M1_RX_BUF_SZ);
					continue;
				}
				ret = r;	/* real USB error -- surface it */
				goto out;
			}
			if (got >= 4) {
				u32 rxfce = get_unaligned_le32(drain);
				u8 rseq = (rxfce >> MT_RXD_CMD_INFO_CMD_SEQ_SHIFT) & 0xf;
				u8 evt  = (rxfce >> MT_RXD_CMD_INFO_EVT_TYPE_SHIFT) & 0xf;

				resp_seen++;
				last_rxfce = rxfce;
				if (rseq == seq && evt == MT_EVT_CMD_DONE) {
					/*
					 * §9 IT-175 (R6) -- CAPTURE THE REPLY PAYLOAD.
					 *
					 * Until now mcu_cmd() proved a reply ARRIVED and threw its
					 * contents away, which is all the datapath arc needed. R6
					 * asks whether the A1 commands DO anything, and "returned
					 * success" is not an answer -- the payload IS the observable
					 * for IDENTITY caps, REPORT counters, CAL_REPORT verdicts and
					 * the MOD state machine. Captured here, at the one point the
					 * frame is known to be OUR reply (seq matched, evt CMD_DONE).
					 *
					 * LEN comes from the rxfce, not from `got`: the transfer
					 * carries the MT_DMA_HDRS framing, so `got` is declared+8.
					 */
					u32 dlen = rxfce & 0x3fffu;
					u32 avail = (got > 4) ? (u32)(got - 4) : 0u;
					u32 i;

					/*
					 * RAW CAPTURE TOO. A decoded payload is a CLAIM about the
					 * frame; the bytes are the frame. The first R6 run reported
					 * nwords=2 and all-zero words for all nine commands --
					 * including IDENTITY, which cannot legitimately answer zero --
					 * and uniform output across nine different commands is the
					 * signature of a broken reader, not nine broken commands. So
					 * the raw frame ships beside the decode and the two are
					 * checked against each other.
					 */
					rf2a4m1_resp_got = got;
					rf2a4m1_resp_rxfce = rxfce;
					for (i = 0; i < RF2A4M1_RAW_MAX && (int)(i * 4) < got; i++)
						rf2a4m1_resp_raw[i] =
							get_unaligned_le32(drain + i * 4);
					rf2a4m1_resp_nraw = i;

					if (dlen > avail)
						dlen = avail;
					rf2a4m1_resp_nwords = dlen / 4u;
					if (rf2a4m1_resp_nwords > RF2A4M1_RESP_MAX)
						rf2a4m1_resp_nwords = RF2A4M1_RESP_MAX;
					for (i = 0; i < rf2a4m1_resp_nwords; i++)
						rf2a4m1_resp_words[i] =
							get_unaligned_le32(drain + 4 + i * 4);
					ret = 0;
					/* The matched frame is already logged as tag=in.
					 * One more read catches a payload that arrived
					 * as its own event after CMD_DONE. 200 ms, then
					 * stop, including on -ETIMEDOUT. */
					if (oneshot_ms > 0) {
						int ngot = 0, nr;

						nr = rf_2a4m1_bulk_in(dev,
							RF_2A4M1_EP_IN_CMD, drain,
							RF_2A4M1_RX_BUF_SZ, &ngot, 200);
						rf_2a4m1_a1raw_dump(dev, cmd, "next",
								    nr, ngot, drain);
					}
					goto out;
				}
			}
			/* else stale/mismatched -- keep draining within this attempt */
		}
		ret = -ETIMEDOUT;	/* no CMD_DONE this attempt -> re-issue */
	}
	} /* oneshot budget scope */
out:
#ifdef RF2A4M1_PROBE_TX0
	/*
	 * POST: leg C was posted from inside fw_fce_respond() while this command was being
	 * handled, so it can only be here. The pre-read above already consumed legs A and B,
	 * which is what makes anything found now unambiguous (§9 IT-160).
	 */
	if (tx0_probing) {
		rf_2a4m1_probe_tx0_check(dev, "post", NULL, &tx0_c_seen, 8, 200, false);
		/*
		 * THE LATE PASS (§9 IT-166) -- the one reading that can distinguish DELAYED from
		 * DISCARDED, and nothing else in this round is worth proposing until it is done.
		 *
		 * Every "lost" leg so far was declared lost after a 1.6 s window. A frame that
		 * egresses late is indistinguishable from one that never egressed, and this arc
		 * has already been wrong once about "did it happen or did I stop looking"
		 * (§9 IT-161's byte-range recogniser). 40 reads at 250 ms is a ~10 s window, run
		 * AFTER the command sequence and every other diagnostic has completed.
		 *
		 * If a C or D leg turns up here, "discarding" is the wrong word for all of it and
		 * the question becomes what STALLS the frame -- a different investigation with a
		 * different shape.
		 */
		{
			u32 before = rf2a4m1_win_seen;
			bool late_ctrl = false, late_c = false;

			u64 t0 = ktime_get_ns();
			u64 dt;

			rf_2a4m1_probe_tx0_check(dev, "late", &late_ctrl, &late_c, 20, 250, true);
			dt = div_u64(ktime_get_ns() - t0, NSEC_PER_MSEC);
			/*
			 * PRINT HOW LONG THE WAIT ACTUALLY TOOK. Three versions of this pass
			 * stopped early -- on `break`, on got==0, on -ETIMEDOUT -- and every time
			 * the tell was a duration inconsistent with the parameters. Now the log
			 * carries it, so "nothing arrived late" can never again be reported by a
			 * pass that did not wait.
			 */
			dev_err(dev->dev,
				"  tx0probe: LATE  win_seen 0x%03x -> 0x%03x   C2_late=%d   waited=%llums (expect ~10000)\n",
				before, rf2a4m1_win_seen, late_c, dt);
			if (rf2a4m1_win_seen != before || late_c)
				dev_err(dev->dev,
					"  tx0probe: LATE VERDICT -- a leg arrived AFTER the short window: frames are DELAYED, not discarded; every earlier 'lost' verdict needs re-reading\n");
			else
				dev_err(dev->dev,
					"  tx0probe: LATE VERDICT -- nothing new in ~10 s: the missing legs are genuinely absent, not late\n");
		}
		rf_2a4m1_probe_tx0_verdict(dev, tx0_ctrl_seen, tx0_c_seen);
	}
#endif
#ifdef RF2A4M1_PROBE_FCE_SWEEP
	/*
	 * AFTER the command resolves, either way. Taken on SUCCESS as well as failure, and that
	 * is the whole point: on stock this path is the successful one, and its change-set is the
	 * reference our failing change-set is diffed against.
	 */
	if (sweeping) {
		rf_2a4m1_fce_sweep(dev, sweep_after);
		dev_err(dev->dev, "  sweep: cmd=%u seq=%u ret=%d (%s)\n",
			cmd, seq, ret, ret ? "FAILED" : "REPLIED");
		rf_2a4m1_fce_sweep_report(dev, sweep_before, sweep_after);
	}
	kfree(sweep_before);
	kfree(sweep_after);
#endif
#ifdef RF2A4M1_PROBE_USBDC_SWEEP
	if (dc_sweeping) {
		u32 attributable;

		rf_2a4m1_dc_sweep(dev, dc3);
		dev_err(dev->dev, "  dcsweep: cmd=%u seq=%u ret=%d (%s)\n",
			cmd, seq, ret, ret ? "FAILED" : "REPLIED");
		/*
		 * TWO INTERVALS, NOT ONE (§9 IT-156). Both are baseline-subtracted against the
		 * same noise set, so a block that appears in "cmd-out" took the command and one
		 * that appears only in "reply-in" is the endpoint our frame was aimed at.
		 */
		if (dc_mid_taken && dc_drn_taken) {
			/*
			 * THE ENDPOINT IDENTIFICATION, from measurement (§9 IT-157). The eight
			 * per-endpoint config registers read SIX 0x89 and TWO 0x88 before any
			 * firmware write (§9 IT-152 read leg), and mainline REFUSES TO PROBE this
			 * device unless it enumerates exactly six bulk-OUT and two bulk-IN
			 * (mt7601u usb.c: `if (ep_i != __MT_EP_IN_MAX || ep_o != __MT_EP_OUT_MAX)`
			 * -> -EINVAL). Six against six and two against two, so bit0 of the
			 * pre-write config value is the direction bit, and the two IN blocks are
			 * 0x4010b0 and 0x401100.
			 *
			 * ⚠️ THE SIGNAL EXISTS ONLY BEFORE THE FIRMWARE WRITES. 0x8b sets bit0 on
			 * all eight, so §9 IT-152's rung -- and the vendor's own init, which writes
			 * the same 0x8b -- erase the discriminator. It has to be read pre-write.
			 */
			rf_2a4m1_dc_report(dev, "in-drain", dc2, dca, dc1, dc2);
			rf_2a4m1_dc_report(dev, "cmd-out",  dca, dcm, dc1, dc2);
			rf_2a4m1_dc_report(dev, "reply-in", dcm, dc3, dc1, dc2);
		}
		attributable = rf_2a4m1_dc_report(dev, "submit", dc2, dc3, dc1, dc2);
		/*
		 * The verdict line, stated as membership rather than interpretation. Zero here
		 * means nothing in the DC block moved for the bulk-IN submit that did not also
		 * move for EP0 traffic alone -- which would say the frame never reaches this
		 * controller at all.
		 */
		dev_err(dev->dev,
			"  dcsweep: VERDICT %u register(s) attributable to the submit\n",
			attributable);
		/*
		 * THE ENDPOINT-BLOCK COMPARISON, ours-vs-ours with the ENDPOINT as the variable
		 * (§9 IT-154).
		 *
		 * The eight per-endpoint config registers are all congruent to 8 mod 0x10, so the
		 * controller's layout is BLOCKS OF 0x10 WITH THE CONFIG REGISTER AT +8 -- derived
		 * from the measured addresses, not assumed (the last formula in these comments
		 * matched none of them). EP0's own block is USB_BASE = 0x401000, and its +8 is
		 * 0x401008, which this driver's firmware already knows as USB_IN_TRIGGER. Same
		 * offset, same meaning, so the derivation is anchored on a register we drive.
		 *
		 * That gives a control the arc has never used: EP0 is a demonstrably WORKING
		 * endpoint and 0x401100 a demonstrably FAILING one, in the same block, on the same
		 * controller, at the same moment. There is no host path to 0x401xxx on stock, so
		 * this ours-vs-ours pair is the substitute for the stock leg that cannot exist.
		 *
		 * Printed for all three snapshots because the interesting question is not only
		 * "what changed" but "does it return to rest": the baseline pair brackets ~1024
		 * COMPLETED EP0 transfers, so if EP0's block reads identically across it while the
		 * bulk-IN block retains a changed value across the submit, the working endpoint
		 * settles and the failing one does not.
		 */
		{
			static const u32 blk[2] = { 0x000u, 0x100u };  /* EP0, and the mover's block */
			u32 b, w;

			for (b = 0; b < 2; b++)
				for (w = 0; w < 4; w++)
					dev_err(dev->dev,
						"  epblk: 0x401%03x  s1=%08x s2=%08x s3=%08x%s\n",
						blk[b] + w * 4u,
						dc1[(blk[b] + w * 4u) / 4],
						dc2[(blk[b] + w * 4u) / 4],
						dc3[(blk[b] + w * 4u) / 4],
						(w == 2) ? "   <- +8, the config/trigger offset" : "");
		}
	}
	kfree(dc1);
	kfree(dc2);
	kfree(dc3);
	kfree(dcm);
	kfree(dca);
#endif
	if (ret) {
		dev_err(dev->dev,
			"mcu_cmd cmd=%u seq=%u FAILED: resp_seen=%d last_rxfce=0x%08x last_rc=%d\n",
			cmd, seq, resp_seen, last_rxfce, last_rc);
		/*
		 * THE RING-STATE READ-BACK -- the discriminator mediatek section 9 IT-121's
		 * PARTIAL verdict asks for, and it costs one EP0 read per failed command.
		 *
		 * With the firmware's ring published, `resp_seen=0` has two very different
		 * causes and the registers separate them cleanly:
		 *   base != our array   -> our publish did not stick (someone overwrote it)
		 *   hw == cpu           -> the FCE never posted a descriptor: the frame is not
		 *                          reaching the ring at all (routing/PDMA config)
		 *   hw  > cpu           -> the frame WAS posted and the firmware did not consume
		 *                          it: the defect is in our dequeue or its DMA_DONE test
		 * Read-only, and safe precisely because EP0 is alive at this point -- which is
		 * itself the thing IT-117's RMW fix established.
		 */
		dev_err(dev->dev,
			"  ring: base=0x%08x count=%u cpu_idx=0x%08x hw_idx=0x%08x\n",
			rf_2a4m1_reg_read(dev, MT_TX_CPU_FROM_FCE_BASE_PTR),
			rf_2a4m1_reg_read(dev, MT_TX_CPU_FROM_FCE_MAX_COUNT),
			rf_2a4m1_reg_read(dev, MT_TX_CPU_FROM_FCE_CPU_DESC_IDX),
			rf_2a4m1_reg_read(dev, MT_TX_CPU_FROM_FCE_CPU_DESC_IDX + 4));
		/*
		 * THE FCE/PSE/PDMA CONFIG READ-BACK.
		 *
		 * The ring read-back above already proved the firmware side: our BASE_PTR stuck
		 * and hw_idx never moves, so the FCE is not posting. That leaves the FCE's own
		 * configuration, and there are three standing candidates (mediatek section 9
		 * IT-121). Rather than program registers on a guess, MEASURE the live config --
		 * these are all read-only over EP0, which is proven alive at this point.
		 *
		 * What each value would mean:
		 *   pse_ctrl  != 1        the PSE was left disabled, so nothing is switched to the
		 *                         CPU port at all
		 *   pdma_conf != 0x44     the host's write did not stick, or the MCU/an earlier
		 *                         step cleared it -- and 0x44's bits are the CPU-port
		 *                         PDMA enables
		 *   skip_fs   != 3        first-segment handling is off, which changes whether a
		 *                         command frame is presented as a complete descriptor
		 *   usb_dma   RX/TX_BULK  the bulk path itself is disabled
		 *   tx ring   base/count  whether OUR response ring publish stuck too, which the
		 *                         first read-back never checked -- if the TX publish stuck
		 *                         but the RX one is fine, the two directions are
		 *                         configured differently and that difference is the lead
		 */
		dev_err(dev->dev,
			"  fce: pse_ctrl=0x%08x pdma_conf=0x%08x skip_fs=0x%08x usb_dma=0x%08x\n",
			rf_2a4m1_reg_read(dev, MT_FCE_PSE_CTRL),
			rf_2a4m1_reg_read(dev, MT_FCE_PDMA_GLOBAL_CONF),
			rf_2a4m1_reg_read(dev, MT_FCE_SKIP_FS),
			rf_2a4m1_reg_read(dev, MT_USB_DMA_CFG));
		dev_err(dev->dev,
			"  txring: base=0x%08x count=%u cpu_idx=0x%08x hw_idx=0x%08x\n",
			rf_2a4m1_reg_read(dev, 0x0990),
			rf_2a4m1_reg_read(dev, 0x0994),
			rf_2a4m1_reg_read(dev, 0x0998),
			rf_2a4m1_reg_read(dev, 0x099c));
#ifdef RF2A4M1_PROBE_USBDC
		/*
		 * READ THE TX DESCRIPTOR BACK OUT OF DEVICE RAM, via the firmware's
		 * EP0_PROBE_MEMRD window (wIndex 0xf800 | idx -> 0xc000 + idx*4).
		 *
		 * Everything so far has checked what we INTENDED to write. This checks what
		 * the descriptor actually HOLDS after the post -- the ctrl word the DMA engine
		 * reads, and buf0. With TX-DONE raised (section 9 IT-138) and no bytes on the
		 * wire, SD_LEN0 = 0 here would mean the engine dutifully transmitted nothing,
		 * and a buf0 that is not our response buffer would be a different failure
		 * nobody has looked for. Read-only.
		 */
		{
			u32 txbase = rf_2a4m1_reg_read(dev, 0x0990);
			u32 i;

			for (i = 0; i < 2; i++) {
				u32 d = txbase + i * 16u;
				u32 b0;
/*
 * TWO MCU-RAM PAGES NOW (§9 IT-155): 0xf800 reaches 0xc000-0xcffc and 0xfd00
 * reaches 0xd000-0xd3fc. The second exists because the image grew past ~52 KB
 * and the response buffers moved above the first window, which the range guard
 * caught -- a run reported buf0=0x0000d0c4 as out of range rather than quietly
 * reading 0xc0c4 and presenting the wrong words as the artifact.
 */
#define RF2A4M1_MEM_OK(a) (((a) >= 0xc000u && (a) <= 0xcff0u) || \
			   ((a) >= 0xd000u && (a) <= 0xd3f0u))
#define RF2A4M1_MEM(a) rf_2a4m1_reg_read(dev, \
		((a) >= 0xd000u) ? (0xfd00u | (((a) - 0xd000u) >> 2)) \
				 : (0xf800u | (((a) - 0xc000u) >> 2)))
				b0 = RF2A4M1_MEM(d);
				dev_err(dev->dev,
					"  txdesc[%u]@0x%04x: buf0=0x%08x ctrl=0x%08x buf1=0x%08x info=0x%08x\n",
					i, d, b0, RF2A4M1_MEM(d + 4u),
					RF2A4M1_MEM(d + 8u), RF2A4M1_MEM(d + 12u));
				/*
				 * AND THE BUFFER CONTENT -- the bytes the DMA engine actually
				 * reads. The descriptor is now known-good (IT-139: SD_LEN0=8,
				 * valid buf0, correct info), so the payload is the only part of
				 * the frame nobody has inspected. Word 0 must be the rxfce info
				 * word fw_fce_respond() composed (SELF_GEN | seq<<16 | evt<<20 |
				 * len); word 1 is the single response word. Zeros here would mean
				 * a well-formed descriptor over an empty payload -- a different
				 * failure entirely from "retired but not transmitted".
				 *
				 * Range-guard: the window only decodes 0xc000..0xcffc, and a
				 * request outside it would read an unrelated address rather than
				 * fail, which would look like data.
				 */
				if (RF2A4M1_MEM_OK(b0))
					dev_err(dev->dev,
						"  txbuf[%u]@0x%04x: %08x %08x %08x %08x\n",
						i, b0, RF2A4M1_MEM(b0), RF2A4M1_MEM(b0 + 4u),
						RF2A4M1_MEM(b0 + 8u), RF2A4M1_MEM(b0 + 12u));
				else
					dev_err(dev->dev,
						"  txbuf[%u]: buf0=0x%08x outside both read windows (0xc000-0xcffc, 0xd000-0xd3fc)\n",
						i, b0);
#undef RF2A4M1_MEM
#undef RF2A4M1_MEM_OK
			}
		}
#endif
		/*
		 * THE OTHER TWO RING BLOCKS, and 0x9e0/0x9e8.
		 *
		 * A live stock dongle (read through mt76 debugfs, 2026-08-27) has ALL FOUR ring
		 * blocks configured -- 0x980=0xdeb4, 0x990=0xded4, 0x9a0=0xde74, 0x9b0=0xde94,
		 * every one count=2 -- while we configure only the command ring and one TX ring.
		 * If the FCE's CPU-port PDMA walks all four blocks, an unconfigured sibling could
		 * stall the one we care about, which is a standing candidate for why our producer
		 * index never moves. Stock also carries 0x9e8=0x03030003, which no write in this
		 * driver produces.
		 *
		 * Measure before changing: if ours already reads 0x03030003 it is a reset default
		 * and not a difference at all, and building a fix for it would be inventing work.
		 */
		/*
		 * DOWNSTREAM OF THE RING. The TX-ring instrument is now validated (mediatek
		 * section 9 IT-128: an unsendable descriptor is refused and hw_idx does NOT
		 * advance), so the FCE demonstrably ACCEPTS our response and the frame still
		 * never reaches the endpoint. That puts the residue after acceptance, and these
		 * are the registers a live stock dongle carries there:
		 *     0x80c = 0x03ff0233   MT_FCE_L2_STUFF (OTHER_PORT = 3 = HOST)
		 *     0x810 = 0   0x9c8 = 0   0x9cc = 0   0x9d0 = 2   0x9d4 = 0
		 * Read ours and diff. Measurement only -- no field is being changed on a guess.
		 */
		/*
		 * 0x804 IS NEW HERE (§9 IT-144). A write census over the vendor image found a
		 * SINGLE read-modify-write to 0x410804 in the whole binary, immediately after the
		 * datapath init returns -- lwi / slli #8 / srli45 #8 / swi, i.e. CLEAR bits[31:24].
		 * Every FCE/PSE register this arc has matched is on the list except this one:
		 * 0x800, 0x80c, 0x810, 0x9c4, 0x9e0/0x9e8, 0xa6c and the ring blocks were all
		 * compared, and 0x804 never was. Its meaning is unresolved; this reads it, and a
		 * reading is not an instruction.
		 */
		/* The print moved to rf_2a4m1_fce_census() so a healthy boot sees it too
		 * (IT-263); it stays here because an MCU command that failed is exactly where
		 * this block was born, and the comments above it are about these registers. */
		rf_2a4m1_fce_census(dev, "mcu-cmd-fail");
#ifdef RF2A4M1_PROBE_USBDC
		/*
		 * THE MCU'S OWN INTERRUPT CONTROLLER, 0x400200-0x400278, via the firmware's
		 * third read window (wIndex 0xfc00 | idx -> 0x400000 + idx*4).
		 *
		 * §9 IT-144: a complete census of the vendor image's writes to 0x410800-0x410fff
		 * found NO post-submit gate -- nothing runs between the submit's single `sbi` and
		 * the frame appearing. The one boot-time write that is NOT in the WLAN window is
		 * `0x400230 = 1`, the final action of boot, in this block: 0x400210 is its status,
		 * 0x400214 its enable mask, established via the vector registrar at 0x5c3c.
		 *
		 * ⚠️ CARRY THE PEER'S OWN CAVEAT, because it is the right one: if 0x400230 is only
		 * the INTC master enable it should NOT gate DMA egress -- we poll with GIE off and
		 * the reapers do no MMIO, so an unarmed interrupt controller costs us nothing. It
		 * qualifies only if it is broader than an IRQ mask, and that cannot be settled from
		 * the image. So this is a READING, not a candidate: a difference here is a lead to
		 * characterise, exactly as 0x810 was, and never an instruction to write it.
		 *
		 * There is no host path to 0x400xxx on stock (the mcu_regidx anchor proved it), so
		 * the comparison is ours-read-here against what the vendor's code writes.
		 */
		{
			u32 a;

			for (a = 0x400200u; a <= 0x400278u; a += 0x10u)
				dev_err(dev->dev,
					"  intc[0x%06x]: %08x %08x %08x %08x\n", a,
					rf_2a4m1_reg_read(dev, 0xfc00u | ((a - 0x400000u) >> 2)),
					rf_2a4m1_reg_read(dev, 0xfc00u | ((a + 4u - 0x400000u) >> 2)),
					rf_2a4m1_reg_read(dev, 0xfc00u | ((a + 8u - 0x400000u) >> 2)),
					rf_2a4m1_reg_read(dev, 0xfc00u | ((a + 12u - 0x400000u) >> 2)));
		}
#endif
		dev_err(dev->dev,
			"  ring0: base=0x%08x count=%u | frame: base=0x%08x count=%u | 9e0=0x%08x 9e8=0x%08x\n",
			rf_2a4m1_reg_read(dev, 0x0980),
			rf_2a4m1_reg_read(dev, 0x0984),
			rf_2a4m1_reg_read(dev, 0x09b0),
			rf_2a4m1_reg_read(dev, 0x09b4),
			rf_2a4m1_reg_read(dev, 0x09e0),
			rf_2a4m1_reg_read(dev, 0x09e8));
	}
	kfree(drain);
	kfree(buf);
	return ret;
}

static int rf_2a4m1_mcu_cmd(struct rf_2a4m1_dev *dev, u8 cmd,
			    const u8 *payload, int len, bool wait_resp)
{
	int ret;

	mutex_lock(&dev->mcu_lock);
	ret = __rf_2a4m1_mcu_cmd(dev, cmd, payload, len, wait_resp);
	mutex_unlock(&dev->mcu_lock);
	return ret;
}

static int rf_2a4m1_mcu_calibrate(struct rf_2a4m1_dev *dev, u32 cal, u32 val)
{
	u8 pl[8];

	put_unaligned_le32(cal, pl);
	put_unaligned_le32(val, pl + 4);
	return rf_2a4m1_mcu_cmd(dev, MT_CMD_CALIBRATION_OP, pl, 8, true);
}

static int rf_2a4m1_mcu_function_select(struct rf_2a4m1_dev *dev, u32 func, u32 val)
{
	u8 pl[8];

	put_unaligned_le32(func, pl);
	put_unaligned_le32(val, pl + 4);
	return rf_2a4m1_mcu_cmd(dev, MT_CMD_FUN_SET_OP, pl, 8, func == 5);
}

static int rf_2a4m1_mcu_burst_write(struct rf_2a4m1_dev *dev, u32 offset,
				    const u32 *vals, int n)
{
	const int max_per = MT_MCU_INBAND_MAX_LEN / 4 - 1;	/* 47 words */
	u8 pl[MT_MCU_INBAND_MAX_LEN];
	int off = 0, ret = 0;

	mutex_lock(&dev->mcu_lock);
	while (off < n) {
		int cnt = min(n - off, max_per), i;

		put_unaligned_le32(MT_MCU_MEMMAP_WLAN + offset + (u32)off * 4, pl);
		for (i = 0; i < cnt; i++)
			put_unaligned_le32(vals[off + i], pl + 4 + i * 4);
		ret = __rf_2a4m1_mcu_cmd(dev, MT_CMD_BURST_WRITE, pl,
					 (cnt + 1) * 4, (off + cnt) == n);
		if (ret < 0)
			break;
		off += cnt;
	}
	mutex_unlock(&dev->mcu_lock);
	return ret < 0 ? ret : 0;
}

/* ---- table writers ---- */
static int rf_2a4m1_wr_mac_table(struct rf_2a4m1_dev *dev,
				 const struct rf_2a4m1_mac_rp *t, int n)
{
	int i, r;

	for (i = 0; i < n; i++)
		if ((r = rf_2a4m1_reg_write(dev, t[i].reg, t[i].val)) < 0)
			return r;
	return 0;
}
/*
 * D1 (default OFF): the MCU RANDOM_WRITE transport, mirroring mainline's
 * mt7601u_write_reg_pairs(). Payload is (addr_le32, value_le32) pairs; the MCU decodes the
 * target space from the address's top bits. Chunked at MT_MCU_INBAND_MAX_LEN / 8 = 24 pairs,
 * and only the FINAL chunk waits for a response -- the same batching contract
 * rf_2a4m1_mcu_burst_write already uses, and the same one mainline uses (`cnt == n`).
 *
 * Deliberately NOT a shared helper over both tables: the address encodings differ (BBP is a
 * flat register number, RF is bank << 16 | reg), and folding them behind a void* plus a flag
 * would hide the one thing a reader needs to check.
 */
static int rf_2a4m1_mcu_wr_bbp_table(struct rf_2a4m1_dev *dev,
				     const struct rf_2a4m1_bbp_rp *t, int n)
{
	const int max_per = MT_MCU_INBAND_MAX_LEN / 8;		/* 24 pairs */
	u8 pl[MT_MCU_INBAND_MAX_LEN];
	int off = 0, ret = 0;

	mutex_lock(&dev->mcu_lock);
	while (off < n) {
		int cnt = min(n - off, max_per), i;

		for (i = 0; i < cnt; i++) {
			put_unaligned_le32(MT_MCU_BBP_ADDR(t[off + i].reg),
					   pl + i * 8);
			put_unaligned_le32(t[off + i].val, pl + i * 8 + 4);
		}
		ret = __rf_2a4m1_mcu_cmd(dev, MT_CMD_RANDOM_WRITE, pl,
					 cnt * 8, (off + cnt) == n);
		if (ret < 0)
			break;
		off += cnt;
	}
	mutex_unlock(&dev->mcu_lock);
	return ret < 0 ? ret : 0;
}

static int rf_2a4m1_mcu_wr_rf_table(struct rf_2a4m1_dev *dev,
				    const struct rf_2a4m1_rf_rp *t, int n)
{
	const int max_per = MT_MCU_INBAND_MAX_LEN / 8;		/* 24 pairs */
	u8 pl[MT_MCU_INBAND_MAX_LEN];
	int off = 0, ret = 0;

	mutex_lock(&dev->mcu_lock);
	while (off < n) {
		int cnt = min(n - off, max_per), i;

		for (i = 0; i < cnt; i++) {
			put_unaligned_le32(MT_MCU_RF_ADDR(t[off + i].bank,
							  t[off + i].reg),
					   pl + i * 8);
			put_unaligned_le32(t[off + i].val, pl + i * 8 + 4);
		}
		ret = __rf_2a4m1_mcu_cmd(dev, MT_CMD_RANDOM_WRITE, pl,
					 cnt * 8, (off + cnt) == n);
		if (ret < 0)
			break;
		off += cnt;
	}
	mutex_unlock(&dev->mcu_lock);
	return ret < 0 ? ret : 0;
}

/*
 * §9 IT-214 mode 3: single-register MCU writes, for the RUNTIME callers.
 *
 * These reuse the batching table writers with n = 1 rather than open-coding the payload, so a
 * runtime write and a table write are byte-identical on the wire apart from the batch size --
 * the framing caveat §9 IT-210 had to attach to its bisect does not recur here, because there
 * is only ever one shape in play for these callers.
 */
static int rf_2a4m1_mcu_wr_bbp_one(struct rf_2a4m1_dev *dev, u8 reg, u8 val)
{
	const struct rf_2a4m1_bbp_rp e = { .reg = reg, .val = val };

	return rf_2a4m1_mcu_wr_bbp_table(dev, &e, 1);
}

static int rf_2a4m1_mcu_wr_rf_one(struct rf_2a4m1_dev *dev, u8 bank, u8 reg, u8 val)
{
	const struct rf_2a4m1_rf_rp e = { .bank = bank, .reg = reg, .val = val };

	return rf_2a4m1_mcu_wr_rf_table(dev, &e, 1);
}

static int rf_2a4m1_wr_bbp_table(struct rf_2a4m1_dev *dev,
				 const struct rf_2a4m1_bbp_rp *t, int n)
{
	int i, r;

	if (rf2a4m1_bbp_via_mcu()) {		/* modes 1 and 2; default off */
		r = rf_2a4m1_mcu_wr_bbp_table(dev, t, n);
		/* Batch path does not enter bbp_wr, so each pair is noted here.
		 * A failed chunk's rc applies to every pair in the table; mode 3
		 * never takes this branch and is counted once inside bbp_wr. */
		for (i = 0; i < n; i++)
			rf_2a4m1_bbp_note(dev, true, t[i].reg, r);
		return r;
	}
	for (i = 0; i < n; i++)
		if ((r = rf_2a4m1_bbp_wr(dev, t[i].reg, t[i].val)) < 0)
			return r;
	return 0;
}
static int rf_2a4m1_wr_rf_table(struct rf_2a4m1_dev *dev,
				const struct rf_2a4m1_rf_rp *t, int n)
{
	int i, r;

	if (rf2a4m1_rf_via_mcu())		/* mode 1 ONLY -- measured fatal, §9 IT-207 */
		return rf_2a4m1_mcu_wr_rf_table(dev, t, n);

	/*
	 * §9 IT-210 bisect. Dispatched PER PAIR rather than per table, because the fatal write
	 * may sit anywhere and a per-table split could not straddle a boundary.
	 *
	 * ⚠️ CORRECTED: this reuses the batching writer with n = 1, so each MCU write here is its
	 * own SINGLE-PAIR RANDOM_WRITE command, while mode 1 batches 24 pairs per command. An
	 * earlier version of this comment claimed the legs "differ only in transport, not in
	 * framing" -- that was wrong. The framing differs too, which is why §9 IT-210's result is
	 * scoped as "the fatal write UNDER SINGLE-PAIR FRAMING" and mode 1's batched death is
	 * recorded as consistent with it rather than proven identical.
	 *
	 * 🎯 RESULT (§9 IT-210): the boundary is N=57 survives / N=58 fatal, naming global index
	 * 57 = rf_channel[13] = RF bank 4, register 13, value 0x3d. Reproduced. Mainline sends
	 * that same write over that same transport, so it is fatal to OUR firmware's handling,
	 * not to the silicon.
	 */
	for (i = 0; i < n; i++, dev->rf_mcu_idx++) {
		if (rf2a4m1_rf_mcu_n > 0 && dev->rf_mcu_idx < (u32)rf2a4m1_rf_mcu_n)
			r = rf_2a4m1_mcu_wr_rf_table(dev, &t[i], 1);
		else
			r = rf_2a4m1_rf_wr(dev, t[i].bank, t[i].reg, t[i].val);
		if (r < 0)
			return r;
	}
	return 0;
}

/* ---- EEPROM (efuse) read ---- */
static int rf_2a4m1_efuse_read16(struct rf_2a4m1_dev *dev, u16 addr, u8 out[16])
{
	u32 val;
	int i;

	/* ~0 is both a failed read and a blank word, so every read here needs its status. */
	if (rf_2a4m1_reg_read_st(dev, MT_EFUSE_CTRL, &val))
		return -EIO;
	val &= ~(MT_EFUSE_CTRL_AIN | MT_EFUSE_CTRL_MODE);
	val |= ((u32)(addr & ~0xf) << 16) & MT_EFUSE_CTRL_AIN;	/* MODE=READ(0) */
	val |= MT_EFUSE_CTRL_KICK;
	rf_2a4m1_reg_write(dev, MT_EFUSE_CTRL, val);
	if (!rf_2a4m1_poll(dev, MT_EFUSE_CTRL, MT_EFUSE_CTRL_KICK, 0, 100))
		return -ETIMEDOUT;
	if (rf_2a4m1_reg_read_st(dev, MT_EFUSE_CTRL, &val))
		return -EIO;
	if ((val & MT_EFUSE_CTRL_AOUT) == MT_EFUSE_CTRL_AOUT) {
		memset(out, 0xff, 16);		/* hole in the usage map - ok */
		return 0;
	}
	for (i = 0; i < 4; i++) {
		if (rf_2a4m1_reg_read_st(dev, MT_EFUSE_DATA_BASE + (i << 2), &val))
			return -EIO;
		put_unaligned_le32(val, out + 4 * i);
	}
	return 0;
}

/* One per-rate power byte; a blank one means no offset. */
static s8 rf_2a4m1_ee_rate_power(u8 b)
{
	return b == 0xff ? 0 : (s8)rf_2a4m1_s6_to_int(b);
}

/* U-Boot mt7601u_config_tx_power_per_rate, then mt7601u_extra_power_over_mac. */
static void rf_2a4m1_config_tx_power_per_rate(struct rf_2a4m1_dev *dev, const u8 *e)
{
	u32 val;
	int i;

	for (i = 0; i < 5; i++) {
		val = get_unaligned_le32(e + MT_EE_TX_POWER_BYRATE_BASE + i * 4);
		if (~val)
			rf_2a4m1_reg_write(dev, MT_TX_PWR_CFG_0 + i * 4, val);
	}
	val = (rf_2a4m1_reg_read(dev, MT_TX_PWR_CFG_1) & 0x0000ff00) >> 8;
	val |= (rf_2a4m1_reg_read(dev, MT_TX_PWR_CFG_2) & 0x0000ff00) << 8;
	rf_2a4m1_reg_write(dev, MT_TX_PWR_CFG_7, val);
	val = (rf_2a4m1_reg_read(dev, MT_TX_PWR_CFG_4) & 0x0000ff00) >> 8;
	rf_2a4m1_reg_write(dev, MT_TX_PWR_CFG_9, val);
}

static int rf_2a4m1_eeprom_read(struct rf_2a4m1_dev *dev)
{
	struct rf_2a4m1_eeprom *ee = &dev->ee;
	u8 e[MT_EEPROM_SIZE];
	u32 alc0, v0, v1;
	u8 max_pwr;
	int i;

	for (i = 0; i + 16 <= MT_EEPROM_SIZE; i += 16)
		if (rf_2a4m1_efuse_read16(dev, (u16)i, e + i) < 0)
			return -EIO;

	memcpy(ee->mac, e + MT_EE_MAC_ADDR, 6);
	ee->rf_freq_off = (u8)rf_2a4m1_ee_field(e[MT_EE_FREQ_OFFSET]);
	ee->ref_temp = (s8)e[MT_EE_REF_TEMP];
	ee->lna_gain = (s8)e[MT_EE_LNA_GAIN];
	for (i = 0; i < 2; i++) {
		s8 r = (s8)e[MT_EE_RSSI_OFFSET + i];

		ee->rssi_offset[i] = (r < -10 || r > 10) ? 0 : r;
	}
	/*
	 * U-Boot mt7601u_set_chip_cap + mt7601u_init_tssi_params.
	 * A blank NIC_CONF_1 low byte clears TEMP_TX_ALC before the enable
	 * test. has_tssi still reads the raw word. Disabled leaves slope
	 * and offset at 0, so set_initial_tssi writes 10.
	 */
	{
		u16 nic_conf1 = get_unaligned_le16(e + MT_EE_NIC_CONF_1);
		bool has_tssi = (u16)~nic_conf1 &&
				(nic_conf1 & MT_EE_NIC_CONF_1_TX_ALC_EN);

		if ((nic_conf1 & 0xff) == 0xff)
			nic_conf1 &= 0xff00;
		ee->tssi_enabled = has_tssi &&
				   !(nic_conf1 & MT_EE_NIC_CONF_1_TEMP_TX_ALC);
		ee->tssi_slope = 0;
		ee->tssi_offset[0] = 0;
		ee->tssi_offset[1] = 0;
		ee->tssi_offset[2] = 0;
		if (ee->tssi_enabled) {
			ee->tssi_slope = e[MT_EE_TX_TSSI_SLOPE];
			ee->tssi_offset[0] = e[MT_EE_TX_TSSI_OFFSET_GROUP];
			ee->tssi_offset[1] = e[MT_EE_TX_TSSI_OFFSET_GROUP + 1];
			ee->tssi_offset[2] = e[MT_EE_TX_TSSI_OFFSET_GROUP + 2];
		}
	}

	alc0 = rf_2a4m1_reg_read(dev, MT_TX_ALC_CFG_0);
	max_pwr = (u8)((alc0 >> 16) & 0x3f);
	for (i = 0; i < 14; i++) {
		s8 p = rf_2a4m1_ee_field(e[MT_EE_TX_POWER_OFFSET + i]);

		if (p > (s8)max_pwr || p < 0)
			p = MT_DEFAULT_TX_POWER;
		ee->chan_pwr[i] = (u8)p;
	}
	memcpy(ee->txpwr_ch_raw, e + MT_EE_TX_POWER_OFFSET, 14);
	memcpy(ee->txpwr_byrate, e + MT_EE_TX_POWER_BYRATE_BASE, 20);
	v0 = get_unaligned_le32(e + MT_EE_TX_POWER_BYRATE_BASE);
	v1 = get_unaligned_le32(e + MT_EE_TX_POWER_BYRATE_BASE + 4);
	ee->cck_bw20[0]  = rf_2a4m1_ee_rate_power((u8)v0);
	ee->cck_bw20[1]  = rf_2a4m1_ee_rate_power((u8)(v0 >> 8));
	ee->ofdm_bw20[0] = rf_2a4m1_ee_rate_power((u8)(v0 >> 16));
	ee->ofdm_bw20[1] = rf_2a4m1_ee_rate_power((u8)(v0 >> 24));
	ee->ofdm_bw20[2] = rf_2a4m1_ee_rate_power((u8)v1);
	ee->ofdm_bw20[3] = rf_2a4m1_ee_rate_power((u8)(v1 >> 8));
	ee->valid = true;

	/* Adopt the chip MAC unless the efuse is blank/broadcast (PB10). */
	if (is_valid_ether_addr(ee->mac)) {
		memcpy(dev->macaddr.a, ee->mac, 6);
	} else {
		dev_warn(dev->dev,
			 "eeprom: missing/invalid MAC (%pM) — using stable locally-administered %pM\n",
			 ee->mac, dev->macaddr.a);
	}
	/* U-Boot mt7601u_config_tx_power_per_rate + mt7601u_extra_power_over_mac. */
	rf_2a4m1_config_tx_power_per_rate(dev, e);
	return 0;
}

/* ---- PHY calibrations (MCU-performed) + channel program ---- */
static void rf_2a4m1_vco_cal(struct rf_2a4m1_dev *dev)
{
	int r;

	rf_2a4m1_rf_wr(dev, 0, 4, 0x0a);
	rf_2a4m1_rf_wr(dev, 0, 5, 0x20);
	r = rf_2a4m1_rf_rr(dev, 0, 4);
	if (r >= 0)
		rf_2a4m1_rf_wr(dev, 0, 4, (u8)(r | 0x80));
	usleep_range(2000, 3000);
}

/* Calibration writes with a sticky error: the first failure ends the sequence. By default each
 * write is an MCU command with 9 s of retries, so a sequence that went on writing to a silent
 * MCU held probe(), and the USB device lock, for minutes. */
static void rf_2a4m1_cal_bbp(struct rf_2a4m1_dev *dev, int *err, u8 reg, u8 val)
{
	int r;

	if (*err)
		return;
	r = rf_2a4m1_bbp_wr(dev, reg, val);
	if (r < 0)
		*err = r;
}

static void rf_2a4m1_cal_rf(struct rf_2a4m1_dev *dev, int *err, u8 bank, u8 reg, u8 val)
{
	int r;

	if (*err)
		return;
	r = rf_2a4m1_rf_wr(dev, bank, reg, val);
	if (r < 0)
		*err = r;
}

static int rf_2a4m1_rxdc_cal(struct rf_2a4m1_dev *dev)
{
	u32 mac_ctrl;
	int i, err;

	/* Restored below: a failed read here would write ~0, which sets the reset bits. */
	err = rf_2a4m1_reg_read_st(dev, MT_MAC_SYS_CTRL, &mac_ctrl);
	if (err)
		return err;
	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL, MT_MAC_SYS_CTRL_ENABLE_RX);
	rf_2a4m1_cal_bbp(dev, &err, 158, 0x8d);
	rf_2a4m1_cal_bbp(dev, &err, 159, 0xfc);
	rf_2a4m1_cal_bbp(dev, &err, 158, 0x8c);
	rf_2a4m1_cal_bbp(dev, &err, 159, 0x4c);
	for (i = 20; i && !err; i--) {
		usleep_range(1000, 1500);
		rf_2a4m1_cal_bbp(dev, &err, 158, 0x8c);
		if (!err && rf_2a4m1_bbp_rr(dev, 159) == 0x0c)
			break;
	}
	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL, 0);
	rf_2a4m1_cal_bbp(dev, &err, 158, 0x8d);
	rf_2a4m1_cal_bbp(dev, &err, 159, 0xe0);
	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL, mac_ctrl);
	return err;
}

/* BW20/BW40 filter calibration (cal=true during init_cal, false at channel set). */
static int rf_2a4m1_set_bw_filter(struct rf_2a4m1_dev *dev, bool cal)
{
	u32 filter = cal ? 0 : 0x10000;

	if (dev->cur_bw == 40)
		filter |= 0x00100;
	{
		int ret = rf_2a4m1_mcu_calibrate(dev, MCU_CAL_BW, filter | 1);	/* TX */

		if (ret < 0)
			return ret;
	}
	return rf_2a4m1_mcu_calibrate(dev, MCU_CAL_BW, filter);		/* RX */
}

#define BBP_R47_FLAG	0x07
#define BBP_R47_F_TEMP	4

/*
 * U-Boot mt7601u_read_bootup_temp (drivers/net/wireless/mt7601u/phy.c).
 * That function is what leaves BBP R47 at F_TEMP. This driver's bbp_rmw
 * returns a write status, so the value U-Boot's bbp_rmw returns is kept
 * in bbp_val. RF bypass and setting are restored. BBP 21 is pulsed.
 */
static int rf_2a4m1_read_bootup_temp(struct rf_2a4m1_dev *dev)
{
	u32 rf_set, rf_bp;
	int bbp_val, temp, i, r21;

	/* Both are written back below. */
	temp = rf_2a4m1_reg_read_st(dev, MT_RF_SETTING_0, &rf_set);
	if (!temp)
		temp = rf_2a4m1_reg_read_st(dev, MT_RF_BYPASS_0, &rf_bp);
	if (temp)
		return temp;
	rf_2a4m1_reg_write(dev, MT_RF_BYPASS_0, 0);
	rf_2a4m1_reg_write(dev, MT_RF_SETTING_0, 0x00000010);
	rf_2a4m1_reg_write(dev, MT_RF_BYPASS_0, 0x00000010);

	bbp_val = rf_2a4m1_bbp_rr(dev, 47);
	if (bbp_val < 0) {
		temp = bbp_val;
		goto restore;
	}
	bbp_val |= 0x10;
	temp = rf_2a4m1_bbp_wr(dev, 47, (u8)bbp_val);
	if (temp < 0)
		goto restore;
	temp = rf_2a4m1_bbp_wr(dev, 22, 0x40);
	if (temp < 0)
		goto restore;
	for (i = 100; i && (bbp_val & 0x10); i--) {
		bbp_val = rf_2a4m1_bbp_rr(dev, 47);
		if (bbp_val < 0) {
			temp = bbp_val;
			goto stop;
		}
	}
	bbp_val = BBP_R47_F_TEMP | (bbp_val & ~BBP_R47_FLAG);
	rf_2a4m1_bbp_wr(dev, 47, (u8)bbp_val);
	udelay(600);
	temp = rf_2a4m1_bbp_rr(dev, 49);
	dev_info(dev->dev, "bootup temp: raw=%d r47=%d polls_left=%d\n",
		 temp, bbp_val, i);
stop:	/* the measurement is on: switch it off, also after a failed poll */
	rf_2a4m1_bbp_wr(dev, 22, 0);
	r21 = rf_2a4m1_bbp_rr(dev, 21);
	if (r21 >= 0) {
		rf_2a4m1_bbp_wr(dev, 21, (u8)(r21 | 0x02));
		rf_2a4m1_bbp_wr(dev, 21, (u8)(r21 & ~0x02));
	}
restore:
	rf_2a4m1_reg_write(dev, MT_RF_BYPASS_0, 0);
	rf_2a4m1_reg_write(dev, MT_RF_SETTING_0, rf_set);
	rf_2a4m1_reg_write(dev, MT_RF_BYPASS_0, rf_bp);
	if (temp < 0)
		dev_info(dev->dev, "bootup temp: bbp access failed %d\n", temp);
	return temp;
}

/* U-Boot phy.c lin2dBd. The vendor copy, including the misspelled mantissa. */
static s16 rf_2a4m1_lin2dBd(u16 linear)
{
	short exp = 0;
	unsigned int mantisa;
	int app, dBd;

	if (!linear)
		return -10000;

	mantisa = linear;
	exp = fls(mantisa) - 16;
	if (exp > 0)
		mantisa >>= exp;
	else
		mantisa <<= abs(exp);

	if (mantisa <= 0xb800)
		app = (mantisa + (mantisa >> 3) + (mantisa >> 4) - 0x9600);
	else
		app = (mantisa - (mantisa >> 3) - (mantisa >> 6) - 0x5a00);
	if (app < 0)
		app = 0;

	dBd = ((15 + exp) << 15) + app;
	dBd = (dBd << 2) + (dBd << 1) + (dBd >> 6) + (dBd >> 7);
	dBd = (dBd >> 10);
	return (s16)dBd;
}

/* U-Boot mt7601u_set_initial_tssi. The rmw result is the traced 0x13b4 word. */
static void rf_2a4m1_set_initial_tssi(struct rf_2a4m1_dev *dev,
				      s16 tssi_db, s16 tssi_hvga_db)
{
	int init_offset;

	(void)tssi_hvga_db;
	init_offset = -((tssi_db * dev->ee.tssi_slope +
			 dev->ee.tssi_offset[1]) / 4096) + 10;
	rf_2a4m1_reg_rmw(dev, MT_TX_ALC_CFG_1, MT_TX_ALC_CFG_1_TEMP_COMP,
			 rf_2a4m1_int_to_s6(init_offset) &
			 MT_TX_ALC_CFG_1_TEMP_COMP);
}

/*
 * U-Boot mt7601u_tssi_dc_gain_cal, whole body. The five BBP R21 writes of
 * 1 then 0 are this function's soft resets: four in the measurement loop
 * and one in the epilogue. read_bootup_temp's R21 pulse is bit 1 of the
 * saved value and is a different site.
 */
static int rf_2a4m1_tssi_dc_gain_cal(struct rf_2a4m1_dev *dev)
{
	/* Read here and written back at the end; negative = the read failed, and an errno must
	 * not reach a gain register. */
	int rf_vga = -EIO, rf_mixer = -EIO, bbp_r47;
	bool measured = false;
	int i, j, rd, err = 0, rerr = 0;
	s8 res[4];

	rf_2a4m1_reg_write(dev, MT_RF_SETTING_0, 0x00000030);
	rf_2a4m1_reg_write(dev, MT_RF_BYPASS_0, 0x000c0030);
	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL, 0);

	rf_2a4m1_cal_bbp(dev, &err, 58, 0);
	rf_2a4m1_cal_bbp(dev, &err, 241, 0x2);
	rf_2a4m1_cal_bbp(dev, &err, 23, 0x8);
	bbp_r47 = rf_2a4m1_bbp_rr(dev, 47);
	if (err || bbp_r47 < 0)
		goto out;
	rf_vga = rf_2a4m1_rf_rr(dev, 5, 3);
	if (rf_vga < 0)
		goto out;
	rf_2a4m1_cal_rf(dev, &err, 5, 3, 8);
	rf_mixer = rf_2a4m1_rf_rr(dev, 4, 39);
	if (err || rf_mixer < 0)
		goto out;
	rf_2a4m1_cal_rf(dev, &err, 4, 39, 0);

	for (i = 0; i < 4; i++) {
		rf_2a4m1_cal_rf(dev, &err, 4, 39, (i & 1) ? (u8)rf_mixer : 0);
		rf_2a4m1_cal_bbp(dev, &err, 23, (i < 2) ? 0x08 : 0x02);
		rf_2a4m1_cal_rf(dev, &err, 5, 3, (i < 2) ? 0x08 : 0x11);

		rf_2a4m1_cal_bbp(dev, &err, 22, 0);
		rf_2a4m1_cal_bbp(dev, &err, 244, 0);
		rf_2a4m1_cal_bbp(dev, &err, 21, 1);
		udelay(1);
		rf_2a4m1_cal_bbp(dev, &err, 21, 0);

		rf_2a4m1_cal_bbp(dev, &err, 47, 0x50);
		rf_2a4m1_cal_bbp(dev, &err, (i & 1) ? 244 : 22,
				 (i & 1) ? 0x31 : 0x40);
		for (j = 20; j && !err; j--) {
			rd = rf_2a4m1_bbp_rr(dev, 47);
			if (rd >= 0 && !(rd & 0x10))
				break;
		}

		rf_2a4m1_cal_bbp(dev, &err, 47, 0x40);
		rd = err ? err : rf_2a4m1_bbp_rr(dev, 49);
		if (rd < 0)
			goto out;
		res[i] = (s8)rd;
	}
	measured = true;
out:
	/* A sequence of its own: the restore is tried even after a failure above. */
	rf_2a4m1_cal_bbp(dev, &rerr, 22, 0);
	rf_2a4m1_cal_bbp(dev, &rerr, 244, 0);
	rf_2a4m1_cal_bbp(dev, &rerr, 21, 1);
	udelay(1);
	rf_2a4m1_cal_bbp(dev, &rerr, 21, 0);

	rf_2a4m1_reg_write(dev, MT_RF_BYPASS_0, 0);
	rf_2a4m1_reg_write(dev, MT_RF_SETTING_0, 0);
	if (rf_vga >= 0)
		rf_2a4m1_cal_rf(dev, &rerr, 5, 3, (u8)rf_vga);
	if (rf_mixer >= 0)
		rf_2a4m1_cal_rf(dev, &rerr, 4, 39, (u8)rf_mixer);
	if (bbp_r47 >= 0)
		rf_2a4m1_cal_bbp(dev, &rerr, 47, (u8)bbp_r47);
	if (measured)
		rf_2a4m1_set_initial_tssi(dev,
			rf_2a4m1_lin2dBd((u16)((short)res[1] - res[0])),
			rf_2a4m1_lin2dBd((u16)(((short)res[3] - res[2]) * 4)));
	else if (!err && !rerr)
		dev_warn(dev->dev, "tssi dc gain: a read failed, TX power stays uncompensated\n");
	return err ? err : rerr;
}

/* U-Boot mt7601u_agc_default. HOP_AGC calls this only while scanning. */
static u8 rf_2a4m1_agc_default(struct rf_2a4m1_dev *dev)
{
	return (u8)((dev->ee.lna_gain - 8) * 2 + 0x34);
}

/* U-Boot mt7601u_restore_rf5_0: bank 5 reg 0 = 0x47. The reads around it
 * are not traced. do_wifi_init calls it after the first channel. */
static void rf_2a4m1_restore_rf5_0(struct rf_2a4m1_dev *dev)
{
	rf_2a4m1_rf_wr(dev, 5, 0, 0x47);
}

static int rf_2a4m1_init_cal(struct rf_2a4m1_dev *dev)
{
	u32 mac_ctrl;
	int ret, r, raw_temp, dpd_temp;

	/*
	 * U-Boot mt7601u_init_cal reads the boot temperature once and passes
	 * (raw - ref) * MT_EE_TEMPERATURE_SLOPE (39) as the MCU_CAL_DPD argument.
	 */
	raw_temp = rf_2a4m1_read_bootup_temp(dev);
	ret = rf_2a4m1_reg_read_st(dev, MT_MAC_SYS_CTRL, &mac_ctrl);
	if (ret)
		return ret;

	/*
	 * 🔴 MCU_CAL_DCOC (id 2) IS NEVER ISSUED -- NOT HERE, NOT ANYWHERE -- AND IT
	 * IS THE THIRD LINK OF THE FIRMWARE'S DEPENDENCY CHAIN.
	 *
	 * The chain (mt7601u_cal_steps.c g_order) is
	 *   1 R -> 9 TXDCOC -> 2 DCOC -> 6 BW -> 4 LOFT -> 5 TXIQ -> 8 RXIQ -> 7 DPD
	 * and this driver kicks R, TXDCOC, BW, LOFT, TXIQ, RXIQ. So the sequencer
	 * satisfies 1 and 9, reaches its third link, and refuses EVERY step after it
	 * with CAL_V_ORDER -- "submitted before a predecessor produced usable output;
	 * the step DID NOT RUN". §9 IT-253's CAL_REPORT reads exactly that: 1 and 9
	 * CONVERGED, 6/4/5/7 ORDER, and no row at all for 2 because it was never
	 * submitted.
	 *
	 * It is a CONTRACT mismatch, not a typo, and each half is self-consistent.
	 * In mainline rxdc is a HOST-SIDE routine (mt7601u_rxdc_cal), never an MCU
	 * command -- so a driver mirroring mainline's command sequence correctly never
	 * sends id 2. Our firmware makes it an MCU step on purpose (§19.10.6 item 3:
	 * the step our id 2 must IMPLEMENT rather than mirror). Firmware requires a
	 * step the host was never going to send.
	 *
	 * That is why it outlived every fix aimed at either half -- the weak stubs,
	 * the bridge corruption, the bank-0 addressing. None of them can reach a step
	 * that is never submitted. Six of eight chain steps have therefore never
	 * executed in ANY configuration measured in this arc, including BW (RX filter
	 * bandwidth), LOFT, TXIQ and RXIQ.
	 *
	 * NOT FIXED HERE: adding the kick presumes something implemented behind id 2,
	 * and a kick to an unimplemented step returns NOT_IMPLEMENTED, which
	 * cal_seq.h says does NOT satisfy -- the chain would stall in the same place
	 * with a different verdict. Establish what DCOC does when kicked first.
	 */
	if ((ret = rf_2a4m1_mcu_calibrate(dev, MCU_CAL_R, 0)) < 0)
		return ret;
	r = rf_2a4m1_rf_rr(dev, 0, 4);
	if (r >= 0)
		rf_2a4m1_rf_wr(dev, 0, 4, (u8)(r | 0x80));
	usleep_range(2000, 3000);
	if ((ret = rf_2a4m1_mcu_calibrate(dev, MCU_CAL_TXDCOC, 0)) < 0)
		return ret;
	/*
	 * rxdc: HOST-SIDE (mainline's shape) or ON-CHIP (ours), selected at LOAD
	 * time so one build serves both legs.
	 *
	 * Both are already implemented, which §9 IT-255 got wrong in both
	 * directions: the driver has done rxdc host-side all along (the call below),
	 * and the firmware's mt7601u_cal_dcoc is a full probe -- prologue, the
	 * phy.c:566-573 loop (400 µs delay, BBP158=0x8c, poll BBP159==0x0c), and an
	 * epilogue that restores MAC_SYS_CTRL on every path. The "until a real probe
	 * exists" note in mt7601u_cal_steps.c is STALE; the probe was written since.
	 *
	 * So the deadlock is narrower than it looked: the work IS done, the firmware
	 * chain is simply never TOLD, because id 2 is never submitted and only a
	 * submitted step can satisfy cal_seq. Issuing the kick both performs the
	 * calibration on-chip AND satisfies the dependency, in one line and with no
	 * firmware change -- which makes the on-chip option the CHEAPER one here, not
	 * the more expensive one.
	 *
	 * Default stays host-side: this flips the behaviour of a step that has never
	 * run on this silicon and unblocks six more, on a plane whose only measured
	 * effect so far is an 8x TX regression (§9 IT-252). Opt in per leg.
	 */
	if (rf2a4m1_cal_dcoc_onchip) {
		if ((ret = rf_2a4m1_mcu_calibrate(dev, MCU_CAL_DCOC, 0)) < 0)
			return ret;
	} else if ((ret = rf_2a4m1_rxdc_cal(dev)) < 0) {
		return ret;
	}
	/*
	 * Chain positions past DCOC, gated so a leg is ONE variable.
	 *
	 * Unblocking DCOC lets BW, LOFT, TXIQ and RXIQ execute for the FIRST time on
	 * this silicon -- five steps at once, on a plane whose only measured effect
	 * so far is an 8x TX regression (§9 IT-252). cal_max_step caps how far down
	 * the chain the driver goes, so each is added on its own leg with TX and RX
	 * both in the verdict.
	 *
	 * BW first is not arbitrary: it is the RX FILTER BANDWIDTH calibration and
	 * the one with the clearest path to the measured sensitivity profile (CCK and
	 * MCS0 arrive, nothing above MCS3). If a single step moves reception, it is
	 * the prior.
	 *
	 * Default 4 = every step this driver has always issued, so an ungated build
	 * behaves exactly as before.
	 */
	if (rf2a4m1_cal_max_step >= 1 &&
	    (ret = rf_2a4m1_set_bw_filter(dev, true)) < 0)		/* BW   */
		return ret;
	if (rf2a4m1_cal_max_step >= 2 &&
	    (ret = rf_2a4m1_mcu_calibrate(dev, MCU_CAL_LOFT, 0)) < 0)	/* LOFT */
		return ret;
	if (rf2a4m1_cal_max_step >= 3 &&
	    (ret = rf_2a4m1_mcu_calibrate(dev, MCU_CAL_TXIQ, 0)) < 0)	/* TXIQ */
		return ret;
	if (rf2a4m1_cal_max_step >= 4 &&
	    (ret = rf_2a4m1_mcu_calibrate(dev, MCU_CAL_RXIQ, 0)) < 0)	/* RXIQ */
		return ret;
	/*
	 * U-Boot sends MCU_CAL_DPD here, after RXIQ, with that temperature.
	 * The ordered trace's calibration list had this command on U-Boot
	 * and not on Linux. Temperature compensation stays omitted.
	 */
	if (rf2a4m1_cal_max_step >= 4) {
		/*
		 * U-Boot stores the BBP R49 byte in s8 raw_temp. 252 is -4.
		 * Treating the byte as unsigned produced 0x2775; the signed
		 * difference times slope 39 is the 0x75 U-Boot sends. A
		 * failed read stays an errno and is not sign-extended.
		 */
		if (raw_temp >= 0)
			dpd_temp = ((int)(s8)raw_temp -
				    (int)dev->ee.ref_temp) * 39;
		else
			dpd_temp = 0;
		if ((ret = rf_2a4m1_mcu_calibrate(dev, MCU_CAL_DPD,
						  (u32)dpd_temp)) < 0)
			return ret;
	}
	if ((ret = rf_2a4m1_rxdc_cal(dev)) < 0)
		return ret;
	/* U-Boot calls mt7601u_tssi_dc_gain_cal here, then restores MAC_SYS_CTRL.
	 * Temperature compensation stays omitted. */
	ret = rf_2a4m1_tssi_dc_gain_cal(dev);
	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL, mac_ctrl);
	return ret;
}

/* §9 IT-204 readback census -- defined below, beside init_bbp. */
static void rf_2a4m1_phy_readback_bbp(struct rf_2a4m1_dev *dev);
static void rf_2a4m1_phy_readback_rf(struct rf_2a4m1_dev *dev);

static int rf_2a4m1_phy_init(struct rf_2a4m1_dev *dev)
{
	int ret;

	/* §9 IT-210: the bisect index counts the whole RF replay, so it resets here and is
	 * stated in the log beside the run rather than inferred from the module params line --
	 * the same reason the census prints its own transport. */
	dev->rf_mcu_idx = 0;
	dev_err(dev->dev, "  rfbisect: rf_mcu_n=%d (first N of 163 RF pairs via MCU, rest via bridge)\n",
		rf2a4m1_rf_mcu_n);

	(void)rf_2a4m1_reg_read(dev, MT_RF_PA_MODE_CFG0);
	(void)rf_2a4m1_reg_read(dev, MT_RF_PA_MODE_CFG1);
	if ((ret = rf_2a4m1_rf_wr(dev, 0, 12, dev->ee.rf_freq_off)) < 0)
		return ret;
	rf_2a4m1_rf_freq_cal_init(&dev->freq_cal, dev->ee.rf_freq_off, 0, 0x5f, 2, 2);
	rf_2a4m1_rf_tssi_init(&dev->tssi_loop, 0, 256, -24, 0, 2, dev->ee.ref_temp);
	if ((ret = rf_2a4m1_wr_rf_table(dev, rf_2a4m1_rf_central,
					ARRAY_SIZE(rf_2a4m1_rf_central))) < 0)
		return ret;
	if ((ret = rf_2a4m1_wr_rf_table(dev, rf_2a4m1_rf_channel,
					ARRAY_SIZE(rf_2a4m1_rf_channel))) < 0)
		return ret;
	if ((ret = rf_2a4m1_wr_rf_table(dev, rf_2a4m1_rf_vga,
					ARRAY_SIZE(rf_2a4m1_rf_vga))) < 0)
		return ret;
	/* §9 IT-204: before init_cal, which drives the RF banks itself. */
	rf_2a4m1_phy_readback_rf(dev);
	return rf_2a4m1_init_cal(dev);
}

/* 2.4 GHz, 20 MHz channel program. */
int rf_2a4m1_do_set_channel_bw(struct rf_2a4m1_dev *dev, int channel,
			       u8 bw_mhz, bool ext_below)
{
	static const u8 freq_plan[14][4] = {
		{0x99,0x99,0x09,0x50},{0x46,0x44,0x0a,0x50},{0xec,0xee,0x0a,0x50},{0x99,0x99,0x0b,0x50},
		{0x46,0x44,0x08,0x51},{0xec,0xee,0x08,0x51},{0x99,0x99,0x09,0x51},{0x46,0x44,0x0a,0x51},
		{0xec,0xee,0x0a,0x51},{0x99,0x99,0x0b,0x51},{0x46,0x44,0x08,0x52},{0xec,0xee,0x08,0x52},
		{0x99,0x99,0x09,0x52},{0x33,0x33,0x0b,0x52},
	};
	struct rf_2a4m1_eeprom *ee = &dev->ee;
	int idx = channel - 1, i, ret;
	u8 bw = (bw_mhz == 40) ? 40 : 20;
	u32 pwr;

	if (idx < 0 || idx > 13)
		return -EINVAL;
	if (bw == 40) {
		if (ext_below && idx > 1)
			idx -= 2;
		else if (!ext_below && idx < 12)
			idx += 2;
		else
			bw = 20;
	}
	dev->cur_bw = bw;
	dev->cur_ext_below = (bw == 40) && ext_below;

	rf_2a4m1_seq_ch_begin();
	rf_2a4m1_bbp_rmw(dev, 4, 0x18, bw == 40 ? 0x10 : 0);
	rf_2a4m1_bbp_rmw(dev, 3, 0x20, dev->cur_ext_below ? 0x20 : 0);
	rf_2a4m1_reg_rmw(dev, MT_TX_BAND_CFG, 1, dev->cur_ext_below ? 1 : 0);
	for (i = 0; i < 4; i++)
		if ((ret = rf_2a4m1_rf_wr(dev, 0, 17 + i, freq_plan[idx][i])) < 0) {
			rf_2a4m1_seq_ch_end();
			return ret;
		}

	/*
	 * ============ §9 IT-213: IS THE RADIO ACTUALLY TUNED? ============
	 *
	 * The four writes above ARE the channel: bank 0 registers 17..20 carry the PLL's
	 * frequency plan. They go through rf_2a4m1_rf_wr -- the host CSR bridge -- and §9 IT-209
	 * measured that path landing NOTHING (readback 0x00 across 119 registers, with the read
	 * side control-validated on a stock dongle). `phy_via_mcu` does not help here: it gates
	 * the TABLE writers only, so every runtime RF write in this driver still takes the bridge.
	 *
	 * That predicts the radio is never re-tuned and stays wherever the tables left it. ⚠️ AND
	 * THAT PREDICTION IS ALREADY PARTLY FALSIFIED, which is why this reads rather than assumes:
	 * for channel 1 the plan {0x99,0x99,0x09,0x50} is IDENTICAL to what rf_central writes to
	 * those same four registers, so with the tables landing (mode 1) channel 1 should be tuned
	 * -- yet §9 IT-211's sweep measured false_cca = 0 on 2412 along with every other channel.
	 *
	 * So the write path being broken is established and its consequence is NOT. Read the four
	 * registers back and say what the PLL actually holds, instead of inferring it from
	 * which function wrote them. The RF read side is proven live (§9 IT-209), so a readback
	 * here is a measurement rather than a null probe -- and it prints the expected plan beside
	 * it so a reader is not left to look it up.
	 */
	{
		int v17 = rf_2a4m1_rf_rr(dev, 0, 17), v18 = rf_2a4m1_rf_rr(dev, 0, 18);
		int v19 = rf_2a4m1_rf_rr(dev, 0, 19), v20 = rf_2a4m1_rf_rr(dev, 0, 20);

		dev_dbg(dev->dev,
			"  chanverify: ch=%d want %02x %02x %02x %02x  got %02x %02x %02x %02x  (b0 r17..r20, via CSR_BRIDGE)\n",
			channel, freq_plan[idx][0], freq_plan[idx][1],
			freq_plan[idx][2], freq_plan[idx][3],
			v17 & 0xff, v18 & 0xff, v19 & 0xff, v20 & 0xff);

		/*
		 * ============ §9 IT-218: WHAT DOES THE BRIDGE READ ACTUALLY RETURN? ============
		 *
		 * §9 IT-213 measured four DISTINCT registers returning ONE REPEATED BYTE after a
		 * bridge write, varying per channel and per repeat, with the register+bank echo
		 * PASSING -- while the same read function returns 60/60 with 38 distinct values
		 * after an MCU write. The read works after an MCU write and not after a bridge one.
		 *
		 * The echo passing is the strange part: the protocol verifies register and bank and
		 * they verify, while the data is wrong. That points at the DATA path rather than the
		 * addressing -- so print the WHOLE 32-bit CSR word instead of the byte
		 * rf_2a4m1_rf_rr() extracts, and stop assuming the data field is the register.
		 *
		 * Four questions, one line each, and each is a control for the next:
		 *   raw17a/raw17b  the SAME register read TWICE in a row. A stuck latch gives the
		 *                  same word twice; a stale/partial transaction can differ.
		 *   raw_r0         a bank-0 register do_set_channel NEVER writes, so it still holds
		 *                  what the MCU table put there. If IT reads correctly while r17
		 *                  does not, the anomaly follows the BRIDGE WRITE rather than being
		 *                  a property of reading bank 0.
		 *   bbp_raw        the same question on the BBP bridge, after a BBP bridge write.
		 *                  If BBP shows the signature too, the anomaly is TRANSPORT-WIDE and
		 *                  the RF framing is incidental -- which is the finding that would
		 *                  unify this with the write-side defect instead of adding a second.
		 */
		{
			u32 raw17a, raw17b, raw_r0, bbp_raw;

			rf_2a4m1_poll(dev, MT_RF_CSR_CFG, MT_RF_CSR_CFG_KICK, 0, 5);
			rf_2a4m1_reg_write(dev, MT_RF_CSR_CFG,
					   (17u << 8) | (0u << 14) | MT_RF_CSR_CFG_KICK);
			rf_2a4m1_poll(dev, MT_RF_CSR_CFG, MT_RF_CSR_CFG_KICK, 0, 5);
			raw17a = rf_2a4m1_reg_read(dev, MT_RF_CSR_CFG);

			rf_2a4m1_poll(dev, MT_RF_CSR_CFG, MT_RF_CSR_CFG_KICK, 0, 5);
			rf_2a4m1_reg_write(dev, MT_RF_CSR_CFG,
					   (17u << 8) | (0u << 14) | MT_RF_CSR_CFG_KICK);
			rf_2a4m1_poll(dev, MT_RF_CSR_CFG, MT_RF_CSR_CFG_KICK, 0, 5);
			raw17b = rf_2a4m1_reg_read(dev, MT_RF_CSR_CFG);

			rf_2a4m1_poll(dev, MT_RF_CSR_CFG, MT_RF_CSR_CFG_KICK, 0, 5);
			rf_2a4m1_reg_write(dev, MT_RF_CSR_CFG,
					   (0u << 8) | (0u << 14) | MT_RF_CSR_CFG_KICK);
			rf_2a4m1_poll(dev, MT_RF_CSR_CFG, MT_RF_CSR_CFG_KICK, 0, 5);
			raw_r0 = rf_2a4m1_reg_read(dev, MT_RF_CSR_CFG);

			/* BBP: bridge-write a register, then read the whole CSR word back.
			 *
			 * 🔴 THIS PROBE DAMAGES THE THING IT MEASURES, and the damage is
			 * the AGC. R66 is the AGC/VGA gain register. The write below is a
			 * RAW bridge write -- by design, since the probe exists to measure
			 * the bridge -- so it bypasses rf_2a4m1_bbp_wr() and mode 3's MCU
			 * routing. The bridge corrupts 0x37 to 0x02 (the §9 IT-218
			 * signature) and NOTHING RESTORES IT. This block is unconditional
			 * and sits in do_set_channel, so it runs on every scan step and
			 * every connect tune in the shipping build.
			 *
			 * R66 has no other runtime writer: the gain write below is regs
			 * 62..64, and the static table sets {66, 0x38} once. So after the
			 * first channel tune the AGC holds 0x02 -- a value mainline's own
			 * formula ((lna_gain-8)*2 + 0x34, minus at most 0x20) cannot
			 * produce -- and it holds it for the rest of the run.
			 *
			 * FIX (not applied here, deliberately): probe a scratch register
			 * instead, or save R66 and restore it after the read. Left in place
			 * for one round so the fix and the re-measurement are one
			 * experiment with a pre-committed verdict, rather than a change
			 * folded into the commit that found it.
			 */
			/* WRITE DELETED. It wrote 0x37 to R66 -- the AGC/VGA gain --
			 * through the bridge, which corrupted it to 0x02 and left it
			 * there, on every scan step and every connect tune. The bridge
			 * corruption it was probing is already characterised (§9 IT-218)
			 * and unchanged by removing this; what is removed is the probe's
			 * cost. A diagnostic that damages the subsystem it observes has a
			 * negative balance once its finding is banked.
			 *
			 * The READ stays: it is harmless and still reports what R66 holds,
			 * which is now the quantity of interest. */
			if (!rf_2a4m1_poll(dev, MT_BBP_CSR_CFG, MT_BBP_CSR_CFG_BUSY, 0, 50))
				rf_2a4m1_bbp_note(dev, false, 66, -ETIMEDOUT);
			rf_2a4m1_reg_write(dev, MT_BBP_CSR_CFG, (66u << 8) |
					   MT_BBP_CSR_CFG_RW | MT_BBP_CSR_CFG_BUSY |
					   MT_BBP_CSR_CFG_READ);
			if (!rf_2a4m1_poll(dev, MT_BBP_CSR_CFG, MT_BBP_CSR_CFG_BUSY, 0, 50))
				rf_2a4m1_bbp_note(dev, false, 66, -ETIMEDOUT);
			bbp_raw = rf_2a4m1_reg_read(dev, MT_BBP_CSR_CFG);

			dev_dbg(dev->dev,
				"  bridgediag: ch=%d RF b0r17 raw=%08x %08x | b0r0(mcu-written) raw=%08x | BBP r66 raw=%08x (READ-ONLY; probe write removed)\n",
				channel, raw17a, raw17b, raw_r0, bbp_raw);
		}
	}
	/* U-Boot mt7601u_hop_step HOP_TX_ALC, clamped by core txpwr resolver
	 * (min of regulatory, SAR, user limit/fixed, thermal; MT7601U target
	 * power register MT_TX_ALC_CFG_0 uses 0.5 dBm units = qdbm / 2). */
	{
		int qdbm;
		u8 alc_pwr = ee->chan_pwr[idx] & 0x3f;
		u8 cap;

		mutex_lock(&dev->txpwr_lock);
		qdbm = rf_2a4m1_txpwr_resolve_qdbm(&dev->txpwr, (u8)channel, 0);
		cap = (qdbm <= 0) ? 0u : (u8)min_t(int, qdbm / 2, 0x3f);
		if (alc_pwr > cap)
			alc_pwr = cap;
		rf_2a4m1_reg_rmw(dev, MT_TX_ALC_CFG_0, 0x3f3f, alc_pwr);
		mutex_unlock(&dev->txpwr_lock);
	}
	for (i = 62; i <= 64; i++)
		rf_2a4m1_bbp_wr(dev, (u8)i, (u8)(0x37 - ee->lna_gain));

	rf_2a4m1_vco_cal(dev);
	rf_2a4m1_bbp_rmw(dev, 4, 0x18, bw == 40 ? 0x10 : 0);
	if ((ret = rf_2a4m1_set_bw_filter(dev, false)) < 0) {
		rf_2a4m1_seq_ch_end();
		return ret;
	}
	rf_2a4m1_bbp_rmw(dev, 4, 0x20, 0);		/* ch != 14 fixup */
	/* U-Boot mt7601u_apply_ch14_fixup / HOP_CH14_B writes R178 = 0xff
	 * unless channel 14 and BW20. This is that write. */
	rf_2a4m1_bbp_wr(dev, 178, 0xff);

	pwr = (rf_2a4m1_int_to_s6(ee->ofdm_bw20[1]) << 24) |
	      (rf_2a4m1_int_to_s6(ee->ofdm_bw20[0]) << 16) |
	      (rf_2a4m1_int_to_s6(ee->cck_bw20[1]) << 8) |
	       rf_2a4m1_int_to_s6(ee->cck_bw20[0]);
	/* U-Boot mt7601u_hop_step HOP_PWR. */
	rf_2a4m1_reg_write(dev, MT_TX_PWR_CFG_0, pwr);
	/* U-Boot mt7601u_agc_reset at HOP_AGC. Scanning is the gate. */
	if (dev->scanning)
		rf_2a4m1_bbp_wr(dev, 66, rf_2a4m1_agc_default(dev));
	rf_2a4m1_seq_ch_end();
	dev->cur_channel = channel;
	return 0;
}

int rf_2a4m1_do_set_channel(struct rf_2a4m1_dev *dev, int channel)
{
	return rf_2a4m1_do_set_channel_bw(dev, channel, 20, false);
}

static int rf_2a4m1_write_mac_initvals(struct rf_2a4m1_dev *dev)
{
	u32 regs[4] = { 0, 0, 0, 0 };
	int i, ret;

	if ((ret = rf_2a4m1_wr_mac_table(dev, rf_2a4m1_mac_common,
					 ARRAY_SIZE(rf_2a4m1_mac_common))) < 0)
		return ret;
	if ((ret = rf_2a4m1_wr_mac_table(dev, rf_2a4m1_mac_chip,
					 ARRAY_SIZE(rf_2a4m1_mac_chip))) < 0)
		return ret;
	/* Beacon offsets: 512 B/beacon default table (offset[i] = i*8). */
	for (i = 0; i < 16; i++)
		regs[i / 4] |= (u32)(i * 8) << (8 * (i % 4));
	for (i = 0; i < 4; i++)
		rf_2a4m1_reg_write(dev, MT_BCN_OFFSET_BASE + (i << 2), regs[i]);
	/* U-Boot mt7601u_write_mac_initvals writes 0xffff. Absent, the
	 * post-scan dump reads 0. */
	rf_2a4m1_reg_write(dev, MT_BCN_BYPASS_MASK, 0xffff);
	rf_2a4m1_reg_write(dev, MT_AUX_CLK_CFG, 0);
	/* IT-294: the arm, and deliberately the LAST write of this sequence -- the two tables above
	 * both run first, so with the param set nothing re-writes the register behind it. With the
	 * param at its -1 default this compiles to a single never-taken branch and the { 0x1204, 0 }
	 * row of rf_2a4m1_mac_common[] stands exactly as it always did. */
	if (rf2a4m1_pwr_pin_cfg >= 0)
		rf_2a4m1_reg_write(dev, MT_PWR_PIN_CFG, (u32)rf2a4m1_pwr_pin_cfg);
	return 0;
}

/*
 * ============ §9 IT-204: DO OUR BBP/RF WRITES ACTUALLY LAND? ============
 *
 * §9 IT-203 diffed all five BBP/RF init-val tables against mainline as ORDERED sequences:
 * 329 entries, ZERO differences, with a self-tested differ. So the programming VALUES are
 * exonerated and the residue is the sequence -- of which the cheapest question by far is
 * whether the writes reach the hardware at all.
 *
 * ⚠️ THIS ARC HAS FOUND EXACTLY THIS FAILURE TWICE: `fw_led_mmio_rd/wr` were weak no-op
 * stubs, and the whole cal plane linked against no-ops. A write path that computes the right
 * value and DISCARDS it is the established local failure mode here, and "a deaf receiver
 * whose programming tables are byte-perfect" is precisely its signature.
 *
 * EXPECTED IS LAST-WRITE-WINS, NOT THE TABLE ENTRY. bbp_common and bbp_chip both write
 * registers 66/68/69/70/73/84/86/91/92/103/105/106, with different values. Comparing each
 * entry against its own row would manufacture ~12 false mismatches and read as "the writes
 * do not land" -- the instrument inventing the very finding it was built to test for. The
 * expected value is therefore folded across the replay order first.
 *
 * INDEXED PAIRS ARE SKIPPED, not compared. BBP 195/196 and 142/143 are an (index, value)
 * port: reading 195 returns the last index selected, not a programmed value, so scoring them
 * against a table row is meaningless. They are excluded and the exclusion is reported.
 *
 * 🔴 AND THE READ BRIDGE GETS ITS OWN POSITIVE CONTROL, because "every readback mismatches"
 * and "the read path returns a constant" are the same reading. Two controls are printed:
 *   bbp0        the BBP version register, which wait_bbp_ready already requires to be
 *               nonzero and != 0xff. A live value here proves the READ bridge works before
 *               any comparison is interpreted.
 *   distinct    how many DISTINCT byte values the readback returned. A dead bridge returns
 *               one value (all 0x00 or all 0xff); a live one returns many. If distinct == 1
 *               the run proves NOTHING about the write path and must not be read as a verdict.
 *
 * ⚠️ THE RF LEG'S `distinct == 1` IS NOW RESOLVED, AND IT IS NO LONGER VOID (§9 IT-209).
 *
 * `distinct == 1` was always a PROXY for "the read channel might be dead", and the correct way
 * to discharge it was named at the time: find out whether the channel is readable at all. It
 * is. Two measurements settle it, and neither is on our device:
 *
 *   1. The RF read protocol here is FIELD-FOR-FIELD mainline's `mt7601u_rf_rr` -- same KICK
 *      poll, same KICK-without-WR read, and both the REG_ID and REG_BANK echoes checked
 *      before a value is accepted. The two bridges are genuinely symmetric; that was verified
 *      rather than assumed.
 *   2. Driven on a WORKING stock dongle through mt7601u's regidx/regval, that same protocol
 *      returned 30 of 33 registers matching THIS table, with 30 distinct values, zero EIO and
 *      zero timeouts. (The three misses are b0r0 and the two VGA gain registers b5r6/b5r7,
 *      all runtime-tuned on a live device -- the RF twin of BBP r60.)
 *
 * So RF readback IS valid on this silicon. Our RF census reporting `distinct_values = 1` with
 * `rderr = 0` -- every read passing the bank+register echo and returning 0x00 -- is therefore a
 * MEASUREMENT, not a null probe: our RF registers hold 0x00.
 *
 * 🔴 WHICH MEANS THE RF WRITES DO NOT LAND EITHER, and the picture is coherent rather than
 * new: the host CSR-bridge WRITE path does not reach the PHY on our firmware for EITHER plane.
 * The MCU path lands BBP (mode 2, measured) and is FATAL for RF (mode 1, measured). So the RF
 * tables are correctly programmed in NO configuration we have, which is why mode 2 did not
 * cure the deafness -- it fixed one plane of two.
 *
 * ⚪ HELD AT ITS STRENGTH: this says the RF registers read back 0x00, not that landing them
 * would restore reception. No configuration exists yet that programs RF correctly, so that
 * remains unmeasured -- and "which part of RF-via-MCU kills EP0" is now the critical path
 * rather than a side rung.
 */
static void rf_2a4m1_phy_readback_bbp(struct rf_2a4m1_dev *dev)
{
	/* Fold the two tables in replay order: later writes win. 0x1ff = never written. */
	static u16 exp[256];
	u32 seen_mask[8];
	int i, checked = 0, match = 0, mism = 0, rderr = 0, distinct = 0;
	int bbp0 = rf_2a4m1_bbp_rr(dev, 0);

	for (i = 0; i < 256; i++)
		exp[i] = 0x1ff;
	for (i = 0; i < (int)ARRAY_SIZE(rf_2a4m1_bbp_common); i++)
		exp[rf_2a4m1_bbp_common[i].reg] = rf_2a4m1_bbp_common[i].val;
	for (i = 0; i < (int)ARRAY_SIZE(rf_2a4m1_bbp_chip); i++)
		exp[rf_2a4m1_bbp_chip[i].reg] = rf_2a4m1_bbp_chip[i].val;
	/* the (index, value) ports -- not directly comparable */
	exp[195] = exp[196] = exp[142] = exp[143] = 0x1ff;

	memset(seen_mask, 0, sizeof(seen_mask));
	for (i = 0; i < 256; i++) {
		int got;

		if (exp[i] == 0x1ff)
			continue;
		got = rf_2a4m1_bbp_rr(dev, (u8)i);
		checked++;
		if (got < 0) {
			rderr++;
			continue;
		}
		if (!(seen_mask[(got & 0xff) >> 5] & (1u << (got & 31)))) {
			seen_mask[(got & 0xff) >> 5] |= 1u << (got & 31);
			distinct++;
		}
		if ((u8)got == (u8)exp[i]) {
			match++;
		} else {
			mism++;
			if (mism <= 8)
				dev_err(dev->dev,
					"  phyrb: BBP r%-3d wrote 0x%02x read 0x%02x MISMATCH\n",
					i, exp[i], got);
		}
	}
	/* The transport is printed WITH the result, never inferred from it: a D1 run and a
	 * control run differ only in a module param, and a reader must never have to guess
	 * which produced a given census (the assert_our_firmware discipline, applied to a
	 * transport instead of a blob). */
	dev_err(dev->dev,
		"  phyrb: BBP checked=%d match=%d mismatch=%d rderr=%d | distinct_values=%d bbp0=0x%02x transport=%s mode=%d\n",
		checked, match, mism, rderr, distinct, bbp0,
		rf2a4m1_bbp_via_mcu() ? "MCU_RANDOM_WRITE" : "CSR_BRIDGE",
		rf2a4m1_phy_via_mcu);
}

static void rf_2a4m1_phy_readback_rf(struct rf_2a4m1_dev *dev)
{
	static const struct { const struct rf_2a4m1_rf_rp *t; int n; const char *name; } tabs[] = {
		{ rf_2a4m1_rf_central, ARRAY_SIZE(rf_2a4m1_rf_central), "central" },
		{ rf_2a4m1_rf_channel, ARRAY_SIZE(rf_2a4m1_rf_channel), "channel" },
		{ rf_2a4m1_rf_vga,     ARRAY_SIZE(rf_2a4m1_rf_vga),     "vga"     },
	};
	int ti;

	for (ti = 0; ti < (int)ARRAY_SIZE(tabs); ti++) {
		u32 seen_mask[8];
		int i, checked = 0, match = 0, mism = 0, rderr = 0, distinct = 0;

		memset(seen_mask, 0, sizeof(seen_mask));
		for (i = 0; i < tabs[ti].n; i++) {
			const struct rf_2a4m1_rf_rp *e = &tabs[ti].t[i];
			int got;
			int j, last = 1;

			/* last-write-wins inside this table */
			for (j = i + 1; j < tabs[ti].n; j++)
				if (tabs[ti].t[j].bank == e->bank &&
				    tabs[ti].t[j].reg == e->reg) { last = 0; break; }
			if (!last)
				continue;
			got = rf_2a4m1_rf_rr(dev, e->bank, e->reg);
			checked++;
			if (got < 0) {
				rderr++;
				continue;
			}
			if (!(seen_mask[(got & 0xff) >> 5] & (1u << (got & 31)))) {
				seen_mask[(got & 0xff) >> 5] |= 1u << (got & 31);
				distinct++;
			}
			if ((u8)got == e->val) {
				match++;
			} else {
				mism++;
				if (mism <= 6)
					dev_err(dev->dev,
						"  phyrb: RF %s b%u r%-2u wrote 0x%02x read 0x%02x MISMATCH\n",
						tabs[ti].name, e->bank, e->reg, e->val, got);
			}
		}
		dev_err(dev->dev,
			"  phyrb: RF %-7s checked=%d match=%d mismatch=%d rderr=%d | distinct_values=%d transport=%s mode=%d\n",
			tabs[ti].name, checked, match, mism, rderr, distinct,
			rf2a4m1_rf_via_mcu() ? "MCU_RANDOM_WRITE" : "CSR_BRIDGE",
			rf2a4m1_phy_via_mcu);
	}
}

static void rf_2a4m1_bbp_acct_end(struct rf_2a4m1_dev *dev)
{
	if (!dev->bbp_acct)
		return;
	dev_err(dev->dev, "bbpacct mode=%d wr_err=%u rd_err=%u wr=%u rd=%u\n",
		rf2a4m1_phy_via_mcu, dev->bbp_wr_err, dev->bbp_rd_err,
		dev->bbp_wr_n, dev->bbp_rd_n);
	dev->bbp_acct = false;
}

static int rf_2a4m1_init_bbp(struct rf_2a4m1_dev *dev)
{
	int i, ret;

	for (i = 20; i; i--) {		/* wait_bbp_ready: not counted */
		int v = rf_2a4m1_bbp_rr(dev, 0);

		if (v > 0 && v != 0xff)
			break;
		usleep_range(1000, 1500);
	}
	if (!i) {
		dev_err(dev->dev, "BBP is not ready after 20 polls\n");
		return -EIO;
	}
	dev->bbp_wr_n = 0;
	dev->bbp_rd_n = 0;
	dev->bbp_wr_err = 0;
	dev->bbp_rd_err = 0;
	dev->bbp_err_logged = 0;
	dev->bbp_acct = true;
	if ((ret = rf_2a4m1_wr_bbp_table(dev, rf_2a4m1_bbp_common,
					 ARRAY_SIZE(rf_2a4m1_bbp_common))) < 0) {
		rf_2a4m1_bbp_acct_end(dev);
		return ret;
	}
	if ((ret = rf_2a4m1_wr_bbp_table(dev, rf_2a4m1_bbp_chip,
					 ARRAY_SIZE(rf_2a4m1_bbp_chip))) < 0) {
		rf_2a4m1_bbp_acct_end(dev);
		return ret;
	}
	/* §9 IT-204: read back IMMEDIATELY, before anything downstream rewrites a register --
	 * a census taken after do_set_channel would score legitimate later writes as mismatches. */
	rf_2a4m1_phy_readback_bbp(dev);
	return 0;
}

static int rf_2a4m1_init_wcid_mem(struct rf_2a4m1_dev *dev)
{
	const int n_wcid = 128;
	u32 z[4] = { 0, 0, 0, 0 };
	u32 *vals;
	int i, ret;

	vals = kmalloc_array(n_wcid * 2, sizeof(u32), GFP_KERNEL);
	if (!vals)
		return -ENOMEM;

	for (i = 0; i < n_wcid; i++) {
		vals[i * 2]     = 0xffffffff;
		vals[i * 2 + 1] = 0x00ffffff;
	}
	if ((ret = rf_2a4m1_mcu_burst_write(dev, MT_WCID_ADDR_BASE,
					    vals, n_wcid * 2)) < 0)
		goto out;
	if ((ret = rf_2a4m1_mcu_burst_write(dev, MT_SKEY_MODE_BASE_0, z, 4)) < 0)
		goto out;
	for (i = 0; i < n_wcid * 2; i++)
		vals[i] = 1;
	ret = rf_2a4m1_mcu_burst_write(dev, MT_WCID_ATTR_BASE, vals, n_wcid * 2);
out:
	kfree(vals);
	return ret;
}

/*
 * Compose the full bring-up: reset, USB DMA, firmware-ready confirm, Q_SELECT,
 * the MAC/BBP/RF register tables, WCID clear, the EEPROM MAC + PHY params, the
 * RF calibrations, and the channel program.  Leaves the MAC RX/TX engine
 * disabled - rf_2a4m1_mac_start_rx() enables it when the interface starts.
 */
/*
 * IT-263: the eight candidate FCE registers, and the register each one is derived from
 * according to fce-values.py over the vendor disassembly. The sources are read and
 * printed beside the targets because if the source itself differs between the two
 * firmwares, writing the target is not the whole story and the row has to say so.
 */
static const u32 rf_2a4m1_fce_regs[8] = {
	0x086c, 0x0874, 0x0900, 0x0904, 0x0908, 0x090c, 0x0910, 0x0914
};
static const u32 rf_2a4m1_fce_srcs[8] = {
	0x0888, 0x090c, 0x0900, 0x0900, 0x0900, 0x0a44, 0x090c, 0x090c
};

/*
 * The FCE/PSE/PDMA read census. It used to live only inside rf_2a4m1_mcu_cmd()'s
 * `if (ret)` branch -- the MCU-command FAILURE path -- so on every healthy boot in the
 * rig's history it has never once printed, and a round was designed around reading it.
 * It now runs unconditionally at chip init and still runs on a failed command.
 */
static void rf_2a4m1_fce_census(struct rf_2a4m1_dev *dev, const char *why)
{
	dev_err(dev->dev,
		"  l2: why=%s 804=0x%08x 80c=0x%08x 810=0x%08x | pdma: 9c8=0x%08x 9cc=0x%08x 9d0=0x%08x 9d4=0x%08x\n",
		why,
		rf_2a4m1_reg_read(dev, 0x0804),
		rf_2a4m1_reg_read(dev, 0x080c),
		rf_2a4m1_reg_read(dev, 0x0810),
		rf_2a4m1_reg_read(dev, 0x09c8),
		rf_2a4m1_reg_read(dev, 0x09cc),
		rf_2a4m1_reg_read(dev, 0x09d0),
		rf_2a4m1_reg_read(dev, 0x09d4));
}

static const u32 rf_2a4m1_fce2_regs[3] = {
	0x0880, 0x0888, 0x088c
};
/* Each row prints the live value of the register the vendor's own code reads beside it: 0x34c8/0x35c4
 * read 0x410888 and 0x410880 as a PAIR (`lwi $r10,[$r1+#8]` then `lwi450 $r8,[$r1]`), so a row that
 * shows one moving without the other is telling us the pair is not one quantity. */
static const u32 rf_2a4m1_fce2_srcs[3] = {
	0x0888, 0x0880, 0x088c
};

/*
 * One implementation for both banks. It used to be inline in rf_2a4m1_fce_instrument(); the second
 * bank needed the same read/print/write/read-back sequence, and two copies of a sequence that
 * decides whether a register holds what it was handed is two ways to be wrong.
 *
 * The ROWS, though, are per-bank LITERALS handed in as a table. The first version of this shared
 * helper took the bank tag and formatted "%s: cap reg=...", which left no contiguous "fce: cap reg="
 * anywhere in the artifact -- and the module gate proves the instrument is in the .ko that boots by
 * reading that artifact's strings, so it refused the build (INSTRUMENT_NOT_IN_MODULE missing=6).
 * The cost of this shape is that -Wformat cannot check a variable format string; what verifies the
 * rows instead is that gate (ROW_IN_MODULE, one line per row, for both banks), which is the check
 * that caught this. The sequence that decides whether a register kept its value stays single-sourced.
 */
struct rf_2a4m1_fce_rows {
	const char *cap, *write, *done, *refuse;
};

static const struct rf_2a4m1_fce_rows rf_2a4m1_fce_rowfmt = {
	.cap	= "fce: cap reg=0x%04x val=0x%08x src=0x%04x=0x%08x\n",
	.write	= "fce: write reg=0x%04x old=0x%08x new=0x%08x rb=0x%08x src=0x%04x=0x%08x\n",
	.done	= "fce: done wrote=%d mask=0x%02x cap=%d\n",
	.refuse	= "fce: refusing: fce_init=%d but fce_vals supplied n=%d (need %d) -- no write performed\n",
};

static const struct rf_2a4m1_fce_rows rf_2a4m1_fce2_rowfmt = {
	.cap	= "fce2: cap reg=0x%04x val=0x%08x src=0x%04x=0x%08x\n",
	.write	= "fce2: write reg=0x%04x old=0x%08x new=0x%08x rb=0x%08x src=0x%04x=0x%08x\n",
	.done	= "fce2: done wrote=%d mask=0x%02x cap=%d\n",
	.refuse	= "fce2: refusing: fce2_init=%d but fce2_vals supplied n=%d (need %d) -- no write performed\n",
};

static void rf_2a4m1_fce_bank(struct rf_2a4m1_dev *dev,
			      const struct rf_2a4m1_fce_rows *rowfmt,
			      const u32 *regs, const u32 *srcs, int n,
			      int cap, int mask, const uint *vals, int nvals)
{
	int i, wrote = 0;

	if (mask && nvals < n) {
		dev_err(dev->dev, rowfmt->refuse, mask, nvals, n);
		return;
	}

	for (i = 0; i < n; i++) {
		u32 old = rf_2a4m1_reg_read(dev, regs[i]);
		u32 src = rf_2a4m1_reg_read(dev, srcs[i]);

		if ((mask & (1 << i)) == 0) {
			dev_err(dev->dev, rowfmt->cap, regs[i], old, srcs[i], src);
			continue;
		}

		rf_2a4m1_reg_write(dev, regs[i], vals[i]);
		wrote++;
		dev_err(dev->dev, rowfmt->write, regs[i], old, vals[i],
			rf_2a4m1_reg_read(dev, regs[i]), srcs[i], src);
	}

	dev_err(dev->dev, rowfmt->done, wrote, mask, cap);
}

static void rf_2a4m1_fce_instrument(struct rf_2a4m1_dev *dev)
{
	/* The census is not an instrument: it prints on every boot, instrument or not. */
	rf_2a4m1_fce_census(dev, "post-init");

	if (!rf2a4m1_fce_cap && !rf2a4m1_fce_init)
		return;

	dev_err(dev->dev,
		"INSTRUMENT: fce_init=%d fce_cap=%d fce_vals_n=%d -- programming FCE registers that our own image does not. This is a DIAGNOSTIC run, not a product configuration; its result is NOT a pass.\n",
		rf2a4m1_fce_init, rf2a4m1_fce_cap, rf2a4m1_fce_vals_n);

	rf_2a4m1_fce_bank(dev, &rf_2a4m1_fce_rowfmt, rf_2a4m1_fce_regs, rf_2a4m1_fce_srcs, 8,
			   rf2a4m1_fce_cap, rf2a4m1_fce_init,
			   rf2a4m1_fce_vals, rf2a4m1_fce_vals_n);
}

/* IT-264: the 0x410880/0x410888 queue pair. Same shape, its own bank and its own parameters, so an
 * IT-263 arm and an IT-264 arm can never be mistaken for one another on a console. */
static void rf_2a4m1_fce2_instrument(struct rf_2a4m1_dev *dev)
{
	if (!rf2a4m1_fce2_cap && !rf2a4m1_fce2_init)
		return;

	dev_err(dev->dev,
		"INSTRUMENT: fce2_init=%d fce2_cap=%d fce2_vals_n=%d -- replaying the FCE queue-pair word the stock blob leaves at 0x410888 and our own image leaves at zero. The producer of that word is NOT identified (both vendor stores to it sit behind bits[19:16] of 0x410900/0x41090c, which read 0 on a working chip), so this tests the word, not the vendor's mechanism. This is a DIAGNOSTIC run, not a product configuration; its result is NOT a pass.\n",
		rf2a4m1_fce2_init, rf2a4m1_fce2_cap, rf2a4m1_fce2_vals_n);

	rf_2a4m1_fce_bank(dev, &rf_2a4m1_fce2_rowfmt, rf_2a4m1_fce2_regs, rf_2a4m1_fce2_srcs, 3,
			   rf2a4m1_fce2_cap, rf2a4m1_fce2_init,
			   rf2a4m1_fce2_vals, rf2a4m1_fce2_vals_n);
}

/* ---- IT-266: REGION A, read twice around chip init ---------------------------------------------
 *
 * The ten words the pre-registration names. Read ONCE BEFORE rf_2a4m1_chip_init() touches anything
 * and ONCE after it, because the claim under test is "the firmware's FCE bring-up leaves these
 * registers in the vendor's state": a single post-init read says what the value IS, two reads say it
 * MOVED, and only the second one distinguishes an arm that wrote from an arm that did not. IT-264
 * pre-registered exactly this read and did not reach it; IT-263 and IT-264 both had to argue from a
 * single sample.
 *
 * The rows are literals (see rf_2a4m1_fce_rows above -- the module gate proves the instrument is in
 * the .ko by reading these strings out of the artifact), including the why= token, which is the whole
 * point of the row: "fce4: cap why=pre-init" vs "why=post-init" is what makes the claim checkable by
 * the reader instead of asserted by the operator.
 *
 * `moved` counts words whose value differs between the two reads. It is NOT the arm test on its own:
 * 0x09e0/0x09e8 are written by our firmware in both arms (FW_FCE_EVT_ENABLE), so
 * the reader looks for a moved row among the eight region words, and expects none on the control.
 */
#define RF_2A4M1_FCE4_N 10
static const u32 rf_2a4m1_fce4_regs[RF_2A4M1_FCE4_N] = {
	0x086c, 0x0874, 0x0900, 0x0904, 0x0908, 0x090c, 0x0910, 0x0914, 0x09e0, 0x09e8
};
/* Where the vendor's value for each word came from, as the backward-walking tool read it
 * (region-A manifest); self where it resolved to nothing. The column is
 * printed so a COPY can be told from a CONSTANT on the console -- 0x086c<-0x0888 is the word IT-264
 * showed moving between boots with no identified writer, and that is worth seeing. */
static const u32 rf_2a4m1_fce4_srcs[RF_2A4M1_FCE4_N] = {
	0x0888, 0x090c, 0x0900, 0x0900, 0x0900, 0x090c, 0x090c, 0x090c, 0x09e0, 0x09e8
};
static u32 rf_2a4m1_fce4_pre_vals[RF_2A4M1_FCE4_N];
static u32 rf_2a4m1_fce4_fwload_vals[RF_2A4M1_FCE4_N];
static int rf_2a4m1_fce4_pre_ran;	/* one device per boot; a second probe would re-read anyway */
static int rf_2a4m1_fce4_fwload_ran;

/*
 * THE READ THAT ACTUALLY BRACKETS THE FIRMWARE, AND WHY THE OTHER ONE COULD NOT.
 * `why=pre-init` is read at the top of rf_2a4m1_chip_init() -- but probe hands the image to the MCU and
 * starts it BEFORE that: rf_2a4m1_usb_load_firmware() at main.c:145, rf_2a4m1_chip_init() at main.c:152.
 * So by the time pre-init runs, the MCU has already executed fw_startup_reset.c's call to
 * fw_fce_ring_bind_default(), which is where the region-A writes
 * live. IT-266's cap leg (pmf9sb142, region-ON image) proved this on the console: 0x09e8 already read
 * 0x03030003 -- the value that same routine writes -- in the PRE row, and
 * `fce4: done cap=1 n=10 moved=1 moved_region=0`. A pre/post pair that both sit downstream of the writes
 * cannot show movement for ANY arm, so the pre-registered arm proof was unsatisfiable as written and the
 * reader's ARM_NOT_VISIBLE_ON_CONSOLE refusal is what said so. This read runs from probe before the
 * image is loaded, which is the only host-side point upstream of the vendor's bring-up.
 */
void rf_2a4m1_fce4_pre_fwload(struct rf_2a4m1_dev *dev)
{
	int i;

	if (!rf2a4m1_fce4_cap)
		return;

	for (i = 0; i < RF_2A4M1_FCE4_N; i++) {
		u32 v = rf_2a4m1_reg_read(dev, rf_2a4m1_fce4_regs[i]);

		rf_2a4m1_fce4_fwload_vals[i] = v;
		dev_err(dev->dev,
			"fce4: cap why=pre-fwload reg=0x%04x val=0x%08x src=0x%04x=0x%08x\n",
			rf_2a4m1_fce4_regs[i], v, rf_2a4m1_fce4_srcs[i],
			rf_2a4m1_reg_read(dev, rf_2a4m1_fce4_srcs[i]));
	}
	rf_2a4m1_fce4_fwload_ran = 1;
	dev_err(dev->dev, "fce4: pre-fwload rows n=%d -- read BEFORE rf_2a4m1_usb_load_firmware, the only point upstream of the MCU's own FCE bring-up\n",
		RF_2A4M1_FCE4_N);
}

static void rf_2a4m1_fce4_pre(struct rf_2a4m1_dev *dev)
{
	int i;

	if (!rf2a4m1_fce4_cap)
		return;

	for (i = 0; i < RF_2A4M1_FCE4_N; i++) {
		u32 v = rf_2a4m1_reg_read(dev, rf_2a4m1_fce4_regs[i]);

		rf_2a4m1_fce4_pre_vals[i] = v;
		dev_err(dev->dev,
			"fce4: cap why=pre-init reg=0x%04x val=0x%08x src=0x%04x=0x%08x\n",
			rf_2a4m1_fce4_regs[i], v, rf_2a4m1_fce4_srcs[i],
			rf_2a4m1_reg_read(dev, rf_2a4m1_fce4_srcs[i]));
	}
	rf_2a4m1_fce4_pre_ran = 1;
}

static void rf_2a4m1_fce4_instrument(struct rf_2a4m1_dev *dev)
{
	int i, moved = 0, moved_region = 0;

	if (!rf2a4m1_fce4_cap)
		return;

	dev_err(dev->dev,
		"INSTRUMENT: fce4_cap=1 -- REGION A is a FIRMWARE arm: it is built into the image (-DRF2A4M1_FW_REGION_A), this driver only READS. The words are read before and after chip init; `moved` counts those that changed. 0x09e0/0x09e8 are written by our own image in BOTH arms, so only the first eight say anything about the arm. This is a DIAGNOSTIC run, not a product configuration; its result is NOT a pass.\n");

	for (i = 0; i < RF_2A4M1_FCE4_N; i++) {
		u32 v = rf_2a4m1_reg_read(dev, rf_2a4m1_fce4_regs[i]);
		/* The baseline is the pre-fwload read when we got one: it is the only sample taken
		 * before the MCU programs this block. pre-init is the fallback, and says so on the row --
		 * a moved=0 computed against a baseline that is itself downstream of the writes is not
		 * evidence, and the reader must be able to see which one it is reading. */
		const u32 *base = rf_2a4m1_fce4_fwload_ran ? rf_2a4m1_fce4_fwload_vals
							 : rf_2a4m1_fce4_pre_vals;
		const char *bname = rf_2a4m1_fce4_fwload_ran ? "pre-fwload" : "pre-init";
		int ch = (rf_2a4m1_fce4_fwload_ran || rf_2a4m1_fce4_pre_ran) && v != base[i];

		moved += ch;
		moved_region += (ch && i < 8);
		dev_err(dev->dev,
			"fce4: cap why=post-init reg=0x%04x val=0x%08x src=0x%04x=0x%08x\n",
			rf_2a4m1_fce4_regs[i], v, rf_2a4m1_fce4_srcs[i],
			rf_2a4m1_reg_read(dev, rf_2a4m1_fce4_srcs[i]));
		if (ch)
			dev_err(dev->dev,
				"fce4: moved reg=0x%04x pre=0x%08x post=0x%08x region=%d base=%s\n",
				rf_2a4m1_fce4_regs[i], base[i], v, i < 8 ? 1 : 0, bname);
	}

	dev_err(dev->dev, "fce4: done cap=1 n=%d moved=%d moved_region=%d pre_ran=%d fwload_ran=%d base=%s\n",
		RF_2A4M1_FCE4_N, moved, moved_region, rf_2a4m1_fce4_pre_ran, rf_2a4m1_fce4_fwload_ran,
		rf_2a4m1_fce4_fwload_ran ? "pre-fwload" : (rf_2a4m1_fce4_pre_ran ? "pre-init" : "none"));
}

/*
 * IT-267 -- REGION B UNION C, READ THE WAY IT-266 PROVED YOU MUST READ IT.
 *
 * Five words: 0x0238 (region B, the single store at stock 0x46ae), 0x0504, 0x050c, 0x1328, 0x13b0
 * (region C, stock sites in the 0x5exx-0x7fxx range). Together they are everything the fixed census
 * still believes the stock image writes and ours does not, after IT-266 refuted the eight words of
 * region A with the arm visibly taken.
 *
 * The three phases are not decoration and IT-266 is the evidence: a pair of reads taken around
 * chip_init sits DOWNSTREAM of the MCU's own FCE bring-up (probe loads and starts the image first,
 * main.c), so it shows no movement for any arm. `pre-fwload` runs from probe before the image is
 * handed over; `moved` is computed against it and every row says which baseline it used.
 *
 * Every word in this bank is an arm word, so region=1 is constant here -- unlike fce4, where two of
 * the ten (0x09e0/0x09e8) our own image writes on both sides of the macro and had to be excluded.
 * If the census ever shows one of these five is likewise both-image-written, the manifest gate
 * refuses the round rather than letting the control prove the arm.
 */
#define RF_2A4M1_FCE5_N 5
static const u32 rf_2a4m1_fce5_regs[RF_2A4M1_FCE5_N] = {
	0x0238, 0x0504, 0x050c, 0x1328, 0x13b0
};
/* Where the vendor's value for each word came from at the
 * believed store site (region-BC manifest); self where the
 * tool resolved nothing, so the console says "copied from itself" rather than implying a constant. */
static const u32 rf_2a4m1_fce5_srcs[RF_2A4M1_FCE5_N] = {
	0x0238, 0x0504, 0x050c, 0x1328, 0x13b0
};
static u32 rf_2a4m1_fce5_pre_vals[RF_2A4M1_FCE5_N];
static u32 rf_2a4m1_fce5_fwload_vals[RF_2A4M1_FCE5_N];
static int rf_2a4m1_fce5_pre_ran;
static int rf_2a4m1_fce5_fwload_ran;

void rf_2a4m1_fce5_pre_fwload(struct rf_2a4m1_dev *dev)
{
	int i;

	if (!rf2a4m1_fce5_cap)
		return;

	for (i = 0; i < RF_2A4M1_FCE5_N; i++) {
		u32 v = rf_2a4m1_reg_read(dev, rf_2a4m1_fce5_regs[i]);

		rf_2a4m1_fce5_fwload_vals[i] = v;
		dev_err(dev->dev,
			"fce5: cap why=pre-fwload reg=0x%04x val=0x%08x src=0x%04x=0x%08x\n",
			rf_2a4m1_fce5_regs[i], v, rf_2a4m1_fce5_srcs[i],
			rf_2a4m1_reg_read(dev, rf_2a4m1_fce5_srcs[i]));
	}
	rf_2a4m1_fce5_fwload_ran = 1;
	dev_err(dev->dev, "fce5: pre-fwload rows n=%d -- read BEFORE rf_2a4m1_usb_load_firmware, the only point upstream of the MCU's own FCE bring-up\n",
		RF_2A4M1_FCE5_N);
}

static void rf_2a4m1_fce5_pre(struct rf_2a4m1_dev *dev)
{
	int i;

	if (!rf2a4m1_fce5_cap)
		return;

	for (i = 0; i < RF_2A4M1_FCE5_N; i++) {
		u32 v = rf_2a4m1_reg_read(dev, rf_2a4m1_fce5_regs[i]);

		rf_2a4m1_fce5_pre_vals[i] = v;
		dev_err(dev->dev,
			"fce5: cap why=pre-init reg=0x%04x val=0x%08x src=0x%04x=0x%08x\n",
			rf_2a4m1_fce5_regs[i], v, rf_2a4m1_fce5_srcs[i],
			rf_2a4m1_reg_read(dev, rf_2a4m1_fce5_srcs[i]));
	}
	rf_2a4m1_fce5_pre_ran = 1;
}

static void rf_2a4m1_fce5_instrument(struct rf_2a4m1_dev *dev)
{
	int i, moved = 0, moved_region = 0;

	if (!rf2a4m1_fce5_cap)
		return;

	dev_err(dev->dev,
		"INSTRUMENT: fce5_cap=1 -- REGION B UNION C is a FIRMWARE arm: it is built into the image (-DRF2A4M1_FW_REGION_BC), this driver only READS. The five words are read before the image is handed to the MCU and after chip init; `moved` counts those that changed, against the pre-fwload sample. This is a DIAGNOSTIC run, not a product configuration; its result is NOT a pass.\n");

	for (i = 0; i < RF_2A4M1_FCE5_N; i++) {
		u32 v = rf_2a4m1_reg_read(dev, rf_2a4m1_fce5_regs[i]);
		const u32 *base = rf_2a4m1_fce5_fwload_ran ? rf_2a4m1_fce5_fwload_vals
							 : rf_2a4m1_fce5_pre_vals;
		const char *bname = rf_2a4m1_fce5_fwload_ran ? "pre-fwload" : "pre-init";
		int ch = (rf_2a4m1_fce5_fwload_ran || rf_2a4m1_fce5_pre_ran) && v != base[i];

		moved += ch;
		moved_region += ch;	/* every word in this bank is an arm word */
		dev_err(dev->dev,
			"fce5: cap why=post-init reg=0x%04x val=0x%08x src=0x%04x=0x%08x\n",
			rf_2a4m1_fce5_regs[i], v, rf_2a4m1_fce5_srcs[i],
			rf_2a4m1_reg_read(dev, rf_2a4m1_fce5_srcs[i]));
		if (ch)
			dev_err(dev->dev,
				"fce5: moved reg=0x%04x pre=0x%08x post=0x%08x region=%d base=%s\n",
				rf_2a4m1_fce5_regs[i], base[i], v, 1, bname);
	}

	dev_err(dev->dev, "fce5: done cap=1 n=%d moved=%d moved_region=%d pre_ran=%d fwload_ran=%d base=%s\n",
		RF_2A4M1_FCE5_N, moved, moved_region, rf_2a4m1_fce5_pre_ran, rf_2a4m1_fce5_fwload_ran,
		rf_2a4m1_fce5_fwload_ran ? "pre-fwload" : (rf_2a4m1_fce5_pre_ran ? "pre-init" : "none"));
}

int rf_2a4m1_chip_init(struct rf_2a4m1_dev *dev, int channel)
{
	u32 v, com3;
	int i, stable, ret;

	/* IT-266: the region-A bank read BEFORE anything here or the MCU boot that follows writes.
	 * This is the other half of the arm proof -- rf_2a4m1_fce4_instrument() prints the same words
	 * after init, and `moved` is the difference. Placed above the first MMIO access on purpose:
	 * a read taken after the first write is not a pre-init read, it is a post-write read with a
	 * misleading name. */
	rf_2a4m1_fce4_pre(dev);
	rf_2a4m1_fce5_pre(dev);

	/*
	 * (PROBE, §9 IT-113) -DRF2A4M1_PROBE_NO_MAC_RESET skips ONLY this one write.
	 *
	 * §9 IT-112 measured EP0 dying between the post-load `COM_REG0 == 1` read and the first
	 * chip_init access, and the log localises it to a single half-write:
	 *
	 *   rf-2a4m1: MCU running - COM_REG0 == 1            <- 4.46 s
	 *   rf-2a4m1: vendor req 02 off 1006 failed: -110    <- 7.58 s
	 *
	 * 0x1006 is MT_MAC_SYS_CTRL + 2, i.e. the HIGH half of this very write -- rf_2a4m1_single_wr
	 * splits a 32-bit register write into two 16-bit vendor requests, low half at `offset` and
	 * high half at `offset + 2`. RESET_CSR|RESET_BBP is bits 0..1, so the ENTIRE reset value
	 * rides in the low half, which SUCCEEDED. The reset therefore landed, took effect, and the
	 * high half then timed out. EP0 dies at the instant this reset is applied.
	 *
	 * ONE VARIABLE: only the reset write is skipped. MT_USB_DMA_CFG = 0, the settle, and the
	 * MAC_SYS_CTRL = 0 that follows are all kept, so a surviving EP0 indicts the reset itself
	 * rather than the surrounding sequence. If EP0 still dies, the reset is EXONERATED and the
	 * next access is the candidate -- which is the reading this rung exists to make possible.
	 */
	/* reset CSR + BBP, then bring up USB DMA. */
#ifndef RF2A4M1_PROBE_NO_MAC_RESET
	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL,
			   MT_MAC_SYS_CTRL_RESET_CSR | MT_MAC_SYS_CTRL_RESET_BBP);
#else
	dev_info(dev->dev, "PROBE: chip_init MAC/BBP reset SKIPPED (RF2A4M1_PROBE_NO_MAC_RESET)\n");
#endif
	rf_2a4m1_reg_write(dev, MT_USB_DMA_CFG, 0);
	usleep_range(1000, 1500);
	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL, 0);

	v = ((u32)MT_USB_AGGR_TIMEOUT & 0xff)
	  | (((u32)MT_USB_AGGR_SIZE_LIMIT & 0xff) << 8)
	  | MT_USB_DMA_CFG_RX_BULK_EN | MT_USB_DMA_CFG_TX_BULK_EN
	  | MT_USB_DMA_CFG_RX_BULK_AGG_EN;
	rf_2a4m1_reg_write(dev, MT_USB_DMA_CFG, v);
	rf_2a4m1_reg_write(dev, MT_USB_DMA_CFG, v | MT_USB_DMA_CFG_UDMA_RX_WL_DROP);
	rf_2a4m1_reg_write(dev, MT_USB_DMA_CFG, v);

	/* Confirm the MCU is up + settled (COM_REG0 == 1 on 5 consecutive polls)
	 * before the first MCU command. */
	for (i = 0, stable = 0; i < 200 && stable < 5; i++) {
		stable = (rf_2a4m1_reg_read(dev, MT_MCU_COM_REG0) == 1) ? stable + 1 : 0;
		usleep_range(5000, 6000);
	}
	if (stable < 5) {
		dev_err(dev->dev, "firmware not ready (COM_REG0 != 1) before init\n");
		return -ETIMEDOUT;
	}

	/*
	 * PAIR IDENTITY -- REFUSE ANY FIRMWARE THAT IS NOT OURS.
	 *
	 * ⚠️ COM_REG0 == 1 IS NOT AN IDENTITY CHECK, AND UNTIL NOW IT WAS THE ONLY ONE. The stock
	 * MediaTek blob raises COM_REG0 exactly the same way -- that is the vendor boot handshake,
	 * not ours -- so this probe path ran happily on stock firmware, and the driver was in the
	 * only sense that matters validated against the vendor blob. That is precisely the
	 * regression this product exists to avoid: the driver DERIVES from our firmware's capability
	 * surface, so running it on stock is not a degraded mode, it is an untested combination.
	 *
	 * IT ALSO HAS TO BE DONE HERE RATHER THAN AT BIND TIME. The USB VID:PID cannot discriminate:
	 * it is factory-burned into OTP efuse upstream of us, so our id_table necessarily carries
	 * the same USB IDs the generic in-tree driver matches on. The firmware identity is therefore the ONLY thing that can distinguish our
	 * pair from the stock combination, which makes this check load-bearing rather than
	 * belt-and-braces.
	 *
	 * COM_REG3 carries it. Our runtime stamps MAGIC 0x47 into [31:24] in plat_fw_identity_stamp()
	 * before anything else runs, and the predicate is SHARED SOURCE with the firmware
	 * (src/platform/rf2a4m1_scratch.h), so the two halves cannot drift. Measured on silicon:
	 *
	 *   ours   COM_REG3 = 0x47131c14   magic 0x47 -> accept
	 *   stock  COM_REG3 = 0x00000a02   magic 0x00 -> refuse
	 *
	 * PROBE reports -ENODEV to the bus: from the host's point of view this is not the device
	 * this driver drives, and failing cleanly leaves it to whatever else wants it. But this
	 * function returns -EKEYREJECTED, and the difference is load-bearing rather than stylistic.
	 *
	 * ⚠️ -ENODEV CANNOT BE THE INTERNAL SIGNAL, because it is not unique. rf_2a4m1_vendor_req()
	 * returns -ENODEV for a device that has gone away, so every helper this function calls can
	 * produce one, and a caller keying on -ENODEV to mean "refused" would announce a refusal for
	 * an unplugged dongle. -EKEYREJECTED ("key was rejected by service") is returned nowhere else
	 * in this driver and is exactly what happened, so rf_2a4m1_probe() can distinguish the one
	 * chip_init failure that MUST abort the bind from the ones that legitimately continue.
	 *
	 * That distinction is the whole of the mediatek section 9 IT-119 defect: the refusal fired
	 * correctly on silicon and probe warned and bound anyway.
	 */
	com3 = rf_2a4m1_reg_read(dev, MT_MCU_COM_REG3);
	if (rf2a4m1_com_reg3_is_ours(com3)) {
		/* The row that makes the identity state a FACT of the boot rather than an absence. */
		dev_info(dev->dev,
			 "fwid: verdict=ours com_reg3=0x%08x magic=0x%02x\n",
			 com3, rf2a4m1_com_reg3_magic(com3));
	}
	if (!rf2a4m1_com_reg3_is_ours(com3)) {
		dev_err(dev->dev,
			"refusing: firmware is not ours (COM_REG3=0x%08x, magic=0x%02x, expected 0x%02x)\n",
			com3, rf2a4m1_com_reg3_magic(com3), RF2A4M1_COM_REG3_MAGIC);
		dev_err(dev->dev,
			"this driver is one half of a firmware+driver pair; it does not run on the stock blob\n");
		return -EKEYREJECTED;
	}
	/*
	 * EARLY sample of 0x810, to be diffed against the LATE one in the mcu_cmd failure
	 * path. A live stock dongle reads 0 there and ours reads 0x00001fff, which is the
	 * first measured difference DOWNSTREAM of the ring (mediatek section 9 IT-128 proved
	 * the FCE accepts our descriptor). Two readings in one run separate the two things
	 * that value could be: unchanged between them = a configuration register that stock
	 * happens to leave clear; grown = a counter, and 0x1fff is then saturation.
	 */
	/*
	 * EARLY sample of the FCE EVENT STATUS, to be paired with the LATE one in the mcu_cmd
	 * failure path -- BEFORE any in-band command has been sent, so the two readings
	 * bracket the whole command sequence in ONE build and ONE boot.
	 *
	 * This is the test the register DIFF could never be: at rest ours and stock read the
	 * same values, so comparison shows nothing. What matters is whether a bit CHANGES
	 * across a submit and then STICKS. Per the FCE interrupt map, source 1 is TX-DONE for
	 * ring 0x990 -- our response ring -- and 16/17 are the cmd/frame consumers.
	 *
	 *   bit1 clear early, SET late  -> the FCE completed a TX. It thinks it transmitted,
	 *                                  and the bit stuck because we never acknowledge it.
	 *                                  That is a firmware-behaviour finding, not a value.
	 *   bit1 clear at both          -> the engine never reached TX-DONE, and "accepted"
	 *                                  means something weaker than we have been reading it as
	 *
	 * Read-only. No writes anywhere in this path.
	 */
	/*
	 * GATED, because unlike the LATE sample this one is on the SUCCESS path and would
	 * fire three dev_err lines on every probe of a working device. It reads ordinary
	 * CSRs and needs no firmware window, so the gate is about noise, not capability --
	 * it shares RF2A4M1_PROBE_USBDC because it is one half of that experiment's bracket
	 * and there is no configuration in which you want one end of a bracket.
	 */
#ifdef RF2A4M1_PROBE_USBDC
	dev_err(dev->dev, "  early: 810=0x%08x 9e0=0x%08x 9e8=0x%08x\n",
		rf_2a4m1_reg_read(dev, 0x0810),
		rf_2a4m1_reg_read(dev, 0x09e0),
		rf_2a4m1_reg_read(dev, 0x09e8));
#endif
	/*
	 * THE USB DEVICE-CONTROLLER WINDOW, via the firmware's EP0_PROBE_USBDC channel
	 * (wIndex 0xf400 | idx -> 0x401000 + idx*4). This is the one surface the arc never
	 * censused: every register matched against stock so far is FCE/PSE.
	 *
	 * The vendor configures endpoints ONCE at 0x4fb0-0x5030, writing 0x8b to eight
	 * per-endpoint registers, plus 0x401628 = 0xff (0x5010) and 0x401660 = 0x39 (0x501c).
	 *
	 * ⚠️ THE ADDRESSES ARE A LIST, NOT A FORMULA (§9 IT-151). This used to say
	 * `0x401008 + (ep << 5)`, which yields 0x401008/0x401028/0x401048/... and matches NONE
	 * of the eight the image actually writes. Read off the stores at 0x4fd8..0x500c:
	 *
	 *     0x401088  0x401098  0x4010a8  0x4010b8
	 *     0x4010c8  0x4010e8  0x401108  0x401128
	 *
	 * (0x10 apart, with 0x4010d8 and 0x4010f8 and 0x401118 skipped -- so it is not a
	 * uniform stride either, and guessing one was the original error.)
	 *
	 * 🟡 AND "CONFIGURED" IS NOT "MATCHING". §9 IT-135 refuted the endpoint-unconfigured
	 * hypothesis -- they are configured -- but never compared the VALUES. §9 IT-151
	 * measured 0x4010a8 = 0x89 against the vendor's 0x8b, on a register we never write.
	 * Read-only.
	 */
	/* ⚠️ GATED, and it must be: without EP0_PROBE_USBDC in the firmware these wIndex
	 * values fall through to the normal arm and read WLAN_BASE + 0xf400 = 0x41f400,
	 * outside the WLAN window. An unconditional out-of-window EP0 read on a shipped
	 * build is a hazard, and this is an instrument, not a feature. */
#ifdef RF2A4M1_PROBE_USBDC
#define RF2A4M1_USBDC(a)  rf_2a4m1_reg_read(dev, 0xf400u | (((a) - 0x401000u) >> 2))
	dev_err(dev->dev,
		"  usbdc ep cfg: 088=0x%08x 098=0x%08x 0a8=0x%08x 0b8=0x%08x\n",
		RF2A4M1_USBDC(0x401088u), RF2A4M1_USBDC(0x401098u),
		RF2A4M1_USBDC(0x4010a8u), RF2A4M1_USBDC(0x4010b8u));
	dev_err(dev->dev,
		"  usbdc ep cfg: 0c8=0x%08x 0e8=0x%08x 108=0x%08x 128=0x%08x\n",
		RF2A4M1_USBDC(0x4010c8u), RF2A4M1_USBDC(0x4010e8u),
		RF2A4M1_USBDC(0x401108u), RF2A4M1_USBDC(0x401128u));
	dev_err(dev->dev,
		"  usbdc misc:   628=0x%08x 660=0x%08x 688=0x%08x 008=0x%08x\n",
		RF2A4M1_USBDC(0x401628u), RF2A4M1_USBDC(0x401660u),
		RF2A4M1_USBDC(0x401688u), RF2A4M1_USBDC(0x401008u));
#undef RF2A4M1_USBDC
#endif /* RF2A4M1_PROBE_USBDC */
	/* IT-319 INSTRUMENT -- READ-ONLY, 17 ALIGNED ADDRESSES. The live sys-page words behind the
	 * census's 18 stock-only stores (CW_ONLY window=sys
	 * arm=stock) minus the two the census reached only as SUB-WORD stores -- 0x0096 and 0x0098 --
	 * plus 0x0204 (MT_INT_MASK_CSR, defined regs.h:85, written by nobody) and 0x0208
	 * (MT_WPDMA_GLO_CFG, whose committed value the static trace could not recover -- IT-316).
	 *
	 * WHY 0x0096/0x0098 ARE GONE (parent ruling, IT-319). IT-318's ours boot read eight words in
	 * under half a millisecond and then died AT THE NINTH: `0x0096` timed out at 3.195 s and every
	 * read after it returned -110/0xffffffff, including four the driver needs after the dump
	 * (audit 2026-11-25-...-the-it-318-pair-carried-the-sysdump-...). The ninth address was the
	 * first half-word-offset read of the pass, and a 32-bit CSR read at a half-word offset over
	 * the EP0 bridge is the leading cause of that death -- so it is out of the burst, and every
	 * remaining offset is 4-byte aligned. That is a ruling for this round, NOT a refutation: the
	 * pair cannot separate "the misaligned address" from "the ninth transfer", and both addresses
	 * stay on the census's unresolved list with `ours=` unmeasured.
	 *
	 * (1) EVERY READ IS PRINTED TWICE -- once before the transfer, once the moment it returns.
	 * IT-318's vendor boot died inside insmod and left ZERO rows, because the old form printed
	 * only after the transfer returned; now a boot that never comes back still names the offset it
	 * died in. The pre-transfer row is `sysdump try: 0xNNNN` and the value row is unchanged, so a
	 * reader that matches `sysdump: 0xNNNN=0xVVVVVVVV` cannot mistake a pending read for a word.
	 *
	 * (2) THE ALIGNMENT IS A COMPILE-TIME FACT, not a convention: the addresses live in one
	 * X-macro list and the build refuses the file if any offset is not & 3 == 0, so nobody can
	 * re-add a half-word offset to this instrument by editing the array. */
	{
#define RF2A4M1_SYSDUMP_LIST(X)										\
		X(0x0004) X(0x0038) X(0x003c) X(0x0064) X(0x0080) X(0x0088) X(0x0090) X(0x0094) \
		X(0x00c0) X(0x00dc) X(0x0204) X(0x0208) X(0x0214) X(0x023c) X(0x0258) X(0x025c) \
		X(0x0400)
#define RF2A4M1_SYSDUMP_ADDR(a)	(a),
#define RF2A4M1_SYSDUMP_ALIGN(a)	BUILD_BUG_ON(((a) & 3u) != 0u);
		/* IT-321 mode 2's fixed address. It is a dump offset like any other, so the alignment gate
		 * covers it too -- the rule of this instrument is "every offset it reads is & 3 == 0", not
		 * "every offset in the list", or a mode could smuggle in the class of read IT-318 died on. */
#define RF2A4M1_SYSDUMP_FIXED	0x0004u
		static const u16 it319_sys[] = { RF2A4M1_SYSDUMP_LIST(RF2A4M1_SYSDUMP_ADDR) };
		/*
		 * IT-326 MODE 3 -- the RX-path CSRs the UPSTREAM driver reads at runtime, and nothing
		 * else. The safety criterion for this list is a CITATION, not a hunch: an address may
		 * enter only if drivers/net/wireless/mediatek/mt7601u/ reads it with mt7601u_rr() on a
		 * live interface, so the read is already known not to wedge the bridge. Lines are from
		 * the linux-6.18.y-lc tree's copy of those files, read this session:
		 *   0x0080 drivers/net/wireless/mediatek/mt7601u/regs.h:36  MT_WLAN_FUN_CTRL
		 *       read drivers/net/wireless/mediatek/mt7601u/init.c:65  (also in mode 1: the
		 *       same-boot cross-check that the two lists agree on a word)
		 *   0x0730 drivers/net/wireless/mediatek/mt7601u/mcu.h:15  MT_MCU_COM_REG0
		 *       read drivers/net/wireless/mediatek/mt7601u/mcu.c:26
		 *   0x09a8 drivers/net/wireless/mediatek/mt7601u/regs.h:230  MT_TX_CPU_FROM_FCE_CPU_DESC_IDX
		 *       read drivers/net/wireless/mediatek/mt7601u/mcu.c:382 -- the FCE member
		 *   0x1000 drivers/net/wireless/mediatek/mt7601u/regs.h:238  MT_MAC_CSR0
		 *       read drivers/net/wireless/mediatek/mt7601u/core.c:18,
		 *            drivers/net/wireless/mediatek/mt7601u/usb.c:296
		 *   0x1004 drivers/net/wireless/mediatek/mt7601u/regs.h:240  MT_MAC_SYS_CTRL
		 *       read drivers/net/wireless/mediatek/mt7601u/phy.c:559, 1132, 1193, 1256
		 *   0x1114 drivers/net/wireless/mediatek/mt7601u/regs.h:300  MT_BEACON_TIME_CFG
		 *       read drivers/net/wireless/mediatek/mt7601u/mac.c:269, 362
		 *   0x1700/04/08 drivers/net/wireless/mediatek/mt7601u/regs.h:495-497  MT_RX_STA_CNT0/1/2
		 *       read drivers/net/wireless/mediatek/mt7601u/init.c:240-242
		 *   0x170c/10/14 drivers/net/wireless/mediatek/mt7601u/regs.h:498-500  MT_TX_STA_CNT0/1/2
		 *       read drivers/net/wireless/mediatek/mt7601u/init.c:243-245
		 * REFUSED, and the refusal is part of the record, because the criterion cuts both ways:
		 *   MT_TX_STAT_FIFO 0x1718 (drivers/net/wireless/mediatek/mt7601u/regs.h:510, read
		 *     drivers/net/wireless/mediatek/mt7601u/mac.c:162) -- that read POPS the TX-status
		 *     FIFO. Upstream reads it as a CONSUMER, not an observer; an instrument that eats a TX
		 *     status entry is not measuring the wall, it is moving it. Out.
		 *   MT_WCID_ATTR() (drivers/net/wireless/mediatek/mt7601u/regs.h:579) -- parameterized by
		 *     station index, so there is no single cited constant and any address would be our
		 *     invention. Out.
		 *   The families this round was ASKED for that upstream never reads -- each is DEFINED and
		 *     WRITTEN, none is read, so there is no read semantics we are entitled to assume:
		 *     MT_USB_DMA_CFG (drivers/net/wireless/mediatek/mt7601u/regs.h:139, written
		 *     drivers/net/wireless/mediatek/mt7601u/init.c:105)
		 *     MT_FCE_PSE_CTRL (drivers/net/wireless/mediatek/mt7601u/regs.h:211, written
		 *     drivers/net/wireless/mediatek/mt7601u/mcu.c:516)
		 *     MT_FCE_SKIP_FS (drivers/net/wireless/mediatek/mt7601u/regs.h:236, written
		 *     drivers/net/wireless/mediatek/mt7601u/mcu.c:546)
		 *     MT_RX_FILTR_CFG (drivers/net/wireless/mediatek/mt7601u/regs.h:449, written
		 *     drivers/net/wireless/mediatek/mt7601u/init.c:263)
		 *     MT_PBF_SYS_CTRL (drivers/net/wireless/mediatek/mt7601u/regs.h:166, defined, never read)
		 *     MT_PBF_TX_MAX_CNT / MT_AGG_LIMIT -- not defined in this driver at all.
		 */
#define RF2A4M1_SYSDUMP_RX_LIST(X)						\
		X(0x0080) X(0x0730) X(0x09a8) X(0x1000) X(0x1004) X(0x1114)			\
		X(0x1700) X(0x1704) X(0x1708) X(0x170c) X(0x1710) X(0x1714)
		static const u16 it326_rx[] = { RF2A4M1_SYSDUMP_RX_LIST(RF2A4M1_SYSDUMP_ADDR) };
		u32 i_, n_;
		int mode = rf2a4m1_sysdump_mode;

		RF2A4M1_SYSDUMP_LIST(RF2A4M1_SYSDUMP_ALIGN)
		RF2A4M1_SYSDUMP_RX_LIST(RF2A4M1_SYSDUMP_ALIGN)
		BUILD_BUG_ON(((RF2A4M1_SYSDUMP_FIXED) & 3u) != 0u);
		BUILD_BUG_ON(ARRAY_SIZE(it319_sys) != 17u);
		BUILD_BUG_ON(ARRAY_SIZE(it326_rx) != 12u);

		if (mode != 0 && mode != 1 && mode != 2 && mode != 3) {
			dev_err(dev->dev, "sysdump_mode=%d invalid (0|1|2|3); refusing to guess, using 1\n",
				mode);
			mode = 1;
		}
		n_ = (mode == 0) ? 0u : ((mode == 3) ? ARRAY_SIZE(it326_rx) : ARRAY_SIZE(it319_sys));
		/* Printed at bind, on every boot, whatever the mode -- including mode 0, whose whole job is to
		 * be the boot where the burst is absent. A control that announces nothing cannot be told apart
		 * from a build that lost the instrument, which is the IT-280 lesson this family already paid for. */
		dev_info(dev->dev, "sysdump_mode=%d reads=%u fixed=%d\n",
			 mode, n_, mode == 2 ? 1 : 0);
		for (i_ = 0; i_ < n_; i_++) {
			u16 a_ = (mode == 2) ? (u16)RF2A4M1_SYSDUMP_FIXED :
				 (mode == 3) ? it326_rx[i_] : it319_sys[i_];
			u32 w_;

			dev_info(dev->dev, "sysdump try: 0x%04x\n", a_);
			w_ = rf_2a4m1_reg_read(dev, a_);
			dev_info(dev->dev, "sysdump: 0x%04x=0x%08x\n", a_, w_);
		}
#undef RF2A4M1_SYSDUMP_LIST
#undef RF2A4M1_SYSDUMP_RX_LIST
#undef RF2A4M1_SYSDUMP_ADDR
#undef RF2A4M1_SYSDUMP_ALIGN
#undef RF2A4M1_SYSDUMP_FIXED
	}
	dev_info(dev->dev, "firmware identity OK (COM_REG3=0x%08x, boot=%u, state=%u)\n",
		 com3, rf2a4m1_com_reg3_boot(com3), rf2a4m1_com_reg3_state(com3));

	if ((ret = rf_2a4m1_mcu_function_select(dev, 1, 1)) < 0)	/* Q_SELECT */
		return ret;

	/* Layer 3 identity: verify live FCE FW_CMD_IDENTITY magic+ABI+caps. */
	{
		u8 id_pl[8] = { 0 };
		struct rf_2a4m1_fw_ctrl_caps fw_caps;

		mutex_lock(&dev->mcu_lock);
		ret = __rf_2a4m1_mcu_cmd(dev, RF_2A4M1_FW_CMD_IDENTITY,
					 id_pl, sizeof(id_pl), true);
		if (ret == 0 &&
		    rf_2a4m1_fw_ctrl_identity_ok(rf2a4m1_resp_words,
						 rf2a4m1_resp_nwords,
						 &fw_caps)) {
			mutex_unlock(&dev->mcu_lock);
			dev_info(dev->dev,
				 "fwid: cmd=identity fw_ver=0x%08x caps=0x%08x:%08x\n",
				 fw_caps.fw_version,
				 fw_caps.caps_hi, fw_caps.caps_lo);
		} else {
			u32 w0 = rf2a4m1_resp_nwords ? rf2a4m1_resp_words[0] : 0;
			u32 nw = rf2a4m1_resp_nwords;

			mutex_unlock(&dev->mcu_lock);
			dev_err(dev->dev,
				"refusing: firmware identity handshake failed (rc=%d nwords=%u w0=0x%08x)\n",
				ret, nw, w0);
			return -EKEYREJECTED;
		}
	}
	/* D2's second call site: mainline re-checks ASIC-ready explicitly "after FW load". */
	rf_2a4m1_d2d3_probe(dev, "post-fw-load");

	if ((ret = rf_2a4m1_write_mac_initvals(dev)) < 0)
		return ret;
	/* D3's call site: mainline polls MAC_STATUS TX|RX idle here, between the MAC init values
	 * and BBP programming. This is the sample that decides whether that check would fire. */
	rf_2a4m1_d2d3_probe(dev, "pre-init-bbp");

	if ((ret = rf_2a4m1_init_bbp(dev)) < 0)
		return ret;
	if ((ret = rf_2a4m1_init_wcid_mem(dev)) < 0) {
		rf_2a4m1_bbp_acct_end(dev);
		return ret;
	}

	/* Clear beacon timers, read-clear the stat counters, US-cycle + TXOP. */
	rf_2a4m1_reg_rmw(dev, MT_BEACON_TIME_CFG, MT_BEACON_TIME_CFG_MASK, 0);
	(void)rf_2a4m1_reg_read(dev, MT_RX_STA_CNT0);
	(void)rf_2a4m1_reg_read(dev, MT_TX_STA_CNT0);
	rf_2a4m1_reg_rmw(dev, MT_US_CYC_CFG, MT_US_CYC_CNT, 0x1e);
	rf_2a4m1_reg_write(dev, MT_TXOP_CTRL_CFG, 0x3fu | (0x58u << 8));

	if ((ret = rf_2a4m1_eeprom_read(dev)) < 0) {
		rf_2a4m1_bbp_acct_end(dev);
		return ret;
	}
	rf_2a4m1_usb_set_hw_mac(dev, dev->macaddr.a);

	if ((ret = rf_2a4m1_phy_init(dev)) < 0) {
		rf_2a4m1_bbp_acct_end(dev);
		return ret;
	}
	if ((ret = rf_2a4m1_do_set_channel(dev, channel)) < 0) {
		rf_2a4m1_bbp_acct_end(dev);
		return ret;
	}
	/*
	 * U-Boot do_wifi_init calls phy_set_channel(1), then
	 * mt7601u_restore_rf5_0. scan.c then sets SCANNING and calls
	 * phy_set_channel(1) again, before mac_start_rx. That second hop
	 * is inside the trace window: both tracers stop on the first
	 * ENABLE_RX after the first channel. The cfg80211 sweep is later.
	 */
	rf_2a4m1_restore_rf5_0(dev);
	dev->scanning = true;
	ret = rf_2a4m1_do_set_channel(dev, 1);
	dev->scanning = false;
	if (ret < 0) {
		rf_2a4m1_bbp_acct_end(dev);
		return ret;
	}

	/* RX/TX path selects + control-channel + BW20. */
	rf_2a4m1_bbp_rmw(dev, 3, 0x18, 0);
	rf_2a4m1_bbp_rmw(dev, 1, 0x18, 0);
	rf_2a4m1_reg_rmw(dev, MT_TX_BAND_CFG, 1, 0);
	rf_2a4m1_bbp_rmw(dev, 3, 0x20, 0);
	rf_2a4m1_bbp_rmw(dev, 4, 0x18, 0);

	/* Close the census before front_snapshot and the post-scan dump.
	 * The dump's bbp 194 -EIO is a later read, not an init failure. */
	rf_2a4m1_bbp_acct_end(dev);

	dev->hw_inited = true;
	dev_info(dev->dev, "chip init complete (channel %d, MAC %pM)\n",
		 channel, dev->macaddr.a);
	/* Before probe_r4: that probe writes BBP/RF the U-Boot pair does not. */
	rf_2a4m1_front_snapshot(dev, "post-init", channel, false, false);
	/*
	 * The R6 sweep used to run here, inside probe, so a synchronous bulk
	 * wait held the USB device lock and the insmod never returned. A1
	 * commands are one debugfs write each, after this function returns.
	 */
	if (rf2a4m1_bridgefit)
		rf_2a4m1_bridgefit_probe(dev, (u8)rf2a4m1_bridgefit);
	rf_2a4m1_probe_r4(dev);
	/* IT-263: after our image is running and the datapath is up -- the point the vendor
	 * image's own FCE init has already passed by. Reads, and writes only if fce_init. */
	rf_2a4m1_fce_instrument(dev);
	rf_2a4m1_fce2_instrument(dev);
	rf_2a4m1_fce4_instrument(dev);
	rf_2a4m1_fce5_instrument(dev);
	/*
	 * U-Boot stops the trace on mac_start_rx, which is the first
	 * ENABLE_RX after the channel program. Publish that trace here,
	 * before any cfg80211 scan hop. A later scan finds rx_running set
	 * and does not append.
	 */
	return rf_2a4m1_usb_rx_ensure(dev);
}

/* One A1 command after bind. Deadline is 1000 ms of usb_bulk_msg time.
 * The file is absent until debugfs is mounted, and probe never calls this. */
#define RF_2A4M1_A1CMD_DEADLINE_MS 1000

static void rf_2a4m1_a1cmd_log(struct rf_2a4m1_dev *dev, unsigned int id, int rc)
{
	char buf[160];
	u32 i;
	int n = 0;

	for (i = 0; i < rf2a4m1_resp_nwords && n < (int)sizeof(buf) - 12; i++)
		n += scnprintf(buf + n, sizeof(buf) - n, " %08x",
			       rf2a4m1_resp_words[i]);
	buf[n] = '\0';
	if (rc == -ETIMEDOUT) {
		dev_err(dev->dev,
			"a1cmd: id=%u rc=%d -ETIMEDOUT nwords=%u words:%s COM_REG0=%08x COM_REG1=%08x COM_REG2=%08x COM_REG3=%08x\n",
			id, rc, rf2a4m1_resp_nwords, n ? buf : " (none)",
			rf_2a4m1_reg_read(dev, MT_MCU_COM_REG0),
			rf_2a4m1_reg_read(dev, MT_MCU_COM_REG1),
			rf_2a4m1_reg_read(dev, MT_MCU_COM_REG2),
			rf_2a4m1_reg_read(dev, MT_MCU_COM_REG3));
		return;
	}
	dev_err(dev->dev, "a1cmd: id=%u rc=%d nwords=%u words:%s\n",
		id, rc, rf2a4m1_resp_nwords, n ? buf : " (none)");
}

static ssize_t rf_2a4m1_a1cmd_write(struct file *filp, const char __user *ubuf,
				    size_t count, loff_t *ppos);

int rf_2a4m1_usb_send_wow_config(struct rf_2a4m1_dev *dev, const u8 *buf, u32 len)
{
	int rc;

	if (!dev || !dev->hw_inited || !buf || (len != 48u && len != 96u))
		return -EINVAL;
	mutex_lock(&dev->mcu_lock);
	dev->mcu_oneshot_ms = 500;
	rc = __rf_2a4m1_mcu_cmd(dev, 17u /* FW_CMD_WOW_CONFIG */, buf, len, true);
	dev->mcu_oneshot_ms = 0;
	mutex_unlock(&dev->mcu_lock);
	return rc;
}

static ssize_t rf_2a4m1_a1cmd_write(struct file *filp, const char __user *ubuf,
				    size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev = filp->private_data;
	char kbuf[32];
	unsigned int id;
	u32 addr = MT_MCU_MEMMAP_WLAN | 0x1000u;
	int rc, ntok;
	u8 pl[8] = { 0 };
	size_t n;

	if (!dev)
		return -ENODEV;
	(void)ppos;
	if (count == 0 || count >= sizeof(kbuf))
		return -EINVAL;
	n = count;
	if (copy_from_user(kbuf, ubuf, n))
		return -EFAULT;
	kbuf[n] = '\0';
	ntok = sscanf(kbuf, "%u %x", &id, &addr);
	if (ntok < 1 || id > 31)
		return -EINVAL;

	/* id 10 is RANDOM_READ of MAC_CSR0. The argument is an MCU bus
	 * address: MT_MCU_MEMMAP_WLAN | 0x1000. A second token is OR'd with
	 * the same base, so a MAC offset and a full bus address both land. */
	if (id == 10)
		put_unaligned_le32(MT_MCU_MEMMAP_WLAN | addr, pl);

	mutex_lock(&dev->lock);
	if (id == 10)
		dev_err(dev->dev, "a1raw: id=10 vendor MAC_CSR0=%08x\n",
			rf_2a4m1_reg_read(dev, MT_MAC_CSR0));
	rf2a4m1_resp_nwords = 0;
	rf2a4m1_resp_nraw = 0;
	rf2a4m1_resp_got = 0;
	rf2a4m1_resp_rxfce = 0;
	/* The log reads the captured reply, so it runs before the next command can. */
	mutex_lock(&dev->mcu_lock);
	dev->mcu_oneshot_ms = RF_2A4M1_A1CMD_DEADLINE_MS;
	rc = __rf_2a4m1_mcu_cmd(dev, (u8)id, pl, 8, true);
	dev->mcu_oneshot_ms = 0;
	rf_2a4m1_a1cmd_log(dev, id, rc);
	mutex_unlock(&dev->mcu_lock);
	mutex_unlock(&dev->lock);
	return rc ? rc : (ssize_t)count;
}

/* debugfs stores the device pointer in inode->i_private. The regular proxy
 * calls fops->open and does not copy that pointer; simple_open does.
 * A NULL private_data still returns -ENODEV and sends no command. */
static const struct file_operations rf_2a4m1_a1cmd_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.write = rf_2a4m1_a1cmd_write,
};

/* One bounded dump of the MCU mailbox. Does not send a command.
 * Each register read is the vendor EP0 retry loop (10 x 300 ms). */
static ssize_t rf_2a4m1_comreg_write(struct file *filp, const char __user *ubuf,
				     size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev = filp->private_data;

	(void)ubuf;
	(void)ppos;
	if (!dev)
		return -ENODEV;
	if (count == 0 || count >= 16)
		return -EINVAL;
	mutex_lock(&dev->lock);
	dev_err(dev->dev,
		"comreg: COM_REG0=%08x COM_REG1=%08x COM_REG2=%08x COM_REG3=%08x\n",
		rf_2a4m1_reg_read(dev, MT_MCU_COM_REG0),
		rf_2a4m1_reg_read(dev, MT_MCU_COM_REG1),
		rf_2a4m1_reg_read(dev, MT_MCU_COM_REG2),
		rf_2a4m1_reg_read(dev, MT_MCU_COM_REG3));
	mutex_unlock(&dev->lock);
	return count;
}

static const struct file_operations rf_2a4m1_comreg_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.write = rf_2a4m1_comreg_write,
};

/* Process-context read of one MAC register. TX_STA_CNT0 is clear-on-read. */
static ssize_t rf_2a4m1_regword_read(struct file *filp, char __user *ubuf,
				     size_t count, loff_t *ppos, u16 offset,
				     bool stash_mac)
{
	struct rf_2a4m1_dev *dev = filp->private_data;
	char buf[16];
	u32 val;
	int n;

	if (!dev || !dev->hw_inited)
		return -ENODEV;
	val = rf_2a4m1_reg_read(dev, offset);
	if (stash_mac)
		rf_2a4m1_txdesc_mac = val;
	n = scnprintf(buf, sizeof(buf), "0x%08x\n", val);
	return simple_read_from_buffer(ubuf, count, ppos, buf, n);
}

static ssize_t rf_2a4m1_macsys_read(struct file *filp, char __user *ubuf,
				    size_t count, loff_t *ppos)
{
	return rf_2a4m1_regword_read(filp, ubuf, count, ppos,
				     MT_MAC_SYS_CTRL, true);
}

static ssize_t rf_2a4m1_txsta_read(struct file *filp, char __user *ubuf,
				   size_t count, loff_t *ppos)
{
	return rf_2a4m1_regword_read(filp, ubuf, count, ppos,
				     MT_TX_STA_CNT0, false);
}

/* Process-context dump. TX_STA_CNT0 is clear-on-read, so one cat consumes it.
 * 0x042c/0x0430 are the addresses a caller named for the beacon offsets; the
 * programmed words are MT_BCN_OFFSET(0/1) at 0x041c/0x0420. */
static int rf_2a4m1_ap_beacon_text(struct rf_2a4m1_dev *dev, char *out,
				   size_t outlen)
{
	static const struct {
		const char *name;
		u16 off;
	} regs[] = {
		{ "BCN_OFFSET0", 0x041c },
		{ "BCN_OFFSET1", 0x0420 },
		{ "REG_042C", 0x042c },
		{ "REG_0430", 0x0430 },
		{ "MAC_ADDR_DW0", MT_MAC_ADDR_DW0 },
		{ "MAC_ADDR_DW1", MT_MAC_ADDR_DW1 },
		{ "MAC_BSSID_DW0", MT_MAC_BSSID_DW0 },
		{ "MAC_BSSID_DW1", MT_MAC_BSSID_DW1 },
		{ "INT_TIMER_EN", MT_INT_TIMER_EN },
		{ "TBTT_SYNC_CFG", MT_TBTT_SYNC_CFG },
		{ "BCN_BYPASS_MASK", MT_BCN_BYPASS_MASK },
		{ "BCN_TIME_CFG", MT_BEACON_TIME_CFG },
		{ "TX_STA_CNT0", MT_TX_STA_CNT0 },
	};
	size_t n = 0;
	int i;

	for (i = 0; i < 16; i++) {
		n += scnprintf(out + n, outlen - n, "SRAM%u=0x%08x\n", i,
			       rf_2a4m1_reg_read(dev, MT_BEACON_BASE + i * 4));
		if (n >= outlen)
			return (int)n;
	}
	for (i = 0; i < ARRAY_SIZE(regs); i++) {
		n += scnprintf(out + n, outlen - n, "%s=0x%08x\n",
			       regs[i].name, rf_2a4m1_reg_read(dev, regs[i].off));
		if (n >= outlen)
			return (int)n;
	}
	return (int)n;
}

static ssize_t rf_2a4m1_beacon_read(struct file *filp, char __user *ubuf,
				    size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev = filp->private_data;
	char *buf;
	int n;
	ssize_t ret;

	if (!dev || !dev->hw_inited)
		return -ENODEV;
	buf = kmalloc(1280, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	n = rf_2a4m1_ap_beacon_text(dev, buf, 1280);
	ret = simple_read_from_buffer(ubuf, count, ppos, buf, n);
	kfree(buf);
	return ret;
}

static const struct file_operations rf_2a4m1_macsys_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.read = rf_2a4m1_macsys_read,
	.llseek = default_llseek,
};

static const struct file_operations rf_2a4m1_txsta_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.read = rf_2a4m1_txsta_read,
	.llseek = default_llseek,
};

static const struct file_operations rf_2a4m1_beacon_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.read = rf_2a4m1_beacon_read,
	.llseek = default_llseek,
};

/* One shot of the AP receive registers. RX_STA_CNT is clear-on-read, so this
 * read is the measurement window since the previous read. */
static ssize_t rf_2a4m1_rxregs_read(struct file *filp, char __user *ubuf,
				    size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev = filp->private_data;
	struct wireless_dev *wdev;
	char buf[320];
	u16 stype = 0;
	int n;

	if (!dev || !dev->hw_inited)
		return -ENODEV;
	wdev = dev->ndev ? dev->ndev->ieee80211_ptr : NULL;
	if (wdev && wdev->wiphy && wdev->wiphy->mgmt_stypes)
		stype = wdev->wiphy->mgmt_stypes[NL80211_IFTYPE_AP].rx;
	n = scnprintf(buf, sizeof(buf),
		      "RX_FILTR_CFG=0x%08x\n"
		      "RX_STA_CNT0=0x%08x\n"
		      "RX_STA_CNT1=0x%08x\n"
		      "RX_STA_CNT2=0x%08x\n"
		      "MAC_ADDR_DW0=0x%08x\n"
		      "MAC_ADDR_DW1=0x%08x\n"
		      "MAC_BSSID_DW0=0x%08x\n"
		      "MAC_BSSID_DW1=0x%08x\n"
		      "MGMT_STYPES_AP_RX=0x%04x\n"
		      "RX_STA_CNT_CLEAR_ON_READ=1\n",
		      rf_2a4m1_reg_read(dev, MT_RX_FILTR_CFG),
		      rf_2a4m1_reg_read(dev, MT_RX_STA_CNT0),
		      rf_2a4m1_reg_read(dev, MT_RX_STA_CNT1),
		      rf_2a4m1_reg_read(dev, MT_RX_STA_CNT2),
		      rf_2a4m1_reg_read(dev, MT_MAC_ADDR_DW0),
		      rf_2a4m1_reg_read(dev, MT_MAC_ADDR_DW1),
		      rf_2a4m1_reg_read(dev, MT_MAC_BSSID_DW0),
		      rf_2a4m1_reg_read(dev, MT_MAC_BSSID_DW1),
		      stype);
	return simple_read_from_buffer(ubuf, count, ppos, buf, n);
}

static const struct file_operations rf_2a4m1_rxregs_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.read = rf_2a4m1_rxregs_read,
	.llseek = default_llseek,
};

/* TX power config and the EEPROM bytes it is programmed from.
 * Channel 6 is EEPROM index 5 (the channel program uses channel - 1).
 * These registers are not clear-on-read. */
static int rf_2a4m1_txpwr_text(struct rf_2a4m1_dev *dev, char *out,
			       size_t outlen)
{
	static const struct {
		const char *name;
		u16 off;
	} regs[] = {
		{ "TX_PWR_CFG_0", MT_TX_PWR_CFG_0 },
		{ "TX_PWR_CFG_1", MT_TX_PWR_CFG_1 },
		{ "TX_PWR_CFG_2", MT_TX_PWR_CFG_2 },
		{ "TX_PWR_CFG_3", MT_TX_PWR_CFG_3 },
		{ "TX_PWR_CFG_4", MT_TX_PWR_CFG_4 },
		{ "TX_PWR_CFG_7", MT_TX_PWR_CFG_7 },
		{ "TX_PWR_CFG_9", MT_TX_PWR_CFG_9 },
	};
	size_t n = 0;
	int i;

	for (i = 0; i < ARRAY_SIZE(regs); i++) {
		n += scnprintf(out + n, outlen - n, "%s=0x%08x\n",
			       regs[i].name,
			       rf_2a4m1_reg_read(dev, regs[i].off));
		if (n >= outlen)
			return (int)n;
	}
	n += scnprintf(out + n, outlen - n, "EE_VALID=%d\n",
		       dev->ee.valid ? 1 : 0);
	if (!dev->ee.valid || n >= outlen)
		return (int)n;
	n += scnprintf(out + n, outlen - n,
		       "EE_CH6_OFF=0x%02x\nEE_CH6_RAW=0x%02x\nEE_CH6_PWR=%u\n",
		       MT_EE_TX_POWER_OFFSET + 5,
		       dev->ee.txpwr_ch_raw[5], dev->ee.chan_pwr[5]);
	for (i = 0; i < 5 && n < outlen; i++) {
		u32 w = get_unaligned_le32(dev->ee.txpwr_byrate + i * 4);

		n += scnprintf(out + n, outlen - n, "EE_BYRATE_%d=0x%08x\n",
			       i, w);
	}
	return (int)n;
}

static ssize_t rf_2a4m1_txpwr_read(struct file *filp, char __user *ubuf,
				   size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev = filp->private_data;
	char *buf;
	int n;
	ssize_t ret;

	if (!dev || !dev->hw_inited)
		return -ENODEV;
	buf = kmalloc(1024, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	n = rf_2a4m1_txpwr_text(dev, buf, 1024);
	ret = simple_read_from_buffer(ubuf, count, ppos, buf, n);
	kfree(buf);
	return ret;
}

static const struct file_operations rf_2a4m1_txpwr_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.read = rf_2a4m1_txpwr_read,
	.llseek = default_llseek,
};

static ssize_t rf_2a4m1_rfcal_read(struct file *filp, char __user *ubuf,
				   size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev = filp->private_data;
	char *buf;
	size_t n = 0;
	int ch, resolved_qdbm, reg_qdbm, sar_qdbm, user_qdbm, thermal_qdbm;
	u8 bw_mhz;
	s32 cap_code, tssi_temp, tssi_ref, tssi_comp;
	u32 fc_updates, tssi_ticks;
	u16 fc_cnt;
	ssize_t ret;

	if (!dev || !dev->hw_inited)
		return -ENODEV;
	buf = kmalloc(1024, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	spin_lock_bh(&dev->link_lock);
	cap_code = dev->freq_cal.cap_code;
	fc_updates = dev->freq_cal.updates_applied;
	fc_cnt = dev->freq_cal.foff_count;
	spin_unlock_bh(&dev->link_lock);

	tssi_temp = dev->tssi_loop.temp_last;
	tssi_ref = dev->tssi_loop.temp_ref;
	tssi_comp = dev->tssi_loop.comp_qdbm;
	tssi_ticks = dev->tssi_loop.ticks;

	mutex_lock(&dev->txpwr_lock);
	ch = dev->cur_channel > 0 ? dev->cur_channel : 1;
	bw_mhz = dev->cur_bw ? dev->cur_bw : 20;
	reg_qdbm = (ch >= 1 && ch <= RF_2A4M1_TXPWR_2G_CH_MAX) ?
		   dev->txpwr.reg_2g_qdbm[ch - 1] : 0;
	sar_qdbm = dev->txpwr.sar_2g_set ? dev->txpwr.sar_2g_qdbm : -1;
	user_qdbm = dev->txpwr.user_mode ? dev->txpwr.user_qdbm : -1;
	thermal_qdbm = dev->txpwr.thermal_backoff_qdbm;
	resolved_qdbm = rf_2a4m1_txpwr_resolve_qdbm(&dev->txpwr, (u8)ch, 0);
	mutex_unlock(&dev->txpwr_lock);

	n += scnprintf(buf + n, 1024 - n,
		       "channel=%d bw_mhz=%u\n"
		       "freq_cal cap_code=0x%02x updates=%u window_cnt=%u\n"
		       "tssi_loop temp_last=%d temp_ref=%d comp_qdbm=%d ticks=%u\n"
		       "txpwr_qdbm reg=%d sar=%d user=%d thermal_backoff=%d resolved=%d alc_05dbm=%d\n",
		       ch, bw_mhz,
		       (unsigned int)(cap_code & 0xff), fc_updates, fc_cnt,
		       tssi_temp, tssi_ref, tssi_comp, tssi_ticks,
		       reg_qdbm, sar_qdbm, user_qdbm, thermal_qdbm,
		       resolved_qdbm, resolved_qdbm / 2);
	ret = simple_read_from_buffer(ubuf, count, ppos, buf, n);
	kfree(buf);
	return ret;
}

static const struct file_operations rf_2a4m1_rfcal_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.read = rf_2a4m1_rfcal_read,
	.llseek = default_llseek,
};

static ssize_t rf_2a4m1_state_read(struct file *filp, char __user *ubuf,
				   size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev = filp->private_data;
	char *buf;
	size_t n = 0;
	bool pno_act, wow_arm, wow_rekey;
	u8 pno_res, ibss_st;
	u32 pno_scans, wow_trig, wow_wake, wow_cfg_len, ibss_merges;
	u8 mesh_peers = 0, mesh_estab = 0, mesh_paths = 0, tdls_en = 0;
	bool mesh_act;
	int mi;
	int32_t cqm_rssi, cqm_thold;
	u32 cqm_hyst;
	u8 cqm_st;
	ssize_t ret;

	if (!dev || !dev->hw_inited)
		return -ENODEV;
	buf = kmalloc(1024, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	spin_lock_bh(&dev->link_lock);
	cqm_rssi = dev->cqm.rssi_valid ? (dev->cqm.rssi_ewma_q3 >> 3) : 0;
	cqm_thold = dev->cqm.rssi_thold_dbm;
	cqm_hyst = dev->cqm.rssi_hyst_dbm;
	cqm_st = dev->cqm.rssi_state;
	spin_unlock_bh(&dev->link_lock);

	spin_lock_bh(&dev->pno_lock);
	pno_act = dev->pno.active;
	pno_res = dev->pno.n_results;
	pno_scans = dev->pno.scans_run;
	spin_unlock_bh(&dev->pno_lock);

	spin_lock_bh(&dev->wow_lock);
	wow_arm = dev->wow.armed;
	wow_trig = dev->wow.triggers;
	wow_wake = dev->wow.wakeups_fired;
	wow_rekey = dev->wow_rekey_valid;
	wow_cfg_len = dev->wow_cfg_len;
	spin_unlock_bh(&dev->wow_lock);

	mutex_lock(&dev->ibss_lock);
	ibss_st = dev->ibss.state;
	ibss_merges = dev->ibss.merge_count;
	mutex_unlock(&dev->ibss_lock);

	mutex_lock(&dev->mesh_lock);
	mesh_act = dev->mesh_joined;
	for (mi = 0; mi < RF_2A4M1_MESH_MAX_PEERS; mi++) {
		if (!dev->mesh_peer_used[mi])
			continue;
		mesh_peers++;
		if (dev->mesh_peers[mi].state == RF_2A4M1_MESH_MPM_ESTAB)
			mesh_estab++;
	}
	mutex_unlock(&dev->mesh_lock);

	spin_lock_bh(&dev->mesh_path_lock);
	for (mi = 0; mi < RF_2A4M1_MESH_MAX_PATHS; mi++) {
		if (dev->mesh_hwmp.table.paths[mi].valid)
			mesh_paths++;
	}
	spin_unlock_bh(&dev->mesh_path_lock);

	spin_lock_bh(&dev->tdls_lock);
	for (mi = 0; mi < RF_2A4M1_TDLS_MAX_PEERS; mi++) {
		if (dev->tdls_peers[mi].used && dev->tdls_peers[mi].enabled)
			tdls_en++;
	}
	spin_unlock_bh(&dev->tdls_lock);

	n += scnprintf(buf + n, 1024 - n,
		       "cqm rssi=%d thold=%d hyst=%u state=%u\n"
		       "pno active=%u results=%u scans=%u\n"
		       "wow armed=%u triggers=0x%x wakeups=%u rekey=%u cfg=%u\n"
		       "ibss state=%u merges=%u\n"
		       "mesh joined=%u peers=%u estab=%u paths=%u\n"
		       "ft en=%u r0=%u reassocs=%u tdls=%u\n"
		       "link bw_mhz=%u ext_below=%u use_4addr=%u qos=%u stealth=%u\n"
		       "rate_mask ht_mcs=0x%02x legacy=0x%03x ant_tx=0x%x ant_rx=0x%x\n"
		       "ps enabled=%u timeout=%d in_ps=%u rts=%u amsdu=%d/%d mvif=0x%x/%u\n",
		       cqm_rssi, cqm_thold, cqm_hyst, cqm_st,
		       pno_act, pno_res, pno_scans,
		       wow_arm, wow_trig, wow_wake, wow_rekey, wow_cfg_len,
		       ibss_st, ibss_merges,
		       mesh_act, mesh_peers, mesh_estab, mesh_paths,
		       dev->sme_ft.enabled, dev->sme_ft.r0_valid,
		       dev->sme_ft.reassocs, tdls_en,
		       dev->cur_bw ? dev->cur_bw : 20,
		       dev->cur_ext_below, dev->wdev.use_4addr,
		       dev->sme.qos_enabled, dev->auto_rsp_saved,
		       dev->tx_mcs_mask, dev->tx_legacy_mask,
		       dev->tx_ant_mask, dev->rx_ant_mask,
		       READ_ONCE(dev->ps_enabled), READ_ONCE(dev->ps_timeout),
		       READ_ONCE(dev->sta_in_ps), dev->rts_threshold,
		       atomic_read(&dev->tx_amsdu_mpdus),
		       atomic_read(&dev->tx_amsdu_subframes),
		       rf_2a4m1_multivif_active_mask(&dev->mvif),
		       READ_ONCE(dev->aux_mon_up) ? 1u : 0u);
	ret = simple_read_from_buffer(ubuf, count, ppos, buf, n);
	kfree(buf);
	return ret;
}

static const struct file_operations rf_2a4m1_state_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.read = rf_2a4m1_state_read,
	.llseek = default_llseek,
};

static ssize_t rf_2a4m1_airtime_read(struct file *filp, char __user *ubuf,
				     size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev = filp->private_data;
	char *buf;
	size_t n = 0;
	int i;
	ssize_t ret;

	if (!dev || !dev->hw_inited)
		return -ENODEV;
	buf = kmalloc(2048, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	spin_lock_bh(&dev->ap_airtime_lock);
	n += scnprintf(buf + n, 2048 - n,
		       "quantum_us=%u total_tx_us=%u total_rx_us=%u\n",
		       dev->ap_airtime.quantum_us,
		       dev->ap_airtime.total_tx_us,
		       dev->ap_airtime.total_rx_us);
	for (i = 0; i < RF_2A4M1_AP_STA_MAX && n < 2048; i++) {
		const struct rf_2a4m1_airtime_sta *s;

		if (!dev->ap_sta_used[i] || i >= RF_2A4M1_AIRTIME_MAX_STAS)
			continue;
		s = &dev->ap_airtime.stas[i];
		if (!s->in_use)
			continue;
		n += scnprintf(buf + n, 2048 - n,
			       "sta[%d] %pM weight=%u tx_us=%u/%u/%u/%u rx_us=%u/%u/%u/%u def=%d/%d/%d/%d\n",
			       i, dev->ap_sta_addr[i], s->weight,
			       s->tx_airtime_us[0], s->tx_airtime_us[1],
			       s->tx_airtime_us[2], s->tx_airtime_us[3],
			       s->rx_airtime_us[0], s->rx_airtime_us[1],
			       s->rx_airtime_us[2], s->rx_airtime_us[3],
			       s->deficit_us[0], s->deficit_us[1],
			       s->deficit_us[2], s->deficit_us[3]);
	}
	spin_unlock_bh(&dev->ap_airtime_lock);

	ret = simple_read_from_buffer(ubuf, count, ppos, buf, n);
	kfree(buf);
	return ret;
}

static const struct file_operations rf_2a4m1_airtime_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.read = rf_2a4m1_airtime_read,
	.llseek = default_llseek,
};

static ssize_t rf_2a4m1_survey_read(struct file *filp, char __user *ubuf,
				    size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev = filp->private_data;
	char *buf;
	size_t n = 0;
	u32 i;
	ssize_t ret;

	if (!dev || !dev->hw_inited)
		return -ENODEV;
	buf = kmalloc(2048, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	spin_lock_bh(&dev->survey_lock);
	n += scnprintf(buf + n, 2048 - n,
		       "freq_mhz rx_frames rx_beacons rssi_ewma active_ms busy_ms rx_ms busy_pct\n");
	for (i = 0; i < dev->survey.count && n < 2048; i++) {
		const struct rf_2a4m1_channel_survey *s =
			rf_2a4m1_survey_at(&dev->survey, i);

		if (!s)
			continue;
		n += scnprintf(buf + n, 2048 - n,
			       "%u %u %u %d %llu %llu %llu %u\n",
			       s->freq_mhz, s->rx_frames, s->rx_beacons,
			       s->rssi_ewma,
			       (unsigned long long)s->time_active_ms,
			       (unsigned long long)s->time_busy_ms,
			       (unsigned long long)s->time_rx_ms,
			       rf_2a4m1_survey_busy_pct(s));
	}
	spin_unlock_bh(&dev->survey_lock);

	ret = simple_read_from_buffer(ubuf, count, ppos, buf, n);
	kfree(buf);
	return ret;
}

static const struct file_operations rf_2a4m1_survey_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.read = rf_2a4m1_survey_read,
	.llseek = default_llseek,
};

int rf_2a4m1_debugfs_add(struct rf_2a4m1_dev *dev)
{
	struct dentry *file;

	dev->dbg_dir = debugfs_create_dir("rf-2a4m1", NULL);
	if (IS_ERR(dev->dbg_dir)) {
		dev_err(dev->dev, "a1cmd: debugfs create failed (%ld)\n",
			PTR_ERR(dev->dbg_dir));
		dev->dbg_dir = NULL;
		return 0;
	}
	file = debugfs_create_file("a1cmd", 0200, dev->dbg_dir, dev,
				   &rf_2a4m1_a1cmd_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "a1cmd: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	else
		dev_info(dev->dev,
			 "a1cmd: write one command id to /sys/kernel/debug/rf-2a4m1/a1cmd\n");
	file = debugfs_create_file("comreg", 0200, dev->dbg_dir, dev,
				   &rf_2a4m1_comreg_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "comreg: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	file = debugfs_create_file("macsys", 0444, dev->dbg_dir, dev,
				   &rf_2a4m1_macsys_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "macsys: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	file = debugfs_create_file("txsta", 0444, dev->dbg_dir, dev,
				   &rf_2a4m1_txsta_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "txsta: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	file = debugfs_create_file("beacon", 0444, dev->dbg_dir, dev,
				   &rf_2a4m1_beacon_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "beacon: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	file = debugfs_create_file("rxregs", 0444, dev->dbg_dir, dev,
				   &rf_2a4m1_rxregs_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "rxregs: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	file = debugfs_create_file("txpwr", 0444, dev->dbg_dir, dev,
				   &rf_2a4m1_txpwr_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "txpwr: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	file = debugfs_create_file("rfcal", 0444, dev->dbg_dir, dev,
				   &rf_2a4m1_rfcal_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "rfcal: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	file = debugfs_create_file("state", 0444, dev->dbg_dir, dev,
				   &rf_2a4m1_state_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "state: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	file = debugfs_create_file("airtime", 0444, dev->dbg_dir, dev,
				   &rf_2a4m1_airtime_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "airtime: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	file = debugfs_create_file("survey", 0444, dev->dbg_dir, dev,
				   &rf_2a4m1_survey_fops);
	if (IS_ERR(file))
		dev_err(dev->dev, "survey: debugfs file failed (%ld)\n",
			PTR_ERR(file));
	return 0;
}

void rf_2a4m1_debugfs_remove(struct rf_2a4m1_dev *dev)
{
	debugfs_remove_recursive(dev->dbg_dir);
	dev->dbg_dir = NULL;
}

#ifdef RF2A4M1_PROBE_R6
/*
 * ============================ R6 -- AXIS 3's RUNTIME HALF ============================
 *
 * The nine net-new A1 commands EXIST (established by census). R6 measures whether they
 * WORK. It does NOT measure whether they are USEFUL -- that is a further claim this probe
 * does not make, and the report must not drift into it.
 *
 * ⚠️ EVERY CLAIM IS STATED HERE, BEFORE THE RUN. "Returned success" is not a result: a
 * command that answers rc=0 with no checkable effect is exactly the green-gate-standing-in-
 * for-a-verification gap. So each row below names the OBSERVABLE that must hold.
 *
 *   cmd            claim (what must be observably true if it works)
 *   -------------  --------------------------------------------------------------------
 *   IDENTITY 0x40  replies >=2 words; w0 == MAGIC|ABI; w1 (caps) has IDENTITY|REPORT|
 *                  RESET|CAL_REPORT set, and its RULE/MOD/PROG bits AGREE with what this
 *                  image actually links. The caps word is the one field that must not lie.
 *   REPORT   0x41  replies with counters; the dispatched counter must be NON-ZERO and must
 *                  INCREASE across two REPORTs separated by other commands. A frozen
 *                  counter is a stub; a moving one proves the dispatcher is really counting.
 *   CAL_REPORT 0x47 replies with per-step verdict/iteration data (non-zero payload).
 *   RULE_LOAD 0x49 caps bit CLEAR in the floor image -> handler returns NO payload. The
 *                  correct behaviour is an HONEST EMPTY reply, not a false OK.
 *   MOD_* 0x4a-4d  same: caps bit clear -> zero payload. With the engine linked, LOAD
 *                  returns reject=0 + a mod_id, ACTIVATE reject=0, STATUS reports
 *                  active=1, UNLOAD then STATUS reports active=0 -- a real state machine.
 *   RESET    0x46  DESTRUCTIVE (deliberate watchdog stop). NOT sent here: it would tear
 *                  down the device mid-probe and every later row would read as a failure
 *                  caused by our own probe. It gets its own rung.
 *
 * The floor image links neither the rule nor the module engine (they are absent from SRCS
 * in build-reset-image.sh), so five of the nine can only be measured in an engine-enabled
 * build. In THIS image their correct result is the honest empty reply, and that is a real
 * verdict rather than a skip.
 */
static void __maybe_unused rf_2a4m1_r6_one(struct rf_2a4m1_dev *dev, u8 cmd, const char *name)
{
	u8 pl[8] = { 0 };
	int rc;
	u32 i;
	char buf[128];
	int n = 0;

	rc = rf_2a4m1_mcu_cmd(dev, cmd, pl, 8, true);
	for (i = 0; i < rf2a4m1_resp_nwords && n < (int)sizeof(buf) - 12; i++)
		n += scnprintf(buf + n, sizeof(buf) - n, " %08x",
			       rf2a4m1_resp_words[i]);
	buf[n] = '\0';
	dev_err(dev->dev, "  r6: %-11s cmd=0x%02x rc=%d nwords=%u words:%s\n",
		name, cmd, rc, rf2a4m1_resp_nwords, n ? buf : " (none)");
	n = 0;
	for (i = 0; i < rf2a4m1_resp_nraw && n < (int)sizeof(buf) - 12; i++)
		n += scnprintf(buf + n, sizeof(buf) - n, " %08x", rf2a4m1_resp_raw[i]);
	buf[n] = '\0';
	dev_err(dev->dev, "  r6: %-11s RAW got=%u rxfce=%08x frame:%s\n",
		name, rf2a4m1_resp_got, rf2a4m1_resp_rxfce, n ? buf : " (none)");
}

/* Uncalled. The body used to run from chip_init. A1 commands are the
 * debugfs file above; this stays so the measurement record is still in
 * the file, and so a later reader can see what not to put back in probe. */
static void __maybe_unused rf_2a4m1_probe_r6(struct rf_2a4m1_dev *dev)
{
	u32 disp_first = 0, disp_second = 0;

	dev_err(dev->dev, "  r6: ==== axis 3 runtime -- do the net-new commands WORK? ====\n");

	/*
	 * THE CONTROL, AND IT IS ON THE PATH UNDER TEST.
	 *
	 * The first R6 run showed all nine A1 commands answering with a BARE reply (LEN=8,
	 * clamped zero payload) instead of their documented payloads -- so the handlers are
	 * not running. Two very different causes fit that equally well:
	 *
	 *   the A1 handlers are broken          -> a VENDOR payload-bearing command still works
	 *   commands with id >= 0x40 do not ROUTE -> the vendor command works and every A1 one
	 *                                          does not, which names the id space
	 *
	 * RANDOM_READ (id 10) is the discriminator: a vendor id, well below 0x40, whose reply
	 * is defined to carry the read values as payload. Moving FROM the working configuration
	 * toward the failing one -- the step that cracked §9 IT-159.
	 *
	 * Payload is one (addr,val) pair: read MAC_CSR0 (0x1000), a register that is always
	 * readable and whose value we can sanity-check as non-zero.
	 */
	{
		u8 rr[8] = { 0 };

		rr[0] = 0x00; rr[1] = 0x10; rr[2] = 0x00; rr[3] = 0x00;  /* addr 0x1000 LE */
		rf_2a4m1_mcu_cmd(dev, 10, rr, 8, true);
		dev_err(dev->dev,
			"  r6: %-11s cmd=0x0a nwords=%u raw got=%u rxfce=%08x w0=%08x w1=%08x\n",
			"RANDOM_READ(control)", rf2a4m1_resp_nwords, rf2a4m1_resp_got,
			rf2a4m1_resp_rxfce,
			rf2a4m1_resp_nraw > 1 ? rf2a4m1_resp_raw[1] : 0,
			rf2a4m1_resp_nraw > 2 ? rf2a4m1_resp_raw[2] : 0);
	}

	/*
	 * §9 IT-178 -- HOW WIDE IS THE OPCODE, REALLY? Direct measurement, not inference.
	 *
	 * §9 IT-177 concluded "four bits" from the nine A1 ids -- but every id in 0x40..0x4d has
	 * bit24 CLEAR, so not one of them ever exercised bit 24. The observations fit "bits[26:25]
	 * cleared by the FCE's QSEL field" exactly as well, which is FIVE usable bits, and stock's
	 * own capture settles that it sends id 0x1f (31) WITH bit24 set, 113 times, in the same
	 * bits[26:20] layout our driver uses -- and stock dispatches it.
	 *
	 * So send an id that differs in bit 24 alone and read what the dispatcher decoded:
	 *
	 *   0x1d = 0011101 -> bit24 SET, bits[23:20] = 0xd
	 *     decoded 0x1d (29) -> bit24 SURVIVES; the opcode is bits[24:20], FIVE bits, ids 0..31
	 *     decoded 0x0d (13) -> bit24 is clobbered too, and "four bits" stands
	 *
	 * 0x1d is chosen because it is NOT in stock's routed set (16/20/21/24/25/30/31) and has no
	 * handler here, so it falls to the UNKNOWN path and echoes its own decode instead of
	 * executing something. Picking a routed id would have run a real command to ask a question.
	 */
	/*
	 * ⛔ THE BIT24-PROBE LEG WAS REMOVED HERE (§9 IT-179), and removing it is the point.
	 *
	 * It sent id 0x1d, chosen in §9 IT-178 precisely because nothing handled it, so it fell to
	 * the UNKNOWN echo path and reported its own decode. The renumbering just made 0x1d = 29 =
	 * MOD_STATUS -- so the leg silently became a SECOND MOD_STATUS call still labelled
	 * "BIT24-PROBE", reporting a bare reply as if that were a decode result.
	 *
	 * Its question is answered (bit 24 survives; the opcode is bits[24:20]) and the gate now
	 * asserts the invariant it established, so the leg has no question left. Leaving it would
	 * be the §9 IT-173 defect exactly: an instrument that outlived its premise and started
	 * misreporting under a name that still sounds authoritative.
	 */
	rf_2a4m1_r6_one(dev, R6_CMD_IDENTITY, "IDENTITY");
	rf_2a4m1_r6_one(dev, R6_CMD_REPORT, "REPORT");
	/* Snapshot the dispatched counter from that REPORT (w1 by the T1 layout). */
	if (rf2a4m1_resp_nwords >= 2)
		disp_first = rf2a4m1_resp_words[1];

	rf_2a4m1_r6_one(dev, R6_CMD_CAL_REPORT, "CAL_REPORT");
	rf_2a4m1_r6_one(dev, R6_CMD_RULE_LOAD, "RULE_LOAD");
	rf_2a4m1_r6_one(dev, R6_CMD_MOD_LOAD, "MOD_LOAD");
	rf_2a4m1_r6_one(dev, R6_CMD_MOD_ACTIVATE, "MOD_ACTIVATE");
	rf_2a4m1_r6_one(dev, R6_CMD_MOD_STATUS, "MOD_STATUS");
	rf_2a4m1_r6_one(dev, R6_CMD_MOD_UNLOAD, "MOD_UNLOAD");

	/*
	 * THE COUNTER MUST MOVE. Six commands were dispatched between the two REPORTs, so a
	 * dispatcher that is really counting cannot answer the same number twice. This is the
	 * check that separates "REPORT returns a plausible word" from "REPORT reports".
	 */
	rf_2a4m1_r6_one(dev, R6_CMD_REPORT, "REPORT(2nd)");
	if (rf2a4m1_resp_nwords >= 2)
		disp_second = rf2a4m1_resp_words[1];

	dev_err(dev->dev,
		"  r6: REPORT dispatched counter: first=0x%08x second=0x%08x %s\n",
		disp_first, disp_second,
		(disp_second != disp_first) ? "MOVED (dispatcher is counting)"
					    : "UNCHANGED");
	dev_err(dev->dev,
		"  r6: RESET (id 14) deliberately NOT sent -- destructive; it gets its own rung\n");
	/*
	 * ================ §9 IT-188: HOW LONG IS A DELAY UNIT? ================
	 *
	 * fw_cal_delay_us is bound (§9 IT-187) but its ARGUMENT'S UNIT is unverified: stock's
	 * loop counts LOOP UNITS, our caller thinks in MICROSECONDS, and our emitted loop uses
	 * 32-bit encodings where stock uses 16-bit compact ones -- so it need not even match
	 * stock's wall time. The argument is deliberately passed through unscaled until measured.
	 *
	 * MEASURED FROM THE HOST, WITH NO DEVICE TIMER. Time an unknown-id command carrying the
	 * calibration magic, once with N=0 and once with N=HI. Both pay the same USB round-trip
	 * and dispatch overhead, so the DIFFERENCE is the loop alone:
	 *
	 *     us_per_unit = (t_hi - t_lo) / HI
	 *
	 * ⚠️ ONE TIMING ON A USB-MEDIATED PATH IS ONE SAMPLE OF A DISTRIBUTION, so this takes
	 * many and reports the SPREAD. A mean with no spread beside it cannot say whether the
	 * number means anything -- and if the jitter is comparable to the delay, the honest
	 * output is "not resolvable", not a confident quotient. MIN is reported alongside MEAN
	 * because the minimum of a latency sample is the least contaminated estimate: noise only
	 * ever adds.
	 *
	 * Id 3 is used because 3..6 are RESERVED for STAGE2 and route to UNKNOWN today, so no
	 * real command is disturbed -- and the id space has no spare slot for a probe (§9 IT-179).
	 */
	{
		u8 pl[8];
		u32 hi = 20000;
		int k, iters = 16;
		u64 t_lo_sum = 0, t_hi_sum = 0, t_lo_min = ~0ULL, t_hi_min = ~0ULL;
		u64 t_lo_max = 0, t_hi_max = 0;

		pl[0] = 0xa5; pl[1] = 0xc1; pl[2] = 0xd0; pl[3] = 0x5e;

		for (k = 0; k < iters; k++) {
			u64 t0, t1;

			put_unaligned_le32(0, pl + 4);
			t0 = ktime_get_ns();
			rf_2a4m1_mcu_cmd(dev, 3, pl, 8, true);
			t1 = ktime_get_ns();
			t_lo_sum += (t1 - t0);
			if ((t1 - t0) < t_lo_min) t_lo_min = t1 - t0;
			if ((t1 - t0) > t_lo_max) t_lo_max = t1 - t0;

			put_unaligned_le32(hi, pl + 4);
			t0 = ktime_get_ns();
			rf_2a4m1_mcu_cmd(dev, 3, pl, 8, true);
			t1 = ktime_get_ns();
			t_hi_sum += (t1 - t0);
			if ((t1 - t0) < t_hi_min) t_hi_min = t1 - t0;
			if ((t1 - t0) > t_hi_max) t_hi_max = t1 - t0;
		}

		dev_err(dev->dev,
			"  r6: DELAYCAL n=%d N=0     mean=%llu ns  min=%llu  max=%llu\n",
			iters, div_u64(t_lo_sum, iters), t_lo_min, t_lo_max);
		dev_err(dev->dev,
			"  r6: DELAYCAL n=%d N=%u mean=%llu ns  min=%llu  max=%llu\n",
			iters, hi, div_u64(t_hi_sum, iters), t_hi_min, t_hi_max);
		if (t_hi_min > t_lo_min) {
			u64 d_min = t_hi_min - t_lo_min;
			u64 d_mean = div_u64(t_hi_sum, iters) - div_u64(t_lo_sum, iters);

			dev_err(dev->dev,
				"  r6: DELAYCAL delta(min)=%llu ns over %u units -> %llu ps/unit (min-based)\n",
				d_min, hi, div_u64(d_min * 1000ULL, hi));
			dev_err(dev->dev,
				"  r6: DELAYCAL delta(mean)=%llu ns -> %llu ps/unit; jitter(N=0 max-min)=%llu ns\n",
				d_mean, div_u64(d_mean * 1000ULL, hi), t_lo_max - t_lo_min);
		} else {
			dev_err(dev->dev,
				"  r6: DELAYCAL NOT RESOLVABLE -- the N=%u leg is not slower than N=0; the loop is below this path's noise floor\n",
				hi);
		}
	}

	/*
	 * ============ §9 IT-193: WHAT DOES THE WAKE COUNTER COUNT? ============
	 *
	 * R5 (§14.8.4 step 3) demands the SHORTEST VIABLE wake_delay, which cannot be chosen
	 * without the unit -- and choosing blind is exactly how "commanded silence" becomes an
	 * unwakeable device, the one failure that rung exists to avoid.
	 *
	 * Stock does not supply the unit. Its arm at 0x9e76 takes the HOST's wake_delay verbatim
	 * into the low bits of 0x400088 (`add` the preserved top byte, `bset` bit 31, store) with
	 * no conversion and no constant, and the 200/2000/5500 ms mode durations feed only the
	 * budget gate, never the wake count. So there are no (duration, programmed value) pairs to
	 * divide.
	 *
	 * 🟢 BUT 0x400088 IS READABLE, AND READING IT COSTS NOTHING. It sits at idx 0x22 of the
	 * firmware's 0xfc00 MCU window (0x400000 + idx*4), the window §9 IT-181 validated against
	 * a known value. So the counter's RATE can be measured from the host by reading it twice
	 * across a known wall-clock interval -- WITHOUT ever issuing POWER_SAVING_OP, without
	 * arming anything, and without the device ever halting. Zero risk, and it answers the
	 * question a timing rung would have risked a dongle to answer.
	 *
	 *   ticks move          -> rate = delta / elapsed gives the unit directly
	 *   ticks do not move   -> the counter is GATED (it likely runs only in standby), which is
	 *                          itself the answer: the unit cannot be had this way and R5 needs
	 *                          a different approach. An unchanged reading is informative, not
	 *                          a failed measurement.
	 */
	{
#define R5_WAKE_CNT_ADDR 0x00400088u
#define R5_WAKE_CNT_WIN  (0xfc00u | ((R5_WAKE_CNT_ADDR - 0x400000u) >> 2))
		u32 w0, w1, w2;
		u64 t0, t1;

		w0 = rf_2a4m1_reg_read(dev, R5_WAKE_CNT_WIN);
		t0 = ktime_get_ns();
		msleep(200);
		w1 = rf_2a4m1_reg_read(dev, R5_WAKE_CNT_WIN);
		t1 = ktime_get_ns();
		msleep(200);
		w2 = rf_2a4m1_reg_read(dev, R5_WAKE_CNT_WIN);

		dev_err(dev->dev,
			"  r6: WAKECNT 0x400088 via win 0x%04x: %08x -> %08x -> %08x over ~200ms steps (elapsed %llu ns)\n",
			R5_WAKE_CNT_WIN, w0, w1, w2, t1 - t0);
		if (w1 == w0 && w2 == w1) {
			dev_err(dev->dev,
				"  r6: WAKECNT STATIC -- the counter does not free-run; it is gated (probably to standby), so its unit cannot be read this way\n");
		} else {
			u32 d = w1 - w0;

			dev_err(dev->dev,
				"  r6: WAKECNT MOVING -- delta=%u over %llu ns -> ~%llu ns/tick; a wake_delay of N is ~N*that\n",
				d, t1 - t0, d ? div_u64(t1 - t0, d) : 0ULL);
		}
	}

	/*
	 * ==================== §9 R5: POWER_SAVING_OP, ADVANCE ====================
	 *
	 * The rung this arc has been carrying since before the cal detour. §14.8's contract is
	 * already implemented in this file (H1-H4, above) -- this is the leg that drives it.
	 *
	 * ⚠️ TWO DIFFERENT PARAMETERS THAT BOTH LOOK LIKE "wake delay", and conflating them is
	 * how this rung would report a false failure:
	 *
	 *   wake_delay = 1   the DEVICE-side tick count, written into 0x400088's low bits.
	 *                    §9 IT-193: zero is the value never to send (it SKIPS the arm and
	 *                    halts with no wake grant); every non-zero value arms, and smaller
	 *                    is shorter. 1 is the shortest viable, and it is safe PRECISELY
	 *                    because the unit is unknown -- an unknown unit makes LARGE values
	 *                    dangerous, not small ones.
	 *   window deadline  HOST-side headroom, in real milliseconds. One tick could be
	 *                    microseconds or seconds and we do not yet know which, so this is
	 *                    sized far too long ON PURPOSE. A deadline sized for the wrong guess
	 *                    turns a SUCCESSFUL wake into a reported failure, and that is the
	 *                    one error this rung cannot afford to make.
	 *
	 * The silence duration is recorded REGARDLESS of verdict: if the device comes back at
	 * all, the elapsed time less the fixed halt overhead is the tick calibration, and that
	 * number is worth having whether or not R5 passes.
	 */
	if (rf2a4m1_r5_mode) {
		u8 pl[8];
		u32 wake_ticks = (u32)rf2a4m1_r5_wake;
		int rc, i;
		u64 t0, t_back = 0;
		bool answered = false;

		put_unaligned_le32((u32)rf2a4m1_r5_mode, pl);
		put_unaligned_le32(wake_ticks, pl + 4);

		dev_err(dev->dev,
			"  r5: ==== POWER_SAVING_OP mode=%d wake_ticks=%u deadline=%dms ====\n",
			rf2a4m1_r5_mode, wake_ticks, rf2a4m1_r5_deadline_ms);

		/*
		 * H1: the window is opened by the code that sends the command, BEFORE the halt
		 * can happen. The firmware records the request and halts in fw_ps_service()
		 * only after this very response's DMA has settled, so the ACK lands first --
		 * but the window must already be open when it does.
		 */
		rf_2a4m1_ps_window_open(dev, (u32)rf2a4m1_r5_deadline_ms);
		t0 = ktime_get_ns();

		rc = rf_2a4m1_mcu_cmd(dev, 23 /* FW_CMD_POWER_SAVING_OP */, pl, 8, true);
		dev_err(dev->dev, "  r5: command rc=%d nwords=%u w0=%08x w1=%08x\n",
			rc, rf2a4m1_resp_nwords,
			rf2a4m1_resp_nwords > 0 ? rf2a4m1_resp_words[0] : 0,
			rf2a4m1_resp_nwords > 1 ? rf2a4m1_resp_words[1] : 0);

		/*
		 * Poll for the device answering again. rf_2a4m1_reg_read goes through
		 * rf_2a4m1_vendor_request, which enforces H2/H3/H4 itself: -EBUSY inside the
		 * window, one transition to wake-failed past the deadline, and -ENODEV forever
		 * after. So this loop cannot manufacture the retry storm the contract forbids.
		 */
		for (i = 0; i < rf2a4m1_r5_deadline_ms / 50 + 40; i++) {
			u32 v;

			msleep(50);
			if (rf_2a4m1_ps_wake_failed(dev))
				break;
			v = rf_2a4m1_reg_read(dev, 0x1000);
			if (v != 0 && v != 0xffffffffu) {
				t_back = ktime_get_ns();
				answered = true;
				rf_2a4m1_ps_window_close(dev);
				break;
			}
		}

		if (answered) {
			u64 silence_ns = t_back - t0;

			dev_err(dev->dev,
				"  r5: DEVICE CAME BACK after %llu ns (%llu ms) -- COMMANDED SILENCE WORKS\n",
				silence_ns, div_u64(silence_ns, 1000000ULL));
			dev_err(dev->dev,
				"  r5: TICK CALIBRATION: %u tick(s) of silence, less the fixed halt overhead -> upper bound %llu ns/tick\n",
				wake_ticks, wake_ticks ? div_u64(silence_ns, wake_ticks) : 0ULL);
			dev_err(dev->dev, "  r5: VERDICT PASS\n");
		} else if (rf_2a4m1_ps_wake_failed(dev)) {
			dev_err(dev->dev,
				"  r5: WAKE FAILED past the %dms deadline. This is the contract's OWN predicted branch (§14.8 H3 row 3), not a surprise and not a wedge: the silence was COMMANDED. Recovery is an out-of-band port power cycle. NOT RETRYING (H4).\n",
				rf2a4m1_r5_deadline_ms);
			dev_err(dev->dev, "  r5: VERDICT WAKE-FAILURE (not a wedge)\n");
		} else {
			dev_err(dev->dev,
				"  r5: inconclusive -- neither answered nor past deadline; poll budget exhausted first\n");
			dev_err(dev->dev, "  r5: VERDICT INCONCLUSIVE\n");
		}
		dev_err(dev->dev, "  r5: ==== end ====\n");
	}

	dev_err(dev->dev, "  r6: ==== end ====\n");
}
#endif /* RF2A4M1_PROBE_R6 */

/*
 * R4-ARMED (§9 IT-180). Optionally arm the LED deadline, then soak EP0 and count losses.
 *
 * The EP0 probe is a control-plane register read -- the same path the driver uses for every
 * register access, and the one that goes quiet when the MCU's servicer stalls. MT_MAC_CSR0
 * (0x1000) is the target: always readable, and its value is a fixed ASIC id, so a WRONG value is
 * as detectable as no value. Counting only timeouts would miss a servicer answering garbage.
 */
/*
 * MCU-space addresses read through the firmware's 0xfc00 window (wIndex 0xfc00 | idx ->
 * 0x400000 + idx*4). Defined at function scope so both the arm block and the soak block use the
 * same expression -- §9 IT-180 had the LED macro buried inside the soak block, which is how the
 * arm block came to have no detector at all.
 */
#define R4_LED_CTRL_ADDR  0x00400270u
#define R4_LED_CTRL_WIN   (0xfc00u | ((R4_LED_CTRL_ADDR - 0x400000u) >> 2))
#define R4_INTC_ADDR      0x00400204u
#define R4_INTC_WIN       (0xfc00u | ((R4_INTC_ADDR - 0x400000u) >> 2))

static void rf_2a4m1_probe_r4(struct rf_2a4m1_dev *dev)
{
	u32 baseline, v;
	int i, iters, bad = 0, mismatch = 0;

	if (rf2a4m1_r4_soak_s <= 0)
		return;

	baseline = rf_2a4m1_reg_read(dev, 0x1000);
	dev_err(dev->dev, "  r4: soak start arm=%d dur=%ds baseline(MAC_CSR0)=0x%08x\n",
		rf2a4m1_r4_arm, rf2a4m1_r4_soak_s, baseline);

	/*
	 * ================ §9 IT-181: VALIDATE THE INSTRUMENT BEFORE TRUSTING IT ================
	 *
	 * §9 IT-180's fire detector reported FIRED=0 and was INVALID: modes 17/18 write
	 * led_ctrl_byte(ch, 0x82) UNCONDITIONALLY before arming, yet LED_CTRL read byte-identical
	 * in the armed and control legs. Two very different causes fit that equally well, and
	 * nothing in that round separated them:
	 *
	 *   (a) the 0xfc00 MCU-RAM window does not read what we think it reads
	 *   (b) the LED command never reached its handler at all
	 *
	 * ⚠️ (b) IS LIVE BECAUSE rc=0 DOES NOT MEAN ROUTED. An unknown id falls to the UNKNOWN arm
	 * and still gets a bare CMD_DONE, so rc=0 is returned by BOTH a handled LED command and an
	 * unrouted one. §9 IT-180 checked only rc. This build separates them.
	 *
	 * ANCHOR FOR (a): plat_fw_intc_init() writes *(0x400204) = 0x401 at boot -- a MEASURED
	 * reset value, not a self-consistency check. Reading it through the same window is a real
	 * positive control: 0x401 means the window reads MCU space correctly, anything else means
	 * every value this round took through that window is suspect.
	 *
	 * DISCRIMINATOR FOR (b): the reply's WORD COUNT. This image carries the §9 IT-177 UNKNOWN
	 * echo, which answers 6 words; a routed LED_MODE_OP answers bare (2 words after the length
	 * clamp). So nwords alone says whether the id routed.
	 */
	{
		u32 anchor = rf_2a4m1_reg_read(dev, R4_INTC_WIN);

		dev_err(dev->dev,
			"  r4: WINDOW ANCHOR 0x400204 via win 0x%04x -> 0x%08x (expect 0x00000401 from plat_fw_intc_init) -> %s\n",
			R4_INTC_WIN, anchor,
			(anchor == 0x401u) ? "WINDOW OK" : "WINDOW SUSPECT");
	}

	if (rf2a4m1_r4_arm) {
		/*
		 * Stock's own payload shape: 1 or 2 entries of {u32 ch, u32 mode}. Modes 17 and 18
		 * are the two that arm the deadline -- the whole point of the rung. Channels 0 and 1
		 * in one command, because stock's timer is ONE slot (arming B replaces A), so a
		 * two-entry command is the case where the replacement actually happens.
		 */
		u8 pl[16];

		u32 led_before, led_after;

		/*
		 * FIRST: a PLAIN mode whose write is immediate and unconditional, as the detector's
		 * own positive control. Mode 2 writes led_ctrl_byte(ch, 0x80) -- note 0x80, not the
		 * 0x82 every other mode writes, so if LED_CTRL is readable at all this value is
		 * distinguishable from the modes-17/18 write too. If a KNOWN, IMMEDIATE write does
		 * not move the reading, the detector is broken and no deadline result can be read
		 * through it. Run before arming, so it cannot be confused with a fire.
		 */
		led_before = rf_2a4m1_reg_read(dev, R4_LED_CTRL_WIN);
		put_unaligned_le32(0, pl);       put_unaligned_le32(2, pl + 4);
		i = rf_2a4m1_mcu_cmd(dev, 19 /* FW_CMD_LED_MODE_OP */, pl, 8, true);
		led_after = rf_2a4m1_reg_read(dev, R4_LED_CTRL_WIN);
		dev_err(dev->dev,
			"  r4: DETECTOR CONTROL mode2 rc=%d nwords=%u (2=routed, 6=UNKNOWN echo) LED_CTRL 0x%08x -> 0x%08x -> %s\n",
			i, rf2a4m1_resp_nwords, led_before, led_after,
			(led_after != led_before) ? "DETECTOR SEES WRITES"
						 : "DETECTOR BLIND (a known immediate write moved nothing)");
		if (rf2a4m1_resp_nwords >= 6)
			dev_err(dev->dev,
				"  r4: ROUTING -- LED_MODE_OP answered the UNKNOWN echo: the id did NOT route, and §9 IT-180's FIRED=0 needs no other explanation. echoed info=0x%08x decoded cmd=%u\n",
				rf2a4m1_resp_words[1], rf2a4m1_resp_words[2]);
		else
			dev_err(dev->dev,
				"  r4: ROUTING -- LED_MODE_OP answered bare (%u words): the id ROUTED to its handler\n",
				rf2a4m1_resp_nwords);

		/* THEN the deadline arm the rung is actually about. */
		put_unaligned_le32(0, pl);       put_unaligned_le32(17, pl + 4);
		put_unaligned_le32(1, pl + 8);   put_unaligned_le32(18, pl + 12);
		i = rf_2a4m1_mcu_cmd(dev, 19 /* FW_CMD_LED_MODE_OP */, pl, 16, true);
		dev_err(dev->dev, "  r4: armed LED modes 17/18 (ch0,ch1) rc=%d nwords=%u\n",
			i, rf2a4m1_resp_nwords);
	}

	/*
	 * ⚠️ AND WATCH WHETHER THE DEADLINE ACTUALLY FIRES, because rc=0 proves the COMMAND was
	 * accepted, not that the per-pass consumer ever RAN -- and the consumer running is the
	 * entire risk this rung exists to measure. A clean soak whose deadline never fired is not
	 * a PASS; it is a soak of nothing, and it would read exactly like a PASS.
	 *
	 * FW_LED_CTRL (MCU 0x00400270) is the register led_ctrl_byte() writes on every fire, and
	 * led_deadline_fire() re-arms itself at 3000 ms, so an armed deadline must move this byte
	 * several times across a 20 s soak. It is read through the firmware's existing MCU-RAM
	 * window (wIndex 0xfc00 | idx -> 0x400000 + idx*4), so this costs no ABI change and no
	 * firmware rebuild -- it observes the fire path's own side effect rather than asking the
	 * firmware to self-report.
	 */
	{
		u32 led_prev = rf_2a4m1_reg_read(dev, R4_LED_CTRL_WIN);
		u32 led_now;
		int led_changes = 0;

		dev_err(dev->dev, "  r4: LED_CTRL(0x400270) initial=0x%08x\n", led_prev);

		iters = rf2a4m1_r4_soak_s * 10;
		for (i = 0; i < iters; i++) {
			msleep(100);
			v = rf_2a4m1_reg_read(dev, 0x1000);
			if (v == 0xffffffffu || v == 0)
				bad++;
			else if (v != baseline)
				mismatch++;

			led_now = rf_2a4m1_reg_read(dev, R4_LED_CTRL_WIN);
			if (led_now != led_prev) {
				led_changes++;
				led_prev = led_now;
			}
		}
		dev_err(dev->dev,
			"  r4: LED_CTRL transitions during soak = %d (readback LAGS the write -- §9 IT-182 -- so this is NOT the verdict)\n",
			led_changes);

		/*
		 * THE ACTUAL FIRE VERDICT (§9 IT-183): the firmware's own RAM counter, which does
		 * not depend on any register's readback semantics. Bounds-checked against the
		 * window's reachable range, because §9 IT-163 already cost a round to an address
		 * that masked into a DIFFERENT word and returned a plausible number.
		 */
		if (rf2a4m1_r4_fire_addr == 0) {
			dev_err(dev->dev,
				"  r4: FIRE COUNTER not read (r4_fire_addr=0) -- no fire verdict this run\n");
		} else if (!((rf2a4m1_r4_fire_addr >= 0xc000u && rf2a4m1_r4_fire_addr <= 0xcff0u) ||
			     (rf2a4m1_r4_fire_addr >= 0xd000u && rf2a4m1_r4_fire_addr <= 0xd3f0u))) {
			dev_err(dev->dev,
				"  r4: FIRE COUNTER addr 0x%04x OUTSIDE the window's reach (0xc000-0xcff0, 0xd000-0xd3f0) -- NOT READ\n",
				rf2a4m1_r4_fire_addr);
		} else {
			u32 win = (rf2a4m1_r4_fire_addr >= 0xd000u)
				? (0xfd00u | ((rf2a4m1_r4_fire_addr - 0xd000u) >> 2))
				: (0xf800u | ((rf2a4m1_r4_fire_addr - 0xc000u) >> 2));
			u32 fires = rf_2a4m1_reg_read(dev, win);

			dev_err(dev->dev,
				"  r4: FIRE COUNTER g_led_fire_count@0x%04x (win 0x%04x) = %u -> deadline %s\n",
				rf2a4m1_r4_fire_addr, win, fires,
				fires ? "FIRED" : "NEVER FIRED");
			dev_err(dev->dev, "  r4: FIRED=%u\n", fires ? 1u : 0u);
		}
	}

	dev_err(dev->dev,
		"  r4: soak done arm=%d reads=%d dead=%d mismatch=%d -> EP0 %s\n",
		rf2a4m1_r4_arm, iters, bad, mismatch,
		(bad == 0 && mismatch == 0) ? "SURVIVED" : "LOST");
	dev_err(dev->dev,
		"  r4: RESULT arm=%d ep0_ok=%d\n",
		rf2a4m1_r4_arm, (bad == 0 && mismatch == 0) ? 1 : 0);
}

/*
 * §9 IT-216: sample what D2 and D3 would have tested, at a named point. Read-only.
 * `asic_ready` is mainline's own predicate (`val && ~val`); `mac_idle` is its TX|RX-clear test.
 */
static void rf_2a4m1_d2d3_probe(struct rf_2a4m1_dev *dev, const char *where)
{
	u32 csr0 = rf_2a4m1_reg_read(dev, MT_MAC_CSR0);
	u32 mst  = rf_2a4m1_reg_read(dev, MT_MAC_STATUS);

	dev_err(dev->dev,
		"  d2d3: %-14s MAC_CSR0=0x%08x asic_ready=%s | MAC_STATUS=0x%08x mac_idle=%s\n",
		where, csr0, (csr0 && ~csr0) ? "YES" : "NO",
		mst, (mst & (MT_MAC_STATUS_TX | MT_MAC_STATUS_RX)) ? "NO" : "YES");
}

/* Enable the MAC RX/TX engine (called when the interface starts). */
static int rf_2a4m1_mac_start_rx(struct rf_2a4m1_dev *dev)
{
	/* U-Boot mt7601u_mac_start_rx writes ENABLE_RX here. TX|RX follows. */
	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL, MT_MAC_SYS_CTRL_ENABLE_RX);
	rf_2a4m1_poll(dev, MT_WPDMA_GLO_CFG,
		      MT_WPDMA_GLO_CFG_TX_DMA_BUSY | MT_WPDMA_GLO_CFG_RX_DMA_BUSY, 0, 300);
	/*
	 * RX_FILTR_CFG, selected at LOAD time so both legs come from one build.
	 *
	 * Ours writes 0x03 (drop CRC-error and PHY-error frames only); stock writes
	 * 0x00017f97. Every bit here DROPS a class, so ours admits a strict superset
	 * -- which is why the difference was set aside early: a wider filter cannot
	 * make frames disappear. That reasoning is sound about FILTERING and silent
	 * about CAPACITY.
	 *
	 * The census says we admit 6739 foreign frames against 198 of our AP's in
	 * the same 45 s. Every one of those consumes a URB slot, a segment walk and
	 * an skb, and 262 of them a full software CCMP attempt that could never
	 * succeed. A receiver that admits everything can starve on traffic it never
	 * wanted, and a capacity limit looks exactly like what has been measured:
	 * every stage healthy PER FRAME -- URBs complete, extraction 1:1,
	 * classification right, delivery works -- and yet the frames we want do not
	 * arrive. Nothing broken; no room.
	 */
	rf_2a4m1_reg_write(dev, MT_RX_FILTR_CFG, (u32)rf2a4m1_rx_filter);
	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL,
			   MT_MAC_SYS_CTRL_ENABLE_TX | MT_MAC_SYS_CTRL_ENABLE_RX);
	rf_2a4m1_poll(dev, MT_WPDMA_GLO_CFG,
		      MT_WPDMA_GLO_CFG_TX_DMA_BUSY | MT_WPDMA_GLO_CFG_RX_DMA_BUSY, 0, 50);
	/*
	 * Read the filter back rather than trusting the write: every bit in
	 * MT_RX_FILTR_CFG DROPS a class of frames, so a stray bit here silently
	 * removes a whole frame type from the air (a beacon-shaped hole looks
	 * exactly like "no AP in range"). Default is U-Boot's 0x00017f92.
	 */
	dev_info(dev->dev,
		 "mac rx enabled: RX_FILTR_CFG=0x%08x MAC_SYS_CTRL=0x%08x USB_DMA_CFG=0x%08x\n",
		 rf_2a4m1_reg_read(dev, MT_RX_FILTR_CFG),
		 rf_2a4m1_reg_read(dev, MT_MAC_SYS_CTRL),
		 rf_2a4m1_reg_read(dev, MT_USB_DMA_CFG));
	/*
	 * NO RING READ-OUT HERE -- IT WAS HERE, AND IT IS GONE (IT-278, pmf9sb205).
	 *
	 * This call site used to run `rf_2a4m1_print_rxfce(dev, "rx-enable")` on the line after the
	 * MT_MAC_SYS_CTRL enable-TX/RX write and its DMA-busy poll. `rf_2a4m1_reg_read()` is not an MMIO
	 * read: it is a `MT_VEND_MULTI_READ` USB vendor request (this file, above), so 19 of them were 19
	 * control transfers into the MCU, issued from the exact point at which the RX path -- including the
	 * one a scan starts through -- is switched on. The boot that had them (`pmf9sb205`) is the only
	 * boot of ten on this rig whose scan results came back corrupted for our own AP: the supplicant's
	 * BSS table held two entries for the test AP BSSID, one re-stamped onto channel 2417 (a channel
	 * the AP never used) and one whose SSID was garbage with `rsn_ie_len=0`, and the WPA2-PSK block was
	 * therefore unmatched -- `No suitable network found`, `wpa_state=SCANNING`, `BOOT_RUNS n=0`, while
	 * hostapd on the AP side had authenticated that station and received `EAPOL-Key ... ack=1`.
	 *
	 * That is not proof of causation -- the standing RX break (IT-277: 140 of 2336 on the same image
	 * and driver) explains corrupted skel-bss segments on its own, and the cross-boot census that looked
	 * like discrimination was measured against dumps capped at 120 rows that contain no scan section at
	 * all. But an instrument that reads the RX engine's registers from inside the RX enable path, on the
	 * one boot that observed scan corruption, cannot be left there and argued about: it is removed, so
	 * the next boot either still dies (exonerating it) or does not (and it was load-bearing).
	 */
	return 0;
}

/*
 * THE RING STATE, PRINTED ON EVERY LEG, IN THE HEALTHY PATH -- AND MORE THAN ONCE PER BOOT.
 *
 * Not parameter-gated, and not in an error path. Until now the only ring read-back in this file sat
 * inside the `mcu_cmd cmd=%u seq=%u FAILED` branch (below, at the FAILED print) and the fce:/fce2: dump
 * was behind a module parameter that no kept artifact enabled -- so a HEALTHY boot, which is every
 * artifact this arc has ever shipped, has never carried a ring value. That is not a minor gap: the
 * IT-278 candidate is precisely "does 0x9b0 hold what the chip holds at reset, or the address of our
 * image's own static descriptor array", and there was no artifact in which that could be read.
 *
 * WHY THE HOST'S OWN WRITE DOES NOT SETTLE IT: the host programs the COMMAND block only --
 * MT_TX_CPU_FROM_FCE_BASE_PTR/MAX_COUNT in rf_2a4m1_usb_load_firmware(), the same two writes the
 * in-tree mt7601u_load_firmware() makes. Neither driver ever writes 0x9b0/0x9b4. So a non-zero FRAME
 * base can only have come from the image, and a suppressed repoint is distinguishable from a repoint
 * that silently failed to land only if the register is read on a boot that is not reporting a failure.
 *
 * WHY CALLERS PASS A `why=` AND WHY THERE ARE TWO: the read-out condition the parent set on
 * 2026-11-23 asks for the TX1 ring's HARDWARE-INDEX PROGRESSION on the C leg, alongside the 4-way
 * completion and the accepted count -- and a single snapshot cannot show a progression. So this is
 * called when the station reaches CONNECTED (`connected`), and on the connect stall (`timeout`).
 * It used to have a third call site at RX enable; that one is retired above, with the reason and the
 * evidence, because a read of the RX engine's registers issued from the RX-enable path is not a
 * passive observation of the thing it was measuring. The harvest ships every row and the census
 * reports the first and last TX1 hardware index it saw with `samples=`, so the artifact carries the
 * movement, not a claim about it. Cost: 19 MCU vendor requests per call, on paths that run at most
 * once or twice per boot and only after the association decision has already been made.
 *
 * The row is censused (`rxfce ring` ->
 * PMF9D_RXFCE), which prints rows=/seen_boot=/samples=/tx1_hw_first=/tx1_hw_last=/why= per phase, so a
 * phase whose ring rows the cap took is reported as an absence with a named cause rather than as a
 * healthy zero -- the IT-270h `rows=0` misreading, which this row would otherwise have re-imported.
 */
void rf_2a4m1_print_rxfce(struct rf_2a4m1_dev *dev, const char *why)
{
	dev_info(dev->dev,
		 "rxfce ring: why=%s tx0=0x%08x/%u/0x%08x/0x%08x tx1=0x%08x/%u/0x%08x/0x%08x cmd=0x%08x/%u/0x%08x/0x%08x frame=0x%08x/%u/0x%08x/0x%08x pdma_conf=0x%08x len_clamp_0810=0x%08x reg_080c=0x%08x\n",
		 why,
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_TX0_BASE),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_TX0_MAX_COUNT),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_TX0_CPU_IDX),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_TX0_HW_IDX),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_TX1_BASE),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_TX1_MAX_COUNT),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_TX1_CPU_IDX),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_TX1_HW_IDX),
		 rf_2a4m1_reg_read(dev, MT_TX_CPU_FROM_FCE_BASE_PTR),
		 rf_2a4m1_reg_read(dev, MT_TX_CPU_FROM_FCE_MAX_COUNT),
		 rf_2a4m1_reg_read(dev, MT_TX_CPU_FROM_FCE_CPU_DESC_IDX),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_CMD_HW_IDX),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_FRAME_BASE),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_FRAME_MAX_COUNT),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_FRAME_CPU_IDX),
		 rf_2a4m1_reg_read(dev, MT_FCE_RING_FRAME_HW_IDX),
		 rf_2a4m1_reg_read(dev, MT_FCE_PDMA_GLOBAL_CONF),
		 rf_2a4m1_reg_read(dev, MT_FCE_LEN_CLAMP_0810),
		 rf_2a4m1_reg_read(dev, MT_FCE_REG_080C));
}

/* ================================================================== */
/* HAL vtable (struct rf_2a4m1_hal_ops) over usbcore.                  */
/* ================================================================== */

/*
 * A rekey frame from the AP, already decrypted: give the SME the form it reads, the frame as it
 * was before CCMP. Its answer goes out encrypted (rf_2a4m1_op_tx). Caller holds sme_lock.
 * @snap: the LLC/SNAP header and the EAPOL PDU, @snap_len octets.
 */
static void rf_2a4m1_sta_eapol_rx(struct rf_2a4m1_dev *dev, const struct ieee80211_hdr *hdr,
				  const u8 *snap, u16 snap_len)
{
	const unsigned int hlen = 24;
	struct rf_2a4m1_rxinfo info;
	u8 *f = kzalloc(hlen + snap_len, GFP_KERNEL);

	if (!f)
		return;
	f[0] = 0x08;				/* Data */
	f[1] = 0x02;				/* FromDS, not Protected */
	ether_addr_copy(f + 4, hdr->addr1);
	ether_addr_copy(f + 10, hdr->addr2);
	ether_addr_copy(f + 16, hdr->addr3);
	memcpy(f + hlen, snap, snap_len);
	memset(&info, 0, sizeof(info));
	info.data   = f;
	info.len    = (u16)(hlen + snap_len);
	info.fcs_ok = true;

	dev->eapol_prot = true;
	rf_2a4m1_sme_set_time_ms(&dev->sme, rf_2a4m1_plat_time_ms());
	rf_2a4m1_hal_deliver_rx(&dev->hal, &info);
	dev->eapol_prot = false;
	memzero_explicit(f, hlen + snap_len);	/* the Key Data may carry a group key */
	kfree(f);
	rf_2a4m1_sta_bip_note(dev);
	rf_2a4m1_sta_after_rx(dev);
}

/*
 * Bridge a received 802.11 DATA frame up into the network stack.
 *
 * A Protected DATA frame is first software-decrypted (CCMP-128) with the
 * pairwise TK the core's 4-way installed, via the core's
 * rf_2a4m1_ccmp_decrypt_rx (MIC-before-replay + 48-bit PN); the recovered
 * plaintext then takes the same path as a cleartext frame.  Deframe
 * 802.11 -> 802.3 (strip the MAC header + the RFC1042/bridge-tunnel LLC/SNAP
 * shim, rebuild an Ethernet header from DA/SA + the SNAP ethertype), then
 * eth_type_trans() + netif_rx() and account it on the netdev.
 *
 * Returns true iff the frame was consumed here (bridged or dropped): the caller
 * then does NOT hand it to the core.  Returns false for everything that must
 * stay on the core (SME) path -- all management/control frames, a Protected
 * frame arriving before the 4-way installed a key, non-SNAP data, and crucially
 * the 4-way EAPOL (ethertype 0x888E), which the core's handshake owns.
 *
 * The core carries no 802.11->802.3 helper, so this is a minimal
 * LLC/SNAP deframe done in the glue.
 */
/* Batched NAPI poll for RX data frames so TCP segments merge via GRO instead of
 * traversing the network stack one frame at a time. */
static int rf_2a4m1_napi_poll(struct napi_struct *napi, int budget)
{
	struct rf_2a4m1_dev *dev = container_of(napi, struct rf_2a4m1_dev, napi);
	struct sk_buff *skb;
	int n = 0;

	while (n < budget && (skb = skb_dequeue(&dev->napi_queue))) {
		n++;
		if (!dev->ndev || !netif_running(dev->ndev))
			kfree_skb(skb);
		else if (rf_2a4m1_rx_gro)
			napi_gro_receive(napi, skb);
		else
			netif_receive_skb(skb);
	}
	if (n < budget)
		napi_complete_done(napi, n);
	return n;
}

void rf_2a4m1_napi_start(struct rf_2a4m1_dev *dev)
{
	if (!dev->ndev || dev->napi_started)
		return;
	rf_2a4m1_napi_add(dev->ndev, &dev->napi, rf_2a4m1_napi_poll);
	napi_enable(&dev->napi);
	dev->napi_started = true;
}

void rf_2a4m1_napi_stop(struct rf_2a4m1_dev *dev)
{
	if (!dev->napi_started)
		return;
	dev->napi_started = false;
	napi_disable(&dev->napi);
	netif_napi_del(&dev->napi);
	skb_queue_purge(&dev->napi_queue);
	skb_queue_purge(&dev->rx_up);
}

static void rf_2a4m1_rx_up_flush(struct rf_2a4m1_dev *dev)
{
	if (skb_queue_empty(&dev->rx_up))
		return;
	if (!dev->napi_started) {
		struct sk_buff *skb;

		while ((skb = __skb_dequeue(&dev->rx_up)))
			netif_rx(skb);
		return;
	}
	spin_lock_bh(&dev->napi_queue.lock);
	skb_queue_splice_tail_init(&dev->rx_up, &dev->napi_queue);
	napi_schedule(&dev->napi);
	spin_unlock_bh(&dev->napi_queue.lock);
}

struct rf_2a4m1_rx_cb {
	u64	pn;
	u8	tid;
	u8	has_pn;
};

static int rf_2a4m1_ap_find(struct rf_2a4m1_dev *dev, const u8 *mac);

/* Access point: is this data frame new? Nothing reorders between the radio and here, so its
 * packet number counts at once. The chip does not say which key it used: just after a rekey a
 * high number belongs to the old key, and would make a replay of all that follows. */
static bool rf_2a4m1_ap_rx_fresh(struct rf_2a4m1_dev *dev, int idx, const u8 *mpdu, u64 pn)
{
	unsigned int tid = rf_2a4m1_pn_replay_tid(mpdu);

	if (dev->ap_ptk_old_pn[idx] && pn > dev->ap_ptk_old_pn[idx] / 2 &&
	    time_before(jiffies, dev->ap_ptk_at[idx] + HZ / 5))
		return false;
	if (!rf_2a4m1_pn_replay_ok(&dev->ap_data_replay[idx], tid, pn))
		return false;
	rf_2a4m1_pn_replay_commit(&dev->ap_data_replay[idx], tid, pn);
	return true;
}

static void rf_2a4m1_ap_rx_new_key(struct rf_2a4m1_dev *dev, int idx)
{
	u64 old = 0;
	int i;

	for (i = 0; i < ARRAY_SIZE(dev->ap_data_replay[idx].highest); i++)
		old = max_t(u64, old, dev->ap_data_replay[idx].highest[i]);
	rf_2a4m1_pn_replay_reset(&dev->ap_data_replay[idx]);
	dev->ap_ptk_old_pn[idx] = old;
	dev->ap_ptk_at[idx] = jiffies;
}

/* Access point: a station's frame for another station, or for everybody, goes back on the air.
 * Returns whether it is for our own stack as well. An EAPOL frame is for us only. */
static bool rf_2a4m1_ap_forward(struct rf_2a4m1_dev *dev, const struct sk_buff *skb)
{
	bool group = is_multicast_ether_addr(skb->data);
	int idx;

	if (READ_ONCE(dev->ap_isolate) || get_unaligned_be16(skb->data + 12) == ETH_P_PAE)
		return true;
	if (!group) {
		idx = rf_2a4m1_ap_find(dev, skb->data);
		if (idx < 0 || !dev->ap_sta_auth[idx])
			return true;
	}
	(void)rf_2a4m1_ap_data_tx(dev, skb->data, skb->len, 0);
	return group;
}

static void rf_2a4m1_rx_deliver_skb(struct rf_2a4m1_dev *dev,
				    struct sk_buff *skb)
{
	struct net_device *ndev = dev->ndev;
	struct rf_2a4m1_rx_cb *cb = (struct rf_2a4m1_rx_cb *)skb->cb;
	unsigned int frame_len = skb->len;

	BUILD_BUG_ON(sizeof(*cb) > sizeof(skb->cb));
	if (!ndev) {
		kfree_skb(skb);
		return;
	}
	/* Commit per-TID 48-bit CCMP PN replay on in-order delivery (under sme_lock)
	 * so out-of-order A-MPDU retransmissions held in the BA reorder window are
	 * not false-rejected before the hole closes. */
	if (cb->has_pn) {
		if (!rf_2a4m1_pn_replay_ok(&dev->sme.data_rx_replay,
					   cb->tid, cb->pn)) {
			atomic_inc(&dev->rx_nd_ccmp_replay);
			ndev->stats.rx_dropped++;
			ndev->stats.rx_errors++;
			kfree_skb(skb);
			return;
		}
		rf_2a4m1_pn_replay_commit(&dev->sme.data_rx_replay,
					  cb->tid, cb->pn);
	}
	if (READ_ONCE(dev->wow.armed)) {
		struct rf_2a4m1_fw_wow_wakeup wu;
		bool wake;

		spin_lock_bh(&dev->wow_lock);
		wake = rf_2a4m1_fw_wow_pat_eval_eth(&dev->wow, skb->data,
						    skb->len, &wu);
		spin_unlock_bh(&dev->wow_lock);
		if (wake)
			rf_2a4m1_wow_wakeup_fire(dev, &wu);
	}
	skb->protocol = eth_type_trans(skb, ndev);
	ndev->stats.rx_packets++;
	ndev->stats.rx_bytes += frame_len;
	if (!dev->ap_up && dev->sta_linked)
		WRITE_ONCE(dev->sta_last_act_jiffies, jiffies);
	/* The ONLY exit that actually hands the frame to the stack. This one must
	 * track the net_device's own rx_packets; if it does not, the instrument is
	 * wrong before its readings mean anything. */
	atomic_inc(&dev->rx_nd_delivered);
	if (dev->napi_started) {
		__skb_queue_tail(&dev->rx_up, skb);
		if (skb_queue_len(&dev->rx_up) >= RF_2A4M1_RX_UP_BATCH)
			rf_2a4m1_rx_up_flush(dev);
	} else {
		netif_rx(skb);
	}
}

static bool rf_2a4m1_ba_gap_due(struct sk_buff *const *hold,
				const unsigned long *hold_at,
				u16 ws, unsigned long now,
				unsigned long timeout, unsigned long *wait)
{
	unsigned int i;

	for (i = 0; i < RF_2A4M1_BA_HOLD; i++) {
		u8 slot = (u8)((ws + i) & (RF_2A4M1_BA_HOLD - 1));

		if (!hold[slot])
			continue;
		if (time_after_eq(now, hold_at[slot] + timeout))
			return true;
		*wait = (hold_at[slot] + timeout) - now;
		if (*wait == 0)
			*wait = 1;
		return false;
	}
	return true;
}

static void rf_2a4m1_ba_deliver_released(struct rf_2a4m1_dev *dev, u8 tid,
					 const u16 *rel, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++) {
		u8 slot = (u8)(rel[i] & (RF_2A4M1_BA_HOLD - 1));
		struct sk_buff *h = dev->ba_hold[tid][slot];

		dev->ba_hold[tid][slot] = NULL;
		if (h)
			rf_2a4m1_rx_deliver_skb(dev, h);
	}
}

static void rf_2a4m1_ba_ro_work(struct work_struct *work)
{
	struct rf_2a4m1_dev *dev = container_of(work, struct rf_2a4m1_dev,
						ba_ro_work.work);
	unsigned long timeout = msecs_to_jiffies(RF_2A4M1_BA_TIMEOUT_MS);
	unsigned long wait, next = MAX_JIFFY_OFFSET;
	u16 rel[RF_2A4M1_BA_HOLD];
	u8 tid;

	if (!dev->ndev || dev->state == RF_2A4M1_STATE_REMOVING)
		return;
	mutex_lock(&dev->sme_lock);
	for (tid = 0; tid < RF_2A4M1_BA_TIDS; tid++) {
		while (rf_2a4m1_sme_ba_rx_pending_tid(&dev->sme, tid) > 0) {
			u16 ws = dev->sme.ba_rx[tid].reorder.win_start;
			size_t n;

			if (!rf_2a4m1_ba_gap_due(dev->ba_hold[tid],
						 dev->ba_hold_at[tid],
						 ws, jiffies, timeout, &wait)) {
				next = min(next, wait);
				break;
			}
			rf_2a4m1_sme_ba_rx_release_hole(&dev->sme, tid);
			atomic_inc(&dev->rx_ba_timeout);
			n = rf_2a4m1_sme_ba_rx_released(&dev->sme, rel,
							RF_2A4M1_BA_HOLD);
			rf_2a4m1_ba_deliver_released(dev, tid, rel, n);
		}
	}
	rf_2a4m1_rx_up_flush(dev);
	if (next != MAX_JIFFY_OFFSET)
		schedule_delayed_work(&dev->ba_ro_work, next);
	mutex_unlock(&dev->sme_lock);
}

void rf_2a4m1_ba_hold_flush(struct rf_2a4m1_dev *dev)
{
	u8 tid, i;

	if (!dev)
		return;
	cancel_delayed_work_sync(&dev->ba_ro_work);
	mutex_lock(&dev->sme_lock);
	rf_2a4m1_sme_ba_rx_flush(&dev->sme);
	for (tid = 0; tid < RF_2A4M1_BA_TIDS; tid++) {
		for (i = 0; i < RF_2A4M1_BA_HOLD; i++) {
			if (dev->ba_hold[tid][i]) {
				kfree_skb(dev->ba_hold[tid][i]);
				dev->ba_hold[tid][i] = NULL;
			}
		}
	}
	mutex_unlock(&dev->sme_lock);
}


static u32 rf_2a4m1_airtime_estimate_us(u8 hal_phy, u8 mcs, u8 bw_mhz,
					bool short_gi, u16 bytes, bool no_ack)
{
	struct rf_2a4m1_airtime_tx_spec spec;
	u32 dur;

	memset(&spec, 0, sizeof(spec));
	spec.bytes = bytes ? bytes : 1;
	spec.bw_mhz = (bw_mhz == 40) ? 40 : 20;
	spec.nss = 1;
	if (hal_phy == RF_2A4M1_HAL_PHY_CCK) {
		static const u8 cck_500k[4] = { 2, 4, 11, 22 };

		spec.phy = RF_2A4M1_AIRTIME_PHY_CCK;
		spec.mcs_or_rate = cck_500k[mcs & 3];
	} else if (hal_phy == RF_2A4M1_HAL_PHY_OFDM) {
		static const u8 ofdm_500k[8] = { 12, 18, 24, 36, 48, 72, 96, 108 };

		spec.phy = RF_2A4M1_AIRTIME_PHY_OFDM;
		spec.mcs_or_rate = ofdm_500k[mcs & 7];
		spec.flags = RF_2A4M1_AIRTIME_F_2GHZ_SIGEXT;
	} else {
		spec.phy = RF_2A4M1_AIRTIME_PHY_HT;
		spec.mcs_or_rate = mcs & 7;
		spec.flags = RF_2A4M1_AIRTIME_F_2GHZ_SIGEXT |
			     (short_gi ? RF_2A4M1_AIRTIME_F_SHORT_GI : 0);
	}
	dur = rf_2a4m1_airtime_calc_tx_us(&spec);
	if (!no_ack)
		dur += rf_2a4m1_airtime_overhead_us(spec.phy, 1, 0);
	return dur;
}

static bool rf_2a4m1_rx_to_netdev(struct rf_2a4m1_dev *dev,
				  const u8 *data, u16 len, bool hw_decrypted,
				  u32 rxinfo)
{
	struct net_device *ndev = dev->ndev;
	struct ieee80211_hdr *hdr = (struct ieee80211_hdr *)data;
	__le16 fc;
	unsigned int hdrlen;
	const u8 *snap, *payload, *da, *sa, *body;
	u16 ethertype, plen, body_len;
	struct sk_buff *skb;
	u8 *eth;
	u8 *decbuf = NULL;			/* CCMP plaintext scratch (Protected) */
	bool decbuf_alloc = false;
	bool is_amsdu;
	u64 rx_pn = 0;
	u8 rx_pn_tid = 0;
	bool rx_has_pn = false;
	int tdls_idx = -1;
	int ap_idx = -1;

	if (!ndev || len < sizeof(struct ieee80211_hdr))
		return false;
	fc = hdr->frame_control;

	/* Only DATA frames are bridged; mgmt/ctrl stay on the core (SME) path. */
	if (!ieee80211_is_data(fc))
		return false;

	/* To-DS data is from an associated station. hostapd reads this stamp. */
	if (dev->ap_up && ieee80211_has_tods(fc))
		rf_2a4m1_ap_note_rx(dev, hdr->addr2);
	if (dev->ap_up && ndev->ieee80211_ptr &&
	    rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype)) {
		ap_idx = rf_2a4m1_ap_find(dev, hdr->addr2);
		if (ap_idx < 0 || !ieee80211_has_tods(fc) || ieee80211_has_fromds(fc))
			return true;		/* not one of our stations */
	}

	/* Station RX BSSID check (S8-6): accept only FromDS infrastructure data
	 * from our associated AP BSSID (addr2). In IBSS mode accept ToDS=0/FromDS=0
	 * frames matching our IBSS BSSID (addr3). */
	if (ndev->ieee80211_ptr &&
	    ndev->ieee80211_ptr->iftype == NL80211_IFTYPE_MESH_POINT) {
		if (!READ_ONCE(dev->mesh_joined))
			return false;
		if (!ieee80211_has_fromds(fc) || !ieee80211_has_tods(fc) ||
		    !ieee80211_is_data_qos(fc))
			return true;
		if (!ether_addr_equal(hdr->addr1, ndev->dev_addr) &&
		    !is_multicast_ether_addr(hdr->addr1))
			return true;
		if (!rf_2a4m1_mesh_is_peer(dev, hdr->addr2))
			return true;
		/* 802.11s multi-hop Mesh Data forwarding (RA == self, DA != self). */
		if (ether_addr_equal(hdr->addr1, ndev->dev_addr) &&
		    !is_multicast_ether_addr(hdr->addr3) &&
		    !ether_addr_equal(hdr->addr3, ndev->dev_addr)) {
			unsigned int mhl = ieee80211_hdrlen(fc);

			if (READ_ONCE(dev->mesh_kcfg.dot11MeshForwarding) &&
			    len > mhl + 6u && data[mhl + 1] > 1u &&
			    len + MT7601U_TXWI_SIZE + 8 <= RF_2A4M1_TX_BUF_SZ) {
				rf_2a4m1_mac_addr dst;
				struct rf_2a4m1_mesh_path *mp;
				u8 nh[ETH_ALEN];
				bool have_nh = false;

				memcpy(dst.a, hdr->addr3, ETH_ALEN);
				spin_lock_bh(&dev->mesh_path_lock);
				mp = rf_2a4m1_mesh_path_lookup(&dev->mesh_hwmp.table, &dst);
				if (mp) {
					ether_addr_copy(nh, mp->next_hop.a);
					have_nh = true;
				}
				spin_unlock_bh(&dev->mesh_path_lock);
				if (have_nh) {
					u8 *fwd = kmemdup(data, len, GFP_ATOMIC);

					if (fwd) {
						struct rf_2a4m1_mpdu fm;
						struct rf_2a4m1_tx_params ftp;

						ether_addr_copy(fwd + 4, nh);
						ether_addr_copy(fwd + 10, ndev->dev_addr);
						fwd[mhl + 1] -= 1u; /* decrement Mesh TTL */
						memset(&ftp, 0, sizeof(ftp));
						ftp.wcid = 0xff;
						ftp.key_slot = 0xff;
						ftp.gen = RF_2A4M1_HAL_GEN_LEGACY;
						ftp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
						ftp.bw_mhz = 20;
						ftp.n_ss = 1;
						fm.data = fwd;
						fm.len = (u16)len;
						fm.cap = (u16)len;
						(void)dev->hal.ops->tx(&dev->hal, &fm, &ftp);
						kfree(fwd);
					}
				}
			}
			return true;
		}
	} else if (ndev->ieee80211_ptr &&
		   ndev->ieee80211_ptr->iftype == NL80211_IFTYPE_ADHOC) {
		if (dev->ibss.state != RF_2A4M1_IBSS_STATE_JOINED)
			return false;
		if (ieee80211_has_fromds(fc) || ieee80211_has_tods(fc) ||
		    !ether_addr_equal(hdr->addr3, dev->ibss.bssid.a))
			return true;
	} else if (!dev->ap_up) {
		if (dev->sme.state < RF_2A4M1_SME_ASSOCED)
			return false;
		if (!ieee80211_has_fromds(fc) && !ieee80211_has_tods(fc) &&
		    ether_addr_equal(hdr->addr3, dev->sme.peer.a)) {
			int ti;
			bool tdls_need_prot = false;

			spin_lock_bh(&dev->tdls_lock);
			for (ti = 0; ti < RF_2A4M1_TDLS_MAX_PEERS; ti++) {
				if (dev->tdls_peers[ti].used &&
				    dev->tdls_peers[ti].enabled &&
				    ether_addr_equal(dev->tdls_peers[ti].mac,
						     hdr->addr2)) {
					tdls_idx = ti;
					tdls_need_prot = dev->tdls_peers[ti].tpk_valid ||
							 dev->sta_protected;
					break;
				}
			}
			spin_unlock_bh(&dev->tdls_lock);
			if (tdls_idx < 0)
				return true;
			/* Drop plaintext frames on a protected TDLS link. */
			if (tdls_need_prot && !ieee80211_has_protected(fc)) {
				ndev->stats.rx_dropped++;
				return true;
			}
		} else if (!ieee80211_has_fromds(fc) ||
			   (ieee80211_has_tods(fc) && !dev->wdev.use_4addr) ||
			   !ether_addr_equal(hdr->addr2, dev->sme.peer.a)) {
			return true;
		}
	}

	hdrlen = ieee80211_hdrlen(fc);
	if (len < hdrlen)
		return false;

	is_amsdu = ieee80211_is_data_qos(fc) &&
		   (ieee80211_get_qos_ctl(hdr)[0] & IEEE80211_QOS_CTL_A_MSDU_PRESENT);
	/* CVE-2020-24588 (FragAttacks): reject unencrypted A-MSDU on a protected link. */
	if (is_amsdu && !ieee80211_has_protected(fc) && !hw_decrypted &&
	    (dev->ap_up ? dev->ap_protected : dev->sta_protected)) {
		ndev->stats.rx_dropped++;
		return true;
	}

	if (ieee80211_has_protected(fc)) {
		/*
		 * Encrypted DATA frame. Preferred path: the chip HW-decrypted it
		 * (RXINFO.DECRYPT set, MIC verified) under the per-WCID / shared key
		 * table this driver programmed, and stripped the CCMP IV + MIC -- so
		 * the payload right after the 802.11 header is already plaintext and
		 * takes the same deframe as a cleartext frame.  Software fallback:
		 * the chip did not decrypt (no MYBSS / key-table match), so decrypt
		 * in software with the pairwise TK (dev->sme.installed_tk) + the
		 * per-STA PN replay context (dev->sme.data_rx_replay) through the
		 * core's CCMP-128 RX entry (AES-CCM MIC BEFORE the 48-bit-PN replay
		 * check).  Before the 4-way installs a key (data_key_valid == false)
		 * a Protected frame is left on the core (SME) path.
		 */
		if (ieee80211_is_data_qos(fc))
			atomic_inc(hw_decrypted ? &dev->rx_hwdec_qos
						: &dev->rx_swdec_qos);
		else
			atomic_inc(hw_decrypted ? &dev->rx_hwdec_nonqos
						: &dev->rx_swdec_nonqos);

		if (hw_decrypted) {
			/*
			 * The chip verified the AES-CCM MIC and stripped the trailing
			 * MIC/ICV.  Whether it ALSO stripped the 8-octet CCMP header
			 * (IV/PN) is not fixed: mainline mt7601u (mac.c
			 * mt76_mac_process_rx) sets RX_FLAG_IV_STRIPPED on DECRYPT and
			 * clears it again only when the RXWI MT_RXINFO_PN_LEN field is
			 * non-zero.  So the plaintext LLC/SNAP sits EITHER immediately
			 * after the 802.11 header (IV stripped) OR 8 octets in (CCMP
			 * header retained).  Rather than hard-code one offset -- a wrong
			 * guess feeds the deframe garbage, the SNAP check below fails,
			 * and the frame is silently punted to the core (SME) path, which
			 * drops every data frame and stalls the whole L3 datapath --
			 * locate the plaintext by the RFC1042 LLC/SNAP signature, which
			 * is correct in both cases.
			 */
			if (len < hdrlen)
				return false;
			body     = data + hdrlen;
			body_len = len - hdrlen;
			{
				bool iv_present = (rxinfo & MT_RXINFO_PN_LEN) != 0;

				if (!iv_present && body_len >= 8 + 3 &&
				    !(body[0] == 0xaa && body[1] == 0xaa && body[2] == 0x03) &&
				    body[8] == 0xaa && body[9] == 0xaa && body[10] == 0x03)
					iv_present = true;
				if (iv_present) {
					u64 pn;
					unsigned int tid;

					if (body_len < 8 || !(body[3] & 0x20)) {
						ndev->stats.rx_dropped++;
						ndev->stats.rx_errors++;
						return true;
					}
					pn = (u64)body[0] |
					     ((u64)body[1] << 8) |
					     ((u64)body[4] << 16) |
					     ((u64)body[5] << 24) |
					     ((u64)body[6] << 32) |
					     ((u64)body[7] << 40);
					/* S8-6: read-only per-TID 48-bit CCMP PN replay
					 * pre-check before BA reorder; committed on
					 * in-order delivery in rf_2a4m1_rx_deliver_skb(). */
					if (!dev->ap_up &&
					    !is_multicast_ether_addr(hdr->addr1)) {
						tid = rf_2a4m1_pn_replay_tid(data);
						if (!rf_2a4m1_pn_replay_ok(&dev->sme.data_rx_replay,
									   tid, pn)) {
							atomic_inc(&dev->rx_nd_ccmp_replay);
							ndev->stats.rx_dropped++;
							ndev->stats.rx_errors++;
							return true;
						}
						rx_pn = pn;
						rx_pn_tid = (u8)tid;
						rx_has_pn = true;
					}
					if (dev->ap_up && !is_multicast_ether_addr(hdr->addr1)) {
						int aidx = rf_2a4m1_ap_find(dev, data + 10);

						if (aidx >= 0 && dev->ap_sta_key[aidx] &&
						    !rf_2a4m1_ap_rx_fresh(dev, aidx, data, pn)) {
							atomic_inc(&dev->rx_nd_ccmp_replay);
							ndev->stats.rx_dropped++;
							ndev->stats.rx_errors++;
							return true;
						}
					}
					body     += 8;	/* CCMP header retained -> skip it */
					body_len -= 8;
				}
			}
		} else {
			int r;

			if (dev->ap_up && ndev->ieee80211_ptr &&
			    rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype)) {
				int aidx = rf_2a4m1_ap_find(dev, data + 10);

				if (aidx >= 0 && dev->ap_sta_key[aidx] &&
				    (dev->ap_ptk_cipher[aidx] == MT_CIPHER_GCMP ||
				     dev->ap_ptk_cipher[aidx] == MT_CIPHER_GCMP_256)) {
					if (dev->rx_ccmp_scratch &&
					    len <= dev->rx_ccmp_scratch_sz) {
						decbuf = dev->rx_ccmp_scratch;
					} else {
						decbuf = kmalloc(len, GFP_ATOMIC);
						if (!decbuf) {
							ndev->stats.rx_dropped++;
							atomic_inc(&dev->rx_nd_drop_kmalloc);
							return true;
						}
						decbuf_alloc = true;
					}
					if (dev->ap_ptk_cipher[aidx] == MT_CIPHER_GCMP_256)
						r = rf_2a4m1_gcmp256_decrypt_rx(
							data, len, hdrlen,
							dev->ap_ptk[aidx], decbuf, len,
							&rx_pn, NULL);
					else
						r = rf_2a4m1_gcmp_decrypt_rx(
							data, len, hdrlen,
							dev->ap_ptk[aidx], decbuf, len,
							&rx_pn, NULL);
					if (r < 0 || rx_pn == 0 ||
					    !rf_2a4m1_ap_rx_fresh(dev, aidx, data, rx_pn)) {
						ndev->stats.rx_dropped++;
						ndev->stats.rx_errors++;
						if (r >= 0)
							atomic_inc(&dev->rx_nd_ccmp_replay);
						else
							atomic_inc(&dev->rx_nd_ccmp_mic);
						if (decbuf_alloc)
							kfree(decbuf);
						return true;
					}
					body     = decbuf;
					body_len = (u16)r;
					goto ap_sw_decrypted;
				}
				{
					static atomic_t ap_nodec_n = ATOMIC_INIT(0);

					if (atomic_inc_return(&ap_nodec_n) <= 8)
						dev_info(dev->dev,
							 "ap rx protected not hw-decrypted len=%u\n",
							 len);
				}
				ndev->stats.rx_dropped++;
				return true;
			}
			if (!dev->sme.data_key_valid)
				return false;		/* no TK yet -> core path */

			if (dev->rx_ccmp_scratch &&
			    len <= dev->rx_ccmp_scratch_sz) {
				decbuf = dev->rx_ccmp_scratch;
			} else {
				decbuf = kmalloc(len, GFP_ATOMIC);
				if (!decbuf) {
					ndev->stats.rx_dropped++;
					atomic_inc(&dev->rx_nd_drop_kmalloc);
					return true;	/* consumed (dropped) */
				}
				decbuf_alloc = true;
			}
			/* Crypto + MIC verify first; pass rp=NULL so PN replay is
			 * checked read-only here (before BA reorder) and committed on
			 * in-order delivery in rf_2a4m1_rx_deliver_skb(). */
			{
				bool is_mcast = is_multicast_ether_addr(data + 4);
				u8 cipher = is_mcast ? dev->sta_group_cipher :
					    rf_2a4m1_sme_pairwise_cipher(&dev->sme);
				const u8 *key = is_mcast ? dev->sme.gtk :
						dev->sme.installed_tk;

				if (tdls_idx >= 0) {
					u8 tpk[16];
					bool have_tpk = false;

					spin_lock_bh(&dev->tdls_lock);
					if (dev->tdls_peers[tdls_idx].used &&
					    dev->tdls_peers[tdls_idx].tpk_valid) {
						memcpy(tpk, dev->tdls_peers[tdls_idx].tpk, 16);
						have_tpk = true;
					}
					spin_unlock_bh(&dev->tdls_lock);
					if (!have_tpk) {
						r = -1;
					} else {
						spin_lock_bh(&dev->tdls_lock);
						r = rf_2a4m1_ccmp_decrypt_rx(
							data, len, hdrlen, tpk,
							decbuf, len, &rx_pn,
							&dev->tdls_peers[tdls_idx].rx_replay);
						spin_unlock_bh(&dev->tdls_lock);
						memzero_explicit(tpk, sizeof(tpk));
					}
				} else if (cipher == RF_2A4M1_PMF_CIPHER_GCMP128)
					r = rf_2a4m1_gcmp_decrypt_rx(data, len, hdrlen,
								     key, decbuf, len,
								     &rx_pn, NULL);
				else if (cipher == RF_2A4M1_PMF_CIPHER_GCMP256)
					r = rf_2a4m1_gcmp256_decrypt_rx(data, len, hdrlen,
									key, decbuf, len,
									&rx_pn, NULL);
				else
					r = rf_2a4m1_ccmp_decrypt_rx(data, len, hdrlen,
								     key, decbuf, len,
								     &rx_pn, NULL);
				if (r >= 0 && !is_mcast && tdls_idx < 0) {
					unsigned int tid = rf_2a4m1_pn_replay_tid(data);

					if (!rf_2a4m1_pn_replay_ok(&dev->sme.data_rx_replay,
								   tid, rx_pn)) {
						r = RF_2A4M1_CCMP_RX_E_REPLAY;
					} else {
						rx_pn_tid = (u8)tid;
						rx_has_pn = true;
					}
				}
			}
			if (r < 0) {
				dev_dbg(dev->dev, "ccmp rx drop (%s)\n",
					r == RF_2A4M1_CCMP_RX_E_REPLAY ?
						"replay/old PN" : "MIC/malformed");
				ndev->stats.rx_dropped++;
				ndev->stats.rx_errors++;
				atomic_inc(&dev->rx_nd_drop_ccmp);
				/*
				 * DUMP THE ARTIFACT, bounded to the first few. The
				 * AAD/nonce construction reads correct against
				 * §12.5.3.3.3-4 (QoS masked to TID, FC[0]&0x8f for
				 * data, SC&0x0f, A4 conditional), so the suspicion
				 * moves from HOW the AAD is built to WHAT it is built
				 * FROM. Printing the header, the CCMP header (whence
				 * the PN) and the trailing MIC lets the AAD and nonce
				 * be reconstructed off-box and checked against the
				 * standard, rather than reasoned about.
				 */
				if (atomic_inc_return(&dev->rx_mic_dumped) <= 3)
					dev_info(dev->dev,
						 "ccmp MIC reject #%d: hw_dec=%d len=%u hdrlen=%u qos=%d fc=%02x%02x | hdr+ccmp=%32ph | tail16=%16ph\n",
						 atomic_read(&dev->rx_mic_dumped),
						 hw_decrypted, len, hdrlen,
						 ieee80211_is_data_qos(fc),
						 data[0], data[1],
						 data,
						 len >= 16 ? data + len - 16 : data);
				/* WHICH rejection: a replay/PN verdict and a MIC
				 * verdict are different defects in different code.
				 * The distinction already existed here -- but only
				 * inside a dev_dbg, which is compiled out, so the
				 * one bit that names the bug was the one bit not
				 * kept. */
				if (r == RF_2A4M1_CCMP_RX_E_REPLAY)
					atomic_inc(&dev->rx_nd_ccmp_replay);
				else
					atomic_inc(&dev->rx_nd_ccmp_mic);
				if (decbuf_alloc)
					kfree(decbuf);
				return true;		/* consumed (dropped) */
			}
			body     = decbuf;
			body_len = (u16)r;
ap_sw_decrypted:
			;
		}
	} else {
		body     = data + hdrlen;
		body_len = len - hdrlen;
	}

	if (is_amsdu) {
		struct rf_2a4m1_amsdu_reader ar;
		rf_2a4m1_mac_addr sub_da, sub_sa;
		const u8 *msdu;
		u16 msdu_len;
		bool any_ok = false;

		if (rx_has_pn)
			rf_2a4m1_pn_replay_commit(&dev->sme.data_rx_replay,
						  rx_pn_tid, rx_pn);
		ar.buf = body;
		ar.len = body_len;
		ar.pos = 0;
		while (rf_2a4m1_amsdu_read_next(&ar, &sub_da, &sub_sa,
						&msdu, &msdu_len)) {
			u16 sub_etype, sub_plen;
			struct sk_buff *sub_skb;
			u8 *sub_eth;

			if (msdu_len < 8 ||
			    msdu[0] != 0xaa || msdu[1] != 0xaa || msdu[2] != 0x03)
				continue;
			sub_etype = ((u16)msdu[6] << 8) | msdu[7];
			/* CVE-2020-24588: never accept EAPOL inside an A-MSDU. */
			if (sub_etype == ETH_P_PAE)
				continue;
			/* a station sends in its own name only, and once its port is open */
			if (ap_idx >= 0 && (!dev->ap_sta_auth[ap_idx] ||
					    !ether_addr_equal(sub_sa.a, hdr->addr2)))
				continue;
			sub_plen = msdu_len - 8;
			sub_skb = netdev_alloc_skb(ndev, ETH_HLEN + sub_plen);
			if (!sub_skb) {
				ndev->stats.rx_dropped++;
				atomic_inc(&dev->rx_nd_drop_skb);
				continue;
			}
			sub_eth = skb_put(sub_skb, ETH_HLEN);
			memcpy(sub_eth, sub_da.a, ETH_ALEN);
			memcpy(sub_eth + ETH_ALEN, sub_sa.a, ETH_ALEN);
			sub_eth[2 * ETH_ALEN]     = msdu[6];
			sub_eth[2 * ETH_ALEN + 1] = msdu[7];
			if (sub_plen)
				skb_put_data(sub_skb, msdu + 8, sub_plen);
			any_ok = true;
			if (ap_idx >= 0 && !rf_2a4m1_ap_forward(dev, sub_skb)) {
				kfree_skb(sub_skb);
				continue;
			}
			memset(sub_skb->cb, 0, sizeof(struct rf_2a4m1_rx_cb));
			rf_2a4m1_rx_deliver_skb(dev, sub_skb);
		}
		if (!any_ok)
			ndev->stats.rx_dropped++;
		if (decbuf_alloc)
			kfree(decbuf);
		return true;
	}

	if (body_len < 8)			/* need LLC/SNAP (6) + ethertype (2) */
		goto to_core;			/* e.g. QoS-Null: no payload -> core */

	/* 802.11s Mesh Data carries a 6-byte Mesh Control header (+ 6/12 B AE)
	 * right before LLC/SNAP when QoS Control Mesh Control Present is set. */
	if (ndev->ieee80211_ptr &&
	    ndev->ieee80211_ptr->iftype == NL80211_IFTYPE_MESH_POINT &&
	    ieee80211_is_data_qos(fc) &&
	    (ieee80211_get_qos_ctl(hdr)[1] & 0x01)) {
		unsigned int mc_len = 6u;
		u8 ae = body[0] & 0x03;

		if (ae == 1)
			mc_len += 6u;
		else if (ae == 2)
			mc_len += 12u;
		else if (ae == 3)
			goto to_core;
		if (body_len < mc_len + 8u)
			goto to_core;
		body += mc_len;
		body_len -= mc_len;
	}

	snap = body;
	/* RFC1042 / bridge-tunnel LLC-SNAP: AA-AA-03, ethertype at [6..7]. */
	if (snap[0] != 0xaa || snap[1] != 0xaa || snap[2] != 0x03)
		goto to_core;			/* non-SNAP data -> core path */
	ethertype = ((u16)snap[6] << 8) | snap[7];

	/* DIAG: bounded log of every deframed data frame -- ethertype (0x0800 =
	 * IPv4 -> a DHCP OFFER lives here), DA class (bcast/mcast/ucast), and the
	 * HW-decrypt verdict, so an L3 stall can be pinned to "no OFFER arrived" vs
	 * "OFFER arrived and was mis-deframed". */
	{
		static atomic_t diag_n = ATOMIC_INIT(0);

		if (atomic_inc_return(&diag_n) <= 40)
			dev_info(dev->dev,
				 "rxdiag deframe: ethertype=0x%04x da=%pM %s prot=%d hwdec=%d bodylen=%u snap8=%*ph\n",
				 ethertype, ieee80211_get_DA(hdr),
				 is_broadcast_ether_addr(ieee80211_get_DA(hdr)) ? "BCAST" :
				 is_multicast_ether_addr(ieee80211_get_DA(hdr)) ? "MCAST" : "ucast",
				 ieee80211_has_protected(fc), hw_decrypted, body_len,
				 (int)min_t(unsigned int, 12u, body_len), snap);
	}

	/*
	 * DIAG: uncapped detector for an inbound DHCP server->client reply (OFFER
	 * or ACK) -- IPv4 (0x0800) UDP with source port 67 (bootps).  This is the
	 * decisive "did an OFFER arrive at all" datum, and it deliberately survives
	 * the general 40-entry deframe cap above (DHCP replies are rare, so an
	 * unbounded log here cannot flood) so it is seen across the WHOLE DHCP retry
	 * window.  Logs the DA class (a broadcast OFFER lands here group-decrypted;
	 * a unicast OFFER pairwise-decrypted) + the decrypt verdict, so a stall
	 * splits "no OFFER inbound (the AP drops our DISCOVER on decrypt)" from
	 * "OFFER arrived and was delivered (the client/route is the issue)".
	 */
	if (ethertype == ETH_P_IP && body_len >= 8 + 20 + 8) {
		const u8 *ip = snap + 8;
		unsigned int ihl = (unsigned int)(ip[0] & 0x0f) * 4;

		if ((ip[0] >> 4) == 4 && ip[9] == 17 /* IPPROTO_UDP */ &&
		    ihl >= 20 && body_len >= 8 + ihl + 8) {
			const u8 *udp = ip + ihl;
			u16 sport = get_unaligned_be16(udp);
			u16 dport = get_unaligned_be16(udp + 2);
			u16 ip_tot = get_unaligned_be16(ip + 2);	/* IP total_length */
			u16 avail  = body_len - 8;			/* delivered after SNAP */

			if (sport == 67 || dport == 68) {
				atomic_inc(&dev->rx_dhcp_reply);
				dev_info(dev->dev,
					 "rxdhcp: DHCP reply IN da=%pM %s prot=%d hwdec=%d udp %u->%u ip_total_len=%u avail=%u %s -- an OFFER/ACK reached the driver\n",
					 ieee80211_get_DA(hdr),
					 is_broadcast_ether_addr(ieee80211_get_DA(hdr)) ? "BCAST" :
					 is_multicast_ether_addr(ieee80211_get_DA(hdr)) ? "MCAST" : "ucast",
					 ieee80211_has_protected(fc), hw_decrypted,
					 sport, dport, ip_tot, avail,
					 ip_tot <= avail ? "FULL" : "TRUNCATED");
			}
		}
	}

	/*
	 * Station mode keeps EAPOL on the in-driver SME. The first 4-way is in the
	 * clear and goes there as it is; a rekey comes encrypted, and the SME gets
	 * the plaintext. An AP hands EAPOL to the netdev: hostapd owns the 4-way
	 * and reads it with a packet socket.
	 */
	if (ethertype == ETH_P_PAE) {
		bool ap = ndev->ieee80211_ptr &&
			  rf_2a4m1_iftype_is_ap(ndev->ieee80211_ptr->iftype) &&
			  dev->ap_up;

		if (!ap && !ieee80211_has_protected(fc))
			goto to_core;
		if (!ap) {
			/* Under the group key any member could have written it. */
			if (!is_multicast_ether_addr(hdr->addr1)) {
				if (rx_has_pn)
					rf_2a4m1_pn_replay_commit(&dev->sme.data_rx_replay,
								  rx_pn_tid, rx_pn);
				rf_2a4m1_sta_eapol_rx(dev, hdr, snap, body_len);
			}
			if (decbuf_alloc)
				kfree(decbuf);
			return true;
		}
		{
			static atomic_t ap_eapol_n = ATOMIC_INIT(0);

			if (atomic_inc_return(&ap_eapol_n) <= 16)
				dev_info(dev->dev,
					 "ap eapol rx sa=%pM len=%u\n",
					 ieee80211_get_SA(hdr), len);
		}
	}

	/*
	 * On a protected link only EAPOL may arrive in the clear. The station's EAPOL went to the
	 * core above; the AP's goes to hostapd. Anything else unencrypted was not sent by a peer
	 * that holds the key.
	 */
	if (!ieee80211_has_protected(fc) && !hw_decrypted &&
	    ethertype != ETH_P_PAE &&
	    (dev->ap_up ? dev->ap_protected : dev->sta_protected)) {
		ndev->stats.rx_dropped++;
		return true;
	}
	if (ap_idx >= 0 && ethertype != ETH_P_PAE && !dev->ap_sta_auth[ap_idx]) {
		ndev->stats.rx_dropped++;
		if (decbuf_alloc)
			kfree(decbuf);
		return true;
	}

	payload = snap + 8;
	plen = body_len - 8;
	da = ieee80211_get_DA(hdr);
	sa = ieee80211_get_SA(hdr);

	skb = netdev_alloc_skb(ndev, ETH_HLEN + plen);
	if (!skb) {
		ndev->stats.rx_dropped++;
		atomic_inc(&dev->rx_nd_drop_skb);
		if (decbuf_alloc)
			kfree(decbuf);
		return true;			/* consumed (dropped) -- not to core */
	}
	eth = skb_put(skb, ETH_HLEN);
	memcpy(eth, da, ETH_ALEN);			/* dest */
	memcpy(eth + ETH_ALEN, sa, ETH_ALEN);		/* source */
	eth[2 * ETH_ALEN]     = snap[6];		/* ethertype, network order */
	eth[2 * ETH_ALEN + 1] = snap[7];
	if (plen)
		skb_put_data(skb, payload, plen);	/* copies out of body */

	if (decbuf_alloc)
		kfree(decbuf);			/* plaintext now owned by the skb */
	if (ap_idx >= 0 && !rf_2a4m1_ap_forward(dev, skb)) {
		kfree_skb(skb);
		return true;
	}

	{
		struct rf_2a4m1_rx_cb *cb = (struct rf_2a4m1_rx_cb *)skb->cb;

		memset(cb, 0, sizeof(*cb));
		cb->pn = rx_pn;
		cb->tid = rx_pn_tid;
		cb->has_pn = rx_has_pn ? 1 : 0;
	}

	/* Recipient A-MPDU Block Ack reorder (STA unicast QoS data only).
	 * Called under dev->sme_lock. */
	if (rf_2a4m1_rx_ba_reorder && !dev->ap_up &&
	    ieee80211_is_data_qos(fc) &&
	    ether_addr_equal(hdr->addr1, dev->macaddr.a)) {
		u8 tid = ieee80211_get_qos_ctl(hdr)[0] & 0x0f;
		u16 sn = le16_to_cpu(hdr->seq_ctrl) >> 4;

		if (tid < RF_2A4M1_BA_TIDS) {
			int brc = rf_2a4m1_sme_ba_rx_data(&dev->sme, tid, sn);

			if (brc == RF_2A4M1_S8021X_ERR_REJECTED) {
				atomic_inc(&dev->rx_ba_dup);
				kfree_skb(skb);
				return true;
			}
			if (brc == RF_2A4M1_S8021X_OK) {
				u16 rel[RF_2A4M1_BA_HOLD];
				u8 slot = (u8)(sn & (RF_2A4M1_BA_HOLD - 1));
				size_t n;

				atomic_inc(&dev->rx_ba_in);
				if (dev->ba_hold[tid][slot]) {
					atomic_inc(&dev->rx_ba_evict);
					rf_2a4m1_rx_deliver_skb(dev,
						dev->ba_hold[tid][slot]);
				}
				dev->ba_hold[tid][slot] = skb;
				dev->ba_hold_at[tid][slot] = jiffies;
				n = rf_2a4m1_sme_ba_rx_released(&dev->sme, rel,
								RF_2A4M1_BA_HOLD);
				rf_2a4m1_ba_deliver_released(dev, tid, rel, n);
				if (rf_2a4m1_sme_ba_rx_pending(&dev->sme) > 0)
					schedule_delayed_work(&dev->ba_ro_work,
						msecs_to_jiffies(RF_2A4M1_BA_TIMEOUT_MS));
				else
					cancel_delayed_work(&dev->ba_ro_work);
				return true;
			}
		}
	}

	rf_2a4m1_rx_deliver_skb(dev, skb);
	return true;

to_core:
	/*
	 * Not bridged (non-SNAP / EAPOL / too short).  The core (SME) owns it, so
	 * hand the ORIGINAL frame back by returning false; free the CCMP scratch.
	 */
	if (decbuf_alloc)
		kfree(decbuf);
	return false;
}

static void rf_2a4m1_rx_process_seg(struct rf_2a4m1_dev *dev,
				    u8 *seg, u16 seg_len);
static void rf_2a4m1_ap_ps_note(struct rf_2a4m1_dev *dev, const u8 *data,
				u16 len);
/* Defined further down, beside the AP TX funnel they serve. Both are called from
 * rf_2a4m1_ap_ps_note(), which is where a frame's Frame Control — and so its
 * PwrMgt bit, and whether it is a PS-Poll at all — is in reach. */
static int rf_2a4m1_ap_data_tx_send(struct rf_2a4m1_dev *dev, const u8 *eth,
				     unsigned int eth_len, u8 status_pktid,
				     bool more,
				     const struct rf_2a4m1_ap_ps_txinfo *txi);
/*
 * Guards dev->ap_sta_ps[] and dev->ap_grp, the objects they point to, and rf_2a4m1_ap_ps_dev.
 * The TX path (softirq), rx_work, the AP delayed works and the cfg80211 ops all use them, and
 * the cfg80211 ops free them. Nothing sleeps under it. Order: this lock, then ap_txrec_lock.
 */
static DEFINE_SPINLOCK(rf_2a4m1_ap_ps_lock);
static void rf_2a4m1_ap_ps_drain(struct rf_2a4m1_dev *dev, int idx, bool all, u8 kind);
static void rf_2a4m1_ap_ps_arm_retry(struct rf_2a4m1_dev *dev);
static void rf_2a4m1_ap_grp_drain(struct rf_2a4m1_dev *dev, const char *why);
static void rf_2a4m1_ap_grp_arm_dtim(struct rf_2a4m1_dev *dev);
/* The ARP counters' recognisers are defined down by the TX decision and used up in the
 * RX hook: declared here so the RX side does not fall through to an implicit
 * declaration, which would silently give the received-frame form the wrong signature. */
static void rf_2a4m1_ap_arp_note_tx(struct rf_2a4m1_dev *dev, u16 ethertype,
				    const u8 *eth, unsigned int eth_len);
static void rf_2a4m1_ap_arp_note_rx(struct rf_2a4m1_dev *dev, const u8 *d,
				    u32 len);

/*
 * RX bottom half, in PROCESS context: drain the queued segments and deliver
 * them to the core. Sleeping is legal here, which is the whole point -- the
 * core answers a frame by calling sleeping HAL ops straight back down.
 */
static void rf_2a4m1_rx_work(struct work_struct *work)
{
	struct rf_2a4m1_dev *dev = container_of(work, struct rf_2a4m1_dev,
						rx_work);
	struct sk_buff *skb;

	while ((skb = skb_dequeue(&dev->rx_queue))) {
		if (dev->state != RF_2A4M1_STATE_REMOVING)
			rf_2a4m1_rx_process_seg(dev, skb->data, skb->len);
		kfree_skb(skb);
	}
	rf_2a4m1_rx_up_flush(dev);
}

/* RX URB completion (softirq): walk every DMA segment the transfer aggregated,
 * queue each for the process-context worker, then re-arm the URB. */

/* The segment byte layout, once, from the HAL's mt7601u_usb_rx_unwrap():
 *
 *	seg+0  le32 front DMA word; the walk reads its low 16 bits as dlen
 *	seg+4  RXWI, 28 bytes (RF_2A4M1_MT_RXWI_OFF_* into it)
 *	seg+32 payload, dlen - 28 bytes, 4-padded
 *	then   a trailing 4-byte FCE word, so a well-formed segment is 8 + dlen bytes.
 *
 * The two offsets this file does not already name are mirrored here with their canonical source
 * beside them, the way mt7601u_hal.h mirrors `struct mt7601u_rxwi`: MT_DMA_HDR_LEN and
 * MT7601U_RXWI_SIZE. The fields printed are exactly the ones THIS driver's datapath branches on --
 * frag/snr/ant and CRCERR/AMPDU are deliberately absent because nothing in this file consumes them,
 * and an instrument that prints unbranched-on fields invites a reading with no consequence.
 *
 * `seg` is the URB buffer, read only within the `avail` bytes known present: for the break class the
 * descriptor is exactly the thing that is broken, so its RXWI may be garbage -- but garbage read in
 * bounds is still the field the chip wrote. */
#define RXCAP_DMA_HDR_LEN	4u	/* MT_DMA_HDR_LEN */
#define RXCAP_RXWI_SIZE		28u	/* MT7601U_RXWI_SIZE (= struct mt7601u_rxwi) */
/* phN's ceiling. The head row never prints more than this whatever `avail` says.
 */
#define FCE_HEAD_WINDOW		64
/* The trailing FCE dword's own fields, mirrored the same way the two above are mirrored -- this file is
 * not the only copy of these numbers in the tree and a name remembered from the core header is a drift
 * risk, so each carries its canonical source beside it. MT_RXD_INFO_LEN / MT_RXD_INFO_TYPE are the
 * in-kernel include/linux/mt7601u/dma.h:88, :92 masks, mirrored in the HAL,
 * and they are the fields upstream reads out of the trailer: mt7601u_rx_process_seg() takes
 * `fce_info = get_unaligned_le32(data + seg_len - MT_FCE_INFO_LEN)`
 * (drivers/net/wireless/mediatek/mt7601u/dma.c:87) and then asks
 * FIELD_GET(MT_RXD_INFO_TYPE, fce_info) whether the FCE calls the segment a packet at all
 * (drivers/net/wireless/mediatek/mt7601u/dma.c:99-101,
 * "Error: RX path seen a non-pkt urb"). RXCAP_FCE_MIN_SEG is the core's own `min_seg` --
 * MT_DMA_HDRS + MT7601U_RXWI_SIZE + MT_DMA_FCE_LEN -- below which
 * the position off + 8 + dlen - 4 is inside the RXWI and is not a trailer at all. */
#define RXCAP_RXD_INFO_LEN_MASK		0x00003fffu	/* GENMASK(13,0): the FCE's own byte count */
#define RXCAP_RXD_INFO_TYPE_SHIFT	30u		/* GENMASK(31,30): the FCE's type */
#define RXCAP_RXD_INFO_TYPE_MASK	0xc0000000u
#define RXCAP_RXD_TYPE_PKT		0u		/* upstream's test is `type == 0` for a packet */
#define RXCAP_FCE_MIN_SEG		40u		/* 8 + 28 + 4, the core's min_seg */
/* IT-274 (option 1): the DELIVERED tail, the second word on the same row.
 *
 * `fce=` above is the dword at the END OF THE EXTENT THE FRONT WORD CLAIMS, and on the IT-273 pair that
 * position was outside the transfer for every single break record -- 12 of 12 `fce=UNAVAILABLE why=past-urb`
 * across all seven harvested phases (audit 2026-11-17-widening-… §At a glance), because the claimed extent is
 * 29-60 kB inside a URB of 828-1388 bytes. Asking the suspect word where its trailer lives returns an address
 * the URB never delivered, so no amount of adjudication can read it: the position is a function of the very
 * quantity under suspicion.
 *
 * The second word asks the TRANSFER instead: the last dword inside what actually arrived, at
 * `seg + have - 4` with `have = urb_actual - off` taken from the completion callback. Its bound is structural
 * -- `off + have == urb_actual`, so the read lies in [off, urb_actual) by construction, never by a limit a
 * `u32` cannot fail (the IT-270c class).
 * RXCAP_TAIL_MIN_DELIVERED refuses it when the delivered extent is shorter than a segment -- 8 of DMA header +
 * 28 of RXWI + 4 -- because then that dword sits inside the header/RXWI and is the tail of nothing; it is
 * printed as `tail=UNAVAILABLE why=below-min-delivered` rather than as a value.
 *
 * Same endianness and the same two fields as `fce=` (get_unaligned_le32, the LEN/TYPE masks above), so the
 * reader compares like with like: `tlen` vs the front word's `dlen` is the IT-274 discriminator, and the
 * accepted class's `tlen`/`dlen` pair is its own control on the same relation. */
#define RXCAP_TAIL_MIN_DELIVERED	RXCAP_FCE_MIN_SEG
/* IT-275: the gap between the two reads of the SAME tail dword, in microseconds, taken INSIDE the
 * completion callback and BEFORE the URB is resubmitted (`rf_2a4m1_rx_complete` hands the buffer back at
 * :7293-7295). It is a constant, not a knob: the reader refuses a row whose printed `recheck_us` differs
 * from it, so a record cannot choose its own delay and the comparison is the same comparison on every
 * record. A workqueue re-read after the callback is rejected because after resubmit the host controller
 * may be refilling that very buffer, so "the bytes changed" would only prove the ring works.
 *
 * The cost is named rather than denied (§4 of the same file): at 200 us a printed break record it is
 * 0.2 ms x the break population in softirq, bounded for the accepted class by RF_2A4M1_FCE_CTL_MAX
 * (256 x 200 us = 51 ms a boot) by a constant, and the reader prints the total (`IT275_DELAY_US`). */
#define IT275_RECHECK_US		200u
/* IT-273: the accepted class's CONTROL sample -- one record in SAMPLE gets the fourth row, at most MAX rows
 * a boot. Not an economising: the head row only carries the trailer for a frame that fits in 64 bytes, and
 * on the banked IT-271c pair that was 2 readable trailers of 44 accepted records, so a control read out of
 * the head row alone cannot meet the pre-registered control floor (20 a boot) and the pair would come back
 * UNEVALUABLE for want of a control nobody printed. 8192/40 = 204 rows ~ 30 kB, 0.3% of the ring; printing
 * all of them is 5.3 MB and the console gate refuses the round before VBUS.
 */
#define RF_2A4M1_FCE_CTL_SAMPLE		40u
#define RF_2A4M1_FCE_CTL_MAX		256u

/* ---- IT-277 §2 + §3(a): a control that can speak, and an observable that can move ------------------
 * Both come out of PRE-REGISTRATION-it277.txt, and both exist because the last two rounds died on the
 * same thing: §3 step 2's control refused IT-275 (the accepted class asserted the bit on 0 of 61 rows --
 * but that word was never an ownership bit, IT-276 read it as the rxinfo IP-sum flag), and every
 * observable IT-274/IT-275 put on a BREAK record was a read of bytes this transfer had already completed
 * -- a tautology wearing a verdict, because USB forbids anyone but the host from touching the buffer
 * once the transfer is done.
 *
 * IT277_CANARY_WORD is painted over the WHOLE RX buffer immediately before EVERY usb_submit_urb(), by
 * exactly the argument the in-tree driver makes for its own poison fill -- drivers/net/usb/plusb.c:16
 * "We keep reusing the URB and buffer, so the data from the last transfer isn't reusable, and the
 * transfer buffer may be reused by other parts of the host controller driver ... we fill it with a
 * constant, so that bad code on the device (or in between us and it) can't trick the host into reading
 * uninitialized memory."
 *
 * It is the only host-written quantity in the artifact that USB lets the DEVICE change: bytes inside
 * urb->actual_length are this transfer's by the core's own semantics, so they cannot move (that is why
 * tail2= was retired), and bytes outside it were never delivered to the host, so the only way they are
 * ever non-canary is if the device DMA'd them -- or if a PREVIOUS transfer's paint is still there, which
 * is what the regions below tell apart. It is painted only while the capture is armed (rf2a4m1_rxcap), so
 * an unarmed module pays nothing and no production path changes.
 *
 * Three regions, read in the completion callback before the buffer goes back, each with its OWN bound and
 * each with a name (a quantity with no name is how IT-275's own= ended up adjudicating an IP checksum
 * flag): can_front= seg+0..3, the word that carries the length the walk obeyed; can_rxwi= seg+4..31, the
 * 28-byte RXWI whose zero[3] the in-tree driver alone in the tree tests for descriptor validity
 * (dma.c:97-98); can_beyond= the span the descriptor claimed and the transfer did not deliver, bounded by
 * the allocation (below-buffer / beyond-buffer are named separately, never silently skipped) and by
 * IT277_PROBE_MAX so a claimed 0x3fff costs one 4 kB probe.
 */
#define IT277_CANARY_WORD		0xCA5CA5E5u
#define IT277_PROBE_MAX			4096u
/* The trio's offset inside the RXWI: struct mt7601u_rxwi's `u8 unknown; u8 zero[3]; u8 snr;` is
 * drivers/net/wireless/mediatek/mt7601u/mac.h:32-36, and the in-kernel MT_RXWI_OFF_SNR 16 pins it -- the
 * trio is SNR-3..SNR-1, so at struct offset 13 and, with the RXWI starting at seg+4 (dma.c:90 `data +=
 * MT_DMA_HDR_LEN`, :93 `rxwi = (struct mt7601u_rxwi *) data`), at ABSOLUTE seg+17, 18, 19. IT-276 first
 * wrote seg+13..15 from the struct base and called it absolute; the correction is registered in the
 * mediatek audit and both this define and the reader's ZERO_OFFS are the corrected addresses. */
#define RXCAP_RXWI_OFF_ZERO		13u
/* Control 1's guard: the trio is inside the RXWI, so it may be read exactly when the RXWI is. One guard,
 * the same `DMA header + RXWI` bound the rxinfo print already uses -- not one guard per byte. */
#define RXCAP_RXWI_MIN_DELIVERED	(RXCAP_DMA_HDR_LEN + RXCAP_RXWI_SIZE)

/* The canary byte a buffer position should hold if nothing wrote over it. Byte-wise, deliberately: the
 * fill is word-grained from byte 0 of the ALLOCATION, and a segment's `off` need not be word-aligned
 * (dma_len is a u16 and the walk advances off by 8+dlen), so a word compare would call a correctly
 * painted byte corrupt at any off that is not a multiple of 4. */
static u8 rf_2a4m1_rxcap_canary_byte(u32 buf_off)
{
	return (u8)(IT277_CANARY_WORD >> (8 * (buf_off & 3)));
}

/* Every byte of [start,end) still painted, i.e. untouched by any device since the fill. */
static bool rf_2a4m1_rxcap_canary_intact(const u8 *buf, u32 start, u32 end)
{
	u32 j;

	for (j = start; j < end; j++)
		if (buf[j] != rf_2a4m1_rxcap_canary_byte(j))
			return false;
	return true;
}

/* Paint the whole receive buffer. Called at the initial submit and at EVERY resubmit, in the completion
 * callback before the URB goes back, so the state a record's canary fields report is the state this
 * transfer was submitted in. 32 KiB of stores in softirq, ~3 us on the board: §4 of
 * PRE-REGISTRATION-it277.txt prices it, and unlike IT-275's udelay it is not paid per printed record. */
static void rf_2a4m1_rxcap_canary_fill(struct rf_2a4m1_rx_urb *rx)
{
	__le32 *w = (__le32 *)rx->buf;
	u32 i, len = rx->urb->transfer_buffer_length, n = len / 4;

	if (!rf2a4m1_rxcap)
		return;
	for (i = 0; i < n; i++)
		w[i] = cpu_to_le32(IT277_CANARY_WORD);
	/* Dead in the round (the allocation is 32768, a multiple of 4), kept because a buffer size that
	 * stops being a multiple of 4 must not leave the last bytes unpainted and unreported. */
	for (i = 4 * n; i < len; i++)
		rx->buf[i] = rf_2a4m1_rxcap_canary_byte(i);
}

static void rf_2a4m1_rxcap_seg(struct rf_2a4m1_dev *dev, const char *cls, const u8 *seg,
			       u32 urb_actual, u32 off, u16 dlen, u32 avail,
			       const char *why)
{
	const u8 *rxwi = seg + RXCAP_DMA_HDR_LEN;
	u32 front, rxinfo = 0, ctl = 0, mpdu = 0;
	u16 rate = 0;
	u8 gain = 0;

	if (avail < 4)
		return;
	/* The walk cannot reach this function with `off` past what the URB delivered -- its loop condition is
	 * `off + 8 <= urb_actual`. The print does not rely on that: `avail` is computed by the CALLER as
	 * `min_t(u32, 64u, urb_actual - off)`, and that subtraction wraps if it is ever called from somewhere
	 * else, handing the head row a width of 64 on a buffer with nothing behind it. A bound the print
	 * asserts is a bound that survives the next edit to the caller.
	 */
	if (off >= urb_actual)
		return;
	front = get_unaligned_le32(seg);
	dev_err(dev->dev,
		"rxcap: %s urb_actual=%u off=%u dlen=0x%04x slen=%u front=0x%08x why=%s\n",
		cls, urb_actual, off, dlen,
		(u32)MT_DMA_HDRS + dlen, front, why);

	/* The first 64 bytes: the front word, the whole RXWI and the first payload bytes.
	 *
	 * %*phN consumes TWO varargs -- an int WIDTH and then the POINTER. Passing only `seg` made the
	 * width `seg` and took the pointer from whatever followed in the register window, so hex_string()
	 * dereferenced a garbage address and the first armed segment oopsed in interrupt: the IT-270
	 * ours boot (pmf9sb151) died with "Kernel panic - not syncing: Oops: Fatal exception in
	 * interrupt", hex_string+0xa0/0x128 under rf_2a4m1_rxcap_seg+0x70/0xf8. `avail` is already
	 * min(64, urb->actual_length - off) at BOTH call sites, so the width and the bound are the same
	 * number and nothing here reads past what the URB actually delivered. */
	dev_err(dev->dev, "rxcap: %s head avail=%u %*phN\n", cls, avail,
		avail > FCE_HEAD_WINDOW ? FCE_HEAD_WINDOW : (int)avail, seg);

	/* IT-273: the segment's trailing FCE dword -- the one quantity in this record that is NOT a
	 * rendering of the four bytes read at `off`.
	 *
	 * Why this word and not another: the walk takes the whole segment's extent from `dlen`, the low 16
	 * bits of the front word, so `dlen`, `slen` and `front` are three printings of the suspect bytes and
	 * the RXWI row decodes the 28 bytes behind them. The chip's own completion claim is the word at the
	 * END of the extent the front word asserts: upstream reads it as the FCE descriptor
	 * (mt7601u_rx_process_seg, drivers/net/wireless/mediatek/mt7601u/dma.c:87) and its LEN field is a
	 * SECOND length, produced by the FCE rather
	 * than read out of the buffer, while its TYPE is the FCE's verdict on whether what it just ended is a
	 * packet. A descriptor that was never completed for this transfer and a descriptor that was completed
	 * wrongly therefore separate on this word and on nothing else this instrument can reach -- which is
	 * the finding IT-272 §5 left as the one missing print.
	 *
	 * THE BOUND, and why it is not `avail`. `avail` is min(64, urb_actual - off), the head row's bound;
	 * this dword sits at seg + MT_DMA_HDRS + dlen - 4, which for every frame in the ladder is past 64.
	 * The read is allowed only when the ENTIRE segment the front word claims -- trailer included -- lies
	 * inside what the URB delivered: `off + MT_DMA_HDRS + dlen <= urb_actual`. `off` is inside that sum
	 * because the walk reaches off > 0 (`rf_2a4m1_rx_complete`, :7047): a guard on `8 + dlen <=
	 * urb_actual` alone would read past the end of the URB on every non-first segment, and this prints
	 * from the completion callback, so the fault is in interrupt -- exactly the class the %*phN width bug
	 * above cost a cold boot for (:6986). Below the core's `min_seg` there is no trailer at that
	 * position -- the dword would be inside the RXWI -- so it is refused by name rather than printed as
	 * though it were one.
	 *
	 * WHO GETS THE ROW, and why it is not "every segment". The break class always does -- that is the
	 * suspect population and the round's question. The accepted class does too, but SAMPLED (one record in
	 * RF_2A4M1_FCE_CTL_SAMPLE, at most RF_2A4M1_FCE_CTL_MAX rows a boot), and that sampling is a measured
	 * necessity rather than a economising: the rule refuses branch (a) unless the ACCEPTED class passes the
	 * same trailer test, and reading the accepted class's trailer out of the head row reaches only records
	 * whose whole frame fits in 64 bytes. On the banked IT-271c pair that is 2 readable of 44, 3 of 29, 2 of
	 * 40 -- the pre-registered control floor (20 a boot) is unreachable, and the pair would have booted,
	 * harvested and come back UNEVALUABLE for want of a control nobody printed. Printing every accepted
	 * segment instead is the other wrong answer: IT-271c kept 1442 (stock) / 1491 (ours) accepted records at
	 * rxcap=8192, and a fourth row on all of them is 8192 x 4 x 146.34 B x 1.10 = 5.3 MB into the 4 MiB
	 * `log_buf_len` ring the harvest reads, which this round's console gate (it271-console-budget.py)
	 * refuses as INFEASIBLE before VBUS. Sampling puts 204 rows, ~30 kB, 0.3% of the ring, where full
	 * printing puts 5.3 MB: the control exists either way, only one of the two leaves the round able to
	 * boot. The per-class pricing in that tool is what keeps this honest -- it costs accepted rows only for
	 * the sampled count, and an arm that priced all of them refuses the round.
	 *
	 * This is a named departure from the two rules above it: the word is not one the datapath branches on
	 * (our unwrap reads past it and never rejects on it, mt7601u_hal.c:456-458), and it is the bulk class
	 * the header comment above excludes. Both exceptions are the round's question rather than an oversight.
	 */
	{
		static atomic_t fce_ctl_seq;
		static atomic_t fce_ctl_printed;
		bool fce_row;

		if (strcmp(cls, "break") == 0) {
			fce_row = true;
		} else if ((atomic_inc_return(&fce_ctl_seq) % RF_2A4M1_FCE_CTL_SAMPLE) == 0 &&
			   atomic_read(&fce_ctl_printed) < RF_2A4M1_FCE_CTL_MAX &&
			   atomic_inc_return(&fce_ctl_printed) <= RF_2A4M1_FCE_CTL_MAX) {
			fce_row = true;
		} else {
			fce_row = false;
		}

		if (fce_row) {
			u32 have = urb_actual > off ? urb_actual - off : 0;
			u32 want = (u32)MT_DMA_HDRS + dlen - 4;
			bool tail_ok = have >= RXCAP_TAIL_MIN_DELIVERED;
			u32 tail = 0, ttype = 0, tlen = 0;
			char fcerep[72];

			/* The delivered tail first, because it is the word this round exists to get: bounded by
			 * the callback's own `have`, so a claimed extent of 60 kB cannot drag the read out of the
			 * URB. */
			if (tail_ok) {
				tail = get_unaligned_le32(seg + have - 4);
				ttype = (tail & RXCAP_RXD_INFO_TYPE_MASK) >> RXCAP_RXD_INFO_TYPE_SHIFT;
				tlen = tail & RXCAP_RXD_INFO_LEN_MASK;
			}

			/* The claimed-extent word, formatted into a fixed buffer of fixed vocabulary: the row is
			 * ONE print, and `%s` here never carries frame content. */
			if (dlen < RXCAP_FCE_MIN_SEG) {
				scnprintf(fcerep, sizeof(fcerep), "fce=UNAVAILABLE why=below-min-seg");
			} else if (want + 4 <= have) {
				u32 fce = get_unaligned_le32(seg + want);

				scnprintf(fcerep, sizeof(fcerep), "fce=0x%08x type=%u len=0x%04x", fce,
					  (fce & RXCAP_RXD_INFO_TYPE_MASK) >> RXCAP_RXD_INFO_TYPE_SHIFT,
					  fce & RXCAP_RXD_INFO_LEN_MASK);
			} else {
				scnprintf(fcerep, sizeof(fcerep), "fce=UNAVAILABLE why=past-urb");
			}

			if (tail_ok) {
				dev_err(dev->dev,
					"rxcap: %s fce off=%u dlen=0x%04x want=%u have=%u %s tail=0x%08x ttype=%u tlen=0x%04x\n",
					cls, off, dlen, want, have, fcerep, tail, ttype, tlen);
			} else {
				dev_err(dev->dev,
					"rxcap: %s fce off=%u dlen=0x%04x want=%u have=%u %s tail=UNAVAILABLE why=below-min-delivered\n",
					cls, off, dlen, want, have, fcerep);
			}

			/* IT-275: the two observables that separate the two causes the IT-274 C1 cross-tab is
			 * compatible with -- a completion word that IS this transfer's, written by an FCE that
			 * finished the segment under a front word that never got its length back, and a completion
			 * word left in the buffer by an EARLIER transfer that used the same ring slot.
			 *
			 * (i) own=: bit31 of the 32-bit DMA-header word the segment begins with, i.e. the top
			 * bit of byte 7, as DELIVERED IN THE URB. That is the host-received counterpart of the bit
			 * the vendor blob's own descriptor consumer tests before it believes any length
			 * (firmware frame-ring drain 0x3924: `lbi333 $r1, [$r6 + #7]`
			 * then `andi $lp, $r1, #0x80` then `beqz` -- transcribed in the IT-272 audit §2, which also
			 * records that the drain's OWN view of the bit is not host-observable from a completed URB).
			 * So `own=` is evidence about the bytes the host received for that DMA header and nothing
			 * else: no verdict in this round may be phrased as what the drain saw.
			 *
			 * (ii) tail2=: the same dword at `seg + have - 4`, re-read after IT275_RECHECK_US.
			 * A change between two reads of memory whose transfer has completed says someone is still
			 * writing it; stability plus an ownership bit that the vendor's consumer would accept says
			 * the word is this transfer's and the suspect is the front word.
			 *
			 * ONE GUARD PER FIELD, which is the §18 lesson kept: `own=` is bounded by the DMA header
			 * being inside what arrived (`have >= MT_DMA_HDRS`, which the walk's own loop
			 * condition already gives and the print does not rely on); `tail=`/`tail2=` share the single
			 * `have >= RXCAP_TAIL_MIN_DELIVERED` bound at one address, so they refuse together and never
			 * one without the other. Fields that have no value print UNAVAILABLE with a why the reader
			 * checks against the guard it names.
			 */
			{
				bool own_ok = have >= MT_DMA_HDRS;
				u32 own = 0, tail2 = 0, ttype2 = 0, tlen2 = 0;
				char ownrep[32], tailrep[64], tail2rep[64];

				if (own_ok)
					own = (get_unaligned_le32(seg + MT_DMA_HDRS - 4) &
					       BIT(31)) ? 1u : 0u;

				/* Both reads of the tail dword, or neither: one address, one bound, so the pair
				 * refuses together. A field with no value prints UNAVAILABLE and is never printed as a
				 * zero -- the shape that made the IT-274 artifact unreadable was a row carrying a value it
				 * had not read. */
				if (tail_ok) {
					scnprintf(tailrep, sizeof(tailrep), "tail=0x%08x ttype=%u tlen=0x%04x",
						  tail, ttype, tlen);
					udelay(IT275_RECHECK_US);
					tail2 = get_unaligned_le32(seg + have - 4);
					ttype2 = (tail2 & RXCAP_RXD_INFO_TYPE_MASK) >> RXCAP_RXD_INFO_TYPE_SHIFT;
					tlen2 = tail2 & RXCAP_RXD_INFO_LEN_MASK;
					scnprintf(tail2rep, sizeof(tail2rep),
						  "tail2=0x%08x ttype2=%u tlen2=0x%04x", tail2, ttype2, tlen2);
				} else {
					scnprintf(tailrep, sizeof(tailrep), "tail=UNAVAILABLE");
					scnprintf(tail2rep, sizeof(tail2rep), "tail2=UNAVAILABLE");
				}

				if (own_ok)
					scnprintf(ownrep, sizeof(ownrep), "own=%u", own);
				else
					scnprintf(ownrep, sizeof(ownrep), "own=UNAVAILABLE ownwhy=below-min-header");

				dev_err(dev->dev,
					"rxcap: %s it275 off=%u have=%u dlen=0x%04x %s recheck_us=%u tailwhy=%s %s %s\n",
					cls, off, have, dlen, ownrep, IT275_RECHECK_US,
					tail_ok ? "delivered" : "below-min-delivered", tailrep, tail2rep);
			}

			/* ---- IT-277 §2: Control 1, the descriptor-validity trio ---------------------
			 * `zero=0` says rxwi->zero[0..2] are clear, the one thing the in-tree driver demands of a
			 * descriptor before it believes ANY length read from it (dma.c:97-98). It is printed for the
			 * same population as the fce row -- every break record, the sampled accepted class -- because
			 * the control is the ACCEPTED class (§5: >= 20 readable rows a leg a boot): a control the
			 * definitely-completed class cannot speak is what refused IT-275.
			 *
			 * One guard, and it is the rxinfo print's own: the trio is inside the RXWI, so it is readable
			 * exactly when the RXWI is (`have >= 4 + 28`). Below that the row says so by name instead of
			 * printing a zero for a read that was never taken -- the shape that made the IT-274 artifact
			 * unreadable. */
			{
				bool z_ok = have >= RXCAP_RXWI_MIN_DELIVERED;
				bool z_clear = true;
				u32 zi;

				for (zi = 0; z_ok && zi < 3; zi++)
					if (seg[RXCAP_DMA_HDR_LEN + RXCAP_RXWI_OFF_ZERO + zi])
						z_clear = false;

				dev_err(dev->dev, "rxcap: %s zero off=%u have=%u zero=%s\n", cls, off, have,
					z_ok ? (z_clear ? "0" : "1")
					     : "UNAVAILABLE why=below-rxwi-present");
			}

			/* ---- IT-277 §3(a): the canary read back in three named regions ----------------
			 * Every field prints always, and a region with no value prints U (or N, for the beyond span
			 * when the descriptor claimed nothing past what arrived) with its reason in why=. The bounds
			 * are the reader's business: beyond_off/beyond_len are printed even when nothing was probed,
			 * so "0" can never be read as "probed and intact" -- §10 item 8.
			 *
			 * The reads are of the HOST's own buffer inside a 32768-byte allocation, which is why the
			 * bound is the allocation and not `have`: the whole point is to look at bytes the transfer
			 * did not deliver, and the only thing that makes such a read safe is that it is inside what
			 * kmalloc gave us. */
			{
				/* `seg` is the allocation's byte 0 plus `off`, so the buffer base is recovered here
				 * rather than threaded through the printer's signature: the canary's fill is
				 * word-grained from byte 0, so a region's expected bytes are stated ALLOCATION-relative
				 * and every comparison has to speak that frame. */
				const u8 *buf = seg - off;
				static const char *const it277_rep[] = {"0", "1", "U", "N"};
				bool f_ok = off + RXCAP_DMA_HDR_LEN <= RF_2A4M1_RX_BUF_SZ;
				bool r_ok = off + RXCAP_RXWI_MIN_DELIVERED <= RF_2A4M1_RX_BUF_SZ;
				u32 claimed = (u32)dlen + MT_DMA_HDRS;
				bool b_probe = claimed > have, b_ok = false;
				u32 bend = have, wl = 0;
				int fi, ri, bi;
				char why[48];

				if (b_probe) {
					bend = claimed < have + IT277_PROBE_MAX ? claimed
										: have + IT277_PROBE_MAX;
					b_ok = off + bend <= RF_2A4M1_RX_BUF_SZ;
				}

				fi = f_ok ? (rf_2a4m1_rxcap_canary_intact(buf, off,
						off + RXCAP_DMA_HDR_LEN) ? 1 : 0) : 2;
				ri = r_ok ? (rf_2a4m1_rxcap_canary_intact(buf, off + RXCAP_DMA_HDR_LEN,
								off + RXCAP_RXWI_MIN_DELIVERED) ? 1 : 0) : 2;
				if (!b_probe)
					bi = 3;
				else if (!b_ok)
					bi = 2;
				else
					bi = rf_2a4m1_rxcap_canary_intact(buf, off + have, off + bend) ? 1 : 0;

				why[0] = '\0';
				if (!f_ok || !r_ok)
					wl += scnprintf(why + wl, sizeof(why) - wl, "below-buffer");
				if (b_probe && !b_ok)
					wl += scnprintf(why + wl, sizeof(why) - wl, "%sbeyond-buffer",
							  wl ? "," : "");
				if (!b_probe)
					wl += scnprintf(why + wl, sizeof(why) - wl, "%snothing-claimed-beyond",
							  wl ? "," : "");
				if (!wl)
					scnprintf(why, sizeof(why), "none");

				dev_err(dev->dev,
					"rxcap: %s it277 off=%u have=%u dlen=0x%04x can_front=%s can_rxwi=%s can_beyond=%s beyond_off=%u beyond_len=%u why=%s\n",
					cls, off, have, dlen, it277_rep[fi], it277_rep[ri], it277_rep[bi],
					b_probe && b_ok ? have : 0u,
					b_probe && b_ok ? bend - have : 0u, why);
			}
		}
	}

	if (avail < RXCAP_DMA_HDR_LEN + RXCAP_RXWI_SIZE) {
		dev_err(dev->dev, "rxcap: %s rxinfo UNAVAILABLE avail=%u need=%u\n", cls, avail,
			RXCAP_DMA_HDR_LEN + RXCAP_RXWI_SIZE);
		return;
	}

	rxinfo = get_unaligned_le32(rxwi + MT_RXWI_OFF_RXINFO);
	ctl = get_unaligned_le32(rxwi + MT_RXWI_OFF_CTL);
	rate = get_unaligned_le16(rxwi + MT_RXWI_OFF_RATE);
	gain = rxwi[MT_RXWI_OFF_GAIN];
	mpdu = (ctl & MT_RXWI_CTL_MPDU_LEN_MASK) >> MT_RXWI_CTL_MPDU_LEN_SHIFT;

	/* One row, every field the datapath branches on. dec=0 means the chip did NOT hardware-decrypt
	 * this frame -- the IT-261 variable -- so it is printed with the error bits beside it rather
	 * than as a bare flag. */
	dev_err(dev->dev,
		"rxcap: %s rxinfo 0x%08x ctl 0x%08x rate 0x%04x gain %u dec %d icv %d mic %d l2pad %d mpdu %u\n",
		cls, rxinfo, ctl, rate, gain,
		!!(rxinfo & MT_RXINFO_DECRYPT), !!(rxinfo & MT_RXINFO_ICVERR),
		!!(rxinfo & MT_RXINFO_MICERR), !!(rxinfo & MT_RXINFO_L2PAD), mpdu);
}

static void rf_2a4m1_rx_complete(struct urb *urb)
{
	struct rf_2a4m1_rx_urb *rx = urb->context;
	struct rf_2a4m1_dev *dev = rx->dev;

	if (urb->status) {
		atomic_inc(&dev->rx_urb_errs);
		atomic_set(&dev->rx_urb_last_err, urb->status);
		/*
		 * Teardown is terminal; anything else is a transient transfer
		 * error and MUST be re-armed. A URB abandoned here never returns
		 * to the ring, so N such errors silently reduce RX to nothing --
		 * a permanent, invisible failure that looks like dead air.
		 */
		if (urb->status == -ENOENT || urb->status == -ESHUTDOWN ||
		    urb->status == -ECONNRESET)
			return;
		dev_dbg(dev->dev, "rx urb status %d\n", urb->status);
		goto resubmit;
	}
	atomic_inc(&dev->rx_urbs);

	if (urb->actual_length < 40)
		goto resubmit;

	/*
	 * A bulk-IN transfer carries an AGGREGATE of DMA segments (the chip is
	 * configured with MT_USB_DMA_CFG_RX_BULK_AGG_EN), so walk every segment.
	 * Consuming only the first silently discards the rest of the transfer:
	 * the in-tree driver loops the same way (mt7601u_rx_process_entry), and
	 * an Assoc-Resp and the EAPOL-Key M1 that follows it routinely land in
	 * ONE transfer -- taking only the head drops the M1 and the 4-way stalls.
	 */
	{
		u32 off = 0, n = 0;
		bool queued = false;

		while (off + MT_DMA_HDRS <= urb->actual_length) {
			u16 dlen = get_unaligned_le16(rx->buf + off);
			u32 slen = MT_DMA_HDRS + dlen;
			struct sk_buff *skb;
			const char *why = "unknown";

			if (!dlen || (dlen & 0x3) ||
			    off + slen > urb->actual_length) {
				/* Everything after this point in the transfer is
				 * discarded, so count the abort -- an aggregated
				 * bulk-IN can carry many frames behind it.
				 *
				 * And count WHICH condition: these three do not
				 * mean the same thing (see rf-2a4m1.h). A zero
				 * dlen is plausibly the chip's end-of-aggregate
				 * marker and no loss at all; a misaligned dlen is
				 * descriptor corruption; an overrun is a truncated
				 * tail. Summing them produced a number that could
				 * not be interpreted, and it was then interpreted
				 * anyway ("spread evenly, therefore not the
				 * stall"). */
				if (!dlen) {
					atomic_inc(&dev->rx_seg_zlen);
					why = "dlen==0";
				} else if (dlen & 0x3) {
					atomic_inc(&dev->rx_seg_align);
					why = "dlen%4!=0";
				} else {
					atomic_inc(&dev->rx_seg_over);
					why = "overrun";
				}
				atomic_inc(&dev->rx_seg_break);
				/* IT-270: the break capture. Bounded by rxcap so a 250-break ladder
				 * cannot spend 750 UART rows; `avail` is in-bounds by construction --
				 * nothing here reads past what the URB actually delivered.
				 */
				if (rf2a4m1_rxcap &&
				    atomic_inc_return(&rf2a4m1_rxcap_brk_seen) <= rf2a4m1_rxcap)
					rf_2a4m1_rxcap_seg(dev, "break", rx->buf + off,
							    urb->actual_length, off, dlen,
							    min_t(u32, 64u,
								  urb->actual_length - off),
							    why);
				break;
			}
			n++;
			/* IT-270: the accepted class. Stock never breaks, so without this the stock
			 * boot returns nothing and there is no field table to compare at the size
			 * where ours dies. Recorded BEFORE the skb copy so a GFP_ATOMIC loss
			 * (rx_skb_fail) still leaves the segment on the record.
			 */
			if (rf2a4m1_rxcap &&
			    atomic_inc_return(&rf2a4m1_rxcap_ok_seen) <= rf2a4m1_rxcap)
				rf_2a4m1_rxcap_seg(dev, "seg", rx->buf + off,
						    urb->actual_length, off, dlen,
						    min_t(u32, 64u,
							      urb->actual_length - off),
						    "accepted");
			/*
			 * Copy the segment out and hand it to the work item: the
			 * URB's buffer is re-armed below and must not outlive
			 * this callback.
			 */
			skb = alloc_skb(slen, GFP_ATOMIC);
			if (skb) {
				skb_put_data(skb, rx->buf + off, slen);
				skb_queue_tail(&dev->rx_queue, skb);
				queued = true;
			} else {
				/* GFP_ATOMIC fails under memory pressure, and a
				 * sustained bulk stream is exactly when it does.
				 * Silently losing the segment here is
				 * indistinguishable from the air being empty. */
				atomic_inc(&dev->rx_skb_fail);
			}
			off += slen;
		}
		atomic_add(n, &dev->rx_segs);
		if (n > (u32)atomic_read(&dev->rx_seg_max))
			atomic_set(&dev->rx_seg_max, n);
		if (queued)
			schedule_work(&dev->rx_work);
	}

resubmit:
	if (dev->state != RF_2A4M1_STATE_REMOVING) {
		int sret;

		/* IT-277 §3(a): paint the buffer immediately before it goes back to the host controller. This
		 * is the LAST host write to these bytes, so a region reporting not-painted afterwards was
		 * written by something between here and the completion -- which is the only direction USB
		 * allows. */
		rf_2a4m1_rxcap_canary_fill(rx);
		sret = usb_submit_urb(urb, GFP_ATOMIC);

		if (sret) {
			atomic_inc(&dev->rx_urb_sub_fail);
			/* Keep the URB in the ring for retry from stat_worker (GFP_KERNEL)
			 * on transient errors so a single GFP_ATOMIC failure never shrinks
			 * the ring permanently. */
			if (sret != -ENODEV && sret != -ESHUTDOWN && sret != -EPERM)
				set_bit(rx - dev->rx, &dev->rx_resub_mask);
		} else {
			atomic_inc(&dev->rx_urb_sub);
		}
	}
}

/* mt7601u_phy_get_rssi, copied. info.rssi is the negated 6-bit gain and is not dBm. */
static int rf_2a4m1_phy_rssi_dbm(struct rf_2a4m1_dev *dev, u16 rate, u8 gain, u8 ant)
{
	static const s8 lna[2][2][3] = {
		{ { -2, 15, 33 }, {  0, 16, 34 } },
		{ { -2, 15, 33 }, { -2, 16, 34 } },
	};
	int bw = (rate & MT_RATE_BW_40) ? 1 : 0;
	int aux = (ant & RF2A4M1_RXWI_ANT_AUX_LNA) ? 1 : 0;
	int lna_id = (gain >> MT_RXWI_GAIN_LNA_ID_SHIFT) & 3;
	int val;

	if (lna_id)
		lna_id--;
	val = 8;
	val -= lna[aux][bw][lna_id];
	val -= gain & MT_RXWI_GAIN_RSSI_VAL_MASK;
	val -= dev->ee.lna_gain;
	val -= dev->ee.rssi_offset[0];
	return val;
}

/* 500 kbit/s units. Same index map as rf_2a4m1_fill_rate, divided by 5. */
static u8 rf_2a4m1_radiotap_rate(u8 phy, u16 mcs)
{
	static const u8 ofdm[8] = { 12, 18, 24, 36, 48, 72, 96, 108 };
	static const u8 cck[4] = { 2, 4, 11, 22 };
	u16 idx;

	if (phy == RF_2A4M1_HAL_PHY_OFDM)
		return ofdm[mcs & 7];
	idx = mcs;
	if (idx >= 8)
		idx -= 8;
	if (idx >= 4)
		idx = 0;
	return cck[idx];
}

/* Deliver one parsed frame, management included, as radiotap + 802.11. */
static void rf_2a4m1_rx_monitor_ndev(struct rf_2a4m1_dev *dev,
				     struct net_device *ndev, const u8 *rxwi,
				     const struct rf_2a4m1_rxinfo *info,
				     u16 flen)
{
	struct sk_buff *skb;
	u8 hdr[24];
	u16 rate_w, freq, cflags;
	u8 gain, ant, phy, flags;
	int rssi;
	unsigned int off;
	u32 present;
	bool ht;
	static atomic_t bcn_logged = ATOMIC_INIT(0);

	if (!ndev || !rxwi || !info->data || !flen || flen > 2048) {
		if (ndev)
			ndev->stats.rx_dropped++;
		return;
	}

	rate_w = get_unaligned_le16(rxwi + MT_RXWI_OFF_RATE);
	gain = rxwi[MT_RXWI_OFF_GAIN];
	ant = rxwi[RF2A4M1_RXWI_OFF_ANT];
	rssi = rf_2a4m1_phy_rssi_dbm(dev, rate_w, gain, ant);
	if (rssi > 127)
		rssi = 127;
	if (rssi < -128)
		rssi = -128;

	phy = info->phy_mode;
	ht = phy == RF_2A4M1_HAL_PHY_HT;
	flags = 0;
	if (info->crc_err)
		flags |= IEEE80211_RADIOTAP_F_BADFCS;
	if (phy == RF_2A4M1_HAL_PHY_CCK && info->mcs >= 8)
		flags |= IEEE80211_RADIOTAP_F_SHORTPRE;

	freq = dev->cur_channel ?
		ieee80211_channel_to_frequency(dev->cur_channel,
					       NL80211_BAND_2GHZ) : 0;
	cflags = IEEE80211_CHAN_2GHZ |
		 ((phy == RF_2A4M1_HAL_PHY_CCK) ? IEEE80211_CHAN_CCK :
						  IEEE80211_CHAN_OFDM);

	memset(hdr, 0, sizeof(hdr));
	off = 8;
	hdr[off++] = flags;
	if (!ht)
		hdr[off++] = rf_2a4m1_radiotap_rate(phy, info->mcs);
	if (off & 1)
		off++;
	put_unaligned_le16(freq, hdr + off);
	off += 2;
	put_unaligned_le16(cflags, hdr + off);
	off += 2;
	hdr[off++] = (u8)rssi;
	if (ht) {
		hdr[off++] = IEEE80211_RADIOTAP_MCS_HAVE_BW |
			     IEEE80211_RADIOTAP_MCS_HAVE_MCS |
			     IEEE80211_RADIOTAP_MCS_HAVE_GI;
		hdr[off++] = (info->bw_mhz == 40 ? IEEE80211_RADIOTAP_MCS_BW_40
						 : IEEE80211_RADIOTAP_MCS_BW_20) |
			     (info->short_gi ? IEEE80211_RADIOTAP_MCS_SGI : 0);
		hdr[off++] = (u8)(info->mcs & 0x7f);
	}
	put_unaligned_le16((u16)off, hdr + 2);
	present = BIT(IEEE80211_RADIOTAP_FLAGS) |
		  BIT(IEEE80211_RADIOTAP_CHANNEL) |
		  BIT(IEEE80211_RADIOTAP_DBM_ANTSIGNAL);
	present |= ht ? BIT(IEEE80211_RADIOTAP_MCS) : BIT(IEEE80211_RADIOTAP_RATE);
	put_unaligned_le32(present, hdr + 4);

	if (!ht && info->data[0] == 0x80 && (info->data[1] & 0x03) == 0 &&
	    atomic_inc_return(&bcn_logged) == 1)
		dev_info(dev->dev,
			 "monitor rx beacon: rt=%*ph rate=%u signal=%d freq=%u\n",
			 (int)off, hdr, hdr[9], (int)(s8)hdr[14], freq);

	skb = netdev_alloc_skb(ndev, off + flen);
	if (!skb) {
		ndev->stats.rx_dropped++;
		return;
	}
	skb_put_data(skb, hdr, off);
	skb_put_data(skb, info->data, flen);
	skb->protocol = htons(ETH_P_802_2);
	skb_reset_mac_header(skb);
	skb->pkt_type = PACKET_OTHERHOST;
	ndev->stats.rx_packets++;
	ndev->stats.rx_bytes += skb->len;
	netif_rx(skb);
}

static void rf_2a4m1_monitor_drop(struct rf_2a4m1_dev *dev, const char *why)
{
	if (dev->ndev)
		dev->ndev->stats.tx_dropped++;
	dev_info(dev->dev, "monitor tx drop: %s\n", why);
}

/* Radiotap in front is stripped. A version-0 frame-control buffer is raw 802.11. */
static int rf_2a4m1_monitor_strip(const u8 *data, unsigned int len,
				  const u8 **frame, unsigned int *flen)
{
	if (len >= 8 && data[0] == 0 && data[1] == 0) {
		u16 it_len = get_unaligned_le16(data + 2);
		u32 present = get_unaligned_le32(data + 4);

		if (it_len >= 8 && it_len < len && !(present & BIT(31))) {
			if ((len - it_len) < 10 || (data[it_len] & 0x03) != 0)
				return -EINVAL;
			*frame = data + it_len;
			*flen = len - it_len;
			return 0;
		}
	}
	if (len >= 10 && (data[0] & 0x03) == 0) {
		*frame = data;
		*flen = len;
		return 0;
	}
	return -EINVAL;
}

/*
 * ACK and sequence for an injected frame.
 *
 * mt7601u sets ACK_CTL_REQ only when the DA is not multicast
 * (mac80211 sets IEEE80211_TX_CTL_NO_ACK for a multicast address).
 * Radiotap F_TX_NOACK forces the same clear on a unicast DA.
 *
 * The injection path sets ACK_CTL_NSEQ unless the caller kept the
 * sequence (radiotap F_TX_NOSEQNO). A bare 802.11 buffer has no such
 * flag, so NSEQ is set and the hardware assigns the sequence number.
 *
 * pktid is nonzero so the MAC posts one TX_STA_FIFO report per frame.
 */
static void rf_2a4m1_inject_ack_seq(const u8 *data, unsigned int len,
				    const u8 *frame, unsigned int flen,
				    bool *no_ack, bool *hw_seqno)
{
	u16 txflags = 0;

	*hw_seqno = true;
	*no_ack = true;
	if (flen >= 10)
		*no_ack = is_multicast_ether_addr(frame + 4);

	if (data == frame || len < 8 || data[0] != 0 || data[1] != 0)
		return;

	{
		struct ieee80211_radiotap_iterator it;
		struct ieee80211_radiotap_header *rh;
		int tr;

		rh = (struct ieee80211_radiotap_header *)data;
		tr = ieee80211_radiotap_iterator_init(&it, rh,
						      get_unaligned_le16(data + 2),
						      NULL);
		while (!tr) {
			tr = ieee80211_radiotap_iterator_next(&it);
			if (tr)
				continue;
			if (it.this_arg_index == IEEE80211_RADIOTAP_TX_FLAGS &&
			    it.this_arg_size >= (int)sizeof(__le16)) {
				txflags = get_unaligned_le16(it.this_arg);
				break;
			}
		}
	}
	if (txflags & IEEE80211_RADIOTAP_F_TX_NOACK)
		*no_ack = true;
	if (txflags & RF_2A4M1_RADIOTAP_NOSEQNO)
		*hw_seqno = false;
}

/* Last MAC_SYS_CTRL sample. start_xmit cannot sleep on a vendor read, so the
 * monitor line reports the value a process-context debugfs read stored. The
 * station probe path samples in op_tx itself (process context). */
static int rf_2a4m1_op_tx(struct rf_2a4m1_hal *h, struct rf_2a4m1_mpdu *m,
			  const struct rf_2a4m1_tx_params *tp);

static void rf_2a4m1_txdesc_log(struct rf_2a4m1_dev *dev, const char *tag,
				const u8 *bulk, const u8 *txwi,
				unsigned int ep, unsigned int qsel)
{
	u32 txinfo = get_unaligned_le32(bulk);

	dev_info(dev->dev,
		 "txdesc %s: txinfo=0x%08x txwi=%*ph ep=%u qsel=%u wcid=0x%02x mac_sys_ctrl=0x%08x\n",
		 tag, txinfo, MT7601U_TXWI_SIZE, txwi,
		 ep, qsel, txwi[5], rf_2a4m1_txdesc_mac);
}

int rf_2a4m1_usb_monitor_tx(struct rf_2a4m1_dev *dev, const u8 *data,
			    unsigned int len)
{
	const u8 *frame;
	unsigned int flen;
	struct rf_2a4m1_tx_params tp;
	struct rf_2a4m1_mpdu m;
	int ret;

	if (!dev || !dev->hw_inited) {
		if (dev)
			rf_2a4m1_monitor_drop(dev, "device down");
		return -ENODEV;
	}
	if (rf_2a4m1_monitor_strip(data, len, &frame, &flen) || flen > 2048) {
		rf_2a4m1_monitor_drop(dev, "short or unrecognised frame");
		return -EINVAL;
	}

	memset(&tp, 0, sizeof(tp));
	tp.wcid = 0xff;
	tp.ac = 1;
	tp.tid = 0xff;
	tp.gen = RF_2A4M1_HAL_GEN_LEGACY;
	tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
	tp.bw_mhz = 20;
	tp.n_ss = 1;
	tp.key_slot = 0xff;
	tp.pktid = RF_2A4M1_PID_INJECT;
	rf_2a4m1_inject_ack_seq(data, len, frame, flen, &tp.no_ack, &tp.hw_seqno);
	m.data = (u8 *)frame;
	m.len = (u16)flen;
	m.cap = (u16)flen;

	/*
	 * Station management uses op_tx: EDCA queue select, data bulk-out.
	 * Injection keeps the frame it was given, requests an ACK only for a
	 * unicast DA, and keeps pktid 4. op_tx replaces pktid only when it is 0.
	 */
	atomic_inc(&rf_2a4m1_txdesc_mon_depth);
	ret = rf_2a4m1_op_tx(&dev->hal, &m, &tp);
	atomic_dec(&rf_2a4m1_txdesc_mon_depth);
	if (ret) {
		rf_2a4m1_monitor_drop(dev, "submit");
		return ret;
	}
	return 0;
}

/* The URB callback only has a DMA aggregate. The 802.11 header exists once
 * the segment is unwrapped, which is before the monitor return and before
 * the management-subtype gate. Assoc/reassoc/probe request and control
 * frames keep their own budget; every other frame shares a smaller one. */
static void rf_2a4m1_rx_frame_log_line(struct rf_2a4m1_dev *dev,
				       const u8 *data, u16 flen, int rssi)
{
	static atomic_t other_left = ATOMIC_INIT(32);
	static atomic_t want_left = ATOMIC_INIT(64);
	u16 fc;
	u8 typ, sub;
	bool want;

	if (!rf2a4m1_rx_frame_log || !data || flen < 10)
		return;
	fc = (u16)(data[0] | ((u16)data[1] << 8));
	typ = (fc >> 2) & 3;
	sub = (fc >> 4) & 0xf;
	want = (typ == 1) || (typ == 0 && (sub == 0 || sub == 2 || sub == 4));
	if (want) {
		if (atomic_dec_if_positive(&want_left) < 0)
			return;
	} else if (atomic_dec_if_positive(&other_left) < 0) {
		return;
	}
	dev_info(dev->dev,
		 "rx frame pre: type=%u sub=%u addr1=%pM rssi=%d len=%u\n",
		 typ, sub, data + 4, rssi, flen);
}

/* Consume ONE DMA segment: unwrap the framing, parse the RXWI, then either
 * bridge a DATA frame to the stack or hand the frame up to the core (SME).
 * @seg is writable (our own copy) -- removing the L2 pad rewrites it in place. */
static void rf_2a4m1_rx_process_seg(struct rf_2a4m1_dev *dev,
				    u8 *seg, u16 seg_len)
{
	const u8 *rxwi, *payload;
	u16 rxwi_len, payload_len;
	struct rf_2a4m1_rxinfo info;
	u32 rxinfo;
	int ret;

	ret = rf_2a4m1_mt7601u_usb_rx_unwrap(seg, seg_len,
					     &rxwi, &rxwi_len,
					     &payload, &payload_len);
	if (ret != RF_2A4M1_S8021X_OK) {
		static atomic_t unwrap_left = ATOMIC_INIT(8);

		atomic_inc(&dev->rx_unwrap_fail);
		if (rf2a4m1_rx_frame_log &&
		    atomic_dec_if_positive(&unwrap_left) >= 0)
			dev_info(dev->dev, "rx frame pre: unwrap fail seg_len=%u\n",
				 seg_len);
		return;
	}

	rxinfo = rf_2a4m1_get_le32(rxwi + MT_RXWI_OFF_RXINFO);

	ret = rf_2a4m1_mt7601u_parse_rxwi(rxwi, rxwi_len, payload, payload_len,
					  &info);
	if (ret != RF_2A4M1_S8021X_OK)
		atomic_inc(&dev->rx_rxwi_fail);

	if (ret == RF_2A4M1_S8021X_OK) {
		/*
		 * The RXWI MPDU_LEN is the true 802.11 frame length, excluding the
		 * L2 pad (a DMA-alignment artifact, never counted here); clamp it to
		 * the unwrapped (4-aligned) payload span.  It carries the trailing
		 * FCS only for a frame the chip did NOT hardware-decrypt (see below).
		 */
		u16 mpdu_len = (u16)((rf_2a4m1_get_le32(rxwi + MT_RXWI_OFF_CTL)
				      & MT_RXWI_CTL_MPDU_LEN_MASK)
				     >> MT_RXWI_CTL_MPDU_LEN_SHIFT);
		u16 flen = min_t(u16, mpdu_len, payload_len);
		const u16 fcs_len = 4;		/* trailing 802.11 FCS */

		/*
		 * The trailing 4-B FCS is present ONLY in a frame the chip did not
		 * hardware-decrypt.  On a HW-decrypt (RXINFO.DECRYPT) the MAC strips
		 * the CCMP MIC *and* the FCS, and the RXWI MPDU_LEN already reports
		 * that shorter frame -- so subtracting 4 there truncates the real
		 * payload by 4 bytes.  That made every HW-decrypted IP datagram 4 B
		 * shorter than its own total_length, and the stack dropped each one
		 * (the DHCP OFFER, an ARP reply, the ICMP echo-reply) -- stalling the
		 * whole L3 datapath -- while the cleartext 4-way, whose frames DO
		 * carry the FCS, worked.  So strip the FCS only when NOT HW-decrypted
		 * (a cleartext or software-CCMP frame still carries it).
		 */
		/*
		 * MPDU_LEN EXCLUDES the FCS, so there is nothing here to strip, and
		 * this subtraction was removing real payload from every cleartext
		 * frame.
		 *
		 * Measured, not inferred, and on the frame where it is decidable: an
		 * Open-System Authentication response is exactly 24 + 6 = 30 bytes of
		 * 802.11, and the descriptor reports mpdu=30 (payload=32, decrypt=0).
		 * Were MPDU_LEN inclusive of a 4-byte FCS the real frame would be 26 =
		 * 24 header + 2 body, which no Authentication frame can be. The buffer
		 * agrees: payload_len - mpdu_len = 2, not enough room for an FCS to
		 * follow the MPDU at all.
		 *
		 * The condition was the defect, not the arithmetic. `RXINFO.DECRYPT
		 * clear` was read as "the FCS is present"; it only ever meant "the
		 * chip did not decrypt this". So the strip fired on every cleartext
		 * frame and took 4 bytes of body with it -- fatal wherever the body is
		 * small, harmless wherever it has slack, which is exactly the pattern
		 * this arc saw: a 6-byte Authentication body became 2 and was refused
		 * by mgmt_parse_auth (parse=4, algo=0, txn=0 -- every drop, one
		 * reason), while a 173-byte Beacon body became 169 and still parsed
		 * its SSID because that element sits at the front.
		 *
		 * Deliberately NOT a frame-type rule ("strip unless the body is
		 * short"): that is a special case waiting to be wrong on whichever
		 * frame type is reached next -- which is precisely how this defect
		 * survived, having been narrowed once already from an unconditional
		 * strip to a DECRYPT-conditional one rather than being grounded in
		 * whether the trailing bytes are an FCS at all. They are not.
		 *
		 * fcs_len is kept as the documented width of the field that is absent.
		 */
		(void)fcs_len;

		/*
		 * Remove the hardware's L2 padding.
		 *
		 * The MAC 4-byte-aligns the payload that follows the 802.11
		 * header, so when the header is not a multiple of 4 it inserts 2
		 * bytes BETWEEN the header and the LLC/SNAP and flags it with
		 * MT_RXINFO_L2PAD. Management frames have a 24-byte header and
		 * are already aligned, so they are never padded -- but a QoS DATA
		 * header is 26 bytes and always is. Leave the pad in and every
		 * QoS data frame decodes two bytes off: the EAPOL-Key M1 that
		 * opens the 4-way is a QoS data frame, so the handshake silently
		 * never starts while beacons/auth/assoc all parse perfectly.
		 * Shift the header up over the pad (as the in-tree driver's
		 * mt76_remove_hdr_pad does) so header and payload are adjacent.
		 */
		if (info.data) {
			/* IT-249: the pad rule now lives in the portable HAL
			 * (mt7601u_remove_hdr_pad in the HAL), which strips when the
			 * descriptor's L2PAD says the MAC padded -- as upstream's own driver for this chip
			 * does (drivers/net/wireless/mediatek/mt7601u/dma.c:43-49 reads the flag, takes the
			 * header at ieee80211_get_hdrlen_from_buf(), and resumes the payload at hdr_len + 2,
			 * for ANY header width) -- and then CLASSIFIES two anomalies instead of trusting it:
			 * a header that was already 4-byte aligned (odd_align) and a header whose two pad
			 * octets are not the zeros mt76_insert_hdr_pad() writes (odd_nozero). Both are counted
			 * and dumped rather than refused: an earlier cut of this gate refused everything whose
			 * hdrlen was not 26, attributing that rule to "mainline mt76", and the attribution was
			 * wrong (mt76x02's helper takes pad_len from its caller, mt76x02_mac.c:831 ->
			 * mt76x02_util.c:595; mt7601u never consults a width at all) -- refusing where the chip
			 * says it padded would have left 2 pad octets in front of the payload on 52 frames of
			 * this boot's census, a new defect in a guard's clothes.
			 * What the round did establish, from the same source: a strip slides the HEADER, so the
			 * FC octets survive even a wrongly-applied one. The IT-238/239 population that reads as
			 * "non-QoS hdrlen=24, MoreFrag set" therefore is NOT this layer's doing, and the row
			 * stays open as what it says -- non-QoS frames, i.e. a fragmentation question.
			 *
			 * info.len is deliberately untouched here: `info.len = flen` below is the
			 * single length both consumers span (it already excludes the pad once
			 * info.data has advanced), which is what replaced the old in-place -= 2. */
			u8 *pd = (u8 *)info.data;
			u16 plen = flen;
			/* The driver asks the HAL to strip, then asks it what happened -- through
			 * predicates, not constants. The emit exports only the macros its OWN units
			 * reference, so an MT7601U_PAD_* name used solely here is undeclared at module
			 * build time (measured: BUILD_RC=2, 'MT7601U_PAD_RULE_VERIFY' undeclared
			 * while '..._RULE_TRUST', used inside the HAL, resolved fine). The policy -- the
			 * fixed rule, never the flag-only one -- is chosen inside
			 * mt7601u_rx_strip_hdr_pad(), so it cannot be gotten wrong from here either. */
			int pv = rf_2a4m1_mt7601u_rx_strip_hdr_pad(rxinfo, pd, flen, &pd, &plen);
			u16 fc0 = (u16)(info.data[0] | ((u16)info.data[1] << 8));
			unsigned int hl0 = ieee80211_hdrlen((__force __le16)fc0);

			if (rf_2a4m1_mt7601u_pad_stripped(pv)) {
				/* the HAL slid the header itself -- the caller no longer has to agree with it
				 * about the header geometry, which is the whole point of moving the rule. */
				info.data = pd;
				flen = plen;
				atomic_inc(&dev->rx_l2pad_removed);
				if (rf_2a4m1_mt7601u_pad_odd_align(pv))
					atomic_inc(&dev->rx_l2pad_odd_align);
				if (rf_2a4m1_mt7601u_pad_odd_nozero(pv))
					atomic_inc(&dev->rx_l2pad_odd_nozero);
			} else if (rf_2a4m1_mt7601u_pad_refuse_short(pv)) {
				atomic_inc(&dev->rx_l2pad_refuse_short);
			}

			/* The raw artifact for the two cases where the descriptor and the buffer
			 * disagree, bounded to 8 per boot and only for the long frames the collapse
			 * is about. Descriptor rxinfo word + FC + hdrlen + the first 32 octets: enough
			 * to reconstruct, off-box, whether a pad was present, whether the FC is the
			 * real FC or the Duration, and where the LLC/SNAP actually sits. */
			if ((rf_2a4m1_mt7601u_pad_odd_align(pv) ||
			     rf_2a4m1_mt7601u_pad_odd_nozero(pv)) && flen >= 1000 &&
			    atomic_inc_return(&dev->rx_l2pad_dumped) <= 8)
				dev_info(dev->dev,
					 "rxdiag l2pad: verdict=%d flen=%u fc=0x%04x hdrlen=%u qos=%d rxinfo=0x%08x decrypt=%d icv=%d mic=%d | hdr32=%32ph\n",
					 pv, flen, fc0, hl0,
					 ieee80211_is_data_qos((__force __le16)fc0) ? 1 : 0,
					 rxinfo,
					 !!(rxinfo & MT_RXINFO_DECRYPT),
					 !!(rxinfo & MT_RXINFO_ICVERR),
					 !!(rxinfo & MT_RXINFO_MICERR),
					 (const void *)info.data);
		}

		/*
		 * The two consumers must span the SAME frame.
		 *
		 * flen is the true 802.11 frame length: RXWI MPDU_LEN clamped to the
		 * unwrapped payload, with the trailing FCS removed when the chip did
		 * not strip it, and with the L2 pad slid out from under the header
		 * above -- so the frame occupies exactly flen contiguous bytes from
		 * info.data.  info.len is a DIFFERENT span: parse_rxwi set it from the
		 * caller's buffer length, which is the 4-BYTE-ALIGNED unwrapped
		 * payload, so it runs PAST the frame by the FCS plus up to 3 bytes of
		 * alignment padding.
		 *
		 * The scan path is handed flen and parses our AP's SSID correctly; the
		 * core (SME) path reads info.len and parsed the SAME beacon as having
		 * NO SSID -- measured 1004 times with no exception, at flen=193 vs
		 * info.len=200, i.e. a body 7 bytes too long.  An IE walk does not
		 * stop at the frame's real end, and mgmt_parse_beacon does not guard
		 * against a second SSID element, so a `00 00` pair anywhere in that
		 * tail reads as "SSID, length 0" and OVERWRITES the SSID it already
		 * parsed.  The SME then held an empty SSID, could never match the BSS
		 * it was asked to join, and sat in SCANNING forever -- and before the
		 * setter existed (1319c7a44) it ADOPTED that empty SSID and shipped it
		 * in the Assoc Request, which the AP rejected as "unknown SSID ''".
		 * One defect, two symptoms, three iterations apart.
		 *
		 * Assign rather than adjust: flen is the single length both paths mean,
		 * so making them equal by construction is what stops them drifting
		 * apart again.  This subsumes the L2PAD -= 2 above (after the memmove
		 * the frame is contiguous and flen already excludes the pad).
		 */
		info.len = flen;

		rf_2a4m1_rx_frame_log_line(dev, info.data, flen, info.rssi);

		if (dev->ndev && dev->ndev->ieee80211_ptr &&
		    dev->ndev->ieee80211_ptr->iftype == NL80211_IFTYPE_MONITOR) {
			rf_2a4m1_rx_monitor_ndev(dev, dev->ndev, rxwi, &info, flen);
			return;
		}
		if (READ_ONCE(dev->aux_mon_up)) {
			spin_lock_bh(&dev->aux_mon_lock);
			if (dev->aux_mon_up && dev->aux_mon_ndev)
				rf_2a4m1_rx_monitor_ndev(dev, dev->aux_mon_ndev,
							 rxwi, &info, flen);
			spin_unlock_bh(&dev->aux_mon_lock);
		}

		/*
		 * DATA frames (cleartext, or CCMP-decrypted with the installed
		 * pairwise TK) are bridged to the stack here; mgmt/control, the
		 * 4-way EAPOL, and pre-key Protected frames fall through to the
		 * core (SME) path.
		 */
		atomic_inc(&dev->rx_frames);

		/*
		 * Link-signal / rate capture for get_station.  addr2 (offset 10)
		 * is the transmitter: for any frame the AP sends us it equals the
		 * BSSID we connected to, so a match means "this frame came from our
		 * AP".  Record its RXWI RSSI on EVERY such frame (a fresh signal),
		 * and the RX data-rate on DATA frames only -- a beacon rides the
		 * basic rate, which is not the negotiated link rate `iw` should
		 * report.
		 */
		/* Census by TRANSMITTER (addr2), before any type/class filtering, so
		 * beacons and data are both in it. Keyed on our AP versus everyone
		 * else because that is the comparison the overload/AGC reading makes:
		 * the strongest transmitter is the one we are missing. */
		if (flen >= 16 && info.data) {
			bool ours = is_valid_ether_addr(dev->connect_bssid) &&
				    ether_addr_equal(info.data + 10,
						     dev->connect_bssid);
			u8 pm = (u8)(info.phy_mode & 3);

			if (ours) {
				if (!atomic_read(&dev->rx_ours_cnt) ||
				    info.rssi < dev->rx_ours_rssi_min)
					dev->rx_ours_rssi_min = info.rssi;
				if (!atomic_read(&dev->rx_ours_cnt) ||
				    info.rssi > dev->rx_ours_rssi_max)
					dev->rx_ours_rssi_max = info.rssi;
				atomic_inc(&dev->rx_ours_cnt);
				atomic_add(info.rssi, &dev->rx_ours_rssi_sum);
				atomic_inc(&dev->rx_ours_phy[pm]);
				if (info.mcs < 8)
					atomic_inc(&dev->rx_ours_mcs[info.mcs]);
			} else {
				if (!atomic_read(&dev->rx_frn_cnt) ||
				    info.rssi < dev->rx_frn_rssi_min)
					dev->rx_frn_rssi_min = info.rssi;
				if (!atomic_read(&dev->rx_frn_cnt) ||
				    info.rssi > dev->rx_frn_rssi_max)
					dev->rx_frn_rssi_max = info.rssi;
				atomic_inc(&dev->rx_frn_cnt);
				atomic_add(info.rssi, &dev->rx_frn_rssi_sum);
				atomic_inc(&dev->rx_frn_phy[pm]);
			}
		}

		if (flen >= 16 && is_valid_ether_addr(dev->connect_bssid) &&
		    ether_addr_equal(info.data + 10, dev->connect_bssid)) {
			u16 fc0 = (u16)(info.data[0] | ((u16)info.data[1] << 8));

			spin_lock_bh(&dev->link_lock);
			dev->peer_rssi = info.rssi;
			dev->peer_rssi_valid = true;
			if (dev->sta_linked && dev->ndev &&
			    (info.data[0] & 0xfc) == IEEE80211_STYPE_BEACON) {
				enum rf_2a4m1_cqm_event cev =
					rf_2a4m1_cqm_on_rssi(&dev->cqm,
							     (s32)info.rssi);

				if (rxwi && rxwi_len >= 20)
					rf_2a4m1_rf_freq_cal_sample(&dev->freq_cal,
								    (s8)rxwi[19]);

				if (cev == RF_2A4M1_CQM_EV_RSSI_LOW ||
				    cev == RF_2A4M1_CQM_EV_RSSI_HIGH)
					cfg80211_cqm_rssi_notify(
						dev->ndev,
						cev == RF_2A4M1_CQM_EV_RSSI_LOW
							? NL80211_CQM_RSSI_THRESHOLD_EVENT_LOW
							: NL80211_CQM_RSSI_THRESHOLD_EVENT_HIGH,
						rf_2a4m1_cqm_rssi_dbm(&dev->cqm),
						GFP_ATOMIC);
			}
			/*
			 * Capture the RX rate only from a UNICAST DATA frame the AP
			 * sent to us (addr1 == our MAC).  A broadcast/multicast data
			 * frame rides the basic rate (1 Mbps CCK), which is not the
			 * rate-controlled unicast link rate `iw` should report.
			 */
			if (((fc0 >> 2) & 3) == 2 &&
			    ether_addr_equal(info.data + 4, dev->macaddr.a)) {
				dev->peer_rx_mcs      = info.mcs;
				dev->peer_rx_phy_mode = info.phy_mode;
				dev->peer_rx_bw_mhz   = info.bw_mhz;
				dev->peer_rx_sgi      = info.short_gi;
				dev->peer_rxrate_valid = true;
			}
			spin_unlock_bh(&dev->link_lock);
		}

		/*
		 * EAPOL-Key (the 4-way) rides a DATA frame behind LLC/SNAP, so
		 * count it here where every frame passes -- the mgmt histogram
		 * cannot see it, and "no M1 arrived" vs "M1 arrived and was
		 * ignored" are opposite bugs.
		 */
		if (flen >= 2 && info.data) {
			u16 fc0 = (u16)(info.data[0] | ((u16)info.data[1] << 8));

			/*
			 * Histogram by 802.11 TYPE (0=mgmt 1=ctrl 2=data), and
			 * separately count data frames addressed to US. "We hear
			 * no data at all" and "we hear data but the AP never sent
			 * M1" are opposite root causes and the mgmt histogram
			 * cannot distinguish them.
			 */
			atomic_inc(&dev->rx_type[(fc0 >> 2) & 3]);

			/* hl reaches 36 (four addresses, QoS, HTC), so flen >= 32 alone is not enough */
			if (((fc0 >> 2) & 3) == 2 && flen >= 32 &&
			    flen >= ieee80211_hdrlen((__force __le16)fc0)) {
				unsigned int hl = ieee80211_hdrlen((__force __le16)fc0);

				/* addr1 (RA) is at offset 4 for every frame. */
				if (ether_addr_equal(info.data + 4, dev->macaddr.a)) {
					atomic_inc(&dev->rx_data_to_us);
					/*
					 * Dump it. A data frame addressed to us
					 * during the 4-way is almost certainly M1;
					 * if it is not being recognised, the raw
					 * bytes say why (wrong header length, a
					 * Protected bit we did not expect, an
					 * unexpected LLC) where a counter cannot.
					 */
					if (atomic_inc_return(&dev->rx_d2u_logged) <= 6)
						dev_info(dev->dev,
							 "rx DATA to us: fc=0x%04x hdrlen=%u prot=%d len=%u body=%*ph\n",
							 fc0, hl,
							 !!(fc0 & 0x4000), flen,
							 (int)min_t(unsigned int, 16u, flen - hl),
							 info.data + hl);
				} else if (info.data[4] & 0x01) {
					/*
					 * DIAG: GROUP-addressed (bcast/mcast) data frame --
					 * a broadcast DHCP OFFER to an IP-less client lands
					 * here. Log the HW-decrypt verdict (DECRYPT set? MIC
					 * err?) + the body bytes so a stall can be pinned to
					 * "the OFFER arrived group-encrypted and the GTK/SKEY
					 * path did not decrypt it" (multicast=0 at netdev).
					 */
					static atomic_t grp_n = ATOMIC_INIT(0);

					if (atomic_inc_return(&grp_n) <= 20)
						dev_info(dev->dev,
							 "rx GROUP data: da=%pM fc=0x%04x prot=%d rxinfo=0x%08x DECRYPT=%d MICERR=%d body=%*ph\n",
							 info.data + 4, fc0, !!(fc0 & 0x4000),
							 rxinfo, !!(rxinfo & MT_RXINFO_DECRYPT),
							 !!(rxinfo & (MT_RXINFO_ICVERR | MT_RXINFO_MICERR)),
							 (int)min_t(unsigned int, 16u, flen - hl),
							 info.data + hl);
				}
				if (flen >= hl + 8 &&
				    get_unaligned_be16(info.data + hl + 6) == 0x888e)
					atomic_inc(&dev->rx_eapol);
			}
		}

		if (flen >= 2 && info.data) {
			u16 fc = (u16)(info.data[0] | ((u16)info.data[1] << 8));
			u16 sfreq = READ_ONCE(dev->scan_cur_freq);

			if (!sfreq && dev->cur_channel > 0)
				sfreq = (u16)ieee80211_channel_to_frequency(
					dev->cur_channel, NL80211_BAND_2GHZ);
			if (sfreq) {
				u32 rx_air = rf_2a4m1_airtime_estimate_us(
					info.phy_mode, (u8)info.mcs,
					(u8)info.bw_mhz, info.short_gi,
					flen, false);
				bool is_bcn = (((fc >> 2) & 3) == 0 &&
					       ((fc >> 4) & 0xf) == 8);

				spin_lock_bh(&dev->survey_lock);
				rf_2a4m1_survey_record_rx(&dev->survey, sfreq,
							  info.rssi, rx_air,
							  is_bcn);
				spin_unlock_bh(&dev->survey_lock);
			}

			rf_2a4m1_ap_ps_note(dev, info.data, flen);

			if (((fc >> 2) & 3) == 0) {	/* 802.11 mgmt */
				u8 sub = (fc >> 4) & 0xf;

				atomic_inc(&dev->rx_mgmt_sub[sub]);
				/*
				 * What our TARGET BSSID actually sent us, per subtype,
				 * counted HERE -- the last point before the core. The SME
				 * reports what it ACCEPTED; this reports what ARRIVED, and
				 * the gap between the two separates a frame lost in the air
				 * (an RX-window problem, fixed on the radio) from one lost in
				 * our own software (a delivery problem, fixed in code). The
				 * auth response is the frame in question: if it never appears
				 * here, the STA never heard it; if it appears here and the SME
				 * never sees it, we dropped it ourselves.
				 *
				 * scan_req is read without the lock on purpose: this is a
				 * diagnostic counter on the RX hot path, and a torn read costs
				 * one mis-binned frame, not a wrong verdict.
				 */
				if (flen >= 22 &&
				    ether_addr_equal(info.data + 16, dev->connect_bssid)) {
					dev->dbg_ap_sub[sub]++;
					if (rf_2a4m1_sweeping(dev))
						dev->dbg_ap_sub_scan[sub]++;
					/*
					 * The FCS question, on the frame where the answer
					 * matters. An Open-System auth-response is exactly
					 * 30 bytes of 802.11, so MPDU_LEN says outright
					 * whether a 4-byte FCS is appended -- rather than
					 * inferring it from DECRYPT, which is what the
					 * strip currently does.
					 */
					if (sub == 11) {
						dev->dbg_auth_mpdu_len = mpdu_len;
						dev->dbg_auth_payload_len = payload_len;
						dev->dbg_auth_flen = flen;
						dev->dbg_auth_decrypt =
							!!(rxinfo & MT_RXINFO_DECRYPT);
					}
				}
				/*
				 * The AP's VERDICT on us, in its own words. A
				 * counted assoc-response says only that the AP
				 * replied -- not that it said yes; and a deauth's
				 * reason code names exactly why it threw us off
				 * (e.g. 15 = 4-way timeout). Without these two
				 * fields "associated" is an assumption.
				 * Mgmt body starts at 24: assoc-resp is
				 * cap(2) status(2) aid(2); deauth is reason(2).
				 */
				/* C17 hop 1: classify every mgmt frame by subtype before anything
				 * else can consume it, so a missing Assoc-Resp/Auth can be told
				 * apart from a missing delivery downstream. */
				if (sub < 16)
					dev->dbg_rx_hop_seen[sub]++;
				if ((sub == 1 || sub == 11) && flen < 30) {
					dev->dbg_rx_hop_short[sub]++;
					/* C17 candidate (b): is the frame short ON THE WIRE (RXWI MPDU_LEN) or only
					 * by the time the core receives it? fc/seq identify the frame.
					 */
					if (dev->dbg_rx_hop_short[sub] <= 4)
						dev_info(dev->dev,
							 "rx short mgmt: sub=%u mpdu_len=%u payload_len=%u flen=%u info_len=%u fc=0x%04x seq=0x%04x\n",
							 sub, mpdu_len, payload_len, flen, info.len,
							 flen >= 2 ? get_unaligned_le16(info.data) : 0,
							 flen >= 24 ? (unsigned)(get_unaligned_le16(info.data + 22) & 0xfff0) : 0);
				}
				if (sub == 1 && flen >= 30)
					dev_info(dev->dev,
						 "rx assoc-resp: status=%u aid=0x%04x from %pM\n",
						 get_unaligned_le16(info.data + 26),
						 get_unaligned_le16(info.data + 28),
						 info.data + 10);
				else if (sub == 12 && flen >= 26)
					dev_info(dev->dev,
						 "rx DEAUTH: reason=%u from %pM\n",
						 get_unaligned_le16(info.data + 24),
						 info.data + 10);
				else if (sub == 11 && flen >= 30)
					dev_info(dev->dev,
						 "rx auth: alg=%u seq=%u status=%u from %pM\n",
						 get_unaligned_le16(info.data + 24),
						 get_unaligned_le16(info.data + 26),
						 get_unaligned_le16(info.data + 28),
						 info.data + 10);
				/* Was it the AP we were actually asked to join?
				 * SA = addr2, at offset 10 of the mgmt header. */
				if (flen >= 16 &&
				    ether_addr_equal(info.data + 10,
						     dev->connect_bssid)) {
					if (sub == 5)
						atomic_inc(&dev->rx_proberesp_target);
					else if (sub == 11)
						atomic_inc(&dev->rx_auth_target);
				}
				/*
				 * Capture the connect target's beacon (8) /
				 * probe-response (5) so the connect completion can
				 * publish its BSS to cfg80211 with the AP's real IEs
				 * before reporting success -- a FullMAC driver must
				 * announce the AP (a scan or an inform_bss) first, or
				 * cfg80211 warns. Record the signal on every match and
				 * the raw frame whenever it fits the fixed buffer.
				 */
				if ((sub == 8 || sub == 5) &&
				    dev->connect_pending && flen >= 16 &&
				    ether_addr_equal(info.data + 10,
						     dev->connect_bssid)) {
					spin_lock(&dev->bss_frame_lock);
					dev->bss_frame_rssi = info.rssi;
					if (flen >= 36 &&
					    flen <= sizeof(dev->bss_frame)) {
						memcpy(dev->bss_frame,
						       info.data, flen);
						dev->bss_frame_len = flen;
					}
					spin_unlock(&dev->bss_frame_lock);
				}
				/*
				 * Scan harvest: while a scan is dwelling on this
				 * channel, publish EVERY beacon / probe-response
				 * to cfg80211's BSS table (not just the connect
				 * target) -- this is what feeds `iw scan` and
				 * SSID-driven connect.  A no-op when no scan runs.
				 */
				if (sub == 8 || sub == 5) {
					/*
					 * Same frame, two consumers, two spans: the scan
					 * path is handed flen (RXWI MPDU_LEN, FCS-stripped),
					 * the SME path reads info.len (the 4-aligned
					 * unwrapped payload). Record both for our target's
					 * announces -- the two paths disagree about exactly
					 * this frame, so the discrepancy has to be visible
					 * at the one site that feeds them both.
					 */
					if (flen >= 22 &&
					    ether_addr_equal(info.data + 16,
							     dev->connect_bssid)) {
						dev->dbg_ap_bcn_flen = flen;
						dev->dbg_ap_bcn_infolen = info.len;
						dev->dbg_ap_bcn_count++;
					}
					rf_2a4m1_scan_rx_bss(dev, info.data,
							     flen, info.rssi);
				}
				/* Beacon is not a hostapd-subscribed subtype. Deliver
				 * it so a foreign BSSID can be reported as OBSS. */
				if (dev->ap_up && dev->ndev &&
				    dev->ndev->ieee80211_ptr &&
				    rf_2a4m1_iftype_is_ap(dev->ndev->ieee80211_ptr->iftype) &&
				    ((RF_2A4M1_AP_RX_STYPE_MASK & (1u << sub)) ||
				     sub == (IEEE80211_STYPE_BEACON >> 4)) &&
				    info.data && rxwi) {
					u16 rate_w = get_unaligned_le16(rxwi +
						MT_RXWI_OFF_RATE);
					u8 gain = rxwi[MT_RXWI_OFF_GAIN];
					u8 ant = rxwi[RF2A4M1_RXWI_OFF_ANT];
					int rssi = rf_2a4m1_phy_rssi_dbm(dev,
						rate_w, gain, ant);

					rf_2a4m1_ap_rx_mgmt(dev, info.data,
							    flen, rssi);
				} else if (!dev->ap_up && dev->ndev &&
					   dev->ndev->ieee80211_ptr &&
					   rf_2a4m1_iftype_is_sta(dev->ndev->ieee80211_ptr->iftype) &&
					   (sub == (IEEE80211_STYPE_ACTION >> 4) ||
					    sub == (IEEE80211_STYPE_PROBE_REQ >> 4)) &&
					   info.data && rxwi) {
					u16 rate_w = get_unaligned_le16(rxwi +
						MT_RXWI_OFF_RATE);
					u8 gain = rxwi[MT_RXWI_OFF_GAIN];
					u8 ant = rxwi[RF2A4M1_RXWI_OFF_ANT];
					int rssi = rf_2a4m1_phy_rssi_dbm(dev,
						rate_w, gain, ant);

					rf_2a4m1_sta_rx_mgmt(dev, info.data,
							     flen, rssi);
				} else if (!dev->ap_up &&
					   READ_ONCE(dev->mesh_joined) &&
					   dev->ndev &&
					   dev->ndev->ieee80211_ptr &&
					   dev->ndev->ieee80211_ptr->iftype ==
					   NL80211_IFTYPE_MESH_POINT &&
					   sub == (IEEE80211_STYPE_ACTION >> 4) &&
					   info.data) {
					rf_2a4m1_mesh_rx_action(dev, info.data,
								flen);
				}
				/*
				 * Beacon / probe-response detail, incl. RSSI --
				 * dev_dbg, not dev_info: in a busy 2.4 GHz cell
				 * this fires many times per second. Enable via
				 * dynamic debug when diagnosing why a connect
				 * never leaves the scan state.
				 */
				if (sub == 8 || sub == 5) {
					/*
					 * Log the first few with the SOURCE BSSID: which AP
					 * we hear is the only direct evidence of the channel
					 * the radio is REALLY on -- a retune that silently
					 * does not take effect still delivers beacons, just
					 * from the old channel's APs. Bounded so a busy cell
					 * cannot flood the log.
					 */
					if (atomic_inc_return(&dev->rx_bcn_logged) <= 10)
						dev_info(dev->dev,
							 "rx mgmt sub=%u rssi=%d snr=%d mcs=%u from %pM\n",
							 sub, info.rssi, info.snr,
							 info.mcs,
							 flen >= 16 ? info.data + 10 : info.data);
					else
						dev_dbg(dev->dev,
							"rx mgmt sub=%u rssi=%d snr=%d mcs=%u from %pM\n",
							sub, info.rssi, info.snr,
							info.mcs,
							flen >= 16 ? info.data + 10 : info.data);
				}
			}
		}

		/*
		 * HW-decrypt status from the RXWI rxinfo word: the chip decrypted
		 * this frame iff DECRYPT is set and neither ICV nor MIC error. Count
		 * the encrypted data plane so the L3 round-trip can prove the traffic
		 * was HW-crypted (not software CCMP).
		 */
		{
			bool hw_dec = (rxinfo & MT_RXINFO_DECRYPT) &&
				      !(rxinfo & (MT_RXINFO_ICVERR |
						  MT_RXINFO_MICERR));

			if (flen >= 2 && info.data &&
			    ((info.data[0] >> 2) & 3) == 2) {	/* data frame */
				if (info.data[1] & 0x40)	/* FC.Protected */
					atomic_inc(&dev->rx_data_protected);
				if (rxinfo & (MT_RXINFO_ICVERR | MT_RXINFO_MICERR))
					atomic_inc(&dev->rx_mic_err);
				if (hw_dec &&
				    atomic_inc_return(&dev->rx_data_decrypt_ok) == 1)
					dev_info(dev->dev,
						 "hwcrypto: first HW-decrypted RX data frame (RXINFO.DECRYPT set, MIC OK) -- chip decrypt path live\n");
				if (dev->ap_up && flen >= 24 &&
				    (info.data[1] & 0x01)) {	/* ToDS from AP STA */
					int aidx = rf_2a4m1_ap_find(dev, info.data + 10);

					if (aidx >= 0) {
						u8 rx_ac = RF_2A4M1_QOS_AC_BE;
						u32 dur_us;

						if ((info.data[0] & 0x80) && flen >= 26)
							rx_ac = rf_2a4m1_qos_up_to_ac(info.data[24] & 7);
						dur_us = rf_2a4m1_airtime_estimate_us(
							info.phy_mode, (u8)info.mcs,
							(u8)info.bw_mhz, info.short_gi,
							flen, false);
						spin_lock_bh(&dev->ap_airtime_lock);
						rf_2a4m1_airtime_charge_rx(
							&dev->ap_airtime, (u8)aidx,
							rx_ac, dur_us,
							(u32)jiffies_to_msecs(jiffies));
						dev->ap_sta_rssi[aidx] = info.rssi;
						dev->ap_sta_rssi_valid[aidx] = true;
						dev->ap_sta_rx_packets[aidx]++;
						dev->ap_sta_rx_bytes[aidx] += flen;
						dev->ap_sta_rx_phy[aidx] = info.phy_mode;
						dev->ap_sta_rx_mcs[aidx] = (u8)info.mcs;
						dev->ap_sta_rx_bw[aidx] = (u8)info.bw_mhz;
						dev->ap_sta_rx_sgi[aidx] = info.short_gi;
						dev->ap_sta_rxrate_valid[aidx] = true;
						spin_unlock_bh(&dev->ap_airtime_lock);
					}
				}
			}

			/* C17 hop 2: the mgmt frame either goes to the netdev path or to the
			 * core SME -- never both. Counting both sides per subtype is what tells
			 * "the core never got it" from "the core got it and dropped it". */
			{
				u8 hsub = (flen >= 2 && info.data)
					? (u8)((info.data[0] >> 4) & 0xf) : 0xff;

				mutex_lock(&dev->sme_lock);
				if (!rf_2a4m1_rx_to_netdev(dev, info.data, flen, hw_dec, rxinfo)) {
					if (hsub < 16)
						dev->dbg_rx_hop_delivered[hsub]++;
					rf_2a4m1_sme_set_time_ms(&dev->sme,
								 rf_2a4m1_plat_time_ms());
					rf_2a4m1_hal_deliver_rx(&dev->hal, &info);
					/* The frame just went to the SME, so any group-key verdict it
					 * caused is here now: the event row is driven from here, not
					 * only from the connect worker (rf_2a4m1_sta_bip_note). */
					rf_2a4m1_sta_bip_note(dev);
					rf_2a4m1_sta_after_rx(dev);
				} else {
					if (hsub < 16)
						dev->dbg_rx_hop_netdev[hsub]++;
					atomic_inc(&dev->rx_netdev_ok);
				}
				mutex_unlock(&dev->sme_lock);
			}
		}
	}
}

/* One line each for BBP, RF bank 0 (the channel synth), and the MAC block.
 * 0x1400 is MT_RX_FILTR_CFG. 0x1700/1704/1708 are RX_STA_CNT. 0x170c/1710/1714
 * are TX_STA_CNT. A negative BBP/RF value is the reader's errno, not a byte. */
void rf_2a4m1_front_snapshot(struct rf_2a4m1_dev *dev, const char *when,
			     int chan, bool park, bool arm_rx)
{
	static const u8 bbp_n[] = { 0, 1, 2, 3, 4, 47, 105 };
	static const u8 rf_n[] = { 17, 18, 19, 20 };
	int bbp[7], rf[4], i, park_rc = 0, rx_was_off;
	u32 mac, filtr, c0, c1, c2, t0, t1, t2;

	if (!rf2a4m1_debug_trace)
		return;

	if (park) {
		park_rc = rf_2a4m1_do_set_channel(dev, chan);
		if (park_rc)
			dev_err(dev->dev, "front when=%s park ch=%d failed %d\n",
				when, chan, park_rc);
	}

	mac = rf_2a4m1_reg_read(dev, MT_MAC_SYS_CTRL);
	rx_was_off = (mac & MT_MAC_SYS_CTRL_ENABLE_RX) ? 0 : 1;
	if (arm_rx && rx_was_off) {
		mac |= MT_MAC_SYS_CTRL_ENABLE_TX | MT_MAC_SYS_CTRL_ENABLE_RX;
		rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL, mac);
	}

	(void)rf_2a4m1_reg_read(dev, MT_RX_STA_CNT0);
	(void)rf_2a4m1_reg_read(dev, MT_RX_STA_CNT1);
	(void)rf_2a4m1_reg_read(dev, MT_RX_STA_CNT2);
	(void)rf_2a4m1_reg_read(dev, MT_TX_STA_CNT0);
	(void)rf_2a4m1_reg_read(dev, MT_TX_STA_CNT1);
	(void)rf_2a4m1_reg_read(dev, MT_TX_STA_CNT2);
	msleep(200);

	mac = rf_2a4m1_reg_read(dev, MT_MAC_SYS_CTRL);
	filtr = rf_2a4m1_reg_read(dev, MT_RX_FILTR_CFG);
	c0 = rf_2a4m1_reg_read(dev, MT_RX_STA_CNT0);
	c1 = rf_2a4m1_reg_read(dev, MT_RX_STA_CNT1);
	c2 = rf_2a4m1_reg_read(dev, MT_RX_STA_CNT2);
	t0 = rf_2a4m1_reg_read(dev, MT_TX_STA_CNT0);
	t1 = rf_2a4m1_reg_read(dev, MT_TX_STA_CNT1);
	t2 = rf_2a4m1_reg_read(dev, MT_TX_STA_CNT2);
	for (i = 0; i < 7; i++)
		bbp[i] = rf_2a4m1_bbp_rr(dev, bbp_n[i]);
	for (i = 0; i < 4; i++)
		rf[i] = rf_2a4m1_rf_rr(dev, 0, rf_n[i]);

	dev_info(dev->dev,
		 "front when=%s chan=%d bbp r0=%d r1=%d r2=%d r3=%d r4=%d r47=%d r105=%d\n",
		 when, chan, bbp[0], bbp[1], bbp[2], bbp[3], bbp[4], bbp[5],
		 bbp[6]);
	dev_info(dev->dev,
		 "front when=%s rf0 r17=%d r18=%d r19=%d r20=%d\n",
		 when, rf[0], rf[1], rf[2], rf[3]);
	dev_info(dev->dev,
		 "front when=%s mac 1004=0x%08x 1400_rxfiltr=0x%08x 1700=0x%08x 1704=0x%08x 1708=0x%08x 170c_tx=0x%08x 1710_tx=0x%08x 1714_tx=0x%08x false_cca=%u phy_err=%u crc_err=%u rxsubmit=%d rxcomplete=%d subfail=%d window_ms=200 rx_en=%d rx_was_off=%d park_rc=%d\n",
		 when, mac, filtr, c0, c1, c2, t0, t1, t2,
		 c1 & 0xffff, c0 >> 16, c0 & 0xffff,
		 atomic_read(&dev->rx_urb_sub), atomic_read(&dev->rx_urbs),
		 atomic_read(&dev->rx_urb_sub_fail),
		 (mac & MT_MAC_SYS_CTRL_ENABLE_RX) ? 1 : 0, rx_was_off, park_rc);
}

/* The ksmoke ring is LOG_BUF_SHIFT=17 (128 KiB). A line per register does not
 * fit, so the body lives here and userspace cats /proc/rf2a4m1-regdump.
 * dmesg gets only the begin/end markers. */
#define RF_2A4M1_REGDUMP_SZ	(96 * 1024)

static char *rf_2a4m1_regdump_buf;
static size_t rf_2a4m1_regdump_len;
static bool rf_2a4m1_regdump_ready;
static struct proc_dir_entry *rf_2a4m1_regdump_pde;

static ssize_t rf_2a4m1_regdump_read(struct file *file, char __user *buf,
				     size_t count, loff_t *ppos)
{
	if (!rf_2a4m1_regdump_ready || !rf_2a4m1_regdump_buf)
		return 0;
	return simple_read_from_buffer(buf, count, ppos, rf_2a4m1_regdump_buf,
				       rf_2a4m1_regdump_len);
}

RF_2A4M1_PROC_READ(rf_2a4m1_regdump_ops, rf_2a4m1_regdump_read);

static char *rf_2a4m1_regdump_put(char *p, char *end, const char *fmt, ...)
{
	va_list ap;
	int n;

	if (p >= end)
		return end;
	va_start(ap, fmt);
	n = vsnprintf(p, end - p, fmt, ap);
	va_end(ap);
	if (n < 0 || (size_t)n >= (size_t)(end - p))
		return end;
	return p + n;
}

void rf_2a4m1_regdump(struct rf_2a4m1_dev *dev)
{
	static const u8 banks[] = { 0, 4, 5 };
	char *p, *end;
	unsigned int off, i, reg;

	if (!rf2a4m1_debug_trace)
		return;
	rf_2a4m1_regdump_ready = false;
	dev_info(dev->dev, "regdump begin\n");
	if (!rf_2a4m1_regdump_buf)
		rf_2a4m1_regdump_buf = vmalloc(RF_2A4M1_REGDUMP_SZ);
	if (!rf_2a4m1_regdump_buf) {
		dev_err(dev->dev, "regdump alloc failed\n");
		return;
	}
	p = rf_2a4m1_regdump_buf;
	end = p + RF_2A4M1_REGDUMP_SZ;
	p = rf_2a4m1_regdump_put(p, end, "regdump begin\n");
	for (off = 0; off <= 0x17fc && p < end; off += 4) {
		if (off >= 0x1700 && off <= 0x171c)
			continue;
		p = rf_2a4m1_regdump_put(p, end, "mac %04x %08x\n", off,
					 rf_2a4m1_reg_read(dev, (u16)off));
	}
	for (i = 0; i < 256 && p < end; i++)
		p = rf_2a4m1_regdump_put(p, end, "bbp %u %d\n", i,
					 rf_2a4m1_bbp_rr(dev, (u8)i));
	for (i = 0; i < ARRAY_SIZE(banks) && p < end; i++) {
		for (reg = 0; reg < 64 && p < end; reg++)
			p = rf_2a4m1_regdump_put(p, end, "rf %u %u %d\n",
						 banks[i], reg,
						 rf_2a4m1_rf_rr(dev, banks[i],
								 (u8)reg));
	}
	if (p >= end) {
		rf_2a4m1_regdump_len = 0;
		dev_err(dev->dev, "regdump truncated\n");
		return;
	}
	p = rf_2a4m1_regdump_put(p, end, "regdump end\n");
	if (p >= end) {
		rf_2a4m1_regdump_len = 0;
		dev_err(dev->dev, "regdump truncated\n");
		return;
	}
	rf_2a4m1_regdump_len = p - rf_2a4m1_regdump_buf;
	if (!rf_2a4m1_regdump_pde)
		rf_2a4m1_regdump_pde = proc_create("rf2a4m1-regdump", 0444,
						   NULL, &rf_2a4m1_regdump_ops);
	if (!rf_2a4m1_regdump_pde) {
		dev_err(dev->dev, "regdump proc create failed\n");
		return;
	}
	rf_2a4m1_regdump_ready = true;
	dev_info(dev->dev, "regdump end bytes=%zu\n", rf_2a4m1_regdump_len);
}

int rf_2a4m1_usb_rx_start(struct rf_2a4m1_dev *dev)
{
	unsigned int pipe = usb_rcvbulkpipe(dev->udev,
			dev->in_eps[RF_2A4M1_EP_IN_RX] & USB_ENDPOINT_NUMBER_MASK);
	int i, ret;

	for (i = 0; i < RF_2A4M1_RX_URBS; i++) {
		struct rf_2a4m1_rx_urb *rx = &dev->rx[i];

		rx->dev = dev;
		rx->buf = kmalloc(RF_2A4M1_RX_BUF_SZ, GFP_KERNEL);
		rx->urb = usb_alloc_urb(0, GFP_KERNEL);
		if (!rx->buf || !rx->urb) {
			ret = -ENOMEM;
			goto err;
		}
		usb_fill_bulk_urb(rx->urb, dev->udev, pipe,
				  rx->buf, RF_2A4M1_RX_BUF_SZ,
				  rf_2a4m1_rx_complete, rx);
		/* IT-277 §3(a): the ring's FIRST submission needs the paint as much as every resubmit -- a
		 * buffer that went out virgin would report a corrupt RXWI for a device that never wrote it. */
		rf_2a4m1_rxcap_canary_fill(rx);
		ret = usb_submit_urb(rx->urb, GFP_KERNEL);
		if (ret) {
			atomic_inc(&dev->rx_urb_sub_fail);
			goto err;
		}
		atomic_inc(&dev->rx_urb_sub);
	}
	dev_info(dev->dev, "rx submit: submitted=%d ring=%d\n",
		 atomic_read(&dev->rx_urb_sub), RF_2A4M1_RX_URBS);
	return 0;
err:
	rf_2a4m1_usb_rx_stop(dev);
	return ret;
}

/* Quiesce MAC RX/TX and USB DMA before tearing down the host RX ring on unbind.
 * Leaving MAC RX + USB RX DMA pumping into EP 0x84 with no host URBs wedges the
 * MT7601U USB controller. Do NOT clear MT_WLAN_FUN_CTRL_WLAN_EN here: on our
 * NDS32 firmware, deasserting WLAN_EN powers down the MCU while the USB SIE
 * remains attached, causing the subsequent USB bus reset (QEMU release or
 * usb_reset_device() on rebind) to fail GET_DESCRIPTOR with -32/-110 and drop
 * the dongle off the bus. */
void rf_2a4m1_usb_stop_hardware(struct rf_2a4m1_dev *dev)
{
	if (!dev || !dev->udev || dev->udev->state == USB_STATE_NOTATTACHED)
		return;

	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL, 0);
	rf_2a4m1_reg_write(dev, MT_USB_DMA_CFG, 0);
	usleep_range(1000, 1500);
}

void rf_2a4m1_usb_rx_stop(struct rf_2a4m1_dev *dev)
{
	int i;

	dev->rx_running = false;
	rf_2a4m1_usb_stat_stop(dev);
	WRITE_ONCE(dev->rx_resub_mask, 0);
	for (i = 0; i < RF_2A4M1_RX_URBS; i++) {
		struct rf_2a4m1_rx_urb *rx = &dev->rx[i];

		if (rx->urb) {
			usb_kill_urb(rx->urb);
			usb_free_urb(rx->urb);
			rx->urb = NULL;
		}
		kfree(rx->buf);
		rx->buf = NULL;
	}
	/*
	 * Order matters. The URBs are dead, so nothing new can be queued; now
	 * flush the worker (which may still be delivering -- and delivering can
	 * radiate), then wait out the TX URBs it submitted, then drop whatever
	 * never got delivered.
	 */
	cancel_work_sync(&dev->rx_work);
	rf_2a4m1_ba_hold_flush(dev);
	usb_kill_anchored_urbs(&dev->tx_anchor);
	skb_queue_purge(&dev->rx_queue);
	dev->rx_running = false;
}

/*
 * Idempotent RX bring-up.  Enable the MAC RX/TX engine (if the chip came up) +
 * start the TX-status drain + arm the bulk-IN ring -- but only once.  A scan
 * needs RX live before any connect starts it (a standalone `iw scan` before an
 * association must still hear beacons), and a later connect-time hal_start then
 * finds the ring already up and no-ops it here.  rf_2a4m1_usb_rx_start() is NOT
 * idempotent (it re-kmallocs + re-submits every URB), so the rx_running guard is
 * what makes a second caller safe.
 */
int rf_2a4m1_usb_rx_ensure(struct rf_2a4m1_dev *dev)
{
	int ret;

	if (dev->state == RF_2A4M1_STATE_REMOVING)
		return -ENODEV;
	if (dev->rx_running)
		return 0;
	if (dev->hw_inited)
		rf_2a4m1_mac_start_rx(dev);
	rf_2a4m1_usb_stat_start(dev);
	ret = rf_2a4m1_usb_rx_start(dev);
	if (ret)
		return ret;
	dev->rx_running = true;
	return 0;
}

/*
 * Stop everything that can touch dev from outside a cfg80211 op: the RX URBs and their worker,
 * the TX URBs, the status poll and the AP works. For the two callers that go on to free dev:
 * the probe error path and .disconnect. The TX anchor is poisoned, so a frame already past the
 * netdev queue fails its submit instead of completing into freed memory.
 */
void rf_2a4m1_usb_quiesce(struct rf_2a4m1_dev *dev)
{
	int i;

	dev->state = RF_2A4M1_STATE_REMOVING;
	rf_2a4m1_usb_stat_stop(dev);
	rf_2a4m1_usb_rx_stop(dev);
	usb_poison_anchored_urbs(&dev->tx_anchor);
	cancel_work_sync(&dev->ap_tim_work);
	cancel_delayed_work_sync(&dev->ap_ps_retry_work);
	cancel_delayed_work_sync(&dev->ap_grp_dtim_work);
	cancel_delayed_work_sync(&dev->ap_txstat_work);

	/* ap_stop frees these only for an AP that came up; a failed start_ap leaves them behind.
	 * The lock is for the rf2a4m1-ps reader, which .disconnect unbinds later. */
	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	kfree(dev->ap_grp);
	dev->ap_grp = NULL;
	for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++) {
		kfree(dev->ap_sta_ps[i]);
		dev->ap_sta_ps[i] = NULL;
	}
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	kfree(dev->rx_ccmp_scratch);
	dev->rx_ccmp_scratch = NULL;
	dev->rx_ccmp_scratch_sz = 0;
}

/*
 * Non-destructive USB suspend quiesce: stops periodic stat/AP works, bulk-IN
 * RX URBs + worker, and in-flight TX URBs without setting STATE_REMOVING,
 * poisoning tx_anchor, or freeing AP PS / crypto scratch state needed across
 * resume / reset_resume.
 */
void rf_2a4m1_usb_suspend_quiesce(struct rf_2a4m1_dev *dev)
{
	rf_2a4m1_usb_stat_stop(dev);
	rf_2a4m1_usb_rx_stop(dev);
	cancel_work_sync(&dev->ap_tim_work);
	cancel_delayed_work_sync(&dev->ap_ps_retry_work);
	cancel_delayed_work_sync(&dev->ap_grp_dtim_work);
	cancel_delayed_work_sync(&dev->ap_txstat_work);
}

/* The two trace files outlive the device on purpose (they are read after it is gone), but not
 * the module: their read handlers are module text. */
void rf_2a4m1_usb_proc_exit(void)
{
	if (rf_2a4m1_seq_pde)
		remove_proc_entry("rf2a4m1-seq", NULL);
	rf_2a4m1_seq_pde = NULL;
	vfree(rf_2a4m1_seq_buf);
	rf_2a4m1_seq_buf = NULL;
	if (rf_2a4m1_regdump_pde)
		remove_proc_entry("rf2a4m1-regdump", NULL);
	rf_2a4m1_regdump_pde = NULL;
	vfree(rf_2a4m1_regdump_buf);
	rf_2a4m1_regdump_buf = NULL;
}

/* --- ops --- */

void rf_2a4m1_usb_apply_tx_power_locked(struct rf_2a4m1_dev *dev)
{
	int ch, idx, qdbm;
	u8 alc_pwr, cap;

	if (!dev || !dev->hw_inited)
		return;
	ch = dev->cur_channel;
	if (ch < 1 || ch > 14)
		return;
	idx = ch - 1;
	alc_pwr = dev->ee.chan_pwr[idx] & 0x3f;
	qdbm = rf_2a4m1_txpwr_resolve_qdbm(&dev->txpwr, (u8)ch, 0);
	cap = (qdbm <= 0) ? 0u : (u8)min_t(int, qdbm / 2, 0x3f);
	if (alc_pwr > cap)
		alc_pwr = cap;
	rf_2a4m1_reg_rmw(dev, MT_TX_ALC_CFG_0, 0x3f3f, alc_pwr);
}

/* IEEE 802.11e/u WMM + QoS Map Set DSCP/Traffic-Class -> UP (0..7) -> AC.
 * EAPOL (0x888E) and TDLS (0x890D) map to UP 6 (AC_VO) so control never stalls. */
static u8 rf_2a4m1_dscp_to_up(struct rf_2a4m1_dev *dev, u8 dscp)
{
	if (!dev || !READ_ONCE(dev->qos_map_valid))
		return (dscp >> 3) & 7u;
	smp_rmb();
	return READ_ONCE(dev->qos_map_lut[dscp & 0x3fu]);
}

static u8 rf_2a4m1_eth_to_up(struct rf_2a4m1_dev *dev, const u8 *eth,
			     unsigned int eth_len)
{
	u16 ethertype;

	if (!eth || eth_len < ETH_HLEN)
		return 0;
	ethertype = ((u16)eth[12] << 8) | eth[13];
	if (ethertype == ETH_P_PAE || ethertype == 0x890d)
		return 6;
	if (ethertype == ETH_P_IP && eth_len >= ETH_HLEN + 2)
		return rf_2a4m1_dscp_to_up(dev, (eth[ETH_HLEN + 1] >> 2) & 0x3fu);
	if (ethertype == ETH_P_IPV6 && eth_len >= ETH_HLEN + 2)
		return rf_2a4m1_dscp_to_up(
			dev, (u8)(((eth[ETH_HLEN] & 0x0fu) << 2) |
				  (eth[ETH_HLEN + 1] >> 6)));
	return 0;
}

static u8 rf_2a4m1_eth_to_ac(struct rf_2a4m1_dev *dev, const u8 *eth,
			     unsigned int eth_len)
{
	return rf_2a4m1_qos_up_to_ac(rf_2a4m1_eth_to_up(dev, eth, eth_len));
}

void rf_2a4m1_usb_set_bssid(struct rf_2a4m1_dev *dev, const u8 *bssid)
{
	if (!dev || !dev->hw_inited || !bssid)
		return;
	rf_2a4m1_reg_write(dev, MT_MAC_BSSID_DW0, get_unaligned_le32(bssid));
	rf_2a4m1_reg_write(dev, MT_MAC_BSSID_DW1,
			   (u32)bssid[4] | ((u32)bssid[5] << 8));
}

int rf_2a4m1_usb_ibss_data_tx(struct rf_2a4m1_dev *dev, const u8 *eth,
			      unsigned int eth_len)
{
	struct rf_2a4m1_mpdu m;
	struct rf_2a4m1_tx_params tp;
	const u8 *da, *payload;
	unsigned int plen, o;
	u16 ethertype, sc;
	u8 *frame;
	int ret;

	if (!dev || !dev->hw_inited ||
	    dev->ibss.state != RF_2A4M1_IBSS_STATE_JOINED)
		return -ENODEV;
	if (eth_len < ETH_HLEN)
		return -EINVAL;
	plen = eth_len - ETH_HLEN;
	if (24 + 8 + plen + MT7601U_TXWI_SIZE + 8 > RF_2A4M1_TX_BUF_SZ)
		return -EMSGSIZE;

	da        = eth;
	ethertype = ((u16)eth[12] << 8) | eth[13];
	payload   = eth + ETH_HLEN;

	frame = kmalloc(24 + 8 + plen, GFP_ATOMIC);
	if (!frame)
		return -ENOMEM;

	/* IEEE 802.11 IBSS Data: ToDS=0, FromDS=0; A1=DA, A2=SA, A3=BSSID. */
	frame[0] = 0x08;
	frame[1] = 0x00;
	frame[2] = 0;
	frame[3] = 0;
	ether_addr_copy(frame + 4, da);
	ether_addr_copy(frame + 10, dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a);
	ether_addr_copy(frame + 16, dev->ibss.bssid.a);
	sc = (u16)(dev->data_seq++ << 4);
	put_unaligned_le16(sc, frame + 22);
	o = 24;
	frame[o++] = 0xaa; frame[o++] = 0xaa; frame[o++] = 0x03;
	frame[o++] = 0x00; frame[o++] = 0x00; frame[o++] = 0x00;
	frame[o++] = (u8)(ethertype >> 8);
	frame[o++] = (u8)(ethertype & 0xff);
	if (plen)
		memcpy(frame + o, payload, plen);
	o += plen;

	memset(&tp, 0, sizeof(tp));
	tp.wcid     = 0xff;
	tp.key_slot = 0xff;
	tp.ac       = rf_2a4m1_eth_to_ac(dev, eth, eth_len);
	tp.gen      = RF_2A4M1_HAL_GEN_LEGACY;
	tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
	tp.mcs      = 0;
	tp.bw_mhz   = (dev->cur_bw == 40 && tp.phy_mode == RF_2A4M1_HAL_PHY_HT) ? 40 : 20;
	tp.n_ss     = 1;
	tp.no_ack   = is_multicast_ether_addr(da);

	m.data = frame;
	m.len  = (u16)o;
	m.cap  = (u16)o;
	ret = dev->hal.ops->tx(&dev->hal, &m, &tp);
	kfree(frame);
	return ret;
}

int rf_2a4m1_usb_mesh_data_tx(struct rf_2a4m1_dev *dev, const u8 *eth,
			      unsigned int eth_len)
{
	struct rf_2a4m1_mpdu m;
	struct rf_2a4m1_tx_params tp;
	const u8 *da, *sa, *payload;
	unsigned int plen, o;
	u16 ethertype, sc;
	u8 up;
	u8 *frame;
	int ret;

	if (!dev || !dev->hw_inited || !READ_ONCE(dev->mesh_joined))
		return -ENODEV;
	if (eth_len < ETH_HLEN)
		return -EINVAL;
	plen = eth_len - ETH_HLEN;
	/* 32 B 4-addr QoS hdr + 6 B Mesh Control + 8 B LLC/SNAP + payload */
	if (32 + 6 + 8 + plen + MT7601U_TXWI_SIZE + 8 > RF_2A4M1_TX_BUF_SZ)
		return -EMSGSIZE;

	da        = eth;
	sa        = eth + ETH_ALEN;
	ethertype = ((u16)eth[12] << 8) | eth[13];
	payload   = eth + ETH_HLEN;
	up        = rf_2a4m1_eth_to_up(dev, eth, eth_len);

	frame = kmalloc(32 + 6 + 8 + plen, GFP_ATOMIC);
	if (!frame)
		return -ENOMEM;

	/* IEEE 802.11s Mesh Data: QoS-Data, ToDS=1 | FromDS=1, Mesh Control Present.
	 * Resolve next-hop RA via HWMP path table for unicast destinations. */
	frame[0] = 0x88;
	frame[1] = 0x03;
	frame[2] = 0;
	frame[3] = 0;
	if (!is_multicast_ether_addr(da)) {
		rf_2a4m1_mac_addr dst;
		struct rf_2a4m1_mesh_path *mp;
		bool trig_preq = false;

		memcpy(dst.a, da, ETH_ALEN);
		spin_lock_bh(&dev->mesh_path_lock);
		mp = rf_2a4m1_mesh_path_lookup(&dev->mesh_hwmp.table, &dst);
		ether_addr_copy(frame + 4, mp ? mp->next_hop.a : da);
		if (!mp && !dev->mesh_preq_pending &&
		    time_after(jiffies, dev->mesh_preq_jiffies + HZ)) {
			ether_addr_copy(dev->mesh_preq_dst, da);
			dev->mesh_preq_pending = true;
			dev->mesh_preq_jiffies = jiffies;
			trig_preq = true;
		}
		spin_unlock_bh(&dev->mesh_path_lock);
		if (trig_preq)
			schedule_work(&dev->mesh_preq_work);
	} else {
		ether_addr_copy(frame + 4, da);
	}
	ether_addr_copy(frame + 10, dev->ndev ? dev->ndev->dev_addr : dev->macaddr.a);
	ether_addr_copy(frame + 16, da);
	sc = (u16)(dev->data_seq++ << 4);
	put_unaligned_le16(sc, frame + 22);
	ether_addr_copy(frame + 24, sa);
	frame[30] = up & 7;
	frame[31] = 0x01;	/* Mesh Control Present */
	/* 6-byte Mesh Control: flags=0 (AE=0), TTL, 32-bit LE Mesh Seq */
	frame[32] = 0x00;
	frame[33] = READ_ONCE(dev->mesh_kcfg.dot11MeshTTL) ?
		    READ_ONCE(dev->mesh_kcfg.dot11MeshTTL) : 31u;
	put_unaligned_le32(++dev->mesh_seq, frame + 34);
	o = 38;
	frame[o++] = 0xaa; frame[o++] = 0xaa; frame[o++] = 0x03;
	frame[o++] = 0x00; frame[o++] = 0x00; frame[o++] = 0x00;
	frame[o++] = (u8)(ethertype >> 8);
	frame[o++] = (u8)(ethertype & 0xff);
	if (plen)
		memcpy(frame + o, payload, plen);
	o += plen;

	memset(&tp, 0, sizeof(tp));
	tp.wcid     = 0xff;
	tp.key_slot = 0xff;
	tp.tid      = up & 7;
	tp.ac       = rf_2a4m1_qos_up_to_ac(up);
	tp.gen      = RF_2A4M1_HAL_GEN_LEGACY;
	tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
	tp.mcs      = 0;
	tp.bw_mhz   = 20;
	tp.n_ss     = 1;
	tp.no_ack   = is_multicast_ether_addr(da);

	m.data = frame;
	m.len  = (u16)o;
	m.cap  = (u16)o;
	ret = dev->hal.ops->tx(&dev->hal, &m, &tp);
	kfree(frame);
	return ret;
}

static int rf_2a4m1_usb_hw_amsdu_tx(struct rf_2a4m1_dev *dev,
				    const u8 *amsdu, unsigned int amsdu_len,
				    u8 up)
{
	struct rf_2a4m1_mpdu m;
	struct rf_2a4m1_tx_params tp;
	unsigned int hdr_len = 26u, o;
	u16 sc;
	u8 *frame;
	int ret;

	if (!dev->hw_inited || !dev->hw_key_installed || !amsdu || !amsdu_len)
		return -ENODEV;
	if (hdr_len + amsdu_len + 24 + MT7601U_TXWI_SIZE + 8 > RF_2A4M1_TX_BUF_SZ)
		return -EMSGSIZE;

	frame = kmalloc(hdr_len + amsdu_len, GFP_ATOMIC);
	if (!frame)
		return -ENOMEM;

	/* IEEE 802.11 §9.3.2.2.2 STA->AP ToDS=1 A-MSDU: A1=BSSID, A2=SA, A3=BSSID. */
	sc = (u16)(dev->data_seq++ << 4);
	frame[0] = 0x88;				/* QoS-Data */
	frame[1] = 0x01 | 0x40;				/* toDS + Protected */
	frame[2] = 0; frame[3] = 0;
	ether_addr_copy(frame + 4,  dev->hw_peer);	/* A1 = BSSID */
	ether_addr_copy(frame + 10, dev->macaddr.a);	/* A2 = self  */
	ether_addr_copy(frame + 16, dev->hw_peer);	/* A3 = BSSID */
	put_unaligned_le16(sc, frame + 22);
	put_unaligned_le16((u16)((up & 7u) | IEEE80211_QOS_CTL_A_MSDU_PRESENT),
			   frame + 24);
	memcpy(frame + hdr_len, amsdu, amsdu_len);
	o = hdr_len + amsdu_len;

	memset(&tp, 0, sizeof(tp));
	tp.wcid     = dev->hw_wcid;
	tp.key_slot = dev->hw_wcid;
	{
		u8 pc = rf_2a4m1_sme_pairwise_cipher(&dev->sme);

		if (pc == RF_2A4M1_PMF_CIPHER_GCMP128 ||
		    pc == RF_2A4M1_PMF_CIPHER_GCMP256) {
			size_t cap = o + 24;
			u8 *enc;
			size_t elen;
			u64 pn;

			enc = kmalloc(cap, GFP_ATOMIC);
			if (!enc) {
				kfree(frame);
				return -ENOMEM;
			}
			pn = (u64)atomic64_inc_return(&dev->sw_tx_pn);
			elen = (pc == RF_2A4M1_PMF_CIPHER_GCMP256)
			       ? rf_2a4m1_gcmp256_encrypt_mpdu(enc, cap, frame, hdr_len,
							       frame + hdr_len, o - hdr_len,
							       dev->sme.installed_tk, 0, pn)
			       : rf_2a4m1_gcmp_encrypt_mpdu(enc, cap, frame, hdr_len,
							    frame + hdr_len, o - hdr_len,
							    dev->sme.installed_tk, 0, pn);
			kfree(frame);
			if (!elen) {
				kfree(enc);
				return -EIO;
			}
			frame = enc;
			o = (unsigned int)elen;
			tp.key_slot = 0xff;
		}
	}
	tp.ac  = rf_2a4m1_qos_up_to_ac(up);
	tp.tid = up & 7u;
	{
		u8 mcs, mcs_mask;
		u32 leg_mask;

		spin_lock_bh(&dev->link_lock);
		mcs = dev->tx_rc.cur_mcs;
		mcs_mask = dev->tx_mcs_mask;
		leg_mask = dev->tx_legacy_mask;
		spin_unlock_bh(&dev->link_lock);

		if (mcs_mask && (rf_2a4m1_tx_rate_adapt || !leg_mask ||
				 mcs_mask != 0xffu)) {
			if (!(mcs_mask & BIT(mcs & 7u))) {
				int hi = fls(mcs_mask) - 1;
				mcs = (hi >= 0) ? (u8)hi : 0u;
			}
			tp.mcs      = mcs;
			tp.gen      = RF_2A4M1_HAL_GEN_HT;
			tp.phy_mode = RF_2A4M1_HAL_PHY_HT;
		} else if (leg_mask) {
			int bit = fls(leg_mask) - 1;

			tp.gen = RF_2A4M1_HAL_GEN_LEGACY;
			if (bit >= 4) {
				tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
				tp.mcs = (u8)(bit - 4);
			} else {
				tp.phy_mode = RF_2A4M1_HAL_PHY_CCK;
				tp.mcs = (u8)bit;
			}
		} else {
			tp.mcs      = 0;
			tp.gen      = RF_2A4M1_HAL_GEN_HT;
			tp.phy_mode = RF_2A4M1_HAL_PHY_HT;
		}
	}
	tp.bw_mhz = (dev->cur_bw == 40 && tp.phy_mode == RF_2A4M1_HAL_PHY_HT) ? 40 : 20;
	tp.n_ss   = 1;

	m.data = frame;
	m.len  = (u16)o;
	m.cap  = (u16)o;
	ret = dev->hal.ops->tx(&dev->hal, &m, &tp);
	kfree(frame);
	return ret;
}

static bool rf_2a4m1_tx_amsdu_add_eth_locked(struct rf_2a4m1_dev *dev,
					     const u8 *eth,
					     unsigned int eth_len)
{
	rf_2a4m1_mac_addr da, sa;
	unsigned int plen = eth_len - ETH_HLEN;

	if (eth_len < ETH_HLEN || eth_len > RF_2A4M1_TX_AMSDU_MSDU_CAP)
		return false;
	memcpy(da.a, eth, ETH_ALEN);
	memcpy(sa.a, eth + ETH_ALEN, ETH_ALEN);
	dev->tx_amsdu_snap[0] = 0xaa;
	dev->tx_amsdu_snap[1] = 0xaa;
	dev->tx_amsdu_snap[2] = 0x03;
	dev->tx_amsdu_snap[3] = 0x00;
	dev->tx_amsdu_snap[4] = 0x00;
	dev->tx_amsdu_snap[5] = 0x00;
	dev->tx_amsdu_snap[6] = eth[12];
	dev->tx_amsdu_snap[7] = eth[13];
	if (plen)
		memcpy(dev->tx_amsdu_snap + 8, eth + ETH_HLEN, plen);
	return rf_2a4m1_amsdu_build_add(&dev->tx_amsdu_b, &da, &sa,
					dev->tx_amsdu_snap, (u16)(8u + plen));
}

void rf_2a4m1_tx_amsdu_flush(struct rf_2a4m1_dev *dev, bool drop)
{
	u8 *buf = NULL;
	unsigned int len = 0;
	size_t cnt = 0;
	u8 up = 0;

	if (!dev)
		return;
	if (drop)
		cancel_delayed_work_sync(&dev->tx_amsdu_work);

	spin_lock_bh(&dev->tx_amsdu_lock);
	if (dev->tx_amsdu_active) {
		cnt = dev->tx_amsdu_b.count;
		up = dev->tx_amsdu_up;
		if (!drop) {
			if (cnt <= 1) {
				len = dev->tx_amsdu_first_len;
				buf = kmemdup(dev->tx_amsdu_first_eth, len, GFP_ATOMIC);
			} else {
				len = (unsigned int)dev->tx_amsdu_b.pos;
				buf = kmemdup(dev->tx_amsdu_buf, len, GFP_ATOMIC);
			}
		}
		dev->tx_amsdu_active = false;
		dev->tx_amsdu_first_len = 0;
		dev->tx_amsdu_b.count = 0;
		dev->tx_amsdu_b.pos = 0;
	}
	spin_unlock_bh(&dev->tx_amsdu_lock);

	if (buf && len) {
		if (cnt <= 1) {
			(void)rf_2a4m1_usb_hw_data_tx_raw(dev, buf, len);
		} else {
			if (!rf_2a4m1_usb_hw_amsdu_tx(dev, buf, len, up)) {
				atomic_inc(&dev->tx_amsdu_mpdus);
				atomic_add((int)cnt, &dev->tx_amsdu_subframes);
			}
		}
	}
	kfree(buf);
}

static void rf_2a4m1_tx_amsdu_work_fn(struct work_struct *work)
{
	struct rf_2a4m1_dev *dev = container_of(work, struct rf_2a4m1_dev,
						tx_amsdu_work.work);

	rf_2a4m1_tx_amsdu_flush(dev, false);
}

static bool rf_2a4m1_tx_is_tdls_peer(struct rf_2a4m1_dev *dev, const u8 *da)
{
	bool found = false;
	int ti;

	spin_lock_bh(&dev->tdls_lock);
	for (ti = 0; ti < RF_2A4M1_TDLS_MAX_PEERS; ti++) {
		if (dev->tdls_peers[ti].used && dev->tdls_peers[ti].enabled &&
		    ether_addr_equal(dev->tdls_peers[ti].mac, da)) {
			found = true;
			break;
		}
	}
	spin_unlock_bh(&dev->tdls_lock);
	return found;
}

int rf_2a4m1_usb_hw_data_tx(struct rf_2a4m1_dev *dev, const u8 *eth,
			    unsigned int eth_len)
{
	u16 ethertype;
	u8 up, pc;
	bool eligible;

	if (!dev->hw_inited || !dev->hw_key_installed)
		return -ENODEV;
	if (eth_len < ETH_HLEN)
		return -EINVAL;
	ethertype = ((u16)eth[12] << 8) | eth[13];
	pc = rf_2a4m1_sme_pairwise_cipher(&dev->sme);
	eligible = rf_2a4m1_tx_amsdu && dev->sme.qos_enabled &&
		   !dev->wdev.use_4addr &&
		   eth_len <= RF_2A4M1_TX_AMSDU_MSDU_CAP &&
		   ethertype >= ETH_P_802_3_MIN &&
		   (pc == RF_2A4M1_PMF_CIPHER_CCMP128 ||
		    pc == RF_2A4M1_PMF_CIPHER_GCMP128 ||
		    pc == RF_2A4M1_PMF_CIPHER_GCMP256) &&
		   !is_multicast_ether_addr(eth) &&
		   ethertype != ETH_P_PAE && ethertype != 0x890d &&
		   !rf_2a4m1_tx_is_tdls_peer(dev, eth);
	if (!eligible) {
		if (READ_ONCE(dev->tx_amsdu_active))
			rf_2a4m1_tx_amsdu_flush(dev, false);
		return rf_2a4m1_usb_hw_data_tx_raw(dev, eth, eth_len);
	}

	WRITE_ONCE(dev->sta_last_act_jiffies, jiffies);
	if (READ_ONCE(dev->sta_in_ps))
		WRITE_ONCE(dev->sta_in_ps, false);
	up = rf_2a4m1_eth_to_up(dev, eth, eth_len);

	for (;;) {
		u8 *flush_buf = NULL;
		unsigned int flush_len = 0;
		size_t flush_cnt = 0;
		u8 flush_up = 0;
		bool queued = false;
		bool arm_timer = false;

		spin_lock_bh(&dev->tx_amsdu_lock);
		if (!dev->tx_amsdu_active) {
			memcpy(dev->tx_amsdu_first_eth, eth, eth_len);
			dev->tx_amsdu_first_len = (u16)eth_len;
			dev->tx_amsdu_up = up;
			dev->tx_amsdu_active = true;
			dev->tx_amsdu_b.count = 1;
			dev->tx_amsdu_b.pos = 0;
			queued = true;
			arm_timer = true;
		} else if (dev->tx_amsdu_up == up) {
			if (dev->tx_amsdu_b.count == 1) {
				rf_2a4m1_amsdu_build_init(&dev->tx_amsdu_b,
							  dev->tx_amsdu_buf,
							  sizeof(dev->tx_amsdu_buf),
							  RF_2A4M1_TX_AMSDU_MAX);
				if (rf_2a4m1_tx_amsdu_add_eth_locked(
					    dev, dev->tx_amsdu_first_eth,
					    dev->tx_amsdu_first_len) &&
				    rf_2a4m1_tx_amsdu_add_eth_locked(dev, eth, eth_len)) {
					queued = true;
				}
			} else if (rf_2a4m1_tx_amsdu_add_eth_locked(dev, eth, eth_len)) {
				queued = true;
			}
		}
		if (!queued) {
			flush_cnt = dev->tx_amsdu_b.count;
			flush_up = dev->tx_amsdu_up;
			if (flush_cnt <= 1) {
				flush_len = dev->tx_amsdu_first_len;
				flush_buf = kmemdup(dev->tx_amsdu_first_eth,
						    flush_len, GFP_ATOMIC);
			} else {
				flush_len = (unsigned int)dev->tx_amsdu_b.pos;
				flush_buf = kmemdup(dev->tx_amsdu_buf,
						    flush_len, GFP_ATOMIC);
			}
			dev->tx_amsdu_active = false;
			dev->tx_amsdu_first_len = 0;
			dev->tx_amsdu_b.count = 0;
			dev->tx_amsdu_b.pos = 0;
		}
		spin_unlock_bh(&dev->tx_amsdu_lock);

		if (flush_buf && flush_len) {
			if (flush_cnt <= 1) {
				(void)rf_2a4m1_usb_hw_data_tx_raw(dev, flush_buf,
								  flush_len);
			} else if (!rf_2a4m1_usb_hw_amsdu_tx(dev, flush_buf,
							     flush_len, flush_up)) {
				atomic_inc(&dev->tx_amsdu_mpdus);
				atomic_add((int)flush_cnt, &dev->tx_amsdu_subframes);
			}
			kfree(flush_buf);
		}
		if (queued) {
			if (arm_timer)
				schedule_delayed_work(&dev->tx_amsdu_work,
						      max_t(unsigned long, 1UL,
							    msecs_to_jiffies(1)));
			return 0;
		}
		/* Retry once with an empty buffer; if still unable, send raw. */
		if (!flush_cnt)
			return rf_2a4m1_usb_hw_data_tx_raw(dev, eth, eth_len);
	}
}

void rf_2a4m1_usb_tx_settle(struct rf_2a4m1_dev *dev)
{
	if (!usb_wait_anchor_empty_timeout(&dev->tx_anchor, 200))
		dev_warn(dev->dev, "rekey: TX did not drain\n");
	/* The URBs are done, so the frames are in the chip; a few are sent within this time. */
	usleep_range(5000, 6000);
}

/* Group GTK -> shared key table, BSS 0, at the Key ID the AP gave it, so that frames still under
 * the previous key (the other ID) are decrypted too. An unknown ID (0) fills both usual ones.
 * Called at connect and again after a Group Key Handshake, which leaves the pairwise key and
 * its PN alone. */
void rf_2a4m1_usb_install_hw_gtk(struct rf_2a4m1_dev *dev)
{
	const u8 *gtk = dev->sme.gtk;
	const u8 keyid = dev->sme.gtk_keyid & 3;
	bool sw_gcmp = (dev->sta_group_cipher == RF_2A4M1_PMF_CIPHER_GCMP128 ||
			dev->sta_group_cipher == RF_2A4M1_PMF_CIPHER_GCMP256);
	int i, gid;

	for (gid = keyid ? keyid : 1; gid <= (keyid ? keyid : 2); gid++) {
		u32 mode;

		if (!sw_gcmp) {
			for (i = 0; i < 4; i++)
				rf_2a4m1_reg_write(dev, MT_SKEY(0, gid) + i * 4,
						   get_unaligned_le32(gtk + i * 4));
			for (i = 4; i < 8; i++)
				rf_2a4m1_reg_write(dev, MT_SKEY(0, gid) + i * 4, 0);
		}
		mode = rf_2a4m1_reg_read(dev, MT_SKEY_MODE_0(0));
		mode &= ~(MT_SKEY_MODE_MASK << MT_SKEY_MODE_SHIFT(0, gid));
		if (!sw_gcmp)
			mode |= (u32)MT_CIPHER_AES_CCMP << MT_SKEY_MODE_SHIFT(0, gid);
		rf_2a4m1_reg_write(dev, MT_SKEY_MODE_0(0), mode);
	}
	memcpy(dev->hw_gtk, gtk, sizeof(dev->hw_gtk));
	dev->hw_gtk_keyid = dev->sme.gtk_keyid;
	dev_info(dev->dev, "hwcrypto: group key %s programmed, key id %u\n",
		 sw_gcmp ? "(GCMP host SW)" : "(HW CCMP)", keyid);
}

/*
 * Program the MT7601U HW crypto key table from the completed 4-way's derived
 * keys, so the chip does the CCMP data plane in hardware (native offload) rather
 * than the software route.  Mirrors the mainline mt7601u key setup:
 *   - pairwise TK -> per-WCID key table (MT_WCID_ADDR/KEY/IV/ATTR at slot
 *     RF_2A4M1_HW_WCID): the chip HW-encrypts a TX frame whose TXWI.wcid == slot
 *     (WIV=0) and HW-decrypts a Protected RX frame whose TA matches the CAM;
 *   - group GTK   -> shared key table (MT_SKEY / MT_SKEY_MODE, BSS 0): the RX
 *     engine decrypts group-addressed frames indexed by the KeyID in the
 *     received CCMP header (rf_2a4m1_usb_install_hw_gtk);
 *   - BSSID       -> MT_MAC_BSSID (the MYBSS filter the RX crypto engine needs
 *     before it will look up the key and set RXINFO.DECRYPT).
 * The keys are read from the in-driver SME (dev->sme), which runs the 4-way
 * itself -- there is no wpa_supplicant add_key on this FullMAC path, so the glue
 * installs them here, at connect completion (process context: reg writes sleep).
 */
int rf_2a4m1_usb_install_hw_keys(struct rf_2a4m1_dev *dev)
{
	const u8 idx = RF_2A4M1_HW_WCID;
	const u8 *bssid = dev->sme.peer.a;
	const u8 *tk = dev->sme.installed_tk;
	u8 pc = rf_2a4m1_sme_pairwise_cipher(&dev->sme);
	bool sw_gcmp = (pc == RF_2A4M1_PMF_CIPHER_GCMP128 ||
			pc == RF_2A4M1_PMF_CIPHER_GCMP256);
	u32 attr = 0;
	int i;

	if (!dev->hw_inited)
		return -ENODEV;
	if (!dev->sme.ptk_installed || !dev->sme.data_key_valid)
		return -EINVAL;

	/* Pairwise TK -> WCID key slot (unicast HW CCMP TX + RX, or NONE for
	 * host-offloaded GCMP-128/256 so the chip passes Protected frames up). */
	rf_2a4m1_reg_write(dev, MT_WCID_ADDR(idx), get_unaligned_le32(bssid));
	rf_2a4m1_reg_write(dev, MT_WCID_ADDR(idx) + 4,
			   (u32)bssid[4] | ((u32)bssid[5] << 8));
	if (sw_gcmp) {
		rf_2a4m1_reg_write(dev, MT_WCID_ATTR(idx), 0);
	} else {
		for (i = 0; i < 4; i++)		/* 16-B TK in the low half ... */
			rf_2a4m1_reg_write(dev, MT_WCID_KEY(idx) + i * 4,
					   get_unaligned_le32(tk + i * 4));
		for (i = 4; i < 8; i++)		/* ... high half zeroed */
			rf_2a4m1_reg_write(dev, MT_WCID_KEY(idx) + i * 4, 0);
		rf_2a4m1_reg_write(dev, MT_WCID_IV(idx), 0x20000001u);	/* ExtIV, KeyID 0 */
		rf_2a4m1_reg_write(dev, MT_WCID_IV(idx) + 4, 0);
		attr = MT_WCID_ATTR_PAIRWISE |
		       ((u32)(MT_CIPHER_AES_CCMP & 7) << MT_WCID_ATTR_PKEY_MODE_SHIFT);
		rf_2a4m1_reg_write(dev, MT_WCID_ATTR(idx), attr);
	}
	rf_2a4m1_reg_rmw(dev, MT_WCID_DROP(idx), MT_WCID_DROP_MASK(idx), 0);

	memcpy(dev->hw_tk, tk, sizeof(dev->hw_tk));
	if (!dev->hw_key_installed) {		/* a new link: no group key of an earlier one */
		for (i = 1; i <= 3; i++)
			rf_2a4m1_reg_rmw(dev, MT_SKEY_MODE_0(0),
					 MT_SKEY_MODE_MASK << MT_SKEY_MODE_SHIFT(0, i), 0);
		spin_lock_bh(&dev->link_lock);
		rf_2a4m1_ht_rc_init(&dev->tx_rc, 7);
		spin_unlock_bh(&dev->link_lock);
	}
	rf_2a4m1_usb_install_hw_gtk(dev);

	/* BSSID -> MYBSS filter (the RX crypto engine's gate). */
	rf_2a4m1_reg_write(dev, MT_MAC_BSSID_DW0, get_unaligned_le32(bssid));
	rf_2a4m1_reg_write(dev, MT_MAC_BSSID_DW1,
			   (u32)bssid[4] | ((u32)bssid[5] << 8));

	ether_addr_copy(dev->hw_peer, bssid);
	dev->hw_wcid = idx;
	dev->hw_key_installed = true;

	dev_info(dev->dev,
		 "hwcrypto: CCMP key table programmed - WCID %u peer %pM attr=0x%08x (rb 0x%08x) key0=0x%08x skey_mode=0x%08x; chip HW-encrypts TX + HW-decrypts RX\n",
		 idx, bssid, attr, rf_2a4m1_reg_read(dev, MT_WCID_ATTR(idx)),
		 rf_2a4m1_reg_read(dev, MT_WCID_KEY(idx)),
		 rf_2a4m1_reg_read(dev, MT_SKEY_MODE_0(0)));
	return 0;
}

/*
 * Transmit an 802.3 frame as an HW-CCMP-encrypted 802.11 Data frame.  Build the
 * real 24-octet 802.11 Data header (toDS: A1=BSSID, A2=us, A3=DA) + the RFC1042
 * LLC/SNAP shim, set FC.Protected, and hand the chip PLAINTEXT with TXWI.wcid =
 * the pairwise key slot and DMA WIV=0 (op_tx derives WIV from key_slot != 0xff) --
 * so the MT7601U CCMP engine inserts the CCMP header (its own PN counter) +
 * encrypts + appends the 8-B MIC.  Atomic-context safe (GFP_ATOMIC + async
 * bulk-out): ndo_start_xmit can run in softirq.  Returns 0 when queued.
 */
void rf_2a4m1_tdls_clear_all(struct rf_2a4m1_dev *dev)
{
	if (!dev)
		return;
	spin_lock_bh(&dev->tdls_lock);
	memzero_explicit(dev->tdls_peers, sizeof(dev->tdls_peers));
	spin_unlock_bh(&dev->tdls_lock);
}

static int rf_2a4m1_usb_hw_data_tx_raw(struct rf_2a4m1_dev *dev, const u8 *eth,
				       unsigned int eth_len)
{
	struct rf_2a4m1_mpdu m;
	struct rf_2a4m1_tx_params tp;
	const u8 *da, *payload;
	unsigned int plen, o, hdr_len;
	u16 ethertype, sc;
	bool use_4addr, use_qos;
	u8 up;
	u8 *frame;
	int ret;

	if (!dev->hw_inited || !dev->hw_key_installed)
		return -ENODEV;
	if (eth_len < ETH_HLEN)
		return -EINVAL;
	WRITE_ONCE(dev->sta_last_act_jiffies, jiffies);
	if (READ_ONCE(dev->sta_in_ps))
		WRITE_ONCE(dev->sta_in_ps, false);
	up = rf_2a4m1_eth_to_up(dev, eth, eth_len);
	use_4addr = dev->wdev.use_4addr;
	use_qos = dev->sme.qos_enabled;
	hdr_len = (use_4addr ? 30u : 24u) + (use_qos ? 2u : 0u);
	plen = eth_len - ETH_HLEN;
	/* hdr_len + 8 LLC/SNAP + payload + TXWI + DMA framing under the ATOMIC buf. */
	if (hdr_len + 8 + plen + MT7601U_TXWI_SIZE + 8 > RF_2A4M1_TX_BUF_SZ)
		return -EMSGSIZE;

	da        = eth;			/* 802.3 dest -> A3 (DA) */
	ethertype = ((u16)eth[12] << 8) | eth[13];
	payload   = eth + ETH_HLEN;

	frame = kmalloc(hdr_len + 8 + plen, GFP_ATOMIC);
	if (!frame)
		return -ENOMEM;

	sc = (u16)(dev->data_seq++ << 4);		/* seqno << 4, frag 0 */
	if (use_4addr) {
		rf_2a4m1_mac_addr ra, ta;
		int wlen;

		memcpy(ra.a, dev->hw_peer, ETH_ALEN);
		memcpy(ta.a, dev->macaddr.a, ETH_ALEN);
		wlen = rf_2a4m1_wds_encap_eth(eth, eth_len, &ra, &ta, sc,
					      use_qos, (u16)(up & 7u),
					      frame, hdr_len + 8 + plen);
		if (wlen <= 0) {
			kfree(frame);
			return -EINVAL;
		}
		frame[1] |= 0x40;		/* Protected */
		o = (unsigned int)wlen;
	} else {
		bool tdls_direct = false, tdls_has_tpk = false;
		u8 tdls_tpk[16];
		u64 tdls_pn = 0;

		if (!is_multicast_ether_addr(da)) {
			int ti;

			spin_lock_bh(&dev->tdls_lock);
			for (ti = 0; ti < RF_2A4M1_TDLS_MAX_PEERS; ti++) {
				if (dev->tdls_peers[ti].used &&
				    dev->tdls_peers[ti].enabled &&
				    ether_addr_equal(dev->tdls_peers[ti].mac, da) &&
				    (dev->tdls_peers[ti].tpk_valid || !dev->sta_protected)) {
					tdls_direct = true;
					if (dev->tdls_peers[ti].tpk_valid) {
						memcpy(tdls_tpk, dev->tdls_peers[ti].tpk, 16);
						tdls_pn = ++dev->tdls_peers[ti].tx_pn;
						tdls_has_tpk = true;
					}
					break;
				}
			}
			spin_unlock_bh(&dev->tdls_lock);
		}
		frame[0] = use_qos ? 0x88 : 0x08;	/* QoS-Data or Data */
		if (tdls_direct) {
			frame[1] = tdls_has_tpk ? 0x40 : 0x00;	/* ToDS=0, FromDS=0 */
			frame[2] = 0; frame[3] = 0;
			ether_addr_copy(frame + 4,  da);		/* A1 = RA = peer  */
			ether_addr_copy(frame + 10, dev->macaddr.a);	/* A2 = TA = us    */
			ether_addr_copy(frame + 16, dev->hw_peer);	/* A3 = BSSID      */
		} else {
			frame[1] = 0x01 | 0x40;		/* toDS + Protected */
			frame[2] = 0; frame[3] = 0;	/* Duration -- HW fills it */
			ether_addr_copy(frame + 4,  dev->hw_peer);	/* A1 = RA = BSSID */
			ether_addr_copy(frame + 10, dev->macaddr.a);	/* A2 = TA = us    */
			ether_addr_copy(frame + 16, da);		/* A3 = DA         */
		}
		put_unaligned_le16(sc, frame + 22);
		o = 24;
		if (use_qos) {
			put_unaligned_le16((u16)(up & 7u), frame + o);
			o += 2;
		}
		frame[o++] = 0xaa; frame[o++] = 0xaa; frame[o++] = 0x03;	/* LLC/SNAP */
		frame[o++] = 0x00; frame[o++] = 0x00; frame[o++] = 0x00;
		frame[o++] = (u8)(ethertype >> 8);
		frame[o++] = (u8)(ethertype & 0xff);
		if (plen)
			memcpy(frame + o, payload, plen);
		o += plen;

		if (tdls_direct) {
			if (tdls_has_tpk) {
				size_t cap = o + 16;
				u8 *enc;
				size_t elen;

				if (cap + MT7601U_TXWI_SIZE + 8 > RF_2A4M1_TX_BUF_SZ) {
					memzero_explicit(tdls_tpk, sizeof(tdls_tpk));
					kfree(frame);
					return -EMSGSIZE;
				}
				enc = kmalloc(cap, GFP_ATOMIC);
				if (!enc) {
					memzero_explicit(tdls_tpk, sizeof(tdls_tpk));
					kfree(frame);
					return -ENOMEM;
				}
				elen = rf_2a4m1_ccmp_encrypt(enc, cap,
							     frame, hdr_len,
							     frame + hdr_len,
							     o - hdr_len,
							     tdls_tpk, 0,
							     tdls_pn);
				memzero_explicit(tdls_tpk, sizeof(tdls_tpk));
				kfree(frame);
				if (!elen) {
					kfree(enc);
					return -EIO;
				}
				frame = enc;
				o = (unsigned int)elen;
			}
			memset(&tp, 0, sizeof(tp));
			tp.wcid = 0xff;
			tp.key_slot = 0xff;
			tp.tid = use_qos ? (up & 7u) : 0xffu;
			tp.ac = rf_2a4m1_qos_up_to_ac(up);
			{
				u8 mcs_mask = READ_ONCE(dev->tx_mcs_mask);
				u32 leg_mask = READ_ONCE(dev->tx_legacy_mask);

				if (mcs_mask) {
					tp.gen = RF_2A4M1_HAL_GEN_HT;
					tp.phy_mode = RF_2A4M1_HAL_PHY_HT;
					tp.mcs = (u8)fls(mcs_mask) - 1u;
					tp.bw_mhz = dev->cur_bw == 40 ? 40 : 20;
				} else if (leg_mask) {
					int bit = fls(leg_mask) - 1;

					tp.gen = RF_2A4M1_HAL_GEN_LEGACY;
					if (bit >= 4) {
						tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
						tp.mcs = (u8)(bit - 4);
					} else {
						tp.phy_mode = RF_2A4M1_HAL_PHY_CCK;
						tp.mcs = (u8)bit;
					}
					tp.bw_mhz = 20;
				} else {
					tp.gen = RF_2A4M1_HAL_GEN_HT;
					tp.phy_mode = RF_2A4M1_HAL_PHY_HT;
					tp.mcs = 0;
					tp.bw_mhz = dev->cur_bw == 40 ? 40 : 20;
				}
			}
			tp.n_ss = 1;
			m.data = frame;
			m.len = (u16)o;
			m.cap = (u16)o;
			ret = dev->hal.ops->tx(&dev->hal, &m, &tp);
			kfree(frame);
			return ret;
		}
	}

	memset(&tp, 0, sizeof(tp));
	tp.wcid     = dev->hw_wcid;	/* TXWI.wcid = pairwise slot */
	tp.key_slot = dev->hw_wcid;	/* != 0xff => WIV=0 => chip encrypts */
	{
		u8 pc = rf_2a4m1_sme_pairwise_cipher(&dev->sme);

		if (pc == RF_2A4M1_PMF_CIPHER_GCMP128 ||
		    pc == RF_2A4M1_PMF_CIPHER_GCMP256) {
			size_t cap = o + 24;
			u8 *enc;
			size_t elen;
			u64 pn;

			if (cap + MT7601U_TXWI_SIZE + 8 > RF_2A4M1_TX_BUF_SZ) {
				kfree(frame);
				return -EMSGSIZE;
			}
			enc = kmalloc(cap, GFP_ATOMIC);
			if (!enc) {
				kfree(frame);
				return -ENOMEM;
			}
			pn = (u64)atomic64_inc_return(&dev->sw_tx_pn);
			elen = (pc == RF_2A4M1_PMF_CIPHER_GCMP256)
			       ? rf_2a4m1_gcmp256_encrypt_mpdu(enc, cap, frame, hdr_len,
							       frame + hdr_len, o - hdr_len,
							       dev->sme.installed_tk,
							       0, pn)
			       : rf_2a4m1_gcmp_encrypt_mpdu(enc, cap, frame, hdr_len,
							    frame + hdr_len, o - hdr_len,
							    dev->sme.installed_tk,
							    0, pn);
			kfree(frame);
			if (!elen) {
				kfree(enc);
				return -EIO;
			}
			frame = enc;
			o = (unsigned int)elen;
			tp.key_slot = 0xff;	/* WIV=1 => pre-encrypted GCMP MPDU */
		}
	}
	tp.ac       = rf_2a4m1_qos_up_to_ac(up);
	tp.tid      = use_qos ? (up & 7u) : 0xffu;
	if (!is_multicast_ether_addr(da)) {
		u8 mcs, mcs_mask;
		u32 leg_mask;

		spin_lock_bh(&dev->link_lock);
		mcs = dev->tx_rc.cur_mcs;
		mcs_mask = dev->tx_mcs_mask;
		leg_mask = dev->tx_legacy_mask;
		spin_unlock_bh(&dev->link_lock);

		if (mcs_mask && (rf_2a4m1_tx_rate_adapt || !leg_mask ||
				 mcs_mask != 0xffu)) {
			if (!(mcs_mask & BIT(mcs & 7u))) {
				int hi = fls(mcs_mask) - 1;
				mcs = (hi >= 0) ? (u8)hi : 0u;
			}
			tp.mcs      = mcs;
			tp.gen      = RF_2A4M1_HAL_GEN_HT;
			tp.phy_mode = RF_2A4M1_HAL_PHY_HT;
		} else if (leg_mask && (leg_mask != 0xfffu || !mcs_mask)) {
			int bit = fls(leg_mask) - 1;

			tp.gen = RF_2A4M1_HAL_GEN_LEGACY;
			if (bit >= 4) {
				tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
				tp.mcs      = (u8)(bit - 4);
			} else {
				tp.phy_mode = RF_2A4M1_HAL_PHY_CCK;
				tp.mcs      = (u8)(bit >= 0 ? bit : 0);
			}
		} else {
			tp.gen      = RF_2A4M1_HAL_GEN_LEGACY;
			tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;	/* OFDM 6 Mbps -- robust */
		}
	} else {
		tp.gen      = RF_2A4M1_HAL_GEN_LEGACY;
		tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;	/* OFDM 6 Mbps -- robust */
	}
	tp.bw_mhz   = (dev->cur_bw == 40 && tp.phy_mode == RF_2A4M1_HAL_PHY_HT) ? 40 : 20;
	tp.n_ss     = 1;
	/* Stamp the encrypted-class pktid so the MAC posts a TX-status report we
	 * can read back: this is the frame whose ACK/no-ACK is the decisive datum
	 * (does the AP receive our HW-encrypted data frame?). */
	tp.pktid    = RF_2A4M1_PID_ENCRYPTED;

	m.data = frame;
	m.len  = (u16)o;
	m.cap  = (u16)o;
	/* op_tx copies @frame into its own DMA buffer, so free @frame after. */
	ret = dev->hal.ops->tx(&dev->hal, &m, &tp);
	kfree(frame);
	if (!ret && atomic_inc_return(&dev->tx_data_ccmp) == 1)
		dev_info(dev->dev,
			 "hwcrypto: first HW-CCMP data frame TX'd (%u B plaintext MPDU, FC.Protected=1, wcid=%u, WIV=0 -> chip encrypts)\n",
			 (unsigned int)o, dev->hw_wcid);
	/* DIAG: bounded per-frame TX log -- ethertype (0x0800 = the DHCP DISCOVER),
	 * DA (bcast for DISCOVER), length, and the tx return code, so an L3 stall
	 * can be pinned to "the DISCOVER never radiated" vs "it radiated + the AP
	 * did not answer". */
	{
		static atomic_t tx_diag_n = ATOMIC_INIT(0);

		if (atomic_inc_return(&tx_diag_n) <= 16)
			dev_info(dev->dev,
				 "txdiag: ethertype=0x%04x da=%pM %s mpdu=%uB rc=%d\n",
				 ethertype, da,
				 is_broadcast_ether_addr(da) ? "BCAST" :
				 is_multicast_ether_addr(da) ? "MCAST" : "ucast",
				 (unsigned int)o, ret);
	}
	return ret;
}

/* ================================================================== */
/* TX-status (MT_TX_STAT_FIFO) reading -- the decisive data-plane      */
/* measurement: does the AP ACK our frames?                           */
/*                                                                    */
/* rc=0 from the bulk-out is only DMA-enqueue success. To learn if a   */
/* frame reached + was ACK'd by the AP we must read the MAC's TX-status */
/* report FIFO. The MAC posts a report per frame stamped with a nonzero */
/* TXWI pktid; each report carries VALID + SUCCESS(ACK'd) + ACKREQ +    */
/* WCID + the pktid. A glue-side delayed work drains the FIFO in process */
/* context (the vendor-control reg read sleeps) and buckets each report */
/* by pktid, so ACK success is split per frame class:                  */
/*   pktid 1 CLEARTEXT  -- WIV=1 connect mgmt/EAPOL (known-good control) */
/*   pktid 2 ENCRYPTED  -- WIV=0 HW-CCMP data frame to the AP (the ask)  */
/*   pktid 3 BOGUS      -- WIV=0 to a bogus BSSID (success MUST be 0)    */
/* Follows the mainline mt7601u report-FIFO drain                       */
/* (mac.c mt7601u_mac_fetch_tx_status()).                              */
/* ================================================================== */

/* Stamp a 4-bit pktid into the built TXWI's len_ctl (bits 15:12). */
static void rf_2a4m1_txwi_set_pktid(u8 *txwi, u8 pktid)
{
	u16 lenctl = get_unaligned_le16(txwi + MT_TXWI_OFF_LEN);

	lenctl &= ~MT_TXWI_LEN_PKTID_MASK;
	lenctl |= ((u16)pktid << MT_TXWI_LEN_PKTID_SHIFT) & MT_TXWI_LEN_PKTID_MASK;
	put_unaligned_le16(lenctl, txwi + MT_TXWI_OFF_LEN);
}

static void rf_2a4m1_wifi_ack_done(struct rf_2a4m1_dev *dev, bool acked)
{
	struct sk_buff *skb = skb_dequeue(&dev->wifi_ack_q);

	if (!skb)
		return;
	dev_info(dev->dev, "wifi ack acked=%d\n", acked);
	if (skb->sk)
		skb_complete_wifi_ack(skb, acked);
	else
		kfree_skb(skb);
}

void rf_2a4m1_wifi_ack_queue(struct rf_2a4m1_dev *dev, struct sk_buff *skb)
{
	struct sk_buff *old = NULL;
	unsigned long flags;

	if (!dev || !skb)
		return;
	spin_lock_irqsave(&dev->wifi_ack_q.lock, flags);
	if (skb_queue_len(&dev->wifi_ack_q) >= 8)
		old = __skb_dequeue(&dev->wifi_ack_q);
	__skb_queue_tail(&dev->wifi_ack_q, skb);
	spin_unlock_irqrestore(&dev->wifi_ack_q.lock, flags);
	if (old) {
		if (old->sk)
			skb_complete_wifi_ack(old, false);
		else
			kfree_skb(old);
	}
	if (dev->stat_polling)
		mod_delayed_work(system_wq, &dev->stat_work, msecs_to_jiffies(10));
}

void rf_2a4m1_wifi_ack_flush(struct rf_2a4m1_dev *dev)
{
	struct sk_buff *skb;

	if (!dev)
		return;
	while ((skb = skb_dequeue(&dev->wifi_ack_q)) != NULL) {
		if (skb->sk)
			skb_complete_wifi_ack(skb, false);
		else
			kfree_skb(skb);
	}
}

static void rf_2a4m1_ap_txstat_report(struct rf_2a4m1_dev *dev, u8 pid, u8 wcid,
				     bool success, bool ackreq, bool aggr, u16 rate,
				     u32 ext, bool ext_read);

/*
 * Drain the MAC TX-status report FIFO, bucketing each report by pktid.  Reading
 * MT_TX_STAT_FIFO pops the oldest report; stop at the first slot with VALID
 * clear (or a read error).  Process context only (reg_read is a sleeping vendor
 * control transfer).  Bounded per call so a wedged FIFO cannot spin.
 */
static void rf_2a4m1_drain_tx_status(struct rf_2a4m1_dev *dev)
{
	int i;

	for (i = 0; i < 24; i++) {
		u32 fifo = rf_2a4m1_reg_read(dev, MT_TX_STAT_FIFO);
		u32 ext = 0;
		bool ext_read = false;
		bool success, ackreq, aggr;
		u8 pid, wcid;

		if (fifo == ~0u || !(fifo & MT_TXS_FIFO_VALID))
			break;			/* read error or empty slot */

		pid     = (fifo & MT_TXS_FIFO_PID_MASK) >> MT_TXS_FIFO_PID_SHIFT;
		wcid    = (fifo & MT_TXS_FIFO_WCID_MASK) >> MT_TXS_FIFO_WCID_SHIFT;
		success = !!(fifo & MT_TXS_FIFO_SUCCESS);
		ackreq  = !!(fifo & MT_TXS_FIFO_ACKREQ);
		aggr    = !!(fifo & MT_TXS_FIFO_AGGR);

		/* The MAC's attempt count for THIS report, from the EXT FIFO. All-or-nothing
		 * on purpose (see the MT_TX_STAT_FIFO_EXT block): the EXT register pops on its
		 * own read, so it has to be read for every report or the pairing by order
		 * breaks. Read AFTER the main pop, which is the order that pairs them. */
		if (rf2a4m1_txstat_ext) {
			ext = rf_2a4m1_reg_read(dev, MT_TX_STAT_FIFO_EXT);
			if (ext != ~0u) {
				ext_read = true;
				atomic_inc(&dev->txs_ext_read);
				dev->ap_reg_ext_last = ext;
			}
		}

		atomic_inc(&dev->txs_reports);
		atomic_inc(&dev->txs_valid[pid]);
		if (success)
			atomic_inc(&dev->txs_success[pid]);
		if (ackreq)
			atomic_inc(&dev->txs_ackreq[pid]);

		/*
		 * The report's rate word (MT_RATE format: PHY type + MCS + BW +
		 * SGI) is the rate the MAC actually radiated this frame at.  Stash
		 * the encrypted-data class (frames to the AP) so get_station can
		 * report a real TX bitrate; the cleartext/bogus classes are connect
		 * frames, not the steady-state link rate.
		 */
		if (pid == RF_2A4M1_PID_ENCRYPTED) {
			spin_lock_bh(&dev->link_lock);
			dev->peer_tx_rate_word =
				(u16)((fifo >> MT_TXS_FIFO_RATE_SHIFT) & 0xffff);
			dev->peer_txrate_valid = true;
			if (rf_2a4m1_tx_rate_adapt && ackreq)
				rf_2a4m1_ht_rc_update(&dev->tx_rc, success);
			spin_unlock_bh(&dev->link_lock);
		}
		if (pid == RF_2A4M1_PID_APMGMT) {
			dev_info(dev->dev,
				 "txstat apmgmt: fifo=0x%08x success=%d ackreq=%d wcid=%u rate=0x%04x\n",
				 fifo, success, ackreq, wcid,
				 (fifo >> MT_TXS_FIFO_RATE_SHIFT) & 0xffff);
			/*
			 * The per-frame verdict for the software-CCMP robust
			 * management frame armed by rf_2a4m1_ap_pmf_tx_prepare():
			 * did the peer ACK it. "retries" is deliberately absent --
			 * MT_TX_STAT_FIFO carries VALID, PID, SUCCESS, AGGR,
			 * ACKREQ, WCID and RATE and nothing else (mt7601u regs.h
			 * MT_TX_STAT_FIFO_*), so the MAC offers no per-frame retry
			 * count; reports= counts the reports that carried THIS
			 * submit's pktid, which is the only retransmit hint the
			 * FIFO exposes.
			 */
			if (dev->ap_pmf_pending) {
				dev->ap_pmf_reports++;
				dev_info(dev->dev,
					 "ap pmf tx status sub=%u pn=%llu wcid=%u acked=%d ackreq=%d aggr=%d rate=0x%04x reports=%u\n",
					 dev->ap_pmf_sub, dev->ap_pmf_pn,
					 dev->ap_pmf_wcid, success && ackreq,
					 ackreq, aggr,
					 (fifo >> MT_TXS_FIFO_RATE_SHIFT) & 0xffff,
					 dev->ap_pmf_reports);
				dev->ap_pmf_pending = false;
			}
			rf_2a4m1_ap_mgmt_tx_done(dev, 0, success);
		}
		if (pid == RF_2A4M1_PID_WIFIACK)
			rf_2a4m1_wifi_ack_done(dev, success);
		if (pid == RF_2A4M1_PID_PROBE)
			rf_2a4m1_ap_probe_done(dev, success);
		/* The AP's own unicast data class (see RF_2A4M1_PID_APDATA_BASE). A
		 * separate pid window is the whole reason this is measurable: filed under
		 * RF_2A4M1_PID_ENCRYPTED an AP report is indistinguishable from a
		 * client-side one, which is how the AP leg came to have no per-frame
		 * verdict while counters existed. */
		if (pid >= RF_2A4M1_PID_APDATA_BASE &&
		    pid < RF_2A4M1_PID_APDATA_BASE + RF_2A4M1_AP_TXREC_N) {
			rf_2a4m1_ap_txstat_report(dev, pid, wcid, success, ackreq,
						    aggr,
						    (u16)((fifo >> MT_TXS_FIFO_RATE_SHIFT) &
							     0xffff),
						    ext, ext_read);
			if (rf_2a4m1_tx_rate_adapt && ackreq &&
			    wcid >= RF_2A4M1_AP_WCID_BASE) {
				int aidx = (int)wcid - RF_2A4M1_AP_WCID_BASE;

				if (aidx >= 0 && aidx < RF_2A4M1_AP_STA_MAX &&
				    dev->ap_sta_used[aidx] &&
				    dev->ap_sta_ht[aidx]) {
					spin_lock_bh(&dev->ap_airtime_lock);
					rf_2a4m1_ht_rc_update(&dev->ap_sta_rc[aidx],
							      success);
					spin_unlock_bh(&dev->ap_airtime_lock);
				}
			}
		}

		/* Verbatim per-report line, bounded. pid: 1=CLEARTEXT(WIV=1)
		 * 2=ENCRYPTED(WIV=0 to AP) 3=BOGUS(WIV=0 to bogus BSSID). ext_retry is the
		 * chip's own attempt count for this frame — the number C15 has been arguing
		 * about without ever reading — and ext_read=0 says we did not read it. */
		if (atomic_inc_return(&dev->txs_logged) <= 64)
			dev_info(dev->dev,
				 "txstat: fifo=0x%08x valid=1 success=%d ackreq=%d aggr=%d wcid=%u pid=%u rate=0x%04x ext=0x%08x ext_retry=%u ext_read=%d\n",
				 fifo, success, ackreq, aggr, wcid, pid,
				 (fifo >> MT_TXS_FIFO_RATE_SHIFT) & 0xffff,
				 ext, ext_read ? (ext & MT_TXS_EXT_RETRY_MASK) : 0xff,
				 ext_read);
	}
}

/* ---------------------------------------------------------------------------
 * AP unicast TX status — the instrument worklist C15's verdict needed.
 *
 * The power-save round could not say why 3–7 pings in 30 died with the client dozing:
 * the queue released everything it held (queued == released, dropped == 0), so the frames
 * went missing somewhere between this radio and that peer, and the three candidate
 * causes — the peer ACKed and discarded it, the peer's radio was shut so the MAC never
 * got an ACK, the frame never reached the radio at all — need opposite fixes. This
 * reports what the MAC said about each frame the AP put on the air for one station. It
 * decides nothing about power save and changes no TX decision: measurement only.
 */

/* Pull the ICMP identifier + sequence out of the frame we are about to transmit, so a
 * status row can answer "which ping?" and not merely "a frame". The bounds come from the
 * IP header length rather than an assumed 20, and anything we cannot identify still gets
 * a verdict — identification is a convenience here, never a precondition for counting. */
static bool rf_2a4m1_ap_txrec_icmp(const u8 *payload, unsigned int plen, u16 ethertype,
				   u16 *id, u16 *seq)
{
	u8 ihl;

	if (ethertype != ETH_P_IP || plen < 28)
		return false;
	if (payload[9] != 1 /* IPPROTO_ICMP */)
		return false;
	if ((payload[0] >> 4) != 4)
		return false;
	ihl = (u8)((payload[0] & 0x0f) * 4);
	if (ihl < 20 || plen < (unsigned int)(ihl + 8))
		return false;
	if (payload[ihl] != 0 /* ICMP_ECHOREPLY */)
		return false;
	*id = get_unaligned_be16(payload + ihl + 4);
	*seq = get_unaligned_be16(payload + ihl + 6);
	return true;
}

/* Claim a tag for one submit and return the pktid to stamp, or 0 to send untagged. With
 * every tag still outstanding we transmit the frame and record that we could not follow
 * it (ap_txrec_full): holding a station's data behind an instrument would make the
 * measurement the thing that broke the link. */
static u8 rf_2a4m1_ap_txstat_tag(struct rf_2a4m1_dev *dev, u8 wcid, u16 seq11,
				 u16 ethertype, u16 len, const u8 *payload,
				 unsigned int plen, bool ps_frame, u8 path, u32 dseq)
{
	unsigned long flags;
	struct rf_2a4m1_ap_txrec *r;
	u16 id = 0, seq = 0;
	bool icmp;
	int i, free_i = -1;
	u8 pid = 0;

	icmp = rf_2a4m1_ap_txrec_icmp(payload, plen, ethertype, &id, &seq);
	spin_lock_irqsave(&dev->ap_txrec_lock, flags);
	for (i = 0; i < RF_2A4M1_AP_TXREC_N; i++) {
		int c = (dev->ap_txrec_next + i) % RF_2A4M1_AP_TXREC_N;

		if (!dev->ap_txrec[c].in_use) {
			free_i = c;
			dev->ap_txrec_next = (u8)((c + 1) % RF_2A4M1_AP_TXREC_N);
			break;
		}
	}
	if (free_i < 0) {
		dev->ap_txrec_full++;
		goto out;
	}
	r = &dev->ap_txrec[free_i];
	/* Taking a slot the aging pass retired WITHOUT a report is the one way a verdict can
	 * be told about the wrong frame: the aged frame's report, if it arrives at all, can
	 * only come back on this pid, and by then this submit owns it. Counted, because the
	 * d2 reading has to be able to say whether a `fail` ever landed on a frame that did
	 * not earn it. */
	if (r->aged_fold &&
	    time_before(jiffies,
			r->t_fold + msecs_to_jiffies(2 * RF_2A4M1_AP_TXSTAT_AGE_MS)))
		dev->ap_fold_reattrib++;
	r->in_use = true;
	r->folded = false;
	r->pktid = (u8)(RF_2A4M1_PID_APDATA_BASE + free_i);
	r->wcid = wcid;
	r->seq11 = seq11;
	r->ethertype = ethertype;
	r->len = len;
	r->icmp_echo = icmp;
	r->icmp_id = id;
	r->icmp_seq = seq;
	r->ps_frame = ps_frame;
	r->path = path;
	r->dseq = dseq;
	r->aged_fold = false;
	r->t_sub = jiffies;
	r->reports = 0;
	r->success = false;
	r->ackreq = false;
	r->aggr = false;
	r->rate = 0;
	pid = r->pktid;
out:
	spin_unlock_irqrestore(&dev->ap_txrec_lock, flags);
	if (pid)
		schedule_delayed_work(&dev->ap_txstat_work,
				      msecs_to_jiffies(RF_2A4M1_AP_TXSTAT_POLL_MS));
	return pid;
}

/* One report for one of our tags. The verdict itself is the core's
 * rf_2a4m1_ap_txstat_classify() — the same code the host suite pins at 55/55, including
 * the arm that makes a NOT-success report count as fail and not ok — so the driver
 * contributes bookkeeping, never a second opinion on what a report means. */
static void rf_2a4m1_ap_txstat_report(struct rf_2a4m1_dev *dev, u8 pid, u8 wcid,
				     bool success, bool ackreq, bool aggr, u16 rate,
				     u32 ext, bool ext_read)
{
	unsigned long flags, age_ms = 0;
	enum rf_2a4m1_ap_txstat_verdict v;
	struct rf_2a4m1_ap_txrec *r;
	struct rf_2a4m1_ap_txstat *t;
	bool fold = false, say = false, ps_frame = false;
	u8 slot, path = 0;
	u16 seq11 = 0;
	bool rep_success = false;

	if (pid < RF_2A4M1_PID_APDATA_BASE)
		return;
	/* Both sides of the tag table exist only while an AP is up, and the FIFO is read
	 * by the station path's stat worker too — so refuse before touching a lock that
	 * start_ap initialises. A pid in this window can only come from our own tagged
	 * frames, which the AP leg is the only writer of. */
	if (!dev->ap_up)
		return;
	slot = (u8)(pid - RF_2A4M1_PID_APDATA_BASE);
	if (slot >= RF_2A4M1_AP_TXREC_N)
		return;

	r = &dev->ap_txrec[slot];
	spin_lock_irqsave(&dev->ap_txrec_lock, flags);
	if (!r->in_use) {
		/* A report for a slot we hold nothing in: the aging work retired this
		 * frame's record already, so the MAC spoke late. Counted, never folded —
		 * crediting it would double-count a submit that is already in the tally. */
		dev->ap_txrec_stray++;
		spin_unlock_irqrestore(&dev->ap_txrec_lock, flags);
		return;
	}
	age_ms = jiffies_to_msecs(jiffies - r->t_sub);
	r->reports++;
	r->success = success;
	r->ackreq = ackreq;
	r->aggr = aggr;
	r->rate = rate;
	t = (r->wcid < RF_2A4M1_AP_TXSTAT_WCID_N) ? &dev->ap_txstat[r->wcid] : NULL;
	if (t && ext_read)
		/* Booked on EVERY report of this submit, first included: the chip's counter is
		 * the attempt count of the transmission that produced this report, so an
		 * ok-on-first-attempt frame and an ok-after-four frame are different readings
		 * and both are facts about the same submit. */
		rf_2a4m1_ap_txstat_note_retry(t,
						rf_2a4m1_ap_txstat_ext_retry(ext));
	if (!r->folded) {
		r->folded = true;
		fold = true;
		ps_frame = r->ps_frame;
		path = r->path;
		seq11 = r->seq11;
		rep_success = success;
		v = rf_2a4m1_ap_txstat_classify(true, success, r->reports, r->wcid, wcid);
		if (t)
			rf_2a4m1_ap_txstat_note(t, v, r->reports, ackreq);
		dev->ap_txstat_folded++;
		say = true;
	} else if (t) {
		/* the MAC's only retransmit hint: a second report for one submit */
		rf_2a4m1_ap_txstat_dup(t, r->reports);
	}
	spin_unlock_irqrestore(&dev->ap_txrec_lock, flags);

	if (say && dev->ap_txstat_logged++ < 96)
		dev_dbg(dev->dev,
			 "ap txstat: rep pktid=%u wcid=%u exp_wcid=%u seq=%u eth=0x%04x len=%u success=%d ackreq=%d aggr=%d rate=0x%04x reports=%u age_ms=%lu ext=0x%08x ext_retry=%u icmp=%u/%u\n",
			 pid, wcid, r->wcid, r->seq11, r->ethertype, r->len,
			 success, ackreq, aggr, rate, r->reports, age_ms, ext,
			 ext_read ? (u8)(ext & MT_TXS_EXT_RETRY_MASK) : 0xff,
			 r->icmp_echo ? r->icmp_id : 0,
			 r->icmp_echo ? r->icmp_seq : 0);

	/* The retransmission question, asked of the queue and not of this table. It is asked
	 * of BOTH legs now — a frame that came out of a station's PS ring, and a DIRECT send
	 * the AP made because it believed the station awake. The second is the change this
	 * round commits: the MAC's EXT word says such a frame was already attempted up to
	 * sixteen times, so the answer is not another attempt on this clock, it is to stop
	 * calling the frame sent. The ring is the only thing that knows how many attempts a
	 * frame has had and under what Sequence Control. Outside the tag lock because
	 * answering it touches the ring and the beacon. */
	if (fold && wcid >= RF_2A4M1_AP_WCID_BASE) {
		int idx = (int)(wcid - RF_2A4M1_AP_WCID_BASE);
		struct rf_2a4m1_ap_ps_sta *ps;
		int ifi;
		uint32_t now_ms = (uint32_t)jiffies_to_msecs(jiffies);
		uint32_t first_ms = 0, age_first = 0;

		spin_lock_bh(&rf_2a4m1_ap_ps_lock);
		if (idx < RF_2A4M1_AP_STA_MAX)
			ps = dev->ap_sta_ps[idx];
		else
			ps = NULL;
		if (ps) {
			enum rf_2a4m1_ap_ps_retry_action a;

			/* Is this verdict even about the frame the queue is waiting for? The TX-status
			 * FIFO posts pid, wcid, success, ackreq and aggr — it carries NO Sequence
			 * Control — so attribution cannot be checked against the report. It can be
			 * checked from this side: anything this driver hands the radio with a tag has
			 * a slot in the station's in-flight window until it is reported, and a fold
			 * for a seq the window holds nothing against is the misattribution arm of
			 * the d2 reading. */
			ifi = rf_2a4m1_ap_ps_inflight_find(ps, seq11);
			if (ifi < 0) {
				dev->ap_fold_mismatch++;
				if (dev->ap_pn_logged++ < 512)
					dev_dbg(dev->dev,
						 "ap pn: fold-mismatch seq=%u wcid=%u pktid=%u path=%u (the ring holds no such frame in flight)\n",
						 seq11, wcid, pid, path);
			}

			/* The frame's age at the verdict, for the two rows below: "how long had
			 * we been trying" is the number the age bound has to be read against,
			 * and it is only knowable here — tx_report retires the in-flight slot.
			 * Read before the report, not after, for the same reason. */
			if (ifi >= 0) {
				first_ms = ps->it[ifi].first_ms;
				if (first_ms)
					age_first = (uint32_t)(now_ms - first_ms);
			}
			a = rf_2a4m1_ap_ps_tx_report(ps, seq11, rep_success, now_ms);
			if (a == RF_2A4M1_AP_PS_RETRY_REQUEUE) {
				/* Back at the head of the ring, so the beacon has to say so
				 * again. Whether the retry cadence may also run is the frame's
				 * own answer (from_direct): a frame that just failed as a direct
				 * send has already had the MAC's attempts in this wake, and the
				 * cadence re-issuing it now is those attempts again — it waits for
				 * the station's PwrMgt=0 or PS-Poll instead, advertised by the TIM
				 * bit the update below sets. */
				const struct rf_2a4m1_ap_ps_frame *hf =
					rf_2a4m1_ap_ps_frame_head(ps);
				bool direct = hf && hf->from_direct;

				rf_2a4m1_ap_beacon_tim_update(dev);
				if (!direct)
					rf_2a4m1_ap_ps_arm_retry(dev);
				if (dev->ap_txstat_logged++ < 192)
					dev_dbg(dev->dev,
						 "ap ps: retry seq=%u wcid=%u %s path=%u (pending %u, retries %u, ok %u, dropped %u, da_ring %u/%u/%u doze_byfail=%u, age=%ums)\n",
						 seq11, wcid, direct ? "direct" : "ring",
						 path,
						 rf_2a4m1_ap_ps_pending(ps),
						 ps->n_retry, ps->n_retry_ok,
						 ps->n_retry_drop,
						 ps->n_fail_awake_retry,
						 ps->n_fail_awake_retry_ok,
						 ps->n_fail_awake_retry_drop,
						 ps->n_doze_byfail,
						 (unsigned int)age_first);
			} else if (a == RF_2A4M1_AP_PS_RETRY_DROP &&
				   dev->ap_txstat_logged++ < 192) {
				dev_dbg(dev->dev,
					 "ap ps: retry exhausted, dropped seq=%u wcid=%u (retries %u, ok %u, dropped %u, da_ring %u/%u/%u, age=%ums, age_drop=%u cap_drop=%u maxq=%u)\n",
					 seq11, wcid, ps->n_retry, ps->n_retry_ok,
					 ps->n_retry_drop,
					 ps->n_fail_awake_retry,
					 ps->n_fail_awake_retry_ok,
					 ps->n_fail_awake_retry_drop,
					 (unsigned int)age_first,
					 ps->n_age_drop, ps->n_cap_drop,
					 ps->n_max_requeues);
			}
		}
		spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	}
}

/* Retire the records whose deadline passed. A fold that never happened is the reading
 * that matters: the frame was handed to the radio with a tag, and the MAC never said a
 * word about it, which is neither "the peer dropped it" nor "the peer did not ACK it" —
 * it is "this frame never came back from the MAC at all", and it must not be folded as
 * either of the others. */
static void rf_2a4m1_ap_txstat_age(struct rf_2a4m1_dev *dev)
{
	unsigned long age_ms, tmo = msecs_to_jiffies(RF_2A4M1_AP_TXSTAT_AGE_MS);
	unsigned long flags;
	struct rf_2a4m1_ap_ps_sta *aged_ps[RF_2A4M1_AP_TXREC_N];
	u16 aged_seq[RF_2A4M1_AP_TXREC_N];
	int aged = 0, i;

	/* Held to the end: aged_ps[] keeps station pointers past the tag lock. */
	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	spin_lock_irqsave(&dev->ap_txrec_lock, flags);
	for (i = 0; i < RF_2A4M1_AP_TXREC_N; i++) {
		struct rf_2a4m1_ap_txrec *r = &dev->ap_txrec[i];
		struct rf_2a4m1_ap_txstat *t;

		if (!r->in_use || time_before(jiffies, r->t_sub + tmo))
			continue;
		age_ms = jiffies_to_msecs(jiffies - r->t_sub);
		if (!r->folded) {
			t = (r->wcid < RF_2A4M1_AP_TXSTAT_WCID_N) ?
			    &dev->ap_txstat[r->wcid] : NULL;
			if (t)
				rf_2a4m1_ap_txstat_note(t,
					rf_2a4m1_ap_txstat_classify(false, false, 0,
								    r->wcid,
								    r->wcid),
								0, false);
			dev->ap_txstat_folded++;
			if (r->ps_frame && aged < RF_2A4M1_AP_TXREC_N &&
			    r->wcid >= RF_2A4M1_AP_WCID_BASE &&
			    (int)(r->wcid - RF_2A4M1_AP_WCID_BASE) < RF_2A4M1_AP_STA_MAX) {
				aged_ps[aged] = dev->ap_sta_ps[r->wcid - RF_2A4M1_AP_WCID_BASE];
				aged_seq[aged] = r->seq11;
				aged++;
			}
			if (dev->ap_txstat_logged++ < 96)
				dev_dbg(dev->dev,
					 "ap txstat: nostat pktid=%u wcid=%u seq=%u eth=0x%04x len=%u age_ms=%lu icmp=%u/%u (no report)\n",
					 r->pktid, r->wcid, r->seq11, r->ethertype,
					 r->len, age_ms,
					 r->icmp_echo ? r->icmp_id : 0,
					 r->icmp_echo ? r->icmp_seq : 0);
			/* Remember that this pid is now owed a report that may still come. The
			 * next frame tagged into the slot is told about it (ap_fold_reattrib),
			 * which is the only way to see a late verdict credited to the wrong frame. */
			r->aged_fold = true;
			r->t_fold = jiffies;
		}
		/* Retired either way: folded long ago (its duplicate reports have had
		* their window) or just now as a no-status frame. A record that never
		 * leaves would eventually starve the tag table of every slot. */
		r->in_use = false;
	}
	spin_unlock_irqrestore(&dev->ap_txrec_lock, flags);

	/* A frame the MAC never reported has no verdict, so it gets no retransmission —
	 * but its slot in the ring's in-flight window has to come back, or eight frames
	 * that the hardware chose to be silent about would fill the window and every
	 * later release would look untaggable. Outside the tag lock because it touches
	 * the ring. */
	for (i = 0; i < aged; i++)
		if (aged_ps[i])
			rf_2a4m1_ap_ps_inflight_drop(aged_ps[i], aged_seq[i]);
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
}

/* Process context: rf_2a4m1_drain_tx_status() does a sleeping vendor control transfer
 * per slot, so this is the only place the AP leg may go near the FIFO. The stat worker
 * already drains every RF_2A4M1_STAT_POLL_MS while RX is up; this still ages, and drains
 * itself only when that worker is not running, so two readers never race the FIFO. */
static void rf_2a4m1_ap_txstat_work_fn(struct work_struct *w)
{
	struct delayed_work *d = to_delayed_work(w);
	struct rf_2a4m1_dev *dev = container_of(d, struct rf_2a4m1_dev,
						ap_txstat_work);
	bool busy = false;
	int i;

	if (!dev->ap_up || !dev->hw_inited)
		return;
	if (!dev->stat_polling)
		rf_2a4m1_drain_tx_status(dev);
	rf_2a4m1_ap_txstat_age(dev);
	if (rf_2a4m1_ap_mgmt_tx_age(dev))
		busy = true;
	for (i = 0; i < RF_2A4M1_AP_TXREC_N; i++) {
		if (dev->ap_txrec[i].in_use) {
			busy = true;
			break;
		}
	}
	if (busy)
		schedule_delayed_work(&dev->ap_txstat_work,
				      msecs_to_jiffies(RF_2A4M1_AP_TXSTAT_POLL_MS));
}

static void rf_2a4m1_stat_worker(struct work_struct *w)
{
	struct rf_2a4m1_dev *dev =
		container_of(to_delayed_work(w), struct rf_2a4m1_dev, stat_work);

	if (!dev->stat_polling || dev->state == RF_2A4M1_STATE_REMOVING)
		return;
	if (dev->rx_running && READ_ONCE(dev->rx_resub_mask)) {
		int i;

		BUILD_BUG_ON(RF_2A4M1_RX_URBS > BITS_PER_LONG);
		for (i = 0; i < RF_2A4M1_RX_URBS; i++) {
			struct rf_2a4m1_rx_urb *rx = &dev->rx[i];
			int sret;

			if (!test_and_clear_bit(i, &dev->rx_resub_mask))
				continue;
			if (!rx->urb || !dev->rx_running ||
			    dev->state == RF_2A4M1_STATE_REMOVING)
				continue;
			rf_2a4m1_rxcap_canary_fill(rx);
			sret = usb_submit_urb(rx->urb, GFP_KERNEL);
			if (sret) {
				atomic_inc(&dev->rx_urb_sub_fail);
				if (sret != -ENODEV && sret != -ESHUTDOWN && sret != -EPERM)
					set_bit(i, &dev->rx_resub_mask);
			} else {
				atomic_inc(&dev->rx_urb_sub);
			}
		}
	}
	if (dev->hw_inited)
		rf_2a4m1_drain_tx_status(dev);
	if (dev->ap_up)
		rf_2a4m1_ap_mgmt_tx_age(dev);

	/*
	 * The RX stage ladder at 1 Hz, so it can be PHASE-SCOPED.
	 *
	 * The disconnect-time ladder is whole-run, and this run both TXes and RXes
	 * 8 MB -- so it cannot say whether the 256 seg_break aborts cluster in the
	 * RX stream (which would make them the candidate) or spread evenly (a
	 * smaller, separate bug that leaves the collapse unexplained). Those are
	 * different findings and a run-wide total cannot tell them apart.
	 *
	 * Emitted from stat_work rather than from the RX path itself, deliberately:
	 * if URB completion is where the collapse happens, an RX-driven print would
	 * go silent exactly when the measurement is needed. This ticks regardless.
	 * Kernel timestamps let the reader select the lines inside the RX window.
	 */
	if (++dev->stat_tick % (1000 / RF_2A4M1_STAT_POLL_MS) == 0 && rf2a4m1_stat_log) {
		dev_info(dev->dev,
			 "rx ladder tick: urbs=%d submitted=%d subfail=%d urb_errs=%d segs=%d seg_break=%d(zlen=%d align=%d over=%d) skb_fail=%d unwrap_fail=%d rxwi_fail=%d frames=%d mgmt=%d data=%d consumed=%d | exits: dl=%d dkm=%d dccmp=%d dskb=%d | ccmp: replay=%d mic=%d | qos hw=%d/%d sw=%d/%d\n",
			 atomic_read(&dev->rx_urbs),
			 atomic_read(&dev->rx_urb_sub),
			 atomic_read(&dev->rx_urb_sub_fail),
			 atomic_read(&dev->rx_urb_errs),
			 atomic_read(&dev->rx_segs),
			 atomic_read(&dev->rx_seg_break),
			 atomic_read(&dev->rx_seg_zlen),
			 atomic_read(&dev->rx_seg_align),
			 atomic_read(&dev->rx_seg_over),
			 atomic_read(&dev->rx_skb_fail),
			 atomic_read(&dev->rx_unwrap_fail),
			 atomic_read(&dev->rx_rxwi_fail),
			 atomic_read(&dev->rx_frames),
			 atomic_read(&dev->rx_type[0]),
			 atomic_read(&dev->rx_type[2]),
			 atomic_read(&dev->rx_netdev_ok),
			 atomic_read(&dev->rx_nd_delivered),
			 atomic_read(&dev->rx_nd_drop_kmalloc),
			 atomic_read(&dev->rx_nd_drop_ccmp),
			 atomic_read(&dev->rx_nd_drop_skb),
			 atomic_read(&dev->rx_nd_ccmp_replay),
			 atomic_read(&dev->rx_nd_ccmp_mic),
			 atomic_read(&dev->rx_hwdec_qos),
			 atomic_read(&dev->rx_hwdec_nonqos),
			 atomic_read(&dev->rx_swdec_qos),
			 atomic_read(&dev->rx_swdec_nonqos));
	}
	if (rf2a4m1_rx_frame_log &&
	    dev->stat_tick % (1000 / RF_2A4M1_STAT_POLL_MS) == 0)
		dev_info(dev->dev,
				 "rx peek tick: type mgmt=%d ctrl=%d data=%d | sub %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
				 atomic_read(&dev->rx_type[0]),
				 atomic_read(&dev->rx_type[1]),
				 atomic_read(&dev->rx_type[2]),
				 atomic_read(&dev->rx_mgmt_sub[0]),
				 atomic_read(&dev->rx_mgmt_sub[1]),
				 atomic_read(&dev->rx_mgmt_sub[2]),
				 atomic_read(&dev->rx_mgmt_sub[3]),
				 atomic_read(&dev->rx_mgmt_sub[4]),
				 atomic_read(&dev->rx_mgmt_sub[5]),
				 atomic_read(&dev->rx_mgmt_sub[6]),
				 atomic_read(&dev->rx_mgmt_sub[7]),
				 atomic_read(&dev->rx_mgmt_sub[8]),
				 atomic_read(&dev->rx_mgmt_sub[9]),
				 atomic_read(&dev->rx_mgmt_sub[10]),
				 atomic_read(&dev->rx_mgmt_sub[11]),
				 atomic_read(&dev->rx_mgmt_sub[12]),
				 atomic_read(&dev->rx_mgmt_sub[13]),
				 atomic_read(&dev->rx_mgmt_sub[14]),
				 atomic_read(&dev->rx_mgmt_sub[15]));

	/*
	 * AGC/VGA state at 1 Hz, so OUR half of the matched comparison is sampled
	 * continuously rather than twice -- which also separates initialisation
	 * from adaptation for free: a value that is set once and never moves looks
	 * different from one that tracks the traffic.
	 *
	 * R66 is the AGC/VGA gain register. Mainline's agc_save / agc_restore /
	 * agc_reset / agc_tune all read and write exactly this register through the
	 * ordinary BBP path, so it is directly comparable against a working
	 * station's -- no extended block space, and none of the aliasing that
	 * afflicts it (§9 IT-245/246). R65 and R4 come along as neighbours that
	 * should NOT track the traffic, i.e. as a built-in control: if all three
	 * move together the reads are following something other than the AGC.
	 *
	 * rf_2a4m1_bbp_rr() validates its own result the way mt7601u_bbp_rr does --
	 * it returns -EIO unless the readback echoes the register number -- so a
	 * printed value is one the hardware confirmed the address of.
	 */
	if (rf2a4m1_stat_log &&
	    dev->stat_tick % (1000 / RF_2A4M1_STAT_POLL_MS) == 0 && dev->hw_inited) {
		int r66 = rf_2a4m1_bbp_rr(dev, 66);
		int r65 = rf_2a4m1_bbp_rr(dev, 65);
		int r4  = rf_2a4m1_bbp_rr(dev, 4);

		dev_info(dev->dev,
			 "agc tick: R66(AGC/VGA)=%d(0x%02x) R65=%d R4=%d\n",
			 r66, r66 >= 0 ? r66 : 0, r65, r4);
	}

	/* Second line, same tick, so RSSI and rate are phase-scoped like the rest.
	 * avg is a signed integer mean of negative dBm; min/max bracket it. */
	if (rf2a4m1_stat_log &&
	    dev->stat_tick % (1000 / RF_2A4M1_STAT_POLL_MS) == 0) {
		int oc = atomic_read(&dev->rx_ours_cnt);
		int fc2 = atomic_read(&dev->rx_frn_cnt);

		dev_info(dev->dev,
			 "rx rssi/rate tick: ours n=%d rssi avg=%d min=%d max=%d phy=%d/%d/%d/%d mcs=%d,%d,%d,%d,%d,%d,%d,%d | foreign n=%d rssi avg=%d min=%d max=%d phy=%d/%d/%d/%d\n",
			 oc, oc ? atomic_read(&dev->rx_ours_rssi_sum) / oc : 0,
			 dev->rx_ours_rssi_min, dev->rx_ours_rssi_max,
			 atomic_read(&dev->rx_ours_phy[0]), atomic_read(&dev->rx_ours_phy[1]),
			 atomic_read(&dev->rx_ours_phy[2]), atomic_read(&dev->rx_ours_phy[3]),
			 atomic_read(&dev->rx_ours_mcs[0]), atomic_read(&dev->rx_ours_mcs[1]),
			 atomic_read(&dev->rx_ours_mcs[2]), atomic_read(&dev->rx_ours_mcs[3]),
			 atomic_read(&dev->rx_ours_mcs[4]), atomic_read(&dev->rx_ours_mcs[5]),
			 atomic_read(&dev->rx_ours_mcs[6]), atomic_read(&dev->rx_ours_mcs[7]),
			 fc2, fc2 ? atomic_read(&dev->rx_frn_rssi_sum) / fc2 : 0,
			 dev->rx_frn_rssi_min, dev->rx_frn_rssi_max,
			 atomic_read(&dev->rx_frn_phy[0]), atomic_read(&dev->rx_frn_phy[1]),
			 atomic_read(&dev->rx_frn_phy[2]), atomic_read(&dev->rx_frn_phy[3]));
	}
	if (dev->hw_inited && dev->sta_linked && !dev->scanning &&
	    !READ_ONCE(dev->roc_active)) {
		s32 new_cap = 0;
		bool step_cap;

		spin_lock_bh(&dev->link_lock);
		step_cap = rf_2a4m1_rf_freq_cal_step(&dev->freq_cal, &new_cap);
		spin_unlock_bh(&dev->link_lock);
		if (step_cap)
			(void)rf_2a4m1_rf_wr(dev, 0, 12, (u8)new_cap);

		if ((++dev->cal_tick_div % 30u) == 0u) {
			int temp = rf_2a4m1_read_bootup_temp(dev);

			if (temp >= 0) {
				s32 comp = rf_2a4m1_rf_tssi_update(
					&dev->tssi_loop, 0, (s8)temp);
				int backoff = (comp < 0) ? (int)(-comp) : 0;

				mutex_lock(&dev->txpwr_lock);
				rf_2a4m1_txpwr_set_thermal_backoff(&dev->txpwr,
								   backoff);
				rf_2a4m1_usb_apply_tx_power_locked(dev);
				mutex_unlock(&dev->txpwr_lock);
			}
		}
		if (dev->sta_linked && READ_ONCE(dev->ps_enabled) &&
		    !READ_ONCE(dev->sta_in_ps) && !dev->roc_active &&
		    !rf_2a4m1_sweeping(dev) && !dev->ap_up) {
			int to = READ_ONCE(dev->ps_timeout);
			unsigned int idle_ms = (to > 0) ? (unsigned int)to : 500u;

			if (time_after_eq(jiffies,
					  READ_ONCE(dev->sta_last_act_jiffies) +
					  msecs_to_jiffies(idle_ms))) {
				rf_2a4m1_sta_tx_null_pm(dev, true);
				WRITE_ONCE(dev->sta_in_ps, true);
			}
		}
	}
	if (dev->hw_inited && dev->ap_up) {
		spin_lock_bh(&dev->ap_airtime_lock);
		rf_2a4m1_airtime_decay_idle(&dev->ap_airtime,
					    (u32)jiffies_to_msecs(jiffies),
					    5000u);
		spin_unlock_bh(&dev->ap_airtime_lock);
	}
	if (dev->hw_inited && dev->cur_channel > 0 && !dev->scanning &&
	    !READ_ONCE(dev->roc_active) && !rf_2a4m1_sweeping(dev) &&
	    dev->stat_tick % (1000 / RF_2A4M1_STAT_POLL_MS) == 0) {
		u16 sfreq = (u16)ieee80211_channel_to_frequency(
			dev->cur_channel, NL80211_BAND_2GHZ);

		if (sfreq) {
			u32 fcca = rf_2a4m1_reg_read(dev, MT_RX_STA_CNT1) & 0xffffu;
			u32 busy_ms = min_t(u32, 1000u, fcca / 10u);

			spin_lock_bh(&dev->survey_lock);
			rf_2a4m1_survey_record_cca(&dev->survey, sfreq,
						   1000u, busy_ms, 0u,
						   false, 0);
			spin_unlock_bh(&dev->survey_lock);
		}
	}
	if (dev->stat_polling)
		schedule_delayed_work(&dev->stat_work,
				      msecs_to_jiffies(RF_2A4M1_STAT_POLL_MS));
}

void rf_2a4m1_tx_status_poll(struct rf_2a4m1_dev *dev)
{
	if (dev && dev->hw_inited)
		rf_2a4m1_drain_tx_status(dev);
}

void rf_2a4m1_usb_stat_init(struct rf_2a4m1_dev *dev)
{
	INIT_DELAYED_WORK(&dev->stat_work, rf_2a4m1_stat_worker);
}

void rf_2a4m1_usb_stat_start(struct rf_2a4m1_dev *dev)
{
	if (dev->stat_polling)
		return;
	dev->stat_polling = true;
	schedule_delayed_work(&dev->stat_work,
			      msecs_to_jiffies(RF_2A4M1_STAT_POLL_MS));
}

void rf_2a4m1_usb_stat_stop(struct rf_2a4m1_dev *dev)
{
	dev->stat_polling = false;
	cancel_delayed_work_sync(&dev->stat_work);
}

/* Final drain + per-class summary. The decisive line of the whole run. */
void rf_2a4m1_usb_stat_report(struct rf_2a4m1_dev *dev)
{
	if (dev->hw_inited)
		rf_2a4m1_drain_tx_status(dev);
	if (dev->ap_up)
		rf_2a4m1_ap_mgmt_tx_age(dev);		/* sweep trailing reports */
	dev_info(dev->dev,
		 "txstat summary: total_reports=%d | CLEARTEXT(pid=1,WIV=1): valid=%d ackreq=%d success=%d | ENCRYPTED(pid=2,WIV=0->AP): valid=%d ackreq=%d success=%d | BOGUS(pid=3,WIV=0->bogus): valid=%d ackreq=%d success=%d\n",
		 atomic_read(&dev->txs_reports),
		 atomic_read(&dev->txs_valid[RF_2A4M1_PID_CLEARTEXT]),
		 atomic_read(&dev->txs_ackreq[RF_2A4M1_PID_CLEARTEXT]),
		 atomic_read(&dev->txs_success[RF_2A4M1_PID_CLEARTEXT]),
		 atomic_read(&dev->txs_valid[RF_2A4M1_PID_ENCRYPTED]),
		 atomic_read(&dev->txs_ackreq[RF_2A4M1_PID_ENCRYPTED]),
		 atomic_read(&dev->txs_success[RF_2A4M1_PID_ENCRYPTED]),
		 atomic_read(&dev->txs_valid[RF_2A4M1_PID_BOGUS]),
		 atomic_read(&dev->txs_ackreq[RF_2A4M1_PID_BOGUS]),
		 atomic_read(&dev->txs_success[RF_2A4M1_PID_BOGUS]));
}

/*
 * Falsifiable control for the TX-status measurement.  Send a few HW-encrypted
 * (WIV=0, wcid = pairwise slot) data frames whose RA (A1) is a bogus,
 * locally-administered BSSID no device on the channel owns.  No receiver can
 * ACK them, so their TX-status SUCCESS must be 0 -- which proves a SUCCESS=1 on
 * the real path is a genuine ACK, not a stuck bit.  A falsifiable control for
 * the ACK measurement.  One-shot; process context.
 */
void rf_2a4m1_usb_bogus_bssid_probe(struct rf_2a4m1_dev *dev)
{
	static const u8 bogus[RF_2A4M1_ETH_ALEN] = {
		0x02, 0x00, 0x00, 0xde, 0xad, 0x01
	};
	struct rf_2a4m1_tx_params tp;
	struct rf_2a4m1_mpdu m;
	unsigned int o;
	u8 *frame;
	int i;

	if (!dev->hw_inited || !dev->hw_key_installed)
		return;
	if (atomic_cmpxchg(&dev->bogus_probe_done, 0, 1) != 0)
		return;					/* one-shot */

	frame = kmalloc(32, GFP_KERNEL);
	if (!frame)
		return;
	/* Minimal 802.11 Data frame, toDS + Protected: A1 = bogus RA, A2 = us,
	 * A3 = bogus DA, + an 8-B LLC/SNAP shim (no payload).  The chip encrypts
	 * under the pairwise key (TXWI.wcid = hw slot, WIV=0) regardless of A1. */
	frame[0] = 0x08;			/* Data, subtype 0 */
	frame[1] = 0x01 | 0x40;			/* toDS + Protected */
	frame[2] = 0; frame[3] = 0;
	ether_addr_copy(frame + 4,  bogus);		/* A1 = RA = bogus  */
	ether_addr_copy(frame + 10, dev->macaddr.a);	/* A2 = TA = us     */
	ether_addr_copy(frame + 16, bogus);		/* A3 = DA = bogus  */
	put_unaligned_le16((u16)(dev->data_seq++ << 4), frame + 22);
	o = 24;
	frame[o++] = 0xaa; frame[o++] = 0xaa; frame[o++] = 0x03;
	frame[o++] = 0x00; frame[o++] = 0x00; frame[o++] = 0x00;
	frame[o++] = 0x08; frame[o++] = 0x00;	/* ethertype IPv4 (arbitrary) */

	memset(&tp, 0, sizeof(tp));
	tp.wcid     = dev->hw_wcid;
	tp.key_slot = dev->hw_wcid;		/* != 0xff => WIV=0 => chip encrypts */
	tp.ac       = 1;			/* AC_BE */
	tp.gen      = RF_2A4M1_HAL_GEN_LEGACY;
	tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
	tp.bw_mhz   = (dev->cur_bw == 40 && tp.phy_mode == RF_2A4M1_HAL_PHY_HT) ? 40 : 20;
	tp.n_ss     = 1;
	tp.pktid    = RF_2A4M1_PID_BOGUS;

	m.data = frame;
	m.len  = (u16)o;
	m.cap  = (u16)o;
	for (i = 0; i < 4; i++)			/* a few, so one loss is not the result */
		dev->hal.ops->tx(&dev->hal, &m, &tp);
	kfree(frame);
	dev_info(dev->dev,
		 "txstat: bogus-BSSID control -- sent 4x HW-encrypted frames to %pM (pktid=%u); TX-status SUCCESS must be 0\n",
		 bogus, RF_2A4M1_PID_BOGUS);
}

static int rf_2a4m1_op_start(struct rf_2a4m1_hal *h,
			     const struct rf_2a4m1_hal_cfg *cfg)
{
	struct rf_2a4m1_dev *dev = h->priv;

	(void)cfg;
	/*
	 * The MAC/BBP/RF register init + calibration + channel program run once
	 * at probe (rf_2a4m1_chip_init).  Enable the MAC RX/TX engine (only if the
	 * chip actually came up), start draining the TX-status FIFO (so cleartext
	 * connect/EAPOL ACKs are captured alongside the later encrypted data-frame
	 * ACKs), and arm the bulk-IN RX ring -- all idempotent, so a scan that
	 * already brought RX up before this connect-time hal_start is a no-op here.
	 * The core's inline hal_start has already registered the SME rx_cb, so
	 * connect's RX delivery stays wired regardless.
	 */
	return rf_2a4m1_usb_rx_ensure(dev);
}

static void rf_2a4m1_op_stop(struct rf_2a4m1_hal *h)
{
	struct rf_2a4m1_dev *dev = h->priv;

	rf_2a4m1_usb_stat_stop(dev);
	rf_2a4m1_usb_rx_stop(dev);
}

static int rf_2a4m1_op_set_channel(struct rf_2a4m1_hal *h,
				   const struct rf_2a4m1_chan_def *c)
{
	struct rf_2a4m1_dev *dev = h->priv;
	int ch;

	if (!dev->hw_inited || !dev->ee.valid)
		return -ENODEV;
	/* 2.4 GHz: center_mhz 2412..2472 -> channel 1..13. */
	ch = ((int)c->center_mhz - 2407) / 5;
	if (ch < 1 || ch > 13)
		return -EINVAL;
	return rf_2a4m1_do_set_channel_bw(dev, ch, c->width_mhz == 40 ? 40 : 20,
					  c->primary_idx > 0);
}

/* The SME builds its EAPOL answers in the clear. During a rekey the AP takes them encrypted
 * only, so send this one down the hardware-encrypted data path. */
static int rf_2a4m1_tx_eapol_prot(struct rf_2a4m1_dev *dev, const struct rf_2a4m1_mpdu *m,
				  unsigned int hlen)
{
	unsigned int plen = m->len - hlen - 8;
	u8 *eth = kmalloc(ETH_HLEN + plen, GFP_ATOMIC);
	int ret;

	if (!eth)
		return -ENOMEM;
	memcpy(eth, m->data + 16, ETH_ALEN);			/* A3 = DA */
	memcpy(eth + ETH_ALEN, m->data + 10, ETH_ALEN);		/* A2 = us */
	memcpy(eth + 2 * ETH_ALEN, m->data + hlen + 6, 2 + plen);
	ret = rf_2a4m1_usb_hw_data_tx(dev, eth, ETH_HLEN + plen);
	kfree(eth);
	return ret;
}

/* TX: build the TXWI + wrap in the DMA frame (pure funcs), then
 * bulk-out on the EDCA data endpoint. */
static int rf_2a4m1_op_tx(struct rf_2a4m1_hal *h, struct rf_2a4m1_mpdu *m,
			  const struct rf_2a4m1_tx_params *tp)
{
	struct rf_2a4m1_dev *dev = h->priv;
	u8 txwi[MT7601U_TXWI_SIZE];
	u16 out_len = 0;
	u8 *frame;
	int ret;
	bool wiv = (tp->key_slot == 0xff);

	/* The data path also comes through here, on another CPU: its frames are already
	 * marked Protected, so only the SME's own EAPOL matches. */
	if (READ_ONCE(dev->eapol_prot) && m->data && m->len >= 24 &&
	    (m->data[0] & 0x0c) == 0x08 && !(m->data[1] & 0x40)) {
		unsigned int hlen = 24 + ((m->data[0] & 0x80) ? 2 : 0);

		if (m->len > hlen + 8 && m->data[hlen] == 0xaa &&
		    get_unaligned_be16(m->data + hlen + 6) == ETH_P_PAE)
			return rf_2a4m1_tx_eapol_prot(dev, m, hlen);
	}

	ret = rf_2a4m1_mt7601u_build_txwi(txwi, tp, m);
	if (ret != RF_2A4M1_S8021X_OK)
		return -EINVAL;

	/*
	 * TX-status correlation: the MAC only posts a report to MT_TX_STAT_FIFO
	 * for a frame whose TXWI pktid is nonzero.  The encrypted (WIV=0) and
	 * bogus classes carry their pktid via tp->pktid (already stamped by
	 * build_txwi above); tag the remaining cleartext (WIV=1) class -- the
	 * connect mgmt/EAPOL frames the core sends with tp->pktid == 0 -- so its
	 * ACK success is measured too.  The stat_work drain buckets by this pktid.
	 * pktid lives in the TXWI (a host<->chip descriptor); it never goes on air,
	 * so the frame the AP sees is unchanged.
	 */
	if (tp->pktid == 0)
		rf_2a4m1_txwi_set_pktid(txwi, wiv ? RF_2A4M1_PID_CLEARTEXT :
						   RF_2A4M1_PID_ENCRYPTED);

	/*
	 * Count EVERY frame we hand the radio, and record its length. A valid
	 * 802.11 management frame is >= 24 B of header alone, so a short MPDU
	 * here means we are radiating something no AP can parse.
	 */
	atomic_inc(&dev->tx_calls);
	if (m->data && m->len)
		atomic_set(&dev->tx_last_len, m->len);

	/*
	 * GFP_ATOMIC: the core calls this from the RX completion path (softirq),
	 * not just from the connect work -- a sleeping allocation here is a
	 * "scheduling while atomic" panic.
	 */
	frame = kmalloc(RF_2A4M1_TX_BUF_SZ, GFP_ATOMIC);
	if (!frame)
		return -ENOMEM;

	ret = rf_2a4m1_mt7601u_usb_tx_wrap(frame, RF_2A4M1_TX_BUF_SZ,
					   txwi, MT7601U_TXWI_SIZE,
					   m->data, m->len,
					   MT_QSEL_EDCA, wiv, &out_len);
	if (ret != RF_2A4M1_S8021X_OK) {
		kfree(frame);
		return -EINVAL;
	}
	if (rf2a4m1_debug_trace && m->data && m->len >= 10 &&
	    m->data[0] == 0x40) {
		static atomic_t sta_txdesc_once = ATOMIC_INIT(0);
		static atomic_t mon_txdesc_once = ATOMIC_INIT(0);

		if (atomic_read(&rf_2a4m1_txdesc_mon_depth)) {
			if (atomic_inc_return(&mon_txdesc_once) == 1)
				rf_2a4m1_txdesc_log(dev, "mon", frame, txwi,
						    RF_2A4M1_EP_OUT_DATA,
						    MT_QSEL_EDCA);
		} else if (atomic_inc_return(&sta_txdesc_once) == 1) {
			if (!in_interrupt())
				rf_2a4m1_txdesc_mac =
					rf_2a4m1_reg_read(dev, MT_MAC_SYS_CTRL);
			rf_2a4m1_txdesc_log(dev, "sta", frame, txwi,
					    RF_2A4M1_EP_OUT_DATA, MT_QSEL_EDCA);
		}
	}
	if (atomic_read(&rf_2a4m1_txdesc_ap_depth) && m->data && m->len >= 1) {
		u8 fc0 = m->data[0];
		bool interesting = fc0 == 0xb0 || fc0 == 0x10 || fc0 == 0x30 ||
				   fc0 == 0xc0 || fc0 == 0xa0 || fc0 == 0xd0;
		static atomic_t ap_other = ATOMIC_INIT(0);

		if (interesting || atomic_inc_return(&ap_other) <= 12) {
			if (!in_interrupt())
				rf_2a4m1_txdesc_mac =
					rf_2a4m1_reg_read(dev, MT_MAC_SYS_CTRL);
			rf_2a4m1_txdesc_log(dev, "apmgmt", frame, txwi,
					    RF_2A4M1_EP_OUT_DATA, MT_QSEL_EDCA);
		}
	}
	/* The data legs' TXWIs, dumped so the AP's unicast data descriptor can be read word
	 * for word next to the station leg's and next to upstream mt7601u_push_txwi(). A
	 * TXWI has exactly the fields that decide whether the chip retransmits: ACK_CTL's
	 * REQ/BA/NSEQ bits, the WCID the MAC encrypts and rate-aggregates against, and the
	 * len/pktid word that decides whether a report is posted at all. Both legs reach this
	 * one function with a caller-built tx_params, so "the AP leg asks for fewer attempts
	 * than the station leg" is a question about these bytes — answered by reading them,
	 * not by reading the two callers. ap_txwi_dump=N arms N dumps per leg. */
	if (rf2a4m1_ap_txwi_dump > 0 && m->data && m->len >= 2 &&
	    (m->data[0] & 0x0c) == 0x08) {
		static atomic_t data_ap_seen = ATOMIC_INIT(0);
		static atomic_t data_sta_seen = ATOMIC_INIT(0);
		bool ap_leg = dev->ap_up;
		int seen = atomic_inc_return(ap_leg ? &data_ap_seen : &data_sta_seen);

		if (seen <= rf2a4m1_ap_txwi_dump) {
			if (!in_interrupt())
				rf_2a4m1_txdesc_mac =
					rf_2a4m1_reg_read(dev, MT_MAC_SYS_CTRL);
			rf_2a4m1_txdesc_log(dev, ap_leg ? "apdata" : "stadata",
					    frame, txwi, RF_2A4M1_EP_OUT_DATA,
					    MT_QSEL_EDCA);
		}
	}
	/*
	 * Async: this runs in softirq when the core answers a received frame.
	 * On success @frame belongs to the completion handler.
	 * Route tp->ac (0=BK, 1=BE, 2=VI, 3=VO) to MT7601U's 4 hardware EDCA
	 * bulk-OUT endpoints (1..4).
	 */
	{
		int ep_idx = (tp->ac <= 3 && (1 + (int)tp->ac) < dev->n_out)
			     ? (1 + (int)tp->ac)
			     : RF_2A4M1_EP_OUT_DATA;

		ret = rf_2a4m1_bulk_out_async(dev, ep_idx, frame, out_len, 0);
	}
	if (ret)
		kfree(frame);
	return ret;
}

static int rf_2a4m1_ap_find(struct rf_2a4m1_dev *dev, const u8 *mac)
{
	int i;

	if (!mac || is_zero_ether_addr(mac))
		return -1;
	for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++) {
		if (dev->ap_sta_used[i] &&
		    ether_addr_equal(dev->ap_sta_addr[i], mac))
			return i;
	}
	return -1;
}

static struct rf_2a4m1_dev *rf_2a4m1_ap_ps_dev;
static struct proc_dir_entry *rf_2a4m1_ap_ps_pde;
static struct proc_dir_entry *rf_2a4m1_ap_rxact_pde;

#define RF_2A4M1_AP_PS_TEXT 2400
#define RF_2A4M1_AP_PS_SEEN 900

static ssize_t rf_2a4m1_ap_ps_read(struct file *file, char __user *buf,
				   size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev;
	char *line, *seen;
	ssize_t ret;
	u32 rx = 0, pm = 0, pspoll = 0, nullf = 0;
	u32 doze = 0, queued = 0, released = 0, dropped = 0, now = 0, writes = 0, retries = 0;
	u32 rtry = 0, rok = 0, rdrop = 0, fawake = 0;
	u32 dr = 0, drok = 0, drdrop = 0, dbyf = 0;
	u32 adrop = 0, cdrop = 0, maxq = 0;
	u32 rpm0 = 0, rpoll = 0, rretry = 0, rrefb = 0, rhalt = 0, rrefd = 0;
	int n, i, sn = 0;

	/* The kernel allows a function about 2 KiB of stack, and the text needs more. */
	line = kmalloc(RF_2A4M1_AP_PS_TEXT + RF_2A4M1_AP_PS_SEEN, GFP_KERNEL);
	if (!line)
		return -ENOMEM;
	seen = line + RF_2A4M1_AP_PS_TEXT;
	seen[0] = '\0';

	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	dev = rf_2a4m1_ap_ps_dev;
	if (dev) {
		rx = dev->ap_ps_rx;
		pm = dev->ap_ps_pm;
		pspoll = dev->ap_ps_pspoll;
		nullf = dev->ap_ps_null;
		writes = dev->ap_ps_tim_writes;
		retries = dev->ap_ps_retries;
		/* Summed from the per-station core counters, never stored twice: these
		 * numbers are the difference between "buffered and delivered late" and
		 * "buffered and lost", and a second copy of them would be a second
		 * answer that can drift from the queue it describes. */
		for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++) {
			struct rf_2a4m1_ap_ps_sta *ps = dev->ap_sta_ps[i];

			if (!dev->ap_sta_used[i] || !ps)
				continue;
			doze += ps->n_doze_on;
			queued += ps->n_queued;
			released += ps->n_released;
			dropped += ps->n_dropped;
			rtry += ps->n_retry;
			rok += ps->n_retry_ok;
			rdrop += ps->n_retry_drop;
			fawake += ps->n_fail_awake;
			/* One row per associated station: what the hook SAW from it, and
			 * what the doze state did with it. The two readings that decide
			 * Class A sit side by side on this line — pm1_rx (the client said
			 * it was going to sleep) and doze_set (we believed it) — and the
			 * type split says which class of frame carried the bit. assoc_t is
			 * the age of the association, so a late announcement is not
			 * reported as a missing one. */
			sn += scnprintf(seen + sn, RF_2A4M1_AP_PS_SEEN - sn,
				     " wcid=%u pm1_rx=%u pm0_rx=%u null=%u qnull=%u data=%u mgmt=%u other=%u doze_set=%u doze_clear=%u assoc_t=%ums;",
				     RF_2A4M1_AP_WCID_BASE + i, ps->n_pm1_rx,
				     ps->n_pm0_rx, ps->n_rx_null, ps->n_rx_qnull,
				     ps->n_rx_data, ps->n_rx_mgmt, ps->n_rx_other,
				     ps->n_doze_on, ps->n_doze_off,
				     dev->ap_sta_assoc_jif[i] ?
					     (unsigned int)jiffies_to_msecs(
						     jiffies -
						     dev->ap_sta_assoc_jif[i])
					     : 0u);
			rpm0 += ps->n_rel_pm0;
			rpoll += ps->n_rel_pspoll;
			rretry += ps->n_rel_retry;
			rrefb += ps->n_ref_beacon;
			rhalt += ps->n_halt_pm1;
			rrefd += ps->n_ref_retry_direct;
			dr += ps->n_fail_awake_retry;
			drok += ps->n_fail_awake_retry_ok;
			drdrop += ps->n_fail_awake_retry_drop;
			dbyf += ps->n_doze_byfail;
			adrop += ps->n_age_drop;
			cdrop += ps->n_cap_drop;
			if (ps->n_max_requeues > maxq)
				maxq = ps->n_max_requeues;
			now += rf_2a4m1_ap_ps_pending(ps);
		}
	}
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	if (!dev)
		n = scnprintf(line, RF_2A4M1_AP_PS_TEXT, "ap ps absent\n");
	else
		n = scnprintf(line, RF_2A4M1_AP_PS_TEXT,
			      "ap ps rx=%u pm=%u pspoll=%u null=%u tim_writes=%u doze=%u queued=%u released=%u dropped=%u pending=%u retries=%u ps_retry=%u ps_retry_ok=%u ps_retry_drop=%u fail_awake=%u\n",
			      rx, pm, pspoll, nullf, writes, doze, queued, released,
			      dropped, now, retries, rtry, rok, rdrop, fawake);
	/* The release gate, on its own line because it is a different question from the
	 * queue's: not "how much was buffered" but "who was allowed to take it, and who was
	 * refused". rel_on_beacon_refused is the number the milestone-3 claim rests on — a
	 * beacon tick that released a dozing station's ring is the behaviour §11.2.3.1 does
	 * not permit, and it should read nonzero ONLY as denials. */
	if (dev && n <= (int)RF_2A4M1_AP_PS_TEXT - 220)
		n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n,
			     "ap ps wake: rel_pm0=%u rel_pspoll=%u rel_retry=%u beacon_tick_refused=%u halt_pm1=%u ref_retry_direct=%u\n",
			     rpm0, rpoll, rretry, rrefb, rhalt, rrefd);
	/* The doze-on-fail requeue, on the line beside the gate that owns its release: the
	 * three counters are the frames the AP stopped calling sent, the ones the station
	 * eventually took, and the ones it never took. doze_byfail is separated from the
	 * announcements above on purpose — it is the AP's own inference, and a round has to
	 * be able to tell a station that said it was sleeping from one we decided was. */
	if (dev && n <= (int)RF_2A4M1_AP_PS_TEXT - 340)
		n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n,
			     "ap ps direct: fail_awake_retry=%u fail_awake_retry_ok=%u fail_awake_retry_drop=%u doze_byfail=%u\n"
			     "ap ps age: ps_age_drop=%u ps_cap_drop=%u ps_maxq=%u max_age_ms=%u retry_cap=%u\n",
			     dr, drok, drdrop, dbyf,
			     /* Which of the two bounds finished a frame, and how many requeues
			      * the age actually bought. Drops all in ps_cap_drop is a run whose
			      * caller's clock never advanced; drops in ps_age_drop are a peer that
			      * had its wakes and did not take the frame — a result, not a fault. */
			     adrop, cdrop, maxq,
			     /* Read from the core, not re-declared here: a second copy of the
			      * bound in the driver header is a second answer, and a run whose
			      * /proc says 2000 while the ring expires at something else is the
			      * kind of reading this round exists to catch. (The driver's own
			      * RF_2A4M1_AP_PS_RETRY_MAX is a different number — how many frames one
			      * wake may drain — and is not this bound.) */
			     rf_2a4m1_ap_ps_max_age_ms(),
			     rf_2a4m1_ap_ps_retry_cap());
	/* Class A's two lines. The first is what the hook SAW per station and what the
	 * doze state did with it (§11.2.3 obliges a PS client to transmit PwrMgt=1
	 * before it sleeps, so pm1_rx=0 with doze_set=0 means the announcement never
	 * arrived, while pm1_rx>0 with doze_set=0 means it arrived and was ignored).
	 * The second is the reasons frames were turned away BEFORE any station's PS
	 * state saw them — an AP that hears the announcement but cannot attribute it is
	 * a station-table bug, and only this line can say so. */
	if (dev && n <= (int)RF_2A4M1_AP_PS_TEXT - 260)
		n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n, "ap ps pmseen:%s\n", seen);
	if (dev && n <= (int)RF_2A4M1_AP_PS_TEXT - 200)
		n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n,
			     "ap ps drops: short=%u nostation=%u pm1_nostation=%u unwrap=%u rxwi=%u micerr=%u\n",
			     dev->ap_ps_drop_short, dev->ap_ps_drop_nostation,
			     dev->ap_ps_drop_pm1_nostation,
			     (u32)atomic_read(&dev->rx_unwrap_fail),
			     (u32)atomic_read(&dev->rx_rxwi_fail),
			     (u32)atomic_read(&dev->rx_mic_err));
	/* ARP as its own number, on the same page as the power-save counters that were
	 * being blamed for it: req_tx is what this AP's own stack asked the sleeping
	 * client (broadcast, so it travels the DTIM path), rep_rx is what came back from
	 * that station. A gate that cannot state both is measuring ARP and calling it
	 * power save. */
	if (dev && n <= (int)RF_2A4M1_AP_PS_TEXT - 160)
		n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n,
			     "ap arp: req_tx=%u rep_tx=%u req_rx=%u rep_rx=%u m2u=%u m2u_held=%u m2u_fail=%u\n",
			     dev->ap_arp_req_tx, dev->ap_arp_rep_tx,
			     dev->ap_arp_req_rx, dev->ap_arp_rep_rx,
			     dev->ap_arp_m2u, dev->ap_arp_m2u_held,
			     dev->ap_arp_m2u_fail);
	/* Milestone 2's counters beside the unicast ones they complement, and the beacon's
	 * TIM element verbatim: the AID-0 bit and the DTIM fields are this feature's entire
	 * promise to its clients, and a bitmap that cannot be read back out of the driver is
	 * a claim rather than a measurement. */
	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	if (dev && dev->ap_grp) {
		struct rf_2a4m1_ap_ps_group *g = dev->ap_grp;
		char hex[3 * (2 + 3 + RF_2A4M1_AP_PS_TIM_OCTETS) + 1];
		int gi, hn = 0;

		for (gi = 0; gi < (int)dev->ap_beacon_tim_len &&
			     hn < (int)sizeof(hex) - 4; gi++)
			hn += scnprintf(hex + hn, sizeof(hex) - hn, "%s%02x",
					gi ? " " : "", dev->ap_beacon_tim[gi]);
		if (n <= (int)RF_2A4M1_AP_PS_TEXT - 340)
			n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n,
				     "ap grp gq_queued=%u gq_released=%u gq_dropped=%u dtim_beacons=%u pending=%u dtim_period=%u dtim_count=%u tim_len=%u tim=[%s]\n",
				     g->n_queued, g->n_released, g->n_dropped,
				     g->n_dtim, rf_2a4m1_ap_grp_pending(g),
				     g->dtim_period, g->dtim_count,
				     dev->ap_beacon_tim_len, hex);
	}
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	/* Per-WCID TX status, next to the power-save counters that raised the question:
	 * "released everything the queue held" and "the peer ACKed it" are different
	 * claims, and reading them side by side is the point. The counters are plain u32
	 * loads without the tag lock — a diagnostic read of a running counter, the same
	 * way the ap ps line above reads its own. */
	if (dev) {
		for (i = 0; i < RF_2A4M1_AP_TXSTAT_WCID_N; i++) {
			struct rf_2a4m1_ap_txstat *t = &dev->ap_txstat[i];

			if (!t->tx_ok && !t->tx_fail && !t->no_status &&
			    !t->dup_report && !t->wcid_mismatch)
				continue;
			if (n > (int)RF_2A4M1_AP_PS_TEXT - 200)
				break;
			n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n,
				     "ap txstat wcid=%d ok=%u fail=%u nostat=%u ackreq=%u dup=%u wcidmm=%u hist=[%u %u %u %u %u %u %u %u] mac_hist=[%u %u %u %u %u %u %u %u] n_ext=%u maxr=%u\n",
				     i, t->tx_ok, t->tx_fail, t->no_status,
				     t->ackreq, t->dup_report, t->wcid_mismatch,
				     t->retry_hist[0], t->retry_hist[1],
				     t->retry_hist[2], t->retry_hist[3],
				     t->retry_hist[4], t->retry_hist[5],
				     t->retry_hist[6], t->retry_hist[7],
				     t->mac_retry_hist[0], t->mac_retry_hist[1],
				     t->mac_retry_hist[2], t->mac_retry_hist[3],
				     t->mac_retry_hist[4], t->mac_retry_hist[5],
				     t->mac_retry_hist[6], t->mac_retry_hist[7],
				     t->n_ext_read, (unsigned int)t->max_ext_retry);
		}
		/* The two retry-enabling MAC words, as they read at AP start. The init table
		 * WRITES MT_TX_RETRY_CFG=0x47d01f0f and MT_TX_RTS_CFG=0x01092b20; if the readback
		 * disagrees, every conclusion drawn from `dup=0`/`hist=` about "the MAC does not
		 * retransmit" is a conclusion about a register we never read. expect= is the
		 * init-table value, printed beside it so a difference needs no lookup. */
		if (n <= (int)RF_2A4M1_AP_PS_TEXT - 320)
			n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n,
				     "ap mac regs: read=%d tx_retry_cfg=0x%08x(expect 0x47d01f0f) tx_rts_cfg=0x%08x(expect 0x01092b20) auto_rsp=0x%08x(expect 0x00000013) ext_last=0x%08x ext_reads=%u txstat_ext=%d\n",
				     dev->ap_reg_read,
				     dev->ap_reg_tx_retry_cfg, dev->ap_reg_tx_rts_cfg,
				     dev->ap_reg_auto_rsp, dev->ap_reg_ext_last,
				     (unsigned int)atomic_read(&dev->txs_ext_read),
				     rf2a4m1_txstat_ext);
		if (n <= (int)RF_2A4M1_AP_PS_TEXT - 200)
			n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n,
				     "ap txstat tags: full=%u stray=%u folded=%u logged=%u\n",
				     dev->ap_txrec_full, dev->ap_txrec_stray,
				     dev->ap_txstat_folded, dev->ap_txstat_logged);
		/* The PN-ordering line, beside the verdicts it is meant to explain. `backwards`
		 * is the replay arm (a seq below what that station already had, the only shape
		 * a PN regression can take in a driver that never holds the PN); `repeat` is the
		 * retry re-sending the frame still in flight; `fold_mismatch` and `fold_reattrib`
		 * are the two ways a report can be about the wrong frame. */
		if (n <= (int)RF_2A4M1_AP_PS_TEXT - 260)
			n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n,
				     "ap pn submits=%u backwards=%u repeat=%u fold_mismatch=%u fold_reattrib=%u logged=%u\n",
				     dev->ap_pn_submits, dev->ap_pn_backwards,
				     dev->ap_pn_repeat, dev->ap_fold_mismatch,
				     dev->ap_fold_reattrib, dev->ap_pn_logged);
		if (n <= (int)RF_2A4M1_AP_PS_TEXT - 260)
			n += scnprintf(line + n, RF_2A4M1_AP_PS_TEXT - n,
				     "ap pn maxseq=[%u %u %u %u %u %u %u %u]\n",
				     dev->ap_pn_have[RF_2A4M1_AP_WCID_BASE] ?
					dev->ap_pn_max_seq[RF_2A4M1_AP_WCID_BASE] : 0xffff,
				     dev->ap_pn_have[RF_2A4M1_AP_WCID_BASE + 1] ?
					dev->ap_pn_max_seq[RF_2A4M1_AP_WCID_BASE + 1] : 0xffff,
				     dev->ap_pn_have[RF_2A4M1_AP_WCID_BASE + 2] ?
					dev->ap_pn_max_seq[RF_2A4M1_AP_WCID_BASE + 2] : 0xffff,
				     dev->ap_pn_have[RF_2A4M1_AP_WCID_BASE + 3] ?
					dev->ap_pn_max_seq[RF_2A4M1_AP_WCID_BASE + 3] : 0xffff,
				     dev->ap_pn_have[RF_2A4M1_AP_WCID_BASE + 4] ?
					dev->ap_pn_max_seq[RF_2A4M1_AP_WCID_BASE + 4] : 0xffff,
				     dev->ap_pn_have[RF_2A4M1_AP_WCID_BASE + 5] ?
					dev->ap_pn_max_seq[RF_2A4M1_AP_WCID_BASE + 5] : 0xffff,
				     dev->ap_pn_have[RF_2A4M1_AP_WCID_BASE + 6] ?
					dev->ap_pn_max_seq[RF_2A4M1_AP_WCID_BASE + 6] : 0xffff,
				     dev->ap_pn_have[RF_2A4M1_AP_WCID_BASE + 7] ?
					dev->ap_pn_max_seq[RF_2A4M1_AP_WCID_BASE + 7] : 0xffff);
	}
	ret = simple_read_from_buffer(buf, count, ppos, line, n);
	kfree(line);
	return ret;
}

RF_2A4M1_PROC_READ(rf_2a4m1_ap_ps_ops, rf_2a4m1_ap_ps_read);

static ssize_t rf_2a4m1_ap_rxact_read(struct file *file, char __user *buf,
				      size_t count, loff_t *ppos)
{
	static const char * const how_s[] = {
		"clear", "decrypted", "drop", "still-enc"
	};
	struct rf_2a4m1_ap_rxact slot[RF_2A4M1_AP_RXACT_N];
	struct rf_2a4m1_dev *dev;
	unsigned long flags;
	u8 len = 0, pos = 0;
	u32 total = 0;
	char *text;
	int n, i, start;
	ssize_t ret;

	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	dev = rf_2a4m1_ap_ps_dev;
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	if (!dev) {
		char line[] = "ap rx act absent\n";

		return simple_read_from_buffer(buf, count, ppos, line,
					       sizeof(line) - 1);
	}
	spin_lock_irqsave(&dev->ap_rxact_lock, flags);
	len = dev->ap_rxact_len;
	pos = dev->ap_rxact_pos;
	total = dev->ap_rxact_total;
	memcpy(slot, dev->ap_rxact, sizeof(slot));
	spin_unlock_irqrestore(&dev->ap_rxact_lock, flags);
	text = kmalloc(4096, GFP_KERNEL);
	if (!text)
		return -ENOMEM;
	n = scnprintf(text, 4096, "ap rx act n=%u kept=%u\n", total, len);
	start = (len < RF_2A4M1_AP_RXACT_N) ? 0 : pos;
	for (i = 0; i < len && n < 3900; i++) {
		const struct rf_2a4m1_ap_rxact *e =
			&slot[(start + i) % RF_2A4M1_AP_RXACT_N];
		const char *how = (e->how < 4) ? how_s[e->how] : "bad";

		if (e->cat == 0xff)
			n += scnprintf(text + n, 4096 - n,
				"ap rx act cat=na act=na prot=%u how=%s cfg=%u delivered=%u tid=na\n",
				e->prot, how, e->cfg, e->delivered);
		else if (e->tid_ok)
			n += scnprintf(text + n, 4096 - n,
				"ap rx act cat=%u act=%u prot=%u how=%s cfg=%u delivered=%u tid=%02x%02x\n",
				e->cat, e->action, e->prot, how, e->cfg,
				e->delivered, e->tid0, e->tid1);
		else
			n += scnprintf(text + n, 4096 - n,
				"ap rx act cat=%u act=%u prot=%u how=%s cfg=%u delivered=%u tid=na\n",
				e->cat, e->action, e->prot, how, e->cfg,
				e->delivered);
	}
	ret = simple_read_from_buffer(buf, count, ppos, text, n);
	kfree(text);
	return ret;
}

RF_2A4M1_PROC_READ(rf_2a4m1_ap_rxact_ops, rf_2a4m1_ap_rxact_read);

/* ---- C2 station side: the group-key verdicts, read while the link is idle ----
 *
 * A station that refused a forged Deauth has nothing in its log unless somebody counts it, and a
 * station that has verified three hundred Beacons must not put three hundred rows on the console:
 * Beacon protection is driven by the AP's beacon interval, so a per-frame row is a frame trace,
 * and this driver's standing rule (C15) is that per-frame rows do not ship at dev_info — while on
 * this board dev_dbg is no substitute, because the initrd carries no dynamic_debug control to
 * turn it on. So the cumulative counters are read here, and dmesg keeps only the events.
 *
 * This is a read of the CORE's fields, not a second set of counters: a driver-side tally would be
 * a second answer to "did this station check the group key", and the two would drift. ipn_rx and
 * bipn_rx are the replay windows themselves, printed because "the counter went up" and "the
 * replay window advanced" are different claims, and only the second one says the station is
 * actually tracking the group sequence. */
static struct rf_2a4m1_dev *rf_2a4m1_stabip_dev;
static struct proc_dir_entry *rf_2a4m1_stabip_pde;
static DEFINE_SPINLOCK(rf_2a4m1_stabip_lock);

static ssize_t rf_2a4m1_stabip_read(struct file *file, char __user *buf,
				    size_t count, loff_t *ppos)
{
	struct rf_2a4m1_dev *dev;
	char line[480];
	int n;

	spin_lock(&rf_2a4m1_stabip_lock);
	dev = rf_2a4m1_stabip_dev;
	spin_unlock(&rf_2a4m1_stabip_lock);
	if (!dev) {
		char absent[] = "sta bip absent (no station association attempted)\n";

		return simple_read_from_buffer(buf, count, ppos, absent,
					       sizeof(absent) - 1);
	}
	n = scnprintf(line, sizeof(line),
		     "sta bip ok=%u mic=%u replay=%u malformed=%u unprot=%u honored=%u | bigtk inst=%u ok=%u fail=%u replay=%u no_mmie=%u streak=%u | ocv ok=%u missing=%u fail=%u on=%u auto=%u | igtk=%u bigtk=%u ipn=%llu bipn=%llu\n",
		     dev->sme.bip_ok, dev->sme.bip_mic, dev->sme.bip_replay,
		     dev->sme.bip_malformed, dev->sme.mgmt_unprot_dropped,
		     dev->sme.mgmt_prot_honored, dev->sme.bigtk_installed,
		     dev->sme.bigtk_ok, dev->sme.bigtk_fail, dev->sme.bigtk_replay,
		     dev->sme.bigtk_no_mmie, dev->sme.bigtk_fail_streak,
		     dev->sme.ocv_ok, dev->sme.ocv_missing, dev->sme.ocv_fail,
		     (unsigned int)dev->sme.ocv_enabled,
		     (unsigned int)dev->sme.ocv_auto,
		     (unsigned int)dev->sme.igtk.installed,
		     (unsigned int)dev->sme.bigtk.installed,
		     (unsigned long long)dev->sme.igtk.ipn_rx,
		     (unsigned long long)dev->sme.bigtk.ipn_rx);
	return simple_read_from_buffer(buf, count, ppos, line, n);
}

RF_2A4M1_PROC_READ(rf_2a4m1_stabip_ops, rf_2a4m1_stabip_read);

void rf_2a4m1_stabip_bind(struct rf_2a4m1_dev *dev)
{
	spin_lock(&rf_2a4m1_stabip_lock);
	rf_2a4m1_stabip_dev = dev;
	spin_unlock(&rf_2a4m1_stabip_lock);
	if (!rf_2a4m1_stabip_pde)
		rf_2a4m1_stabip_pde = proc_create("rf2a4m1-stabip", 0444, NULL,
						  &rf_2a4m1_stabip_ops);
}

void rf_2a4m1_stabip_unbind(void)
{
	spin_lock(&rf_2a4m1_stabip_lock);
	rf_2a4m1_stabip_dev = NULL;
	spin_unlock(&rf_2a4m1_stabip_lock);
	if (rf_2a4m1_stabip_pde) {
		remove_proc_entry("rf2a4m1-stabip", NULL);
		rf_2a4m1_stabip_pde = NULL;
	}
}

static void rf_2a4m1_ap_ps_bind(struct rf_2a4m1_dev *dev)
{
	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	rf_2a4m1_ap_ps_dev = dev;
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	if (!rf_2a4m1_ap_ps_pde)
		rf_2a4m1_ap_ps_pde = proc_create("rf2a4m1-ps", 0444, NULL,
						 &rf_2a4m1_ap_ps_ops);
	if (!rf_2a4m1_ap_rxact_pde)
		rf_2a4m1_ap_rxact_pde = proc_create("rf2a4m1-rxact", 0444, NULL,
						    &rf_2a4m1_ap_rxact_ops);
}

void rf_2a4m1_ap_ps_unbind(void)
{
	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	rf_2a4m1_ap_ps_dev = NULL;
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	if (rf_2a4m1_ap_ps_pde) {
		remove_proc_entry("rf2a4m1-ps", NULL);
		rf_2a4m1_ap_ps_pde = NULL;
	}
	if (rf_2a4m1_ap_rxact_pde) {
		remove_proc_entry("rf2a4m1-rxact", NULL);
		rf_2a4m1_ap_rxact_pde = NULL;
	}
}

/* Count the PM bit on frames from an associated station. PS-Poll and
 * null are counted even when the station is not in the table yet.
 * Beacons are not: addr2 is another AP. */
/* The queue exists only for a station we have actually SEEN doze, and only while its
 * AID is one the TIM we advertise can speak for (8 bitmap octets cover AIDs 1..64).
 * A station whose AID is unknown or out of range is served immediately instead:
 * without an advertisable bit, buffering would starve it until it deauthed, and
 * "delivered, ignoring power save" is the honest degradation — announced once, never
 * silently. Same for allocation failure: no queue today, the frame goes now. */
static struct rf_2a4m1_ap_ps_sta *rf_2a4m1_ap_ps_get(struct rf_2a4m1_dev *dev,
							int idx)
{
	struct rf_2a4m1_ap_ps_sta *ps = dev->ap_sta_ps[idx];
	u16 aid = dev->ap_sta_aid[idx];

	if (ps)
		return ps;
	if (!dev->ap_sta_used[idx])
		return NULL;
	if (aid < 1 || aid > RF_2A4M1_AP_PS_TIM_OCTETS * 8) {
		if (!dev->ap_sta_aid_warned[idx]) {
			dev->ap_sta_aid_warned[idx] = true;
			dev_warn(dev->dev,
				 "ap ps: aid=%u not advertisable in a %u-octet TIM; not buffering for wcid=%u\n",
				 aid, (u32)RF_2A4M1_AP_PS_TIM_OCTETS,
				 RF_2A4M1_AP_WCID_BASE + idx);
		}
		return NULL;
	}
	ps = kzalloc(sizeof(*ps), GFP_ATOMIC);
	if (!ps)
		return NULL;
	rf_2a4m1_ap_ps_sta_init(ps);
	dev->ap_sta_ps[idx] = ps;
	return ps;
}

/* Hand buffered frames back to a station that is demonstrably listening: exactly one
 * per PS-Poll (the More Data bit we set tells it to poll again — handing the lot to
 * one poll wastes the poll and the station may sleep before the rest land), or the
 * whole queue when it transmits anything with PwrMgt clear.
 *
 * Runs in the RX worker, so the Ethernet frames are handed to the same TX funnel the
 * data path uses; a TX failure after the core has released the frame is a loss we
 * report rather than re-queue, because re-queueing a frame the peer has already been
 * told is on its way makes the counters lie about what was delivered.
 *
 * Named ..._drain, not ..._release: the core's ap_ps_release() arrives in this TU under
 * the rf_2a4m1_ prefix, so the obvious name is already taken by the
 * function this one calls. */
static const char *const rf_2a4m1_ap_rel_name[4] = {
	"pm0", "pspoll", "retry", "beacon"
};

static void rf_2a4m1_ap_ps_drain(struct rf_2a4m1_dev *dev, int idx, bool all, u8 kind)
{
	struct rf_2a4m1_ap_ps_sta *ps;
	u8 *buf;
	int sent = 0, rc = 0;
	const struct rf_2a4m1_ap_ps_frame *fr0;

	if (!dev || idx < 0 || idx >= RF_2A4M1_AP_STA_MAX)
		return;
	ps = dev->ap_sta_ps[idx];
	if (!ps || !rf_2a4m1_ap_ps_pending(ps))
		return;
	/* §11.2.3.1, asked and answered before a single byte is committed. The core decides
	 * and the driver only says who asked; a beacon tick is refused THERE and counted
	 * THERE, so "the beacon released nothing" is a number in /proc rather than a reading
	 * of this function. */
	fr0 = rf_2a4m1_ap_ps_frame_head(ps);
	switch (kind) {
	case RF_2A4M1_AP_REL_PSPOLL:
		if (!rf_2a4m1_ap_ps_may_release_pspoll(ps))
			return;
		break;
	case RF_2A4M1_AP_REL_PM0:
		if (!rf_2a4m1_ap_ps_may_release_pm0(ps))
			return;
		break;
	case RF_2A4M1_AP_REL_RETRY:
		/* The frame itself decides, in the core: attempted-at-all, and not a frame
		 * whose only history is a failed direct send (whose sixteen MAC attempts
		 * already happened in this wake). Refusals are counted there. */
		if (!rf_2a4m1_ap_ps_may_release_retry(ps, fr0))
			return;
		break;
	default:
		(void)rf_2a4m1_ap_ps_may_release_beacon(ps);
		return;
	}
	buf = kmalloc(RF_2A4M1_AP_PS_FRAME_MAX, GFP_ATOMIC);
	if (!buf)
		return;
	for (;;) {
		const struct rf_2a4m1_ap_ps_frame *fr;
		struct rf_2a4m1_ap_ps_txinfo txi;
		const uint8_t *head;
		uint16_t len = 0;
		bool more = false;

		/* The station may put PwrMgt back on WHILE we are serving it — the RX path
		 * sets the bit under this loop. What is already on the air is on the air; the
		 * rest stays buffered and stays advertised, which is what the TIM bit is for.
		 * A PS-Poll is itself a wake event and is not second-guessed. */
		if (sent && kind != RF_2A4M1_AP_REL_PSPOLL && ps->doze) {
			rf_2a4m1_ap_ps_note_halt_pm1(ps);
			break;
		}
		/* The frame's attempt count and sequence number are read BEFORE it leaves
		 * the ring: after the release they are gone, and a retransmission that has to
		 * ask the ring afterwards is a retransmission that re-stamps the frame. */
		fr = rf_2a4m1_ap_ps_frame_head(ps);
		if (!fr)
			break;
		/* The retry cadence retransmits; it does not deliver. A frame with no attempt
		 * on it is not a retransmission and waits for the station to say it is awake. */
		if (kind == RF_2A4M1_AP_REL_RETRY && fr->retries == 0)
			break;
		txi.ps = ps;
		txi.retries = fr->retries;
		txi.seq11 = fr->has_seq ? fr->seq11 : RF_2A4M1_AP_SEQ_NONE;
		/* The age travels with the frame: this is the ring's re-release, so the clock
		 * the expiry measures against is when the frame FIRST went out, not now. */
		txi.first_ms = fr->first_ms;
		head = rf_2a4m1_ap_ps_head(ps, &len);
		if (!head)
			break;
		if (!rf_2a4m1_ap_ps_release(ps, buf, len, &more))
			break;
		rc = rf_2a4m1_ap_data_tx_send(dev, buf, len, 0, more, &txi);
		sent++;
		if (rc) {
			dev_err(dev->dev,
				"ap ps: release tx failed rc=%d after %d (wcid=%u)\n",
				rc, sent, RF_2A4M1_AP_WCID_BASE + idx);
			break;
		}
		if (!all)
			break;
	}
	kfree(buf);
	if (sent) {
		switch (kind) {
		case RF_2A4M1_AP_REL_PSPOLL:
			rf_2a4m1_ap_ps_note_released_pspoll(ps, (u32)sent);
			break;
		case RF_2A4M1_AP_REL_PM0:
			rf_2a4m1_ap_ps_note_released_pm0(ps, (u32)sent);
			break;
		default:
			rf_2a4m1_ap_ps_note_released_retry(ps, (u32)sent);
			break;
		}
		rf_2a4m1_ap_beacon_tim_update(dev);
		dev_dbg(dev->dev,
			 "ap ps: released %d via=%s for aid=%u wcid=%u (pending %u, pspolls %u)\n",
			 sent, rf_2a4m1_ap_rel_name[kind & 3], dev->ap_sta_aid[idx],
			 RF_2A4M1_AP_WCID_BASE + idx,
			 rf_2a4m1_ap_ps_pending(ps), ps->n_pspoll);
	}
	/* Only a frame that has already been attempted keeps the cadence alive. Arming it
	 * for a frame that is waiting on a wake would turn the beacon interval into a poll
	 * of a sleeping radio — the behaviour this gate exists to remove. A from_direct
	 * frame is the same trap in a subtler shape: the cadence cannot deliver it either
	 * (the core refuses it), so arming for it would have the worker wake every beacon,
	 * be refused, count a refusal, and re-arm itself forever while the station sleeps. */
	if (rf_2a4m1_ap_ps_pending(ps) && dev->ap_ps_retry_left) {
		const struct rf_2a4m1_ap_ps_frame *h = rf_2a4m1_ap_ps_frame_head(ps);

		if (h && h->retries > 0 && !h->from_direct)
			rf_2a4m1_ap_ps_arm_retry(dev);
	}
}

/* The cadence is the beacon interval, not a timeout chosen to look responsive: the
 * window this has to land in opens at TBTT, when the station wakes to read the TIM.
 * An un-armed AP never delivers at the TIM at all, which is the defect; being one
 * beacon late is 102 ms, which is not. */
static unsigned int rf_2a4m1_ap_beacon_ms(struct rf_2a4m1_dev *dev)
{
	int tu = dev->ap_beacon_int_tu > 0 ? dev->ap_beacon_int_tu : 100;
	unsigned int ms = (unsigned int)((tu * 1024 + 500) / 1000);

	return ms < 20 ? 20 : ms;
}

static void rf_2a4m1_ap_ps_arm_retry(struct rf_2a4m1_dev *dev)
{
	if (!dev->ap_up)
		return;
	mod_delayed_work(system_wq, &dev->ap_ps_retry_work,
			 msecs_to_jiffies(rf_2a4m1_ap_beacon_ms(dev)));
}

/* The cadence is the beacon interval, and what rides it is a RETRANSMISSION, not a
 * delivery.
 *
 * Two measurements made it this way. The first: with the queue and the TIM bit working,
 * every held frame went out roughly one second late — the ping's own timeout — because
 * the only thing that had been allowed to release the ring was a frame arriving FROM the
 * dozing station, and a dozing station does not transmit (pspoll=0 across the run, so a
 * PS-Poll-driven AP serves this client nothing at all). The build that answered that put
 * the release on the beacon cadence, and the second measurement showed what that had
 * bought: frames left the ring on the AP's own timer, whether or not the station was up,
 * and the counters called a frame fired into a sleeping radio "released" — one cold boot
 * lost four pings with queued==released, dropped=0 and nostat=0.
 *
 * So this worker is no longer the delivery trigger. §11.2.3.1 gives the AP the station's
 * word — a frame it transmitted with PwrMgt clear — or a PS-Poll, and this worker asks as
 * BEACON (refused, counted) and then as RETRY, which takes only a frame the MAC already
 * attempted once. What is still open, and what this round exists to measure, is the cost
 * of the rule: a station that never transmits while dozing is now served only when it
 * says it is up, and if that never happens the ring simply waits — which is the standard
 * being obeyed, not a queue that failed. */
static void rf_2a4m1_ap_ps_retry_fn(struct work_struct *work)
{
	struct delayed_work *d = to_delayed_work(work);
	struct rf_2a4m1_dev *dev = container_of(d, struct rf_2a4m1_dev,
						ap_ps_retry_work);
	bool still = false;
	int i;

	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	if (!dev->ap_up)
		goto out;
	for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++) {
		const struct rf_2a4m1_ap_ps_frame *h;

		if (!dev->ap_sta_used[i] || !dev->ap_sta_ps[i])
			continue;
		if (!rf_2a4m1_ap_ps_pending(dev->ap_sta_ps[i]))
			continue;
		/* This worker runs on the beacon cadence, and a beacon is the AP's own
		 * transmission — it is not evidence that the station is up. Asked, refused,
		 * counted: n_ref_beacon is the number that says the milestone-1 behaviour is
		 * gone rather than a sentence saying so. */
		rf_2a4m1_ap_ps_drain(dev, i, true, RF_2A4M1_AP_REL_BEACON);
		rf_2a4m1_ap_ps_drain(dev, i, true, RF_2A4M1_AP_REL_RETRY);
		h = rf_2a4m1_ap_ps_frame_head(dev->ap_sta_ps[i]);
		if (h && h->retries > 0)
			still = true;
	}
	if (still && dev->ap_ps_retry_left) {
		dev->ap_ps_retry_left--;
		dev->ap_ps_retries++;
		rf_2a4m1_ap_ps_arm_retry(dev);
	}
out:
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
}

/* ---------- group-addressed buffering + the DTIM (worklist C15 milestone 2) ----------
 *
 * §11.2.3.1 in one sentence: while any associated station sleeps, the AP holds every
 * group-addressed frame, advertises the hold with the TIM's AID-0 bit, and puts the whole
 * queue on the air immediately after the next DTIM beacon. This is a milestone of its own
 * rather than a detail because of which frame it exists for: the AP's first contact with a
 * freshly associated dozing client is an ARP or ND *broadcast*, and a broadcast radiated
 * over a sleeping radio is a question nobody hears — the peer never answers, the neighbour
 * entry never forms, and the ping gate reads 0/30 with ZERO frames ever queued, which is
 * what a cold boot of the milestone-1 build measured every time.
 *
 * There is no retransmission on this path and no pretending otherwise: a group frame
 * carries ACKREQ=0, so the MAC has no verdict to return and the TX-status instrument that
 * settles the unicast case has nothing to say. What this path can control is (a) not
 * radiating while nobody is up and (b) radiating inside the window the AID-0 bit buys; its
 * counters therefore count frames HANDED TO THE RADIO, never frames heard. Re-radiating in
 * the hope one lands was rejected deliberately: each attempt would carry a fresh group PN,
 * so a second copy is a NEW frame to the receiver's replay window rather than a duplicate,
 * and the AP would be inventing duplicates of every ARP in the BSS to cover its own phase
 * error. The window is what gets fixed, and the cold boots of the audit are the evidence of
 * whether it was.
 */
static void rf_2a4m1_ap_grp_drain(struct rf_2a4m1_dev *dev, const char *why)
{
	struct rf_2a4m1_ap_ps_group *g = dev->ap_grp;
	u8 *buf;
	int sent = 0, rc = 0;

	if (!g || !rf_2a4m1_ap_grp_pending(g))
		return;
	buf = kmalloc(RF_2A4M1_AP_PS_FRAME_MAX, GFP_ATOMIC);
	if (!buf)
		return;
	for (;;) {
		const u8 *head;
		u16 len = 0;
		bool more = false;

		/* Length read from the head, then the frame released — the unicast drain's
		 * shape, for its reason: release() needs the capacity it is about to fill,
		 * and a frame that does not fit stays at the head instead of being lost. */
		head = rf_2a4m1_ap_grp_head(g, &len);
		if (!head)
			break;
		if (!rf_2a4m1_ap_grp_release(g, buf, len, &more))
			break;
		rc = rf_2a4m1_ap_data_tx_send(dev, buf, len, 0, more, NULL);
		sent++;
		if (rc) {
			dev_err(dev->dev,
				"ap grp: %s tx failed rc=%d after %d (gq_released=%u)\n",
				why, rc, sent, g->n_released);
			break;
		}
	}
	kfree(buf);
	if (!sent)
		return;
	/* The TIM as the air actually gets it, printed rather than asserted: EID, Length,
	 * DTIM Count, DTIM Period, Bitmap Control, then the Partial Virtual Bitmap. AID 0 is
	 * bit 0 of that bitmap and Bitmap Control bit 0 carries the same fact — §9.4.2.5
	 * states it twice and stations read one or the other, so both have to be right.
	 * Bounded, because this is a per-DTIM line on a busy BSS. */
	if (dev->ap_grp_tim_logged < 4 || (dev->ap_grp_tim_logged % 64) == 0) {
		char hex[3 * (2 + 3 + RF_2A4M1_AP_PS_TIM_OCTETS) + 1];
		int k, hn = 0;

		dev->ap_grp_tim_logged++;
		for (k = 0; k < (int)dev->ap_beacon_tim_len; k++)
			hn += scnprintf(hex + hn, sizeof(hex) - hn, "%s%02x",
					k ? " " : "", dev->ap_beacon_tim[k]);
		dev_info(dev->dev,
			 "ap grp: dtim=%s released=%u pending=%u tim=[%s] (gq_queued=%u gq_released=%u gq_dropped=%u dtim_beacons=%u)\n",
			 why, sent, rf_2a4m1_ap_grp_pending(g), hex,
			 g->n_queued, g->n_released, g->n_dropped, g->n_dtim);
	}
	/* AID-0 comes back down as the queue empties. A bit stuck at 1 keeps every station
	 * in the BSS awake for traffic that no longer exists. */
	rf_2a4m1_ap_beacon_tim_update(dev);
}

/* Armed from the hold edge, re-armed while anything is left. The cadence is the beacon
 * interval because that is the only clock this feature is defined against. */
static void rf_2a4m1_ap_grp_arm_dtim(struct rf_2a4m1_dev *dev)
{
	if (!dev->ap_up)
		return;
	mod_delayed_work(system_wq, &dev->ap_grp_dtim_work,
			 msecs_to_jiffies(rf_2a4m1_ap_beacon_ms(dev)));
}

/* The driver's beacon tick. It is NOT a TBTT interrupt: the chip emits beacons out of
 * beacon RAM on its own and tells the host nothing, so "immediately after the DTIM beacon"
 * is honoured at the beacon cadence instead — and the DTIM Period is pinned to 1 at
 * start_ap precisely so that this approximation cannot strand a frame. When every beacon
 * is a DTIM beacon, every tick sits inside a window clients were told to be awake for;
 * advertising a period the driver cannot keep is how the TIM ends up stranding the very
 * broadcast frames it advertised. */
static void rf_2a4m1_ap_grp_dtim_fn(struct work_struct *work)
{
	struct delayed_work *d = to_delayed_work(work);
	struct rf_2a4m1_dev *dev = container_of(d, struct rf_2a4m1_dev,
						ap_grp_dtim_work);
	struct rf_2a4m1_ap_ps_group *g;

	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	g = dev->ap_grp;
	/* nothing buffered: the tick stops by itself */
	if (dev->ap_up && g && rf_2a4m1_ap_grp_pending(g)) {
		if (rf_2a4m1_ap_grp_beacon_tick(g))
			rf_2a4m1_ap_grp_drain(dev, "dtim");
		if (rf_2a4m1_ap_grp_pending(g))
			rf_2a4m1_ap_grp_arm_dtim(dev);
	}
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
}

static void rf_2a4m1_ap_ps_note_locked(struct rf_2a4m1_dev *dev, const u8 *data,
				       u16 len);

static void rf_2a4m1_ap_ps_note(struct rf_2a4m1_dev *dev, const u8 *data,
				u16 len)
{
	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	rf_2a4m1_ap_ps_note_locked(dev, data, len);
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
}

static void rf_2a4m1_ap_ps_note_locked(struct rf_2a4m1_dev *dev, const u8 *data,
				       u16 len)
{
	u16 fc;
	bool pspoll, nullf, qosnull, interesting, pm;
	u32 n_int;
	int idx;
	u8 stype;

	if (!dev->ap_up || !data)
		return;
	if (len < 16) {
		/* Too short to carry a Frame Control and three addresses: whatever it was,
		 * it cannot announce a sleep, and a run with a large `short` count is an
		 * RX-shape problem rather than a power-save one. */
		dev->ap_ps_drop_short++;
		return;
	}
	fc = (u16)(data[0] | ((u16)data[1] << 8));
	pspoll = ieee80211_is_pspoll((__force __le16)fc);
	qosnull = ieee80211_is_qos_nullfunc((__force __le16)fc);
	nullf = ieee80211_is_nullfunc((__force __le16)fc) || qosnull;
	interesting = pspoll || nullf;
	/* The two quantities the Class-A question is about, taken here and once: the
	 * PwrMgt bit as the frame carried it, and the 802.11 TYPE. Everything below
	 * consumes these rather than re-reading fc, so the histogram and the decision
	 * cannot disagree about what the same frame said. */
	pm = (fc & 0x1000) != 0;
	stype = (u8)((fc >> 2) & 3);
	/* The TA of a PS-Poll and the SA of every data/null frame both sit at offset
	 * 10, so one lookup covers them; a frame from a station this AP has never
	 * heard of is not this AP's power-save business. */
	idx = rf_2a4m1_ap_find(dev, data + 10);
	if (!interesting && idx < 0) {
		/* Not ours by address. Counted, and counted TWICE if it carried PwrMgt=1:
		 * a boot with pm1_nostation > 0 heard the announcement and had no station to
		 * hand it to, which indicts this AP's station table rather than the peer. */
		dev->ap_ps_drop_nostation++;
		if (pm)
			dev->ap_ps_drop_pm1_nostation++;
		return;
	}
	dev->ap_ps_rx++;
	if (fc & 0x1000)
		dev->ap_ps_pm++;
	if (pspoll)
		dev->ap_ps_pspoll++;
	if (nullf)
		dev->ap_ps_null++;
	if (idx >= 0) {
		/* Through the getter, not the slot. Reading the slot directly is what made
		 * doze learning depend on luck: the ring was created on the first hold, and a
		 * hold needs the ring. A station whose first PwrMgt=1 frame is a QoS Null —
		 * which is every WMM client's, because a dozing QoS station wakes with Nulls
		 * and never sends a PS-Poll — created nothing, was never believed to be
		 * dozing, and was transmitted at blind. Measured on the second boot of the
		 * TIM-delivery build: doze=0 queued=0 with pm=62 frames carrying PwrMgt set,
		 * where the first boot had happened to see a data frame with the bit set and
		 * ran doze=44 queued=25. The behaviour was a coin toss on frame order. */
		struct rf_2a4m1_ap_ps_sta *ps = rf_2a4m1_ap_ps_get(dev, idx);
		bool was_doze = false;

		/* A reply from OUR station is the only ARP receive that answers the question
		 * being asked (did the board's request get an answer), so it is counted here,
		 * for an attributed station, and outside the ring's existence: a station whose
		 * queue could not be allocated still answers ARP. */
		rf_2a4m1_ap_arp_note_rx(dev, data, len);

		if (ps) {
			/* The histogram, taken before anything can consume the frame. The
			 * pair (pm1_rx, doze_set) is the §11.2.3 claim in two numbers, and the
			 * type split says WHICH frame carried the bit — a WMM client announces
			 * with a QoS Null, so qnull=0 beside data>0 means no announcement was
			 * ever heard, which is a different fact from hearing one and ignoring
			 * it. A PS-Poll is excluded: it is a control frame whose AID field is
			 * not a PwrMgt bit, and it has its own counter. */
			if (!pspoll) {
				if (nullf)
					rf_2a4m1_ap_ps_note_rx_null(ps, qosnull, pm);
				else if (stype == 2)
					rf_2a4m1_ap_ps_note_rx_data(ps, pm);
				else if (stype == 0)
					rf_2a4m1_ap_ps_note_rx_mgmt(ps, pm);
				else
					rf_2a4m1_ap_ps_note_rx_other(ps, pm);
			}
			was_doze = ps->doze;
		}

		if (pspoll) {
			uint16_t paid = 0;

			if (ps)
				ps->n_pspoll++;
			/* Read the AID the poll carries with the SAME decoder the station
			 * side builds it with (qos_ps.c), so a disagreement is a fact about
			 * our AID bookkeeping rather than about the peer: a poll for an AID
			 * we never handed out means the TIM bit we set is not the bit this
			 * station was told to poll for. */
			if (rf_2a4m1_pspoll_parse(data, len, &paid, NULL, NULL) && ps &&
			    paid != dev->ap_sta_aid[idx] &&
			    (ps->n_pspoll <= 4 || (ps->n_pspoll % 64) == 0))
				dev_warn(dev->dev,
					 "ap ps: pspoll aid=%u != assigned %u (wcid=%u, poll %u)\n",
					 paid, dev->ap_sta_aid[idx],
					 RF_2A4M1_AP_WCID_BASE + idx, ps->n_pspoll);
			rf_2a4m1_ap_ps_drain(dev, idx, false, RF_2A4M1_AP_REL_PSPOLL);
		} else if (ps) {
			/* PwrMgt clear means the station is up and transmitting: whatever
			 * we were holding can go now. Set before the release so the queue
			 * cannot refill behind a frame already on its way. */
			rf_2a4m1_ap_ps_set_doze(ps, pm);
			/* The first 10 doze transitions per station, on the record with the
			 * clock beside them. "We never saw PwrMgt=1" is worthless without a
			 * timestamp: this says whether the announcement came 40 ms after the
			 * association (before the first ping, so the ring was empty and awake
			 * by design) or never came at all. */
			if (was_doze != ps->doze &&
			    dev->ap_sta_pm_logged[idx] < 10) {
				dev->ap_sta_pm_logged[idx]++;
				dev_info(dev->dev,
					 "ap ps: pm t=%ums wcid=%u %s pm1_rx=%u pm0_rx=%u null=%u qnull=%u data=%u mgmt=%u other=%u set=%u clear=%u\n",
					 jiffies_to_msecs(jiffies -
							  dev->ap_sta_assoc_jif[idx]),
					 RF_2A4M1_AP_WCID_BASE + idx,
					 ps->doze ? "->doze" : "->awake",
					 ps->n_pm1_rx, ps->n_pm0_rx,
					 ps->n_rx_null, ps->n_rx_qnull, ps->n_rx_data,
					 ps->n_rx_mgmt, ps->n_rx_other,
					 ps->n_doze_on, ps->n_doze_off);
			}
			if (!pm) {
				/* The station is transmitting with PwrMgt clear: by §11.2.3.1
				 * that is the wake event, and the ONLY one the unicast ring may
				 * answer to (besides a PS-Poll). A beacon is not. */
				rf_2a4m1_ap_ps_drain(dev, idx, true, RF_2A4M1_AP_REL_PM0);
				/* A station that is up and transmitting is, for this moment,
				 * a proven listener, so whatever the group queue holds goes too.
				 * This is a SECOND trigger and not a replacement for the DTIM
				 * tick: the other dozing stations were promised the next DTIM and
				 * the AID-0 bit stays up until the queue is empty. It is taken
				 * because our tick is not TBTT-locked, and a window the driver
				 * can SEE is worth using when it appears. */
				rf_2a4m1_ap_grp_drain(dev, "wake");
			}
		}
	}
	n_int = dev->ap_ps_pspoll + dev->ap_ps_null;
	if (dev->ap_ps_rx <= 32 || (dev->ap_ps_rx % 64) == 0 ||
	    (interesting && n_int <= 16))
		dev_info(dev->dev, "ap ps rx=%u pm=%u pspoll=%u null=%u\n",
			 dev->ap_ps_rx, dev->ap_ps_pm, dev->ap_ps_pspoll,
			 dev->ap_ps_null);
}

void rf_2a4m1_ap_note_rx(struct rf_2a4m1_dev *dev, const u8 *sa)
{
	int i;

	if (!dev || !sa)
		return;
	i = rf_2a4m1_ap_find(dev, sa);
	if (i >= 0)
		WRITE_ONCE(dev->ap_sta_last_rx[i], jiffies);
}

bool rf_2a4m1_ap_sta_known(struct rf_2a4m1_dev *dev, const u8 *sa)
{
	return dev && sa && rf_2a4m1_ap_find(dev, sa) >= 0;
}

static void rf_2a4m1_ap_write_addr(struct rf_2a4m1_dev *dev, u8 wcid,
				   const u8 *mac)
{
	u8 zero[RF_2A4M1_ETH_ALEN] = {};

	if (!mac)
		mac = zero;
	rf_2a4m1_reg_write(dev, MT_WCID_ADDR(wcid), get_unaligned_le32(mac));
	rf_2a4m1_reg_write(dev, MT_WCID_ADDR(wcid) + 4,
			   (u32)mac[4] | ((u32)mac[5] << 8));
}

static int rf_2a4m1_ap_slot(struct rf_2a4m1_dev *dev, const u8 *mac, bool create)
{
	int i, free_i = -1;

	i = rf_2a4m1_ap_find(dev, mac);
	if (i >= 0 || !create)
		return i;
	for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++) {
		if (!dev->ap_sta_used[i]) {
			free_i = i;
			break;
		}
	}
	if (free_i < 0)
		return -ENOSPC;
	ether_addr_copy(dev->ap_sta_addr[free_i], mac);
	dev->ap_sta_used[free_i] = true;
	dev->ap_sta_mfp[free_i] = false;
	dev->ap_sta_auth[free_i] = false;
	dev->ap_sta_wme[free_i] = false;
	dev->ap_sta_ht[free_i] = false;
	dev->ap_sta_ht_mcs[free_i] = 0;
	dev->ap_sta_ht40[free_i] = false;
	dev->ap_sta_sgi[free_i] = false;
	dev->ap_sta_rssi[free_i] = 0;
	dev->ap_sta_rssi_valid[free_i] = false;
	dev->ap_sta_rx_packets[free_i] = 0;
	dev->ap_sta_rx_bytes[free_i] = 0;
	dev->ap_sta_tx_packets[free_i] = 0;
	dev->ap_sta_tx_bytes[free_i] = 0;
	dev->ap_sta_rxrate_valid[free_i] = false;
	dev->ap_sta_txrate_valid[free_i] = false;
	dev->ap_sta_assoc_jif[free_i] = jiffies;
	dev->ap_sta_last_rx[free_i] = jiffies;
	rf_2a4m1_ap_write_addr(dev, RF_2A4M1_AP_WCID_BASE + free_i, mac);
	rf_2a4m1_reg_write(dev, MT_WCID_ATTR(RF_2A4M1_AP_WCID_BASE + free_i), 0);
	rf_2a4m1_reg_rmw(dev, MT_WCID_DROP(RF_2A4M1_AP_WCID_BASE + free_i),
			 MT_WCID_DROP_MASK(RF_2A4M1_AP_WCID_BASE + free_i), 0);
	spin_lock_bh(&dev->ap_airtime_lock);
	rf_2a4m1_airtime_sta_add(&dev->ap_airtime, (u8)free_i,
				 RF_2A4M1_AIRTIME_DEFAULT_WEIGHT);
	spin_unlock_bh(&dev->ap_airtime_lock);
	return free_i;
}

void rf_2a4m1_usb_apply_rts_threshold(struct rf_2a4m1_dev *dev, u32 rts)
{
	u32 val;

	if (!dev || !dev->hw_inited)
		return;
	val = (rts > 0xffffu) ? 0xffffu : rts;
	rf_2a4m1_reg_rmw(dev, MT_TX_RTS_CFG, MT_TX_RTS_CFG_THRESH_MASK,
			 val << MT_TX_RTS_CFG_THRESH_SHIFT);
}

void rf_2a4m1_ap_sta_airtime_weight(struct rf_2a4m1_dev *dev, const u8 *mac,
				    u16 weight)
{
	int idx;

	if (!dev || !mac || !weight)
		return;
	idx = rf_2a4m1_ap_find(dev, mac);
	if (idx < 0)
		return;
	spin_lock_bh(&dev->ap_airtime_lock);
	rf_2a4m1_airtime_sta_set_weight(&dev->ap_airtime, (u8)idx, weight);
	spin_unlock_bh(&dev->ap_airtime_lock);
}

void rf_2a4m1_ap_sta_caps(struct rf_2a4m1_dev *dev, const u8 *mac,
			  bool set_wme, bool wme,
			  const struct ieee80211_ht_cap *ht_capa)
{
	int idx;

	if (!dev || !mac)
		return;
	idx = rf_2a4m1_ap_find(dev, mac);
	if (idx < 0)
		return;
	if (set_wme)
		dev->ap_sta_wme[idx] = wme;
	if (ht_capa) {
		u8 mask = ht_capa->mcs.rx_mask[0];
		int m;

		for (m = 7; m >= 0; m--) {
			if (mask & (1u << m)) {
				u16 ci = le16_to_cpu(ht_capa->cap_info);

				dev->ap_sta_ht[idx] = true;
				dev->ap_sta_ht_mcs[idx] = (u8)m;
				dev->ap_sta_ht40[idx] =
					!!(ci & IEEE80211_HT_CAP_SUP_WIDTH_20_40);
				dev->ap_sta_sgi[idx] =
					!!(ci & (IEEE80211_HT_CAP_SGI_20 |
						 IEEE80211_HT_CAP_SGI_40));
				spin_lock_bh(&dev->ap_airtime_lock);
				rf_2a4m1_ht_rc_init(&dev->ap_sta_rc[idx], (u8)m);
				spin_unlock_bh(&dev->ap_airtime_lock);
				break;
			}
		}
	}
}

int rf_2a4m1_ap_add_sta(struct rf_2a4m1_dev *dev, const u8 *mac)
{
	int idx;

	if (!dev->hw_inited || !mac)
		return -EINVAL;
	idx = rf_2a4m1_ap_slot(dev, mac, true);
	if (idx < 0)
		return idx;
	dev_info(dev->dev, "ap sta add wcid=%u\n",
		 RF_2A4M1_AP_WCID_BASE + idx);
	return 0;
}

void rf_2a4m1_ap_sta_mfp(struct rf_2a4m1_dev *dev, const u8 *mac, bool mfp)
{
	int idx = rf_2a4m1_ap_find(dev, mac);

	if (idx >= 0)
		dev->ap_sta_mfp[idx] = mfp;
}

void rf_2a4m1_ap_sta_auth(struct rf_2a4m1_dev *dev, const u8 *mac, bool authorized)
{
	int idx = rf_2a4m1_ap_find(dev, mac);

	if (idx >= 0)
		dev->ap_sta_auth[idx] = authorized;
}

/* The next packet number of a GCMP key. Its nonce is only the sender and this number, so data
 * and management frames, which are sent from different contexts, must not draw the same one. */
static DEFINE_SPINLOCK(rf_2a4m1_ap_pn_lock);

static u64 rf_2a4m1_ap_next_pn(u64 *pn)
{
	unsigned long flags;
	u64 n;

	spin_lock_irqsave(&rf_2a4m1_ap_pn_lock, flags);
	n = ++*pn;
	spin_unlock_irqrestore(&rf_2a4m1_ap_pn_lock, flags);
	return n;
}

static void rf_2a4m1_ap_clear_sta_pmf(struct rf_2a4m1_dev *dev, int idx)
{
	dev->ap_sta_key[idx] = false;
	dev->ap_ptk_cipher[idx] = 0;
	dev->ap_ptk_id[idx] = 0;
	dev->ap_ptk_tx_pn[idx] = 0;
	dev->ap_ptk_rx_pn[idx] = 0;
	dev->ap_ptk_data_tx_pn[idx] = 0;
	rf_2a4m1_ap_rx_new_key(dev, idx);
	memzero_explicit(dev->ap_ptk[idx], sizeof(dev->ap_ptk[idx]));
}

static void rf_2a4m1_ap_clear_pmf(struct rf_2a4m1_dev *dev)
{
	int i;

	for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++)
		rf_2a4m1_ap_clear_sta_pmf(dev, i);
	dev->ap_igtk_valid[0] = false;
	dev->ap_igtk_valid[1] = false;
	dev->ap_igtk_cipher[0] = 0;
	dev->ap_igtk_cipher[1] = 0;
	dev->ap_igtk_tx = 0;
	dev->ap_igtk_ipn = 0;
	dev->ap_igtk_rx_ipn[0] = 0;
	dev->ap_igtk_rx_ipn[1] = 0;
	memzero_explicit(dev->ap_igtk, sizeof(dev->ap_igtk));
	dev->ap_gtk_cipher = 0;
	dev->ap_gtk_tx_pn = 0;
	memzero_explicit(dev->ap_gtk, sizeof(dev->ap_gtk));
}

/* Same exclusions as mac80211 _ieee80211_is_robust_mgmt_frame. hostapd 2.10
 * sends deauth, disassoc, and SA Query (action category 8) with the Protected
 * bit clear; NL80211_CMD_FRAME does not encrypt them. */
static bool rf_2a4m1_ap_robust_mgmt(const u8 *frm, size_t len)
{
	__le16 fc;
	u8 cat;

	if (!frm || len < 24)
		return false;
	fc = get_unaligned((const __le16 *)frm);
	if (ieee80211_is_deauth(fc) || ieee80211_is_disassoc(fc))
		return true;
	if (!ieee80211_is_action(fc) || len < 25)
		return false;
	if (ieee80211_has_protected(fc))
		return true;
	cat = frm[24];
	return cat != WLAN_CATEGORY_PUBLIC &&
	       cat != WLAN_CATEGORY_HT &&
	       cat != WLAN_CATEGORY_WNM_UNPROTECTED &&
	       cat != WLAN_CATEGORY_SELF_PROTECTED &&
	       cat != WLAN_CATEGORY_UNPROT_DMG &&
	       cat != WLAN_CATEGORY_VHT &&
	       cat != RF_2A4M1_CATEGORY_S1G &&
	       cat != WLAN_CATEGORY_VENDOR_SPECIFIC;
}

static void rf_2a4m1_ap_ipn_store(u8 ipn[6], u64 n)
{
	int i;

	for (i = 0; i < 6; i++)		/* little-endian on the air */
		ipn[i] = (u8)(n >> (8 * i));
}

int rf_2a4m1_ap_set_default_mgmt_key(struct rf_2a4m1_dev *dev, u8 key_index)
{
	if (!dev || (key_index != 4 && key_index != 5))
		return -EINVAL;
	if (!dev->ap_igtk_valid[key_index - 4])
		return -ENOKEY;
	dev->ap_igtk_tx = key_index;
	dev_info(dev->dev, "ap igtk default idx=%u\n", key_index);
	return 0;
}

int rf_2a4m1_ap_pmf_tx_prepare(struct rf_2a4m1_dev *dev, const u8 *buf,
			       size_t len, u8 **out, size_t *out_len)
{
	u8 sub;
	int idx;
	u8 *frame;
	size_t nout;
	u64 pn;

	if (out)
		*out = NULL;
	if (!dev || !buf || !out || !out_len || len < 24 || len > 2048)
		return -EINVAL;
	if ((buf[1] & 0x40) || !rf_2a4m1_ap_robust_mgmt(buf, len))
		return 0;
	sub = (buf[0] >> 4) & 0xf;
	if (is_multicast_ether_addr(buf + 4)) {
		u8 kid = dev->ap_igtk_tx;
		u8 slot;
		u8 cipher;
		u8 ipn[6];
		u64 n;
		size_t mmie_len;

		if (kid != 4 && kid != 5) {
			dev_info(dev->dev, "ap pmf tx bip skip sub=%u no-igtk\n",
				 sub);
			return 0;
		}
		slot = kid - 4;
		if (!dev->ap_igtk_valid[slot]) {
			dev_info(dev->dev, "ap pmf tx bip skip sub=%u empty\n",
				 sub);
			return 0;
		}
		cipher = dev->ap_igtk_cipher[slot];
		mmie_len = (cipher == MT_CIPHER_BIP_CMAC)
			   ? RF_2A4M1_BIP_MMIE_LEN
			   : RF_2A4M1_BIP_GMAC_MMIE_LEN;
		n = ++dev->ap_igtk_ipn;
		rf_2a4m1_ap_ipn_store(ipn, n);
		frame = kmalloc(len + mmie_len, GFP_KERNEL);
		if (!frame)
			return -ENOMEM;
		/* FC.Protected stays clear: BIP does not encrypt, and mac80211 looks for the
		 * MMIE only when the bit is clear -- set, it takes the frame for a CCMP one
		 * and drops it. */
		if (cipher == MT_CIPHER_BIP_GMAC_128)
			nout = rf_2a4m1_bip_gmac128_mmie_protect(frame, len + mmie_len,
								 buf, buf + 24, len - 24,
								 dev->ap_igtk[slot], ipn, kid);
		else if (cipher == MT_CIPHER_BIP_GMAC_256)
			nout = rf_2a4m1_bip_gmac256_mmie_protect(frame, len + mmie_len,
								 buf, buf + 24, len - 24,
								 dev->ap_igtk[slot], ipn, kid);
		else if (cipher == MT_CIPHER_BIP_CMAC_256)
			nout = rf_2a4m1_bip_cmac256_mmie_protect(frame, len + mmie_len,
								 buf, buf + 24, len - 24,
								 dev->ap_igtk[slot], ipn, kid);
		else
			nout = rf_2a4m1_bip_mmie_protect(frame, len + mmie_len,
							 buf, buf + 24, len - 24,
							 dev->ap_igtk[slot], ipn, kid);
		if (!nout) {
			kfree(frame);
			dev_info(dev->dev, "ap pmf tx bip fail sub=%u\n", sub);
			return -EINVAL;
		}
		dev_info(dev->dev,
			 "ap pmf tx bip sub=%u cipher=%u plain=%zu crypt=%zu kid=%u ipn=%llu fc=%02x%02x\n",
			 sub, cipher, len, nout, kid, n, frame[0], frame[1]);
		*out = frame;
		*out_len = nout;
		return 1;
	}
	idx = rf_2a4m1_ap_find(dev, buf + 4);
	if (idx < 0 || !dev->ap_sta_key[idx]) {
		dev_info(dev->dev, "ap pmf tx ccmp skip sub=%u no-ptk\n", sub);
		return 0;
	}
	if (!dev->ap_sta_mfp[idx])	/* without 802.11w it could not open the frame */
		return 0;
	{
		u8 pc = dev->ap_ptk_cipher[idx];
		bool is_gcmp = (pc == MT_CIPHER_GCMP || pc == MT_CIPHER_GCMP_256);
		size_t overhead = is_gcmp ? 24u : 16u;

		frame = kmalloc(len + overhead, GFP_KERNEL);
		if (!frame)
			return -ENOMEM;
		pn = rf_2a4m1_ap_next_pn(is_gcmp ? &dev->ap_ptk_data_tx_pn[idx]
						 : &dev->ap_ptk_tx_pn[idx]);
		if (pc == MT_CIPHER_GCMP_256)
			nout = rf_2a4m1_gcmp256_encrypt_mpdu(
				frame, len + overhead, buf, 24, buf + 24,
				len - 24, dev->ap_ptk[idx],
				dev->ap_ptk_id[idx] & 3,
				pn);
		else if (pc == MT_CIPHER_GCMP)
			nout = rf_2a4m1_gcmp_encrypt_mpdu(
				frame, len + overhead, buf, 24, buf + 24,
				len - 24, dev->ap_ptk[idx],
				dev->ap_ptk_id[idx] & 3,
				pn);
		else
			nout = rf_2a4m1_ccmp_encrypt(
				frame, len + overhead, buf, 24, buf + 24,
				len - 24, dev->ap_ptk[idx],
				dev->ap_ptk_id[idx] & 3,
				pn);
	}
	if (!nout) {
		kfree(frame);
		dev_info(dev->dev, "ap pmf tx ccmp fail sub=%u\n", sub);
		return -EINVAL;
	}
	dev_info(dev->dev,
		 "ap pmf tx ccmp sub=%u plain=%zu crypt=%zu pn=%llu fc=%02x%02x ccmp0=%02x\n",
		 sub, len, nout, pn, frame[0], frame[1],
		 frame[24]);
	/* Arm the TX-status correlation for THIS frame: a unicast robust action
	 * is the one AP mgmt class that both waits for an ACK (pktid
	 * PID_APMGMT) and is encrypted here rather than by the cipher engine.
	 * Cleared by rf_2a4m1_drain_tx_status() when the report pops. */
	dev->ap_pmf_pending = true;
	dev->ap_pmf_sub = sub;
	dev->ap_pmf_pn = pn;
	dev->ap_pmf_wcid = 0xff;
	dev->ap_pmf_reports = 0;
	*out = frame;
	*out_len = nout;
	return 1;
}

/*
 * Open a received robust management frame.
 *
 * The copy handed back to cfg80211_rx_mgmt() is the PLAINTEXT with the CCMP
 * header and MIC (or the BIP MMIE) removed, but FC.Protected LEFT SET -- that
 * is what a cfg80211 mgmt consumer expects from a decrypted frame, and what
 * hostapd/wpa_supplicant use to tell an authenticated robust Action frame from
 * a cleartext one. Clearing the bit here made hostapd answer a genuine,
 * MIC-verified SA Query Response with "Dropped unprotected Robust Action frame
 * from an MFP STA". Only reached for a frame that arrived Protected (the
 * early return below), so re-asserting the bit is not inventing it.
 */
int rf_2a4m1_ap_pmf_rx_open(struct rf_2a4m1_dev *dev, const u8 *frame, u16 len,
			    u8 **out, u16 *out_len)
{
	u8 sub;
	bool mcast;

	if (out)
		*out = NULL;
	if (!dev || !frame || !out || !out_len || len < 24)
		return -EINVAL;
	sub = (frame[0] >> 4) & 0xf;
	if (!(frame[1] & 0x40)) {
		int idx = rf_2a4m1_ap_find(dev, frame + 10);

		/* Anybody can send a Deauth in our station's name. hostapd leaves it to the
		 * driver to refuse one that should have been protected. */
		if (idx >= 0 && dev->ap_sta_mfp[idx] && dev->ap_sta_key[idx] &&
		    rf_2a4m1_ap_robust_mgmt(frame, len)) {
			dev_info_ratelimited(dev->dev, "ap pmf rx drop sub=%u unprotected\n",
					     sub);
			return -1;
		}
		return 0;
	}
	mcast = is_multicast_ether_addr(frame + 4);
	if (!mcast) {
		int idx = rf_2a4m1_ap_find(dev, frame + 10);
		u8 *body, *plain;
		int blen;
		u64 pn = 0;

		u8 pc;
		size_t min_len;

		if (idx < 0 || !dev->ap_sta_key[idx]) {
			dev_info(dev->dev, "ap pmf rx ccmp drop sub=%u nokey\n",
				 sub);
			return -1;
		}
		pc = dev->ap_ptk_cipher[idx];
		min_len = (pc == MT_CIPHER_GCMP || pc == MT_CIPHER_GCMP_256)
			  ? 24u + 24u : 24u + 16u;
		if (len < min_len) {
			dev_info(dev->dev, "ap pmf rx ccmp drop sub=%u short\n",
				 sub);
			return -1;
		}
		body = kmalloc(len, GFP_KERNEL);
		if (!body)
			return -ENOMEM;
		if (pc == MT_CIPHER_GCMP_256)
			blen = rf_2a4m1_gcmp256_decrypt_rx(
				frame, len, 24, dev->ap_ptk[idx],
				body, len, &pn, NULL);
		else if (pc == MT_CIPHER_GCMP)
			blen = rf_2a4m1_gcmp_decrypt_rx(
				frame, len, 24, dev->ap_ptk[idx],
				body, len, &pn, NULL);
		else
			blen = rf_2a4m1_ccmp_decrypt(frame, len, 24,
						     dev->ap_ptk[idx],
						     body, len, &pn);
		if (blen < 0) {
			kfree(body);
			dev_info(dev->dev, "ap pmf rx ccmp reject sub=%u\n", sub);
			return -1;
		}
		if (pn == 0 || pn <= dev->ap_ptk_rx_pn[idx]) {
			kfree(body);
			dev_info(dev->dev,
				 "ap pmf rx ccmp replay sub=%u pn=%llu\n",
				 sub, pn);
			return -1;
		}
		plain = kmalloc(24 + blen, GFP_KERNEL);
		if (!plain) {
			kfree(body);
			return -ENOMEM;
		}
		memcpy(plain, frame, 24);
		plain[1] |= 0x40;		/* Protected stays set: see above */
		memcpy(plain + 24, body, blen);
		kfree(body);
		dev->ap_ptk_rx_pn[idx] = pn;
		dev_info(dev->dev,
			 "ap pmf rx ccmp sub=%u plain=%d pn=%llu\n",
			 sub, blen, pn);
		*out = plain;
		*out_len = (u16)(24 + blen);
		return 1;
	}
	{
		size_t mmie_len = 0;
		u16 kid;
		u8 slot, cipher;
		u64 ctr;
		u8 *plain;
		int r;
		u16 body;

		if (len >= 24 + RF_2A4M1_BIP_GMAC_MMIE_LEN &&
		    frame[len - RF_2A4M1_BIP_GMAC_MMIE_LEN] == RF_2A4M1_BIP_MMIE_EID &&
		    frame[len - RF_2A4M1_BIP_GMAC_MMIE_LEN + 1] == RF_2A4M1_BIP_GMAC_MMIE_BODY) {
			mmie_len = RF_2A4M1_BIP_GMAC_MMIE_LEN;
		} else if (len >= 24 + RF_2A4M1_BIP_MMIE_LEN &&
			   frame[len - RF_2A4M1_BIP_MMIE_LEN] == RF_2A4M1_BIP_MMIE_EID &&
			   frame[len - RF_2A4M1_BIP_MMIE_LEN + 1] == RF_2A4M1_BIP_MMIE_BODY) {
			mmie_len = RF_2A4M1_BIP_MMIE_LEN;
		} else {
			dev_info(dev->dev, "ap pmf rx bip drop sub=%u no-mmie\n", sub);
			return -1;
		}

		kid = get_unaligned_le16(frame + len - mmie_len + 2);
		if (kid != 4 && kid != 5) {
			dev_info(dev->dev, "ap pmf rx bip drop sub=%u kid=%u\n",
				 sub, kid);
			return -1;
		}
		slot = kid - 4;
		if (!dev->ap_igtk_valid[slot]) {
			dev_info(dev->dev, "ap pmf rx bip drop sub=%u empty\n",
				 sub);
			return -1;
		}
		cipher = dev->ap_igtk_cipher[slot];
		if ((cipher == MT_CIPHER_BIP_CMAC && mmie_len != RF_2A4M1_BIP_MMIE_LEN) ||
		    (cipher != MT_CIPHER_BIP_CMAC && mmie_len != RF_2A4M1_BIP_GMAC_MMIE_LEN)) {
			dev_info(dev->dev, "ap pmf rx bip drop sub=%u cipher=%u mmie=%zu\n",
				 sub, cipher, mmie_len);
			return -1;
		}
		ctr = dev->ap_igtk_rx_ipn[slot];
		if (cipher == MT_CIPHER_BIP_GMAC_128)
			r = rf_2a4m1_bip_gmac128_mmie_verify(frame, len,
							     dev->ap_igtk[slot],
							     &ctr, NULL);
		else if (cipher == MT_CIPHER_BIP_GMAC_256)
			r = rf_2a4m1_bip_gmac256_mmie_verify(frame, len,
							     dev->ap_igtk[slot],
							     &ctr, NULL);
		else if (cipher == MT_CIPHER_BIP_CMAC_256)
			r = rf_2a4m1_bip_cmac256_mmie_verify(frame, len,
							     dev->ap_igtk[slot],
							     &ctr, NULL);
		else
			r = rf_2a4m1_bip_mmie_verify(frame, len,
						     dev->ap_igtk[slot],
						     &ctr, NULL);
		if (r != RF_2A4M1_BIP_OK) {
			dev_info(dev->dev, "ap pmf rx bip reject sub=%u rc=%d\n",
				 sub, r);
			return -1;
		}
		dev->ap_igtk_rx_ipn[slot] = ctr;
		body = (u16)(len - mmie_len);
		plain = kmemdup(frame, body, GFP_KERNEL);
		if (!plain)
			return -ENOMEM;
		plain[1] |= 0x40;		/* Protected stays set: see above */
		dev_info(dev->dev, "ap pmf rx bip sub=%u cipher=%u plain=%u kid=%u\n",
			 sub, cipher, body, kid);
		*out = plain;
		*out_len = body;
		return 1;
	}
}

int rf_2a4m1_ap_del_sta(struct rf_2a4m1_dev *dev, const u8 *mac)
{
	int i, first, last;

	if (!dev->hw_inited)
		return -EINVAL;
	if (mac) {
		first = rf_2a4m1_ap_find(dev, mac);
		if (first < 0)
			return 0;
		last = first;
	} else {
		first = 0;
		last = RF_2A4M1_AP_STA_MAX - 1;
	}
	for (i = first; i <= last; i++) {
		u8 wcid = RF_2A4M1_AP_WCID_BASE + i;

		if (!dev->ap_sta_used[i])
			continue;
		rf_2a4m1_reg_rmw(dev, MT_WCID_DROP(wcid), MT_WCID_DROP_MASK(wcid),
				 MT_WCID_DROP_MASK(wcid));
		rf_2a4m1_ap_write_addr(dev, wcid, NULL);
		rf_2a4m1_reg_write(dev, MT_WCID_ATTR(wcid), 0);
		spin_lock_bh(&rf_2a4m1_ap_ps_lock);
		dev->ap_sta_used[i] = false;
		dev->ap_sta_wme[i] = false;
		dev->ap_sta_ht[i] = false;
		dev->ap_sta_ht_mcs[i] = 0;
		dev->ap_sta_ht40[i] = false;
		dev->ap_sta_sgi[i] = false;
		dev->ap_sta_rssi_valid[i] = false;
		dev->ap_sta_rx_packets[i] = 0;
		dev->ap_sta_rx_bytes[i] = 0;
		dev->ap_sta_tx_packets[i] = 0;
		dev->ap_sta_tx_bytes[i] = 0;
		dev->ap_sta_rxrate_valid[i] = false;
		dev->ap_sta_txrate_valid[i] = false;
		dev->ap_sta_last_rx[i] = 0;
		dev->ap_sta_aid[i] = 0;
		dev->ap_sta_aid_warned[i] = false;
		/* The station is gone: whatever was held for it is undeliverable, and
		 * the queue itself goes with it — a stale queue on a reused slot would
		 * hand the next association the previous client's ARP replies. */
		kfree(dev->ap_sta_ps[i]);
		dev->ap_sta_ps[i] = NULL;
		eth_zero_addr(dev->ap_sta_addr[i]);
		rf_2a4m1_ap_clear_sta_pmf(dev, i);
		spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
		spin_lock_bh(&dev->ap_airtime_lock);
		rf_2a4m1_airtime_sta_del(&dev->ap_airtime, (u8)i);
		spin_unlock_bh(&dev->ap_airtime_lock);
	}
	/* Nobody left to deliver to: the group queue goes with the last station, and the
	 * rewrite below takes AID-0 down with it. The core's counters survive — a flush is
	 * not a delivery — and leaving the queue up would advertise broadcast to a BSS with
	 * no listeners in it. */
	{
		bool any = false;

		spin_lock_bh(&rf_2a4m1_ap_ps_lock);
		for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++)
			if (dev->ap_sta_used[i])
				any = true;
		if (!any)
			rf_2a4m1_ap_grp_flush(dev->ap_grp);
		spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	}
	rf_2a4m1_ap_beacon_tim_update(dev);
	return 0;
}

int rf_2a4m1_ap_mgmt_submit(struct rf_2a4m1_dev *dev, const u8 *buf,
			    size_t len, bool no_ack)
{
	struct rf_2a4m1_tx_params tp;
	struct rf_2a4m1_mpdu m;
	int idx, ret;

	if (!dev || !dev->hw_inited || !buf || len < 24 || len > 2048)
		return -EINVAL;
	memset(&tp, 0, sizeof(tp));
	tp.wcid = 0xff;
	idx = rf_2a4m1_ap_find(dev, buf + 4);
	if (idx >= 0)
		tp.wcid = RF_2A4M1_AP_WCID_BASE + idx;
	tp.ac = 1;
	tp.tid = 0xff;
	tp.gen = RF_2A4M1_HAL_GEN_LEGACY;
	tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
	tp.bw_mhz = 20;
	tp.n_ss = 1;
	tp.key_slot = 0xff;
	tp.hw_seqno = true;
	tp.no_ack = no_ack;
	/*
	 * A frame we encrypted in software must not ride a WCID that carries a
	 * key. The MAC looks its TX cipher up BY WCID, and once the 4-way ran,
	 * MT_WCID_ATTR(2+idx) reads CCMP|pairwise with the TK in MT_WCID_KEY()
	 * (rf_2a4m1_ap_write_wcid_key(), from .set_key) -- so a Protected frame
	 * offered on that slot reaches the cipher engine a second time after our
	 * own CCMP header + MIC are already in the MPDU. The in-tree reference
	 * moves exactly this frame off the key slot:
	 *   if (!info->control.hw_key && wcid && wcid->hw_key_idx != 0xff &&
	 *       ieee80211_has_protected(hdr->frame_control))
	 *           wcid = NULL;
	 *   txwi->wcid = wcid ? wcid->idx : 0xff;
	 * (mt76x02_mac_write_txwi(),
	 * drivers/net/wireless/mediatek/mt76/mt76x02_mac.c). Same rule here: a
	 * keyless WCID. DMA WIV=1 (key_slot==0xff, op_tx) already tells the chip
	 * the IV is ours; the keyless slot is what keeps the engine out of the
	 * frame. A frame we did NOT protect keeps its station WCID.
	 */
	if ((buf[1] & 0x40) && tp.wcid != 0xff) {
		if (dev->ap_pmf_pending)
			dev_info(dev->dev,
				 "ap pmf tx wcid %u -> 0xff keyless (sw-ccmp: no second encrypt)\n",
				 tp.wcid);
		tp.wcid = 0xff;
	} else if (dev->ap_pmf_pending && !(buf[1] & 0x40)) {
		/* An unprotected mgmt frame went out while a report was still
		 * expected; that report belongs to the earlier frame. */
		dev->ap_pmf_pending = false;
	}
	/* pktid 0 is rewritten by op_tx. Unicast waits on pid 5. A no-ACK
	 * frame is completed in mgmt_tx and must not consume that slot. */
	tp.pktid = no_ack ? RF_2A4M1_PID_INJECT : RF_2A4M1_PID_APMGMT;
	m.data = (u8 *)buf;
	m.len = (u16)len;
	m.cap = (u16)len;
	if (dev->ap_pmf_pending)
		dev->ap_pmf_wcid = tp.wcid;
	atomic_inc(&rf_2a4m1_txdesc_ap_depth);
	ret = rf_2a4m1_op_tx(&dev->hal, &m, &tp);
	atomic_dec(&rf_2a4m1_txdesc_ap_depth);
	return ret;
}

int rf_2a4m1_ap_qos_null_tx(struct rf_2a4m1_dev *dev, const u8 *peer)
{
	struct rf_2a4m1_tx_params tp;
	struct rf_2a4m1_mpdu m;
	u8 frame[26];
	u16 sc;
	int idx, ret;

	if (!dev || !dev->hw_inited || !dev->ap_up || !peer)
		return -EINVAL;
	memset(frame, 0, sizeof(frame));
	frame[0] = 0xc8;			/* QoS null (data, subtype 12) */
	frame[1] = 0x02;			/* FromDS */
	ether_addr_copy(frame + 4, peer);
	ether_addr_copy(frame + 10, dev->macaddr.a);
	ether_addr_copy(frame + 16, dev->macaddr.a);
	sc = (u16)(dev->data_seq++ << 4);
	put_unaligned_le16(sc, frame + 22);

	memset(&tp, 0, sizeof(tp));
	tp.wcid = 0xff;
	idx = rf_2a4m1_ap_find(dev, peer);
	if (idx >= 0)
		tp.wcid = RF_2A4M1_AP_WCID_BASE + idx;
	tp.ac = 1;
	tp.tid = 0;
	tp.gen = RF_2A4M1_HAL_GEN_LEGACY;
	tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
	tp.bw_mhz = 20;
	tp.n_ss = 1;
	tp.key_slot = 0xff;
	tp.hw_seqno = true;
	tp.no_ack = false;
	tp.pktid = RF_2A4M1_PID_PROBE;
	m.data = frame;
	m.len = sizeof(frame);
	m.cap = sizeof(frame);
	ret = rf_2a4m1_op_tx(&dev->hal, &m, &tp);
	dev_info(dev->dev, "ap probe qos-null da=%pM wcid=%u rc=%d\n",
		 peer, tp.wcid, ret);
	return ret;
}

/* One frame out: assemble the 802.11 header + LLC/SNAP around the Ethernet payload and
 * hand it to the HAL. `more` is the More Data bit — the AP sets it when it is STILL
 * holding frames for this station behind this one, which is what tells a power-saving
 * station to stay awake and poll again rather than go back to sleep (§11.2.3.1). The
 * release path calls this directly; nothing else should. */
static int rf_2a4m1_ap_data_tx_send(struct rf_2a4m1_dev *dev, const u8 *eth,
				     unsigned int eth_len, u8 status_pktid,
				     bool more,
				     const struct rf_2a4m1_ap_ps_txinfo *txi)
{
	struct rf_2a4m1_mpdu m;
	struct rf_2a4m1_tx_params tp;
	const u8 *da, *sa, *payload;
	unsigned int plen, o, hdrlen;
	u16 ethertype, sc, seq11;
	u8 up;
	u8 *frame;
	bool eapol, mcast, protect = false, use_qos;
	int idx = -1, ret;
	static atomic_t ap_tx_n = ATOMIC_INIT(0);

	if (!dev || !dev->hw_inited || !dev->ap_up)
		return -ENODEV;
	if (!eth || eth_len < ETH_HLEN)
		return -EINVAL;
	plen = eth_len - ETH_HLEN;
	da = eth;
	sa = eth + ETH_ALEN;
	ethertype = ((u16)eth[12] << 8) | eth[13];
	payload = eth + ETH_HLEN;
	eapol = ethertype == ETH_P_PAE;
	mcast = is_multicast_ether_addr(da);
	up = rf_2a4m1_eth_to_up(dev, eth, eth_len);

	memset(&tp, 0, sizeof(tp));
	tp.wcid = 0xff;
	tp.key_slot = 0xff;
	tp.ac = rf_2a4m1_qos_up_to_ac(up);
	tp.gen = RF_2A4M1_HAL_GEN_LEGACY;
	tp.phy_mode = RF_2A4M1_HAL_PHY_OFDM;
	tp.bw_mhz = 20;
	tp.n_ss = 1;
	tp.no_ack = mcast;
	if (status_pktid)
		tp.pktid = status_pktid;
	if (!mcast) {
		idx = rf_2a4m1_ap_find(dev, da);
		if (idx >= 0)
			tp.wcid = RF_2A4M1_AP_WCID_BASE + idx;
		if (!eapol && idx >= 0 && dev->ap_sta_key[idx]) {
			u8 pc = dev->ap_ptk_cipher[idx];

			if (pc != MT_CIPHER_GCMP && pc != MT_CIPHER_GCMP_256)
				tp.key_slot = tp.wcid;
			protect = true;
		}
		if (!eapol && idx >= 0 && dev->ap_sta_ht[idx] && dev->tx_mcs_mask) {
			u8 top = dev->ap_sta_ht_mcs[idx];
			int m;

			if (rf_2a4m1_tx_rate_adapt) {
				u8 rc_mcs = READ_ONCE(dev->ap_sta_rc[idx].cur_mcs);

				if (rc_mcs < top)
					top = rc_mcs;
			}
			for (m = top; m >= 0; m--) {
				if (dev->tx_mcs_mask & (1u << m)) {
					tp.gen = RF_2A4M1_HAL_GEN_HT;
					tp.phy_mode = RF_2A4M1_HAL_PHY_HT;
					tp.mcs = (u8)m;
					tp.bw_mhz = (dev->cur_bw == 40 &&
						     dev->ap_sta_ht40[idx]) ? 40 : 20;
					tp.short_gi = dev->ap_sta_sgi[idx];
					break;
				}
			}
			if (tp.phy_mode != RF_2A4M1_HAL_PHY_HT) {
				for (m = top + 1; m <= dev->ap_sta_ht_mcs[idx]; m++) {
					if (dev->tx_mcs_mask & (1u << m)) {
						tp.gen = RF_2A4M1_HAL_GEN_HT;
						tp.phy_mode = RF_2A4M1_HAL_PHY_HT;
						tp.mcs = (u8)m;
						tp.bw_mhz = (dev->cur_bw == 40 &&
							     dev->ap_sta_ht40[idx]) ? 40 : 20;
						tp.short_gi = dev->ap_sta_sgi[idx];
						break;
					}
				}
			}
		}
	} else if (!eapol && dev->ap_gtk_valid) {
		tp.wcid = RF_2A4M1_AP_GROUP_WCID;
		if (dev->ap_gtk_cipher != MT_CIPHER_GCMP &&
		    dev->ap_gtk_cipher != MT_CIPHER_GCMP_256)
			tp.key_slot = RF_2A4M1_AP_GROUP_WCID;
		protect = true;
	}
	/* No key yet (the 4-way is still running) or no such station: on a protected BSS the
	 * frame is dropped, never sent in the clear. */
	if (dev->ap_protected && !eapol && !protect)
		return -ENOKEY;

	use_qos = (!mcast && !eapol && idx >= 0 && dev->ap_sta_wme[idx]);
	hdrlen = use_qos ? 26u : 24u;
	if (hdrlen + 8 + plen + MT7601U_TXWI_SIZE + 8 > RF_2A4M1_TX_BUF_SZ)
		return -EMSGSIZE;

	frame = kmalloc(hdrlen + 8 + plen, GFP_ATOMIC);
	if (!frame)
		return -ENOMEM;
	frame[0] = use_qos ? 0x88 : 0x08;
	frame[1] = 0x02;
	if (protect)
		frame[1] |= 0x40;
	if (more)
		frame[1] |= 0x20;	/* FC.More Data: still holding frames for this STA */
	frame[2] = 0;
	frame[3] = 0;
	ether_addr_copy(frame + 4, da);
	ether_addr_copy(frame + 10, dev->macaddr.a);
	ether_addr_copy(frame + 16, sa);
	/* A frame coming back out of the PS ring keeps the Sequence Control it already
	 * went out under (§9.3.1.2 — a retransmitted MSDU carries the same seq, or the
	 * peer sees a new frame and accepts a duplicate); anything new takes the next one.
	 * RF_2A4M1_AP_SEQ_NONE is the allocate-a-new sentinel, and 0xffff is not an 11-bit
	 * value, so it cannot be mistaken for a real sequence number. */
	seq11 = (txi && txi->seq11 != RF_2A4M1_AP_SEQ_NONE) ?
		txi->seq11 : (u16)(dev->data_seq++ & 0x7ff);
	sc = (u16)(seq11 << 4);
	put_unaligned_le16(sc, frame + 22);
	if (use_qos) {
		frame[24] = up & 7;
		frame[25] = 0;
		tp.tid = up & 7;
	}
	o = hdrlen;
	frame[o++] = 0xaa;
	frame[o++] = 0xaa;
	frame[o++] = 0x03;
	frame[o++] = 0x00;
	frame[o++] = 0x00;
	frame[o++] = 0x00;
	frame[o++] = (u8)(ethertype >> 8);
	frame[o++] = (u8)ethertype;
	if (plen)
		memcpy(frame + o, payload, plen);
	o += plen;
	/* The AP's own unicast data class gets a pktid from its private window, because
	 * the MAC posts no report at all for pktid 0 and pid 2 is the station leg's
	 * bucket — an AP report filed there is indistinguishable from a client-side one.
	 * Only unicast to a station we know: that is the leg whose verdict C15 needs.
	 * A frame that could not be tag (every tag still outstanding) goes out anyway,
	 * unmeasured and counted in ap_txrec_full — the instrument never gets to be the
	 * thing that holds up a station's traffic. */
	if (!status_pktid && !mcast && idx >= 0) {
		u32 dseq = dev->ap_pn_submits++;
		bool back = false, rep = false;

		/* Ordering, as far as a driver that never holds the PN can see it. The MAC
		 * encrypts on submit (TXWI.wcid == key slot, DMA WIV=0) and takes the PN from
		 * its own per-WCID counter, so the only shape a PN regression can take in
		 * software is a frame going out with a Sequence Control BELOW the highest one
		 * that station has already been handed — the peer's CCMP window rejects the
		 * older PN, its MAC still ACKs at 802.11 level, and the AP sees success=1 with
		 * no delivery: exactly the pmf8d2 reading. `rep` (the seq failed to advance) is
		 * the retry, which is allowed to repeat a seq and must not be counted as
		 * out-of-order. */
		if (tp.wcid < RF_2A4M1_AP_TXSTAT_WCID_N) {
			if (dev->ap_pn_have[tp.wcid]) {
				back = seq11 < dev->ap_pn_max_seq[tp.wcid];
				rep = seq11 == dev->ap_pn_max_seq[tp.wcid];
			}
			if (back)
				dev->ap_pn_backwards++;
			else if (rep)
				dev->ap_pn_repeat++;
			if (!dev->ap_pn_have[tp.wcid] ||
			    seq11 > dev->ap_pn_max_seq[tp.wcid]) {
				dev->ap_pn_max_seq[tp.wcid] = seq11;
				dev->ap_pn_have[tp.wcid] = true;
			}
		}
		if (dev->ap_pn_logged++ < 512 || back || rep)
			dev_dbg(dev->dev,
				 "ap pn: sub wcid=%u seq=%u path=%s dseq=%u back=%d rep=%d qlen=%u eth=0x%04x\n",
				 tp.wcid, seq11, txi ? "ring" : "direct", dseq,
				 back, rep,
				 txi ? (unsigned int)rf_2a4m1_ap_ps_pending(txi->ps) : 0u,
				 ethertype);
		tp.pktid = rf_2a4m1_ap_txstat_tag(dev, tp.wcid, seq11,
						   ethertype, (u16)o, payload, plen,
						   txi != NULL, txi ? 1 : 0, dseq);
		if (tp.pktid) {
			/* The queue keeps a copy of everything it may have to answer a verdict
			 * about — which now includes the DIRECT sends. It used to hold only what
			 * it had released, and that is exactly why an unACKed direct send had no
			 * answer: there was no copy anywhere, so the frame could not be buffered
			 * even once the AP stopped believing it had been sent. Tagged frames only:
			 * an untagged submit can never be reported, and holding it in flight would
			 * spend the window on frames that have no verdict to wait for. */
			struct rf_2a4m1_ap_ps_sta *psn = txi ? txi->ps :
				(idx >= 0 ? dev->ap_sta_ps[idx] : NULL);

			if (psn)
				rf_2a4m1_ap_ps_note_tx(psn, eth, (u16)eth_len, seq11,
						       txi ? txi->retries : 0,
						       psn->doze || psn->woke_recent,
						       txi ? txi->first_ms :
							       (uint32_t)jiffies_to_msecs(jiffies));
		}
	}
	if (protect && tp.key_slot == 0xff) {
		u8 gc = mcast ? dev->ap_gtk_cipher :
			(idx >= 0 ? dev->ap_ptk_cipher[idx] : 0);

		if (gc == MT_CIPHER_GCMP || gc == MT_CIPHER_GCMP_256) {
			const u8 *gkey = mcast ? dev->ap_gtk : dev->ap_ptk[idx];
			u8 gkid = mcast ? (dev->ap_gtk_id & 3) :
				  (dev->ap_ptk_id[idx] & 3);
			u64 gpn = rf_2a4m1_ap_next_pn(mcast ? &dev->ap_gtk_tx_pn :
						      &dev->ap_ptk_data_tx_pn[idx]);
			size_t cap = o + 24;
			u8 *enc;
			size_t elen;

			if (cap + MT7601U_TXWI_SIZE + 8 > RF_2A4M1_TX_BUF_SZ) {
				kfree(frame);
				return -EMSGSIZE;
			}
			enc = kmalloc(cap, GFP_ATOMIC);
			if (!enc) {
				kfree(frame);
				return -ENOMEM;
			}
			elen = (gc == MT_CIPHER_GCMP_256)
			       ? rf_2a4m1_gcmp256_encrypt_mpdu(
					enc, cap, frame, hdrlen,
					frame + hdrlen, o - hdrlen,
					gkey, gkid, gpn)
			       : rf_2a4m1_gcmp_encrypt_mpdu(
					enc, cap, frame, hdrlen,
					frame + hdrlen, o - hdrlen,
					gkey, gkid, gpn);
			kfree(frame);
			if (!elen) {
				kfree(enc);
				return -EINVAL;
			}
			frame = enc;
			o = elen;
		}
	}
	m.data = frame;
	m.len = (u16)o;
	m.cap = (u16)o;
	ret = dev->hal.ops->tx(&dev->hal, &m, &tp);
	kfree(frame);
	if (!ret && !mcast && idx >= 0) {
		u32 dur_us = rf_2a4m1_airtime_estimate_us(
			tp.phy_mode, tp.mcs, tp.bw_mhz, tp.short_gi,
			(u16)o, tp.no_ack);

		spin_lock_bh(&dev->ap_airtime_lock);
		rf_2a4m1_airtime_charge_tx(&dev->ap_airtime, (u8)idx, tp.ac,
					   dur_us,
					   (u32)jiffies_to_msecs(jiffies));
		dev->ap_sta_tx_packets[idx]++;
		dev->ap_sta_tx_bytes[idx] += eth_len;
		dev->ap_sta_tx_phy[idx] = tp.phy_mode;
		dev->ap_sta_tx_mcs[idx] = tp.mcs;
		dev->ap_sta_tx_bw[idx] = tp.bw_mhz;
		dev->ap_sta_tx_sgi[idx] = tp.short_gi;
		dev->ap_sta_txrate_valid[idx] = true;
		spin_unlock_bh(&dev->ap_airtime_lock);
	}
	if (mcast && !eapol && !dev->ap_bcast_logged) {
		dev->ap_bcast_logged = true;
		dev_info(dev->dev,
			 "ap bcast tx key_idx=%u prot=%d wcid=%u slot=%u iv_key=%u\n",
			 dev->ap_gtk_valid ? dev->ap_gtk_id : 255,
			 protect, tp.wcid, tp.key_slot, dev->ap_group_iv_key);
	}
	if (eapol || atomic_inc_return(&ap_tx_n) <= 16)
		dev_info(dev->dev,
			 "ap tx data ethertype=0x%04x da=%pM %s prot=%d wcid=%u key=%u more=%d pktid=%u rc=%d\n",
			 ethertype, da, mcast ? "mcast" : "ucast", protect,
			 tp.wcid, tp.key_slot, more, tp.pktid, ret);
	return ret;
}

/* The hold-or-send decision, and the only place it is taken.
 *
 * Three exclusions, each for a reason that would otherwise be a bug:
 *   - group/broadcast goes out immediately. Buffering it is the DTIM half of this
 *     feature (worklist C15 milestone 2) and needs the AID-0 bitmap bit, a real DTIM
 *     Count and a group key per wake; holding it now would strand ARP for every
 *     sleeping listener at once.
 *   - EAPOL goes out immediately. The 4-way runs before the station has any reason to
 *     observe the TIM; buffering the handshake behind a wake the station does not yet
 *     know it should make is how a PMF AP comes to look like it does not authenticate.
 *   - a frame to a DA this AP has never associated is not buffered — there is no queue,
 *     no AID, and no station to wake.
 * Everything else to a dozing station is stored, the beacon's TIM is rewritten to
 * advertise it, and the caller is told the frame is accepted (return 0): it is the AP's
 * now, and the counters say what happened to it. */
/* The ARP counters' two recognisers. Deliberately dumb and deliberately local: an ARP
 * frame is identified by its ethertype and its 16-bit opcode, and a received one by the
 * LLC/SNAP header that precedes it, because an 802.11 data frame carries the ethertype
 * INSIDE that header and its own length depends on whether QoS Control is present —
 * scanning a bounded window for the SNAP pattern is the version of this that cannot be
 * wrong about the header length. Only opcodes 1 and 2 are booked; anything else is not
 * an ARP request or reply and is not counted anywhere, so a malformed frame cannot
 * inflate the number the gate is read from. */
static void rf_2a4m1_ap_arp_note_tx(struct rf_2a4m1_dev *dev, u16 ethertype,
				    const u8 *eth, unsigned int eth_len)
{
	u16 op;

	if (ethertype != 0x0806 || eth_len < 22)
		return;
	op = (u16)((eth[20] << 8) | eth[21]);
	if (op == 1)
		dev->ap_arp_req_tx++;
	else if (op == 2)
		dev->ap_arp_rep_tx++;
}

static void rf_2a4m1_ap_arp_note_rx(struct rf_2a4m1_dev *dev, const u8 *d,
				    u32 len)
{
	static const u8 snap[8] = { 0xaa, 0xaa, 0x03, 0x00, 0x00, 0x00, 0x08, 0x06 };
	u32 n = len < 64 ? len : 64, i;
	u16 op;

	if (!d)
		return;
	/* The opcode is at +14 from the SNAP start, NOT at +8. The eight SNAP octets are
	 * LLC DSAP/SSAP/ctrl + the OUI 00:00:00 + the encapsulated ethertype; what follows
	 * is the ARP packet itself, whose first two octets are HTYPE (always 00:01 for
	 * Ethernet/IPv4) and whose seventh and eighth are OPER. Reading +8 and comparing to
	 * 1 and 2 therefore matched HTYPE, which is 0x0001 in a request AND in a reply: every
	 * ARP received was booked as a request and rep_rx stayed 0 for ever — which is exactly
	 * what the C15/C21 rounds kept reading as "the client answered but rep_rx says it didn't"
	 * while the kernel demonstrably resolved its neighbour entry from those replies. The
	 * gate reads this number, so a recogniser that can only say yes is not an instrument. */
	for (i = 0; i + 16 <= n; i++) {
		if (memcmp(d + i, snap, sizeof(snap)))
			continue;
		op = (u16)((d[i + 14] << 8) | d[i + 15]);
		if (op == 1)
			dev->ap_arp_req_rx++;
		else if (op == 2)
			dev->ap_arp_rep_rx++;
		return;
	}
}

/* Hand one frame to ONE station: the hold-or-send decision for a unicast destination,
 * extracted so the normal path and C21's ARP unicast copies cannot drift apart (a copy that
 * quietly skipped the ring would look like a working conversion and deliver nothing).
 * *held says the frame was stored in that station's ring — the answer the C21 counter reads,
 * because a copy that is held is a copy the wake path will deliver, and a copy sent to a
 * dozing station is a copy nobody receives. */
static int rf_2a4m1_ap_data_tx_sta(struct rf_2a4m1_dev *dev, const u8 *eth,
				   unsigned int eth_len, u8 status_pktid, bool *held)
{
	struct rf_2a4m1_ap_ps_sta *ps;
	u16 ethertype;
	int idx, v;

	if (held)
		*held = false;
	ethertype = ((u16)eth[12] << 8) | eth[13];
	idx = rf_2a4m1_ap_find(dev, eth);
	if (idx < 0)
		return rf_2a4m1_ap_data_tx_send(dev, eth, eth_len, status_pktid,
						 false, NULL);
	ps = rf_2a4m1_ap_ps_get(dev, idx);
	if (!ps)
		return rf_2a4m1_ap_data_tx_send(dev, eth, eth_len, status_pktid,
						 false, NULL);
	v = rf_2a4m1_ap_ps_admit(ps, eth, (u16)eth_len);
	if (v != RF_2A4M1_AP_PS_QUEUED && v != RF_2A4M1_AP_PS_QUEUED_DROP)
		/* Awake, unbufferable, or nothing stored: it goes now. AP_PS_REJECTED
		 * deliberately falls through to a send — a frame too big for the queue
		 * must still reach an awake station, and silently dropping it here would
		 * read as a radio fault. */
		return rf_2a4m1_ap_data_tx_send(dev, eth, eth_len, status_pktid,
						 false, NULL);
	if (held)
		*held = true;
	if (ps->n_queued <= 8 || (ps->n_queued % 32) == 0)
		dev_info(dev->dev,
			 "ap ps: hold ethertype=0x%04x da=%pM aid=%u wcid=%u len=%u queued=%u dropped=%u\n",
			 ethertype, eth, dev->ap_sta_aid[idx],
			 RF_2A4M1_AP_WCID_BASE + idx, eth_len, ps->n_queued,
			 ps->n_dropped);
	rf_2a4m1_ap_beacon_tim_update(dev);
	/* A new hold starts a fresh delivery episode: the TIM advertises it now, and the
	 * first attempt goes out one beacon later, into the window the station opens
	 * when it reads that bit. */
	dev->ap_ps_retry_left = RF_2A4M1_AP_PS_RETRY_MAX;
	rf_2a4m1_ap_ps_arm_retry(dev);
	return 0;
}

/* C21: the ARP multicast-to-unicast copies (the decision itself is the core's —
 * the QoS core's ap_m2u logic). An ARP the AP broadcasts is ALSO sent
 * as a unicast copy to each associated, keyed station, which puts it through the per-station
 * hold/ring/wake path that C15 measured at 30/30 instead of the AID-0/DTIM path that depends
 * on a dozing client's ~2 s wake window. This is mac80211 AP mode's multicast_to_unicast.
 *
 * The group frame is NOT replaced — the caller has already admitted it and still does — so a
 * station that has no pairwise key yet, and every other listener, still gets the broadcast.
 * The ARP TX counters are deliberately untouched here: one request the board sent is one
 * request however many copies it takes (rf_2a4m1_ap_arp_note_tx() runs once, at the boundary
 * the IP stack hands the frame over), and the copies are counted as m2u instead. */
static void rf_2a4m1_ap_arp_m2u(struct rf_2a4m1_dev *dev, const u8 *eth,
				unsigned int eth_len, u8 status_pktid)
{
	struct rf_2a4m1_ap_m2u_sta stas[RF_2A4M1_AP_STA_MAX];
	unsigned int idx[RF_2A4M1_AP_STA_MAX];
	u8 *copy;
	int n, i;

	for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++) {
		stas[i].used = dev->ap_sta_used[i];
		stas[i].keyed = dev->ap_sta_key[i];
	}
	n = rf_2a4m1_ap_arp_m2u_plan(stas, RF_2A4M1_AP_STA_MAX, idx,
				     RF_2A4M1_AP_STA_MAX);
	if (n <= 0)
		return;
	/* One scratch frame, rewritten per station, rather than a copy per station: this runs
	 * in the xmit path, and the frames are the size the ring already holds. GFP_ATOMIC
	 * because there is no telling what context the netdev queue called us from. */
	copy = kmalloc(eth_len, GFP_ATOMIC);
	if (!copy) {
		/* The group frame still goes out, so this is a degraded round, not a loss. */
		dev->ap_arp_m2u_fail++;
		return;
	}
	memcpy(copy, eth, eth_len);
	for (i = 0; i < n; i++) {
		bool held = false;

		memcpy(copy, dev->ap_sta_addr[idx[i]], ETH_ALEN);
		dev->ap_arp_m2u++;
		rf_2a4m1_ap_data_tx_sta(dev, copy, eth_len, status_pktid, &held);
		if (held)
			dev->ap_arp_m2u_held++;
		if (dev->ap_arp_m2u <= 8 || (dev->ap_arp_m2u % 32) == 0)
			/* Per-frame: dev_dbg, per the C15 landing rule that a shipped driver
			 * puts no frame trace on the console. /proc carries the counts. */
			dev_dbg(dev->dev,
				"ap arp: m2u da=%pM aid=%u len=%u held=%u m2u=%u m2u_held=%u\n",
				dev->ap_sta_addr[idx[i]], dev->ap_sta_aid[idx[i]],
				eth_len, held, dev->ap_arp_m2u, dev->ap_arp_m2u_held);
	}
	kfree(copy);
}

static int rf_2a4m1_ap_data_tx_locked(struct rf_2a4m1_dev *dev, const u8 *eth,
				      unsigned int eth_len, u8 status_pktid);

int rf_2a4m1_ap_data_tx(struct rf_2a4m1_dev *dev, const u8 *eth,
			unsigned int eth_len, u8 status_pktid)
{
	int ret;

	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	ret = rf_2a4m1_ap_data_tx_locked(dev, eth, eth_len, status_pktid);
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	return ret;
}

static int rf_2a4m1_ap_data_tx_locked(struct rf_2a4m1_dev *dev, const u8 *eth,
				      unsigned int eth_len, u8 status_pktid)
{
	u16 ethertype;

	if (!dev || !dev->hw_inited || !dev->ap_up)
		return -ENODEV;
	if (!eth || eth_len < ETH_HLEN)
		return -EINVAL;
	ethertype = ((u16)eth[12] << 8) | eth[13];
	/* Counted HERE, at the boundary the IP stack hands us the frame, and not at the
	 * submit: an ARP request the ring holds and releases twice is one request the
	 * board sent, and the buffering is already counted by gq_queued / queued. */
	rf_2a4m1_ap_arp_note_tx(dev, ethertype, eth, eth_len);
	/* C21, and BEFORE the group path rather than after it: the group path can return early
	 * once it has queued the frame, and the broadcast is kept, not replaced. Decided by the
	 * core (exact ARP ethertype + all-ones DA), so IPv6/NS, mDNS and every other multicast
	 * take the unconverted route they always took. */
	if (is_multicast_ether_addr(eth) && rf_2a4m1_ap_arp_m2u_needed(ethertype, eth))
		rf_2a4m1_ap_arp_m2u(dev, eth, eth_len, status_pktid);
	if (is_multicast_ether_addr(eth) || ethertype == ETH_P_PAE) {
		/* EAPOL never waits: the 4-way runs before a station has any reason to
		 * observe a TIM, and queueing the handshake behind a wake it does not know it
		 * should make is how an AP comes to look like it does not authenticate.
		 * Everything else group-addressed goes through the BSS queue — whose answer
		 * is SEND whenever nobody is asleep, so an all-awake BSS pays exactly what it
		 * paid before milestone 2 existed (host-pinned by the negative-control arm of
		 * the AP group-queue unit test). */
		if (ethertype != ETH_P_PAE && dev->ap_grp) {
			struct rf_2a4m1_ap_ps_group *g = dev->ap_grp;
			int gv = rf_2a4m1_ap_grp_admit(g, eth, (u16)eth_len,
						      rf_2a4m1_ap_ps_any_dozing(
							      dev->ap_sta_ps,
							      RF_2A4M1_AP_STA_MAX));

			if (gv == RF_2A4M1_AP_PS_QUEUED ||
			    gv == RF_2A4M1_AP_PS_QUEUED_DROP) {
				if (g->n_queued <= 8 || (g->n_queued % 32) == 0)
					dev_info(dev->dev,
						 "ap grp: hold eth=0x%04x len=%u gq_queued=%u gq_dropped=%u pending=%u\n",
						 ethertype, eth_len, g->n_queued,
						 g->n_dropped,
						 rf_2a4m1_ap_grp_pending(g));
				/* The advertisement goes up at the HOLD edge, not at the
				 * release: the AID-0 bit is what buys the awake window that the
				 * release is then delivered into, and a beacon interval is the
				 * station's only warning. */
				rf_2a4m1_ap_beacon_tim_update(dev);
				rf_2a4m1_ap_grp_arm_dtim(dev);
				return 0;
			}
		}
		return rf_2a4m1_ap_data_tx_send(dev, eth, eth_len, status_pktid,
						 false, NULL);
	}
	return rf_2a4m1_ap_data_tx_sta(dev, eth, eth_len, status_pktid, NULL);
}

static void rf_2a4m1_ap_write_gtk(struct rf_2a4m1_dev *dev, u8 key_id,
				  const u8 *gtk)
{
	u32 mode;
	int i;

	for (i = 0; i < 4; i++)
		rf_2a4m1_reg_write(dev, MT_SKEY(0, key_id) + i * 4,
				   get_unaligned_le32(gtk + i * 4));
	for (i = 4; i < 8; i++)
		rf_2a4m1_reg_write(dev, MT_SKEY(0, key_id) + i * 4, 0);
	mode = rf_2a4m1_reg_read(dev, MT_SKEY_MODE_0(0));
	mode &= ~(MT_SKEY_MODE_MASK << MT_SKEY_MODE_SHIFT(0, key_id));
	mode |= (u32)MT_CIPHER_AES_CCMP << MT_SKEY_MODE_SHIFT(0, key_id);
	rf_2a4m1_reg_write(dev, MT_SKEY_MODE_0(0), mode);
}

/* Same WCID key words as rf_2a4m1_usb_install_hw_keys. pairwise sets the
 * PAIRWISE bit. A group key leaves it clear and encodes key_id in the IV. */
static void rf_2a4m1_ap_write_wcid_key(struct rf_2a4m1_dev *dev, u8 wcid,
				       const u8 *tk, u8 key_id, bool pairwise)
{
	u32 iv = 1u | ((u32)(((key_id & 3) << 6) | 0x20) << 24);
	u32 attr = (u32)(MT_CIPHER_AES_CCMP & 7) << MT_WCID_ATTR_PKEY_MODE_SHIFT;
	int i;

	for (i = 0; i < 4; i++)
		rf_2a4m1_reg_write(dev, MT_WCID_KEY(wcid) + i * 4,
				   get_unaligned_le32(tk + i * 4));
	for (i = 4; i < 8; i++)
		rf_2a4m1_reg_write(dev, MT_WCID_KEY(wcid) + i * 4, 0);
	rf_2a4m1_reg_write(dev, MT_WCID_IV(wcid), iv);
	rf_2a4m1_reg_write(dev, MT_WCID_IV(wcid) + 4, 0);
	if (pairwise)
		attr |= MT_WCID_ATTR_PAIRWISE;
	rf_2a4m1_reg_write(dev, MT_WCID_ATTR(wcid), attr);
}

void rf_2a4m1_ap_keyop_reset(struct rf_2a4m1_dev *dev)
{
	if (!dev)
		return;
	dev->ap_keyop_slot = -1;
	dev->ap_keyop_reg = 0;
}

void rf_2a4m1_ap_keyop_wrote(struct rf_2a4m1_dev *dev, int slot, u32 reg)
{
	if (!dev)
		return;
	dev->ap_keyop_slot = slot;
	dev->ap_keyop_reg = reg;
}

/* Group TX key id lives in the top two bits of the group WCID IV. */
void rf_2a4m1_ap_keyop_log(struct rf_2a4m1_dev *dev, const char *op, u8 key_idx)
{
	u32 iv = ~0u;
	unsigned int wcid_key = 255;

	if (!dev || !op)
		return;
	if (dev->hw_inited) {
		iv = rf_2a4m1_reg_read(dev, MT_WCID_IV(RF_2A4M1_AP_GROUP_WCID));
		if (iv != ~0u)
			wcid_key = (iv >> 30) & 3u;
	}
	dev->ap_group_iv_key = (u8)wcid_key;
	dev_info(dev->dev,
		 "ap keyop op=%s idx=%u slot=%d reg=0x%x gtk_sw=%u wcid_iv=0x%08x wcid_key=%u\n",
		 op, key_idx, dev->ap_keyop_slot, dev->ap_keyop_reg,
		 dev->ap_gtk_valid ? dev->ap_gtk_id : 255, iv, wcid_key);
}

static int rf_2a4m1_ap_set_key(struct rf_2a4m1_dev *dev,
			       const struct rf_2a4m1_key *k)
{
	int idx;
	u8 wcid;

	if (!k)
		return -EINVAL;
	if (k->cipher == 0) {
		if (k->key_id == 4 || k->key_id == 5) {
			u8 slot = k->key_id - 4;

			dev->ap_igtk_valid[slot] = false;
			dev->ap_igtk_cipher[slot] = 0;
			dev->ap_igtk_rx_ipn[slot] = 0;
			if (dev->ap_igtk_tx == k->key_id)
				dev->ap_igtk_tx = 0;
			memzero_explicit(dev->ap_igtk[slot], sizeof(dev->ap_igtk[slot]));
			return 0;
		}
		if (k->type == 1) {
			idx = rf_2a4m1_ap_find(dev, k->peer.a);
			if (idx >= 0) {
				rf_2a4m1_reg_write(dev,
					MT_WCID_ATTR(RF_2A4M1_AP_WCID_BASE + idx),
					0);
				rf_2a4m1_ap_clear_sta_pmf(dev, idx);
			}
		} else if (k->key_id <= 3) {
			u32 mode = rf_2a4m1_reg_read(dev, MT_SKEY_MODE_0(0));

			mode &= ~(MT_SKEY_MODE_MASK <<
				  MT_SKEY_MODE_SHIFT(0, k->key_id));
			rf_2a4m1_reg_write(dev, MT_SKEY_MODE_0(0), mode);
			rf_2a4m1_reg_write(dev,
					   MT_WCID_ATTR(RF_2A4M1_AP_GROUP_WCID),
					   0);
			dev->ap_gtk_valid = false;
			dev->ap_gtk_cipher = 0;
			dev->ap_gtk_tx_pn = 0;
			memzero_explicit(dev->ap_gtk, sizeof(dev->ap_gtk));
		}
		return 0;
	}
	if (k->cipher == MT_CIPHER_BIP_CMAC ||
	    k->cipher == MT_CIPHER_BIP_GMAC_128 ||
	    k->cipher == MT_CIPHER_BIP_GMAC_256 ||
	    k->cipher == MT_CIPHER_BIP_CMAC_256) {
		u8 slot;
		u8 need_len = (k->cipher == MT_CIPHER_BIP_GMAC_256 ||
			       k->cipher == MT_CIPHER_BIP_CMAC_256) ? 32 : 16;

		if (k->key_len < need_len || (k->key_id != 4 && k->key_id != 5))
			return -EINVAL;
		slot = k->key_id - 4;
		memzero_explicit(dev->ap_igtk[slot], sizeof(dev->ap_igtk[slot]));
		memcpy(dev->ap_igtk[slot], k->material, need_len);
		dev->ap_igtk_cipher[slot] = k->cipher;
		dev->ap_igtk_valid[slot] = true;
		dev->ap_igtk_rx_ipn[slot] = 0;
		dev_info(dev->dev, "ap igtk idx=%u cipher=%u len=%u\n",
			 k->key_id, k->cipher, (unsigned)k->key_len);
		return 0;
	}
	if ((k->cipher != MT_CIPHER_AES_CCMP &&
	     k->cipher != MT_CIPHER_GCMP &&
	     k->cipher != MT_CIPHER_GCMP_256) || k->key_id > 3)
		return -EOPNOTSUPP;
	{
		u8 need_len = (k->cipher == MT_CIPHER_GCMP_256) ? 32 : 16;
		bool sw_gcmp = (k->cipher == MT_CIPHER_GCMP ||
				k->cipher == MT_CIPHER_GCMP_256);

		if (k->key_len < need_len)
			return -EINVAL;
		/* The same key again must not restart its packet numbers: that repeats nonces. */
		if (k->type == 1) {
			idx = rf_2a4m1_ap_find(dev, k->peer.a);
			if (idx >= 0 && dev->ap_sta_key[idx] &&
			    dev->ap_ptk_cipher[idx] == k->cipher &&
			    dev->ap_ptk_id[idx] == k->key_id &&
			    !crypto_memneq(dev->ap_ptk[idx], k->material, need_len))
				return 0;
		} else if (dev->ap_gtk_valid && dev->ap_gtk_cipher == k->cipher &&
			   dev->ap_gtk_id == k->key_id &&
			   !crypto_memneq(dev->ap_gtk, k->material, need_len)) {
			return 0;
		}
		if (k->type == 1) {
			idx = rf_2a4m1_ap_slot(dev, k->peer.a, true);
			if (idx < 0)
				return idx;
			wcid = RF_2A4M1_AP_WCID_BASE + idx;
			if (sw_gcmp)
				rf_2a4m1_reg_write(dev, MT_WCID_ATTR(wcid), 0);
			else
				rf_2a4m1_ap_write_wcid_key(dev, wcid,
							   k->material,
							   k->key_id, true);
			memzero_explicit(dev->ap_ptk[idx],
					 sizeof(dev->ap_ptk[idx]));
			memcpy(dev->ap_ptk[idx], k->material, need_len);
			dev->ap_ptk_cipher[idx] = k->cipher;
			dev->ap_ptk_id[idx] = k->key_id;
			dev->ap_ptk_tx_pn[idx] = 0;
			dev->ap_ptk_rx_pn[idx] = 0;
			dev->ap_ptk_data_tx_pn[idx] = 0;
			rf_2a4m1_ap_rx_new_key(dev, idx);
			dev->ap_sta_key[idx] = true;
			if (!sw_gcmp)
				rf_2a4m1_ap_keyop_wrote(dev, wcid,
							MT_WCID_KEY(wcid));
			dev_info(dev->dev,
				 "ap pairwise wcid=%u key_id=%u cipher=%u%s\n",
				 wcid, k->key_id, k->cipher,
				 sw_gcmp ? " (GCMP host SW)" : "");
			return 0;
		}
		if (sw_gcmp) {
			u32 mode = rf_2a4m1_reg_read(dev, MT_SKEY_MODE_0(0));

			mode &= ~(MT_SKEY_MODE_MASK <<
				  MT_SKEY_MODE_SHIFT(0, k->key_id));
			rf_2a4m1_reg_write(dev, MT_SKEY_MODE_0(0), mode);
			rf_2a4m1_reg_write(dev,
					   MT_WCID_ATTR(RF_2A4M1_AP_GROUP_WCID),
					   0);
			memzero_explicit(dev->ap_gtk, sizeof(dev->ap_gtk));
			memcpy(dev->ap_gtk, k->material, need_len);
		} else {
			memzero_explicit(dev->ap_gtk, sizeof(dev->ap_gtk));
			memcpy(dev->ap_gtk, k->material, need_len);
			rf_2a4m1_ap_write_gtk(dev, k->key_id, k->material);
			rf_2a4m1_ap_write_addr(dev, RF_2A4M1_AP_GROUP_WCID,
					       dev->macaddr.a);
			rf_2a4m1_ap_write_wcid_key(dev, RF_2A4M1_AP_GROUP_WCID,
						   k->material, k->key_id,
						   false);
			rf_2a4m1_reg_rmw(dev,
					 MT_WCID_DROP(RF_2A4M1_AP_GROUP_WCID),
					 MT_WCID_DROP_MASK(RF_2A4M1_AP_GROUP_WCID),
					 0);
		}
		dev->ap_gtk_valid = true;
		dev->ap_gtk_id = k->key_id;
		dev->ap_gtk_cipher = k->cipher;
		dev->ap_gtk_tx_pn = 0;
		dev->ap_bcast_logged = false;
		if (!sw_gcmp)
			rf_2a4m1_ap_keyop_wrote(dev, k->key_id,
						MT_SKEY(0, k->key_id));
		dev_info(dev->dev,
			 "ap group key_id=%u wcid=%u cipher=%u%s\n",
			 k->key_id, RF_2A4M1_AP_GROUP_WCID, k->cipher,
			 sw_gcmp ? " (GCMP host SW)" : "");
		return 0;
	}
}

/* Advance past a u16 count and count*4 suite bytes. A count that does not
 * fit in the remaining IE is a truncated RSN, not a huge allocation. */
static bool rf_2a4m1_rsn_take_count(const u8 *ie, int elen, int *o, u16 *n)
{
	u16 c;
	unsigned int room;

	if (*o < 0 || *o + 2 > elen)
		return false;
	c = get_unaligned_le16(ie + *o);
	*o += 2;
	room = (unsigned int)(elen - *o) / 4u;
	if ((unsigned int)c > room)
		return false;
	*n = c;
	*o += (int)c * 4;
	return true;
}

/* First RSN IE in the beacon body. MFPC is capability bit 7, MFPR bit 6.
 * The group-mgmt cipher follows the PMKID list when MFPC is set. */
static void rf_2a4m1_ap_log_rsn(struct rf_2a4m1_dev *dev, const u8 *frm, int len)
{
	int p = 36;

	if (!frm || len < 38)
		return;
	while (p + 2 <= len) {
		u8 eid = frm[p];
		u8 elen = frm[p + 1];
		const u8 *ie;
		int o;
		u16 npair = 0, nakm = 0, npmk = 0, cap = 0;
		u8 akm[4] = {};
		u8 gmcs[4] = {};
		bool gmcs_present = false;

		if (p + 2 + (int)elen > len)
			return;
		if (eid != WLAN_EID_RSN) {
			p += 2 + elen;
			continue;
		}
		ie = frm + p + 2;
		if (elen < 8) {
			dev_info(dev->dev, "ap rsn truncated elen=%u\n", elen);
			return;
		}
		o = 6; /* version + group data cipher */
		if (!rf_2a4m1_rsn_take_count(ie, elen, &o, &npair) ||
		    !rf_2a4m1_rsn_take_count(ie, elen, &o, &nakm)) {
			dev_info(dev->dev, "ap rsn truncated elen=%u\n", elen);
			return;
		}
		if (nakm) {
			const u8 *a = ie + o - (int)nakm * 4;

			memcpy(akm, a, 4);
		}
		if (o + 2 <= elen) {
			cap = get_unaligned_le16(ie + o);
			o += 2;
			if (rf_2a4m1_rsn_take_count(ie, elen, &o, &npmk) &&
			    (cap & 0x0080) && o + 4 <= elen) {
				gmcs_present = true;
				memcpy(gmcs, ie + o, 4);
			}
		}
		dev_info(dev->dev,
			 "ap rsn cap=0x%04x mfpc=%u mfpr=%u akm=%02x-%02x-%02x:%u gmcs_present=%u gmcs=%02x-%02x-%02x:%u\n",
			 cap, (cap & 0x0080) ? 1u : 0u, (cap & 0x0040) ? 1u : 0u,
			 akm[0], akm[1], akm[2], akm[3],
			 gmcs_present ? 1u : 0u,
			 gmcs[0], gmcs[1], gmcs[2], gmcs[3]);
		(void)npair;
		(void)npmk;
		return;
	}
	dev_info(dev->dev, "ap rsn absent\n");
}

/* The buffered-traffic bitmap the TIM must carry right now: one bit per associated
 * station, set iff the core is holding a frame for that station's AID. Written with
 * the same absolute-bit arithmetic the STA-side reader reads with
 * (tim_aid_set/qos_ps.c), so the bit the AP puts on the air and the bit a waking
 * station looks for cannot drift apart. */
static void rf_2a4m1_ap_beacon_pvb(struct rf_2a4m1_dev *dev, u8 *pvb, u8 pvb_len)
{
	int i;

	memset(pvb, 0, pvb_len);
	for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++) {
		struct rf_2a4m1_ap_ps_sta *ps = dev->ap_sta_ps[i];

		if (!dev->ap_sta_used[i] || !ps)
			continue;
		rf_2a4m1_tim_bit_set(pvb, pvb_len, dev->ap_sta_aid[i],
				     rf_2a4m1_ap_ps_tim_bit(ps, dev->ap_sta_aid[i]));
	}
}

/* Assemble the beacon slot image — TXWI + head + the TIM + tail — and write it into
 * the chip's beacon RAM, bracketed the way mt76x02 brackets a beacon update (gen off,
 * every slot bypassed, copy, bypass one slot, gen back on).
 *
 * The TIM used to be six constant octets here: EID 5, length 4, and a Partial Virtual
 * Bitmap of 0x00 — a beacon permanently announcing "I am holding nothing for anyone",
 * whatever the AP had actually buffered. That is the whole of why a power-saving
 * client got 8 pings out of 30: the frames were transmitted over a dozing radio, and
 * only those that happened to land inside an awake window were received. The bitmap
 * now comes from the real per-station queue, built by the core (§9.4.2.5), and this
 * runs on every hold/release edge as well as at start-ap.
 *
 * DTIM Count is written 0 and the period is hostapd's, because the chip does not
 * decrement it for us: every beacon therefore presents as a DTIM beacon. Harmless
 * while nothing group-addressed is buffered (C15 milestone 2 is exactly that), and the
 * first thing that must become real when it is.
 *
 * log_rsn is true only for a template the AP actually changed — the RSN parse is a
 * diagnostic of what hostapd handed us, not of the bitmap, and repeating it on every
 * edge would bury the TX lines it exists beside. */
static int rf_2a4m1_ap_beacon_write(struct rf_2a4m1_dev *dev, bool log_rsn)	/* ap_beacon_lock held */
{
	u8 pvb[RF_2A4M1_AP_PS_TIM_OCTETS];
	u8 tim[2 + 3 + RF_2A4M1_AP_PS_TIM_OCTETS];
	size_t blen, tim_len;
	u32 *buf;
	u8 *frame;
	int frame_len, words, ret;

	if (!dev->ap_beacon_ready || dev->ap_beacon_head_len < 36)
		return -EINVAL;
	if (dev->ap_beacon_head_len + dev->ap_beacon_tail_len > 800)
		return -ENOSPC;
	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	rf_2a4m1_ap_beacon_pvb(dev, pvb, (u8)sizeof(pvb));
	tim[0] = 5;			/* WLAN_EID_TIM */
	/* Milestone 2 owns the two facts a client acts on in this element: the AID-0 bit and
	 * the DTIM fields. The core writes AID 0 in BOTH places §9.4.2.5 puts it (Bitmap
	 * Control bit 0 and bit 0 of the Partial Virtual Bitmap) because stations read one or
	 * the other, and it takes them from the queue's own state so the beacon and the queue
	 * cannot disagree. Without the queue the old build stands, which is milestone 1's
	 * behaviour: no group buffering, bitmap control fixed at 0. */
	if (dev->ap_grp)
		blen = rf_2a4m1_ap_grp_tim_build(dev->ap_grp, tim + 2, sizeof(tim) - 2,
						 pvb, (u8)sizeof(pvb));
	else
		blen = rf_2a4m1_tim_build(tim + 2, sizeof(tim) - 2, 0, dev->ap_dtim, 0,
					 pvb, (u8)sizeof(pvb));
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	if (!blen)
		return -EINVAL;
	tim[1] = (u8)blen;
	tim_len = blen + 2;
	/* Kept verbatim for /proc and the TIM dump: what the air carries, readable, rather
	 * than a claim about a bitmap nobody can see. */
	dev->ap_beacon_tim_len = (u8)tim_len;
	memcpy(dev->ap_beacon_tim, tim, tim_len);
	frame_len = (int)dev->ap_beacon_head_len + (int)tim_len +
		    (int)dev->ap_beacon_tail_len;
	if (MT7601U_TXWI_SIZE + frame_len > MT_BEACON_SLOT_SIZE)
		return -ENOSPC;
	/* The initial load is process context; a TIM rewrite can be reached from a
	 * release the RX worker drove, so once the AP is up do it atomically. */
	buf = kzalloc(MT_BEACON_SLOT_SIZE, dev->ap_up ? GFP_ATOMIC : GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	frame = (u8 *)buf;
	/* struct rf_2a4m1_txwi order. Flags match mt76x02_mac_write_txwi for a
	 * beacon (NO_RATE_FALLBACK plus TS). Rate and ACK stay 0. */
	put_unaligned_le16(MT_TXWI_FLAGS_NO_RATE_FALLBACK | MT_TXWI_FLAGS_TS,
			   frame + 0);
	put_unaligned_le16(0, frame + 2);
	frame[4] = 0;
	frame[5] = 0xff;
	put_unaligned_le16((u16)frame_len, frame + 6);
	memcpy(frame + MT7601U_TXWI_SIZE, dev->ap_beacon_head,
	       dev->ap_beacon_head_len);
	memcpy(frame + MT7601U_TXWI_SIZE + dev->ap_beacon_head_len,
	       tim, tim_len);
	if (dev->ap_beacon_tail_len)
		memcpy(frame + MT7601U_TXWI_SIZE +
			       dev->ap_beacon_head_len + tim_len,
		       dev->ap_beacon_tail, dev->ap_beacon_tail_len);
	if (log_rsn)
		rf_2a4m1_ap_log_rsn(dev, frame + MT7601U_TXWI_SIZE,
				    frame_len);
	/* Beacon gen off, every slot bypassed, then the copy. Same bracket as
	 * mt76x02_mac_set_beacon_enable plus mt76x02u_pre_tbtt_work. */
	rf_2a4m1_reg_rmw(dev, MT_BEACON_TIME_CFG, MT_BEACON_TIME_CFG_BEACON_TX, 0);
	rf_2a4m1_reg_write(dev, MT_BCN_BYPASS_MASK, 0xffff);
	words = DIV_ROUND_UP(MT7601U_TXWI_SIZE + frame_len, 4);
	ret = rf_2a4m1_mcu_burst_write(dev, MT_BEACON_BASE, buf, words);
	kfree(buf);
	/* Beacons go back on for a rewrite even if it failed: an AP that stops beaconing loses
	 * every station, and the slot holds the old frame or this one, usually this one. */
	if (!ret || dev->ap_up) {
		rf_2a4m1_reg_write(dev, MT_BCN_BYPASS_MASK, MT_BCN_BYPASS_ONE);
		rf_2a4m1_reg_rmw(dev, MT_BEACON_TIME_CFG, 0, MT_BEACON_TIME_CFG_BEACON_TX);
	}
	/* 0: load_beacon must not skip the same template when hostapd sends it again. */
	dev->ap_beacon_len = ret ? 0 : (u16)frame_len;
	if (ret)
		return ret;
	dev->ap_ps_tim_writes++;
	return 0;
}

static void rf_2a4m1_ap_tim_work_fn(struct work_struct *work)
{
	struct rf_2a4m1_dev *dev = container_of(work, struct rf_2a4m1_dev,
						ap_tim_work);

	mutex_lock(&dev->ap_beacon_lock);
	if (dev->ap_up && dev->ap_beacon_ready && rf_2a4m1_ap_beacon_write(dev, false))
		dev_warn(dev->dev, "ap ps: TIM rewrite failed\n");
	mutex_unlock(&dev->ap_beacon_lock);
}

/* A hold/release EDGE asks for a beacon rewrite; the caller never rewrites. The hold
 * decision is taken in ndo_start_xmit, possibly in softirq, and beacon RAM wants a
 * USB write — so the edge just schedules the one work item, which also means twenty
 * frames queued for one wake cost one rewrite rather than twenty. */
void rf_2a4m1_ap_beacon_tim_update(struct rf_2a4m1_dev *dev)
{
	if (!dev || !dev->ap_up)
		return;
	schedule_work(&dev->ap_tim_work);
}

/* The AID hostapd assigned, from cfg80211 sta_add. Nothing the driver already knew
 * gives this: the TIM bit is indexed by AID, and our slot index is not the AID —
 * hostapd allocates AIDs across the BSS on its own schedule, so inferring one from the
 * other would advertise a bit for the wrong station, and a station whose bit is never
 * set sleeps through its own traffic with no error reported anywhere. */
int rf_2a4m1_ap_sta_aid(struct rf_2a4m1_dev *dev, const u8 *mac, u16 aid)
{
	int idx = rf_2a4m1_ap_find(dev, mac);

	if (idx < 0)
		return -ENOENT;
	dev->ap_sta_aid[idx] = aid;
	/* The clock the PS transitions are measured against starts HERE, at the
	 * association, not at module load: "the announcement never arrived" and "it
	 * arrived 60 ms after this station joined, before anything was buffered" are
	 * different readings, and only a timestamp measured from the association tells
	 * them apart. The transition log restarts with the association too. */
	dev->ap_sta_assoc_jif[idx] = jiffies;
	dev->ap_sta_pm_logged[idx] = 0;
	/* The power-save state belongs to the ASSOCIATION, not to the first frame we
	 * happened to want to hold. This is process context, so the ring is made here
	 * where it can sleep; the RX getter stays the atomic fallback, not the plan. A
	 * re-association into the same slot gets a fresh one — doze and the queue must
	 * not survive a deauth. */
	{
		struct rf_2a4m1_ap_ps_sta *ps = NULL, *old;

		if (aid >= 1 && aid <= RF_2A4M1_AP_PS_TIM_OCTETS * 8)
			ps = kzalloc(sizeof(*ps), GFP_KERNEL);
		if (ps)
			rf_2a4m1_ap_ps_sta_init(ps);
		spin_lock_bh(&rf_2a4m1_ap_ps_lock);
		old = dev->ap_sta_ps[idx];
		dev->ap_sta_ps[idx] = ps;
		spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
		kfree(old);
	}
	dev_info(dev->dev, "ap sta aid=%u wcid=%u\n", aid,
		 RF_2A4M1_AP_WCID_BASE + idx);
	return 0;
}

static int rf_2a4m1_ap_load_beacon(struct rf_2a4m1_dev *dev,
				   const u8 *head, size_t head_len,
				   const u8 *tail, size_t tail_len,
				   int dtim)
{
	int ret = 0;

	if (!head || head_len < 36)
		return -EINVAL;
	if (dtim <= 0 || dtim > 255)
		dtim = 1;
	if (head_len > sizeof(dev->ap_beacon_head) ||
	    tail_len > sizeof(dev->ap_beacon_tail))
		return -ENOSPC;
	/* hostapd re-sends an IDENTICAL template on most change_beacon calls; keeping
	 * the copy we already wrote and returning here saves a bracketed burst write
	 * into beacon RAM for no change of state — and every write is a window where
	 * the chip is not emitting beacons at all. */
	mutex_lock(&dev->ap_beacon_lock);
	if (dev->ap_beacon_ready && dev->ap_beacon_len && dev->ap_dtim == (u8)dtim &&
	    dev->ap_beacon_head_len == head_len &&
	    dev->ap_beacon_tail_len == tail_len &&
	    !memcmp(dev->ap_beacon_head, head, head_len) &&
	    !(tail_len && memcmp(dev->ap_beacon_tail, tail, tail_len)))
		goto out;
	dev->ap_beacon_ready = false;
	memcpy(dev->ap_beacon_head, head, head_len);
	dev->ap_beacon_head_len = head_len;
	if (tail && tail_len) {
		memcpy(dev->ap_beacon_tail, tail, tail_len);
		dev->ap_beacon_tail_len = tail_len;
	} else {
		dev->ap_beacon_tail_len = 0;
	}
	dev->ap_dtim = (u8)dtim;
	dev->ap_beacon_ready = true;
	ret = rf_2a4m1_ap_beacon_write(dev, true);
out:
	mutex_unlock(&dev->ap_beacon_lock);
	return ret;
}

static int rf_2a4m1_ap_arm_timer(struct rf_2a4m1_dev *dev, int interval)
{
	u32 val;

	if (interval <= 0 || interval > 4095)
		interval = 100;
	val = rf_2a4m1_reg_read(dev, MT_BEACON_TIME_CFG);
	val &= ~0xffffu;
	val &= ~MT_BEACON_TIME_CFG_MASK;
	val |= ((u32)interval << 4) & 0xffffu;
	val |= MT_BEACON_TIME_CFG_MASK;
	rf_2a4m1_reg_write(dev, MT_BEACON_TIME_CFG, val);
	/* Remembered for the power-save delivery cadence: buffered unicast is released
	 * at the TIM, so "when" is a fraction of a beacon, not a free parameter. */
	dev->ap_beacon_int_tu = interval;
	return interval;
}

int rf_2a4m1_ap_start(struct rf_2a4m1_dev *dev, struct net_device *ndev,
		      struct cfg80211_ap_settings *s)
{
	const u8 *mac;
	u32 sys;
	unsigned long flags;
	int ch, ret, interval, i;

	if (!dev || !dev->hw_inited || !ndev || !s || !s->chandef.chan)
		return -EINVAL;
	if (s->chandef.chan->band != NL80211_BAND_2GHZ)
		return -EINVAL;
	ch = ieee80211_frequency_to_channel(s->chandef.chan->center_freq);
	ret = rf_2a4m1_do_set_channel_bw(dev, ch,
					 s->chandef.width == NL80211_CHAN_WIDTH_40 ? 40 : 20,
					 s->chandef.center_freq1 < s->chandef.chan->center_freq);
	if (ret)
		return ret;
	mac = ndev->dev_addr;
	rf_2a4m1_reg_write(dev, MT_MAC_ADDR_DW0, get_unaligned_le32(mac));
	rf_2a4m1_reg_write(dev, MT_MAC_ADDR_DW1,
			   (u32)mac[4] | ((u32)mac[5] << 8) | (0xffu << 16));
	rf_2a4m1_reg_write(dev, MT_MAC_BSSID_DW0, get_unaligned_le32(mac));
	rf_2a4m1_reg_write(dev, MT_MAC_BSSID_DW1,
			   (u32)mac[4] | ((u32)mac[5] << 8) |
			   MT_MAC_BSSID_DW1_AP_MODE);
	sys = rf_2a4m1_reg_read(dev, MT_MAC_SYS_CTRL);
	sys |= MT_MAC_SYS_CTRL_ENABLE_TX | MT_MAC_SYS_CTRL_ENABLE_RX;
	rf_2a4m1_reg_write(dev, MT_MAC_SYS_CTRL, sys);
	spin_lock_bh(&dev->ap_airtime_lock);
	rf_2a4m1_airtime_sched_init(&dev->ap_airtime, 0);
	spin_unlock_bh(&dev->ap_airtime_lock);
	/* DTIM Period is PINNED to 1 whatever hostapd asked for, and the reason is a
	 * limitation rather than a preference: the chip emits beacons out of beacon RAM
	 * without the host and raises the driver no TBTT event, so a countdown it cannot keep
	 * would be printed into every beacon as a promise. With period 1 every beacon is a
	 * DTIM beacon, the count is honestly 0 in all of them, and clients are told to be
	 * awake for each one — which is exactly when the group drain runs. Advertising a
	 * longer period while the release ticks at the driver's own cadence strands the
	 * broadcast frames the AID-0 bit had just advertised, which is a worse failure than
	 * a client waking too often. */
	if (s->dtim_period > 1)
		dev_info(dev->dev,
			 "ap dtim: requested period=%u, advertising 1 (no TBTT event to keep a countdown)\n",
			 s->dtim_period);
	dev->ap_dtim = 1;
	dev->ap_protected = s->privacy;
	/* The group queue is allocated here, before the first beacon is written, so the very
	 * first beacon goes out through the same build as every later one. Failing to get it
	 * is not fatal: ap_grp stays NULL, the TX path sends group frames as milestone 1 did,
	 * and the AP is degraded rather than broken — the direction that keeps the network up
	 * when 100 KB of ring cannot be had. */
	if (!dev->ap_grp)
		dev->ap_grp = kzalloc(sizeof(*dev->ap_grp), GFP_KERNEL);
	if (dev->ap_grp)
		rf_2a4m1_ap_ps_group_init(dev->ap_grp, 1);
	else
		dev_warn(dev->dev, "ap grp: no group queue (OOM); broadcast stays unbuffered\n");
	dev->ap_beacon_tim_len = 0;
	dev->ap_grp_tim_logged = 0;
	ret = rf_2a4m1_ap_load_beacon(dev, s->beacon.head, s->beacon.head_len,
				      s->beacon.tail, s->beacon.tail_len,
				      dev->ap_dtim);
	if (ret)
		return ret;
	interval = rf_2a4m1_ap_arm_timer(dev, s->beacon_interval);
	rf_2a4m1_reg_write(dev, MT_RX_FILTR_CFG, RF2A4M1_RX_FILTR_AP);
	dev->ap_ps_rx = 0;
	dev->ap_ps_pm = 0;
	dev->ap_ps_pspoll = 0;
	dev->ap_ps_null = 0;
	spin_lock_irqsave(&dev->ap_rxact_lock, flags);
	dev->ap_rxact_pos = 0;
	dev->ap_rxact_len = 0;
	dev->ap_rxact_total = 0;
	memset(dev->ap_rxact, 0, sizeof(dev->ap_rxact));
	spin_unlock_irqrestore(&dev->ap_rxact_lock, flags);
	rf_2a4m1_ap_ps_bind(dev);
	/* The four AP work items are initialised ONCE, in rf_2a4m1_usb_probe_setup() -- not
	 * here: re-INITing a work item from a runtime path can catch it while it is still
	 * pending. What IS per-start stays here (the txrec table, the tallies, the per-STA
	 * histograms): that is state, not initialisation. */
	dev->ap_ps_retry_left = 0;
	/* A fresh AP start is a fresh measurement: the tally that a run is judged on must
	 * not carry a previous start_ap's frames, and the tag table must not hold records
	 * whose WCIDs belong to stations that have since deauthed. */
	memset(dev->ap_txrec, 0, sizeof(dev->ap_txrec));
	dev->ap_txrec_next = 0;
	dev->ap_txrec_full = 0;
	dev->ap_txrec_stray = 0;
	dev->ap_txstat_folded = 0;
	dev->ap_txstat_logged = 0;
	/* Same reasoning for the Class-A instrument: the drop reasons and the per-station
	 * PS histogram describe the AP start they were measured under, and a second
	 * start_ap must not be judged on the frames the first one saw. */
	dev->ap_ps_drop_short = 0;
	dev->ap_ps_drop_nostation = 0;
	dev->ap_ps_drop_pm1_nostation = 0;
	dev->ap_arp_req_tx = 0;
	dev->ap_arp_rep_tx = 0;
	dev->ap_arp_req_rx = 0;
	dev->ap_arp_rep_rx = 0;
	dev->ap_arp_m2u = 0;
	dev->ap_arp_m2u_held = 0;
	dev->ap_arp_m2u_fail = 0;
	for (i = 0; i < RF_2A4M1_AP_STA_MAX; i++) {
		dev->ap_sta_assoc_jif[i] = 0;
		dev->ap_sta_pm_logged[i] = 0;
	}
	/* The ordering instrument is per AP start too: a run is judged on the submits it
	 * made, not on the ones a previous start_ap handed to the MAC. */
	dev->ap_pn_submits = 0;
	dev->ap_pn_backwards = 0;
	dev->ap_pn_repeat = 0;
	dev->ap_fold_mismatch = 0;
	dev->ap_fold_reattrib = 0;
	dev->ap_pn_logged = 0;
	for (i = 0; i < RF_2A4M1_AP_TXSTAT_WCID_N; i++) {
		dev->ap_pn_max_seq[i] = 0;
		dev->ap_pn_have[i] = false;
	}
	for (i = 0; i < RF_2A4M1_AP_TXSTAT_WCID_N; i++)
		rf_2a4m1_ap_txstat_init(&dev->ap_txstat[i]);
	/* ap_txstat_work is initialised at probe (see rf_2a4m1_usb_probe_setup); its first
	 * queue is the txrec drain above, which is guarded by a tag match, not by code order. */
	dev->ap_keyop_slot = -1;
	dev->ap_keyop_reg = 0;
	dev->ap_group_iv_key = 0xff;
	dev->ap_bcast_logged = false;
	/* Last: from here the TX path, rx_work and the status drain use everything above. */
	dev->ap_up = true;
	/* Read the retry configuration back instead of assuming the init table survived
	 * contact with the chip. MT_TX_STAT_FIFO_EXT is deliberately NOT read here: it pops on
	 * its own read, so an unpaired read outside the drain loop would misalign the FIFO
	 * pairing for the rest of the boot — its last word is captured in the drain instead.
	 * Process context: these are the sleeping vendor EP0 reads. */
	dev->ap_reg_tx_retry_cfg = rf_2a4m1_reg_read(dev, MT_TX_RETRY_CFG);
	dev->ap_reg_tx_rts_cfg = rf_2a4m1_reg_read(dev, MT_TX_RTS_CFG);
	dev->ap_reg_auto_rsp = rf_2a4m1_reg_read(dev, MT_AUTO_RSP_CFG);
	dev->ap_reg_read = dev->ap_reg_tx_retry_cfg != ~0u &&
			   dev->ap_reg_tx_rts_cfg != ~0u &&
			   dev->ap_reg_auto_rsp != ~0u;
	dev_info(dev->dev,
		 "ap mac regs: read=%d tx_retry_cfg=0x%08x(expect 0x47d01f0f) tx_rts_cfg=0x%08x(expect 0x01092b20) auto_rsp=0x%08x(expect 0x00000013) txstat_ext=%d\n",
		 dev->ap_reg_read, dev->ap_reg_tx_retry_cfg, dev->ap_reg_tx_rts_cfg,
		 dev->ap_reg_auto_rsp, rf2a4m1_txstat_ext);
	dev_info(dev->dev,
		 "ap start ch=%d beacon_len=%u intval=%d BCN_TIME_CFG=0x%08x RX_FILTR_CFG=0x%08x\n",
		 ch, dev->ap_beacon_len, interval,
		 rf_2a4m1_reg_read(dev, MT_BEACON_TIME_CFG),
		 rf_2a4m1_reg_read(dev, MT_RX_FILTR_CFG));
	{
		char *snap = kmalloc(1280, GFP_KERNEL);

		if (snap) {
			rf_2a4m1_ap_beacon_text(dev, snap, 1280);
			dev_info(dev->dev, "ap beacon\n%s", snap);
			kfree(snap);
		}
	}
	return 0;
}

int rf_2a4m1_ap_change_beacon(struct rf_2a4m1_dev *dev,
			      struct cfg80211_beacon_data *beacon)
{
	if (!dev || !dev->ap_up || !beacon)
		return -EINVAL;
	return rf_2a4m1_ap_load_beacon(dev, beacon->head, beacon->head_len,
				       beacon->tail, beacon->tail_len,
				       dev->ap_dtim);
}

int rf_2a4m1_ap_stop(struct rf_2a4m1_dev *dev)
{
	if (!dev || !dev->hw_inited)
		return -EINVAL;
	/* Under the lock: whoever holds it next sees the AP down and arms nothing. */
	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	dev->ap_up = false;
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	/* No beacon writer after this point, and no queued rewrite that would fire
	 * against a stopped AP or (worse) a later start_ap's slot. */
	cancel_work_sync(&dev->ap_tim_work);
	/* After the last rewrite: a rewrite ends by switching the beacon back on. */
	rf_2a4m1_reg_rmw(dev, MT_BEACON_TIME_CFG, MT_BEACON_TIME_CFG_MASK, 0);
	cancel_delayed_work_sync(&dev->ap_ps_retry_work);
	cancel_delayed_work_sync(&dev->ap_grp_dtim_work);
	cancel_delayed_work_sync(&dev->ap_txstat_work);
	/* The group queue belongs to a running AP: freed here (process context) so that a
	 * start_ap after a stop can never inherit frames whose listeners are gone, and so the
	 * AID-0 bit of the next AP starts from an empty queue rather than a stale one. */
	spin_lock_bh(&rf_2a4m1_ap_ps_lock);
	kfree(dev->ap_grp);
	dev->ap_grp = NULL;
	spin_unlock_bh(&rf_2a4m1_ap_ps_lock);
	spin_lock_bh(&dev->ap_airtime_lock);
	rf_2a4m1_airtime_sched_init(&dev->ap_airtime, 0);
	spin_unlock_bh(&dev->ap_airtime_lock);
	dev->ap_beacon_tim_len = 0;
	/* The next start_ap must rewrite the slot unconditionally: load_beacon skips a
	 * byte-identical template, and after a stop the RAM behind that judgement is no
	 * longer ours to assume. */
	dev->ap_beacon_ready = false;
	rf_2a4m1_ap_mgmt_tx_flush(dev);
	rf_2a4m1_wifi_ack_flush(dev);
	rf_2a4m1_ap_probe_done(dev, false);
	rf_2a4m1_ap_del_sta(dev, NULL);
	dev->ap_gtk_valid = false;
	rf_2a4m1_ap_clear_pmf(dev);
	WRITE_ONCE(dev->ap_isolate, false);
	rf_2a4m1_ap_lmac_init_defaults(&dev->ap_lmac);
	if (dev->hal.ops && dev->hal.ops->set_lower_mac)
		dev->hal.ops->set_lower_mac(&dev->hal, &dev->ap_lmac);
	spin_lock_bh(&dev->qos_map_lock);
	WRITE_ONCE(dev->qos_map_valid, false);
	spin_unlock_bh(&dev->qos_map_lock);
	rf_2a4m1_apply_rx_filter(dev, false);
	dev_info(dev->dev, "ap stop BCN_TIME_CFG=0x%08x\n",
		 rf_2a4m1_reg_read(dev, MT_BEACON_TIME_CFG));
	return 0;
}

static int rf_2a4m1_op_set_key(struct rf_2a4m1_hal *h, u8 slot,
			       const struct rf_2a4m1_key *k)
{
	struct rf_2a4m1_dev *dev = h->priv;

	(void)slot;
	if (dev->ndev && dev->ndev->ieee80211_ptr &&
	    rf_2a4m1_iftype_is_ap(dev->ndev->ieee80211_ptr->iftype))
		return rf_2a4m1_ap_set_key(dev, k);
	/*
	 * The MT7601U per-WCID HW crypto key table is programmed by
	 * rf_2a4m1_usb_install_hw_keys() at connect completion, from the keys the
	 * in-driver SME derived in its own 4-way (this FullMAC driver runs the
	 * handshake itself, so there is no wpa_supplicant .add_key here).  This op
	 * stays wired for the external-supplicant path (cfg80211 .add_key ->
	 * set_key): a pairwise CCMP key with a peer triggers the same HW install.
	 */
	if (k && k->type == 1 && k->cipher == MT_CIPHER_AES_CCMP &&
	    dev->sme.ptk_installed)
		rf_2a4m1_usb_install_hw_keys(dev);
	else
		dev_dbg(dev->dev, "set_key slot %u (cipher %u) - deferred to connect completion\n",
			slot, k ? k->cipher : 0);
	return 0;
}

static int rf_2a4m1_op_set_sta(struct rf_2a4m1_hal *h, u8 wcid,
			       const struct rf_2a4m1_sta_cfg *s)
{
	struct rf_2a4m1_dev *dev = h->priv;

	if (!dev->hw_inited || !s)
		return -ENODEV;
	/* Program the peer MAC into the WCID address CAM: the RX engine matches a
	 * Protected frame's TA against this to pick the per-STA key slot. */
	rf_2a4m1_reg_write(dev, MT_WCID_ADDR(wcid),
			   get_unaligned_le32(s->addr.a));
	rf_2a4m1_reg_write(dev, MT_WCID_ADDR(wcid) + 4,
			   (u32)s->addr.a[4] | ((u32)s->addr.a[5] << 8));
	return 0;
}

/*
 * mt7601u monitor filter. mt76_configure_filter (mt7601u/main.c) clears the
 * drop bit for each FIF flag mac80211 sets on a monitor iface
 * (FIF_OTHER_BSS, FIF_CONTROL, FIF_PSPOLL) and sets the drop bit for the
 * ones it does not (FIF_FCSFAIL, FIF_PLCPFAIL). Starting from the init.c
 * value, the bits that stay set are CRC, PHY, VER_ERR, DUP and RTS.
 * 0x1093 = BIT(0)|BIT(1)|BIT(4)|BIT(7)|BIT(12).
 */
#define RF2A4M1_RX_FILTR_MONITOR	0x1093u

void rf_2a4m1_ap_open_rx_filter(struct rf_2a4m1_dev *dev, u32 stypes)
{
	if (!dev)
		return;
	dev->ap_mgmt_stypes = stypes;
	if (!dev->hw_inited || !dev->ap_up)
		return;
	rf_2a4m1_reg_write(dev, MT_RX_FILTR_CFG, RF2A4M1_RX_FILTR_AP);
	dev_info(dev->dev,
		 "ap rx filter stypes=0x%08x RX_FILTR_CFG=0x%08x\n",
		 stypes, rf_2a4m1_reg_read(dev, MT_RX_FILTR_CFG));
}

static bool rf2a4m1_monitor_stealth = true;
module_param_named(monitor_stealth, rf2a4m1_monitor_stealth, bool, 0644);
MODULE_PARM_DESC(monitor_stealth,
		 "Disable hardware auto-ACK (MT_AUTO_RSP_CFG=0) in Monitor mode (default: Y)");

void rf_2a4m1_apply_rx_filter(struct rf_2a4m1_dev *dev, bool monitor)
{
	u32 cfg = monitor ? RF2A4M1_RX_FILTR_MONITOR : (u32)rf2a4m1_rx_filter;
	bool primary_mon, stealth;

	if (!dev || !dev->hw_inited)
		return;
	primary_mon = (!dev->ndev || !dev->ndev->ieee80211_ptr ||
		       dev->ndev->ieee80211_ptr->iftype ==
		       NL80211_IFTYPE_MONITOR);
	stealth = monitor && primary_mon && rf2a4m1_monitor_stealth;
	if (stealth) {
		if (!dev->auto_rsp_saved) {
			dev->saved_auto_rsp = rf_2a4m1_reg_read(dev, MT_AUTO_RSP_CFG);
			dev->auto_rsp_saved = true;
		}
		rf_2a4m1_reg_write(dev, MT_AUTO_RSP_CFG, 0);
	} else if (!stealth && dev->auto_rsp_saved) {
		rf_2a4m1_reg_write(dev, MT_AUTO_RSP_CFG, dev->saved_auto_rsp);
		dev->auto_rsp_saved = false;
	}
	rf_2a4m1_reg_write(dev, MT_RX_FILTR_CFG, cfg);
	dev_info(dev->dev, "rx filter %s: RX_FILTR_CFG=0x%08x stealth=%d\n",
		 monitor ? "monitor" : "iface", cfg, stealth ? 1 : 0);
}

/* MT_RX_FILTR_CFG (0x1400) drop bits (bit=1 drops the frame class in HW). */
#define MT_RX_FILTR_CFG_VER_ERR		BIT(4)
#define MT_RX_FILTR_CFG_CFACK		BIT(8)
#define MT_RX_FILTR_CFG_CFEND		BIT(9)
#define MT_RX_FILTR_CFG_ACK		BIT(10)
#define MT_RX_FILTR_CFG_CTS		BIT(11)
#define MT_RX_FILTR_CFG_RTS		BIT(12)
#define MT_RX_FILTR_CFG_PSPOLL		BIT(13)
#define MT_RX_FILTR_CFG_BA		BIT(14)
#define MT_RX_FILTR_CFG_BAR		BIT(15)
#define MT_RX_FILTR_CFG_CTRL_RSV	BIT(16)
/* Core hal.h pass_mask bits (HAL_RXF_CTRL=0x02, HAL_RXF_PROMISC=0x10). */
#define RF_2A4M1_PASS_CTRL		0x02u
#define RF_2A4M1_PASS_PROMISC		0x10u

static int rf_2a4m1_op_set_rx_filter(struct rf_2a4m1_hal *h, u32 pass_mask)
{
	struct rf_2a4m1_dev *dev = h->priv;
	u32 cfg = MT_RX_FILTR_CFG_CRC_ERR | MT_RX_FILTR_CFG_PHY_ERR;

	if (!dev->hw_inited)
		return -ENODEV;
	if (!(pass_mask & RF_2A4M1_PASS_PROMISC)) {
		cfg |= MT_RX_FILTR_CFG_VER_ERR;
		if (!(pass_mask & RF_2A4M1_PASS_CTRL)) {
			cfg |= MT_RX_FILTR_CFG_CFACK |
			       MT_RX_FILTR_CFG_CFEND |
			       MT_RX_FILTR_CFG_ACK |
			       MT_RX_FILTR_CFG_CTS |
			       MT_RX_FILTR_CFG_RTS |
			       MT_RX_FILTR_CFG_BA |
			       MT_RX_FILTR_CFG_BAR |
			       MT_RX_FILTR_CFG_CTRL_RSV;
			if (!dev->ap_up)
				cfg |= MT_RX_FILTR_CFG_PSPOLL;
		}
	}
	rf_2a4m1_reg_write(dev, MT_RX_FILTR_CFG, cfg);
	return 0;
}

static int rf_2a4m1_op_calibrate(struct rf_2a4m1_hal *h,
				 enum rf_2a4m1_hal_cal what)
{
	struct rf_2a4m1_dev *dev = h->priv;

	if (!dev->hw_inited)
		return -ENODEV;
	switch (what) {
	case RF_2A4M1_HAL_CAL_RF:
		return rf_2a4m1_mcu_calibrate(dev, MCU_CAL_R, 0);
	case RF_2A4M1_HAL_CAL_RX_DCOC:
		return rf_2a4m1_rxdc_cal(dev);
	case RF_2A4M1_HAL_CAL_TX_LO:
		return rf_2a4m1_mcu_calibrate(dev, MCU_CAL_LOFT, 0);
	case RF_2A4M1_HAL_CAL_ALL:
		return rf_2a4m1_init_cal(dev);
	default:
		/* RF_2A4M1_HAL_CAL_TEMP: temp_comp not ported */
		return 0;
	}
}

/* MT7601U WMM / EDCA per-AC timing registers (BE=0, BK=1, VI=2, VO=3). */
#define MT_WMM_AIFSN			0x0214
#define MT_WMM_CWMIN			0x0218
#define MT_WMM_CWMAX			0x021c
#define MT_WMM_TXOP_BASE		0x0220
#define MT_WMM_TXOP(_q)			(MT_WMM_TXOP_BASE + (((_q) / 2) << 2))
#define MT_EDCA_CFG_BASE		0x1300
#define MT_EDCA_CFG_AC(_q)		(MT_EDCA_CFG_BASE + ((_q) << 2))

static int rf_2a4m1_op_set_lower_mac(struct rf_2a4m1_hal *h,
				     const struct rf_2a4m1_lmac_cfg *cfg)
{
	/* core lmac_cfg.ac[] order is BK(0), BE(1), VI(2), VO(3);
	 * MT7601U HW EDCA queue order is BE(0), BK(1), VI(2), VO(3). */
	static const u8 ac_to_hwq[4] = { 1, 0, 2, 3 };
	struct rf_2a4m1_dev *dev = h->priv;
	u32 slot, aifsn_reg = 0, cwmin_reg = 0, cwmax_reg = 0;
	u32 txop_reg[2] = { 0, 0 };
	int i;

	if (!dev->hw_inited || !cfg)
		return -ENODEV;
	/* Slot time (backoff) + per-AC WMM/EDCA parameters. */
	slot = rf_2a4m1_reg_read(dev, MT_BKOFF_SLOT_CFG) & ~0xffu;
	rf_2a4m1_reg_write(dev, MT_BKOFF_SLOT_CFG, slot | (cfg->slot_us & 0xff));

	for (i = 0; i < 4; i++) {
		u8 hwq = ac_to_hwq[i];
		u32 aifsn = min_t(u32, cfg->ac[i].aifsn, 0x0fu);
		u32 cwmin = cfg->ac[i].cw_min ? min_t(u32, fls(cfg->ac[i].cw_min), 0x0fu) : 4u;
		u32 cwmax = cfg->ac[i].cw_max ? min_t(u32, fls(cfg->ac[i].cw_max), 0x0fu) : 10u;
		u32 txop  = min_t(u32, cfg->ac[i].txop, 0xffu);
		u32 edca  = txop | (aifsn << 8) | (cwmin << 12) | (cwmax << 16);

		rf_2a4m1_reg_write(dev, MT_EDCA_CFG_AC(hwq), edca);
		aifsn_reg |= aifsn << (hwq * 4);
		cwmin_reg |= cwmin << (hwq * 4);
		cwmax_reg |= cwmax << (hwq * 4);
		txop_reg[hwq >> 1] |= ((u32)cfg->ac[i].txop & 0xffffu) << ((hwq & 1) * 16);
	}
	rf_2a4m1_reg_write(dev, MT_WMM_AIFSN, aifsn_reg);
	rf_2a4m1_reg_write(dev, MT_WMM_CWMIN, cwmin_reg);
	rf_2a4m1_reg_write(dev, MT_WMM_CWMAX, cwmax_reg);
	rf_2a4m1_reg_write(dev, MT_WMM_TXOP(0), txop_reg[0]);
	rf_2a4m1_reg_write(dev, MT_WMM_TXOP(2), txop_reg[1]);
	return 0;
}

static const struct rf_2a4m1_hal_ops rf_2a4m1_usb_hal_ops = {
	.start		= rf_2a4m1_op_start,
	.stop		= rf_2a4m1_op_stop,
	.set_channel	= rf_2a4m1_op_set_channel,
	.tx		= rf_2a4m1_op_tx,
	.set_key	= rf_2a4m1_op_set_key,
	.set_sta	= rf_2a4m1_op_set_sta,
	.set_rx_filter	= rf_2a4m1_op_set_rx_filter,
	.calibrate	= rf_2a4m1_op_calibrate,
	.set_lower_mac	= rf_2a4m1_op_set_lower_mac,
};

/* Install the kernel USB HAL ops + the MT7601U capability descriptor into the
 * device's in-module HAL, so the core's hal_* wrappers dispatch to this file. */
void rf_2a4m1_usb_hal_init(struct rf_2a4m1_dev *dev)
{
	struct rf_2a4m1_hal *h = &dev->hal;

	memset(h, 0, sizeof(*h));
	h->ops  = &rf_2a4m1_usb_hal_ops;
	h->priv = dev;

	/* MT7601U: single-chip USB 802.11n 1T1R 2.4 GHz. */
	h->caps.max_gen	  = RF_2A4M1_HAL_GEN_HT;
	h->caps.bands	  = RF_2A4M1_HAL_BAND_2G4;
	h->caps.max_bw_mhz = 40;
	h->caps.tx_chains = 1;
	h->caps.rx_chains = 1;
	h->caps.max_mcs	  = 7;
	h->caps.n_links	  = 1;
	h->caps.operational	    = true;   /* the shipping datapath */
	h->caps.lower_mac_does_acks = true;
	h->caps.crypto_offload	    = true;
	h->caps.n_key_slots = 4;
	h->caps.n_sta_slots = 8;
}
