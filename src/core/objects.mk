# SPDX-License-Identifier: GPL-2.0
#
# rf-2a4m1 -- GPL Wi-Fi driver for MediaTek MT7601U USB silicon.
# Core object list + build flags (Kbuild fragment).
#
# This file is machine-generated. Do not hand-edit.
#
# Compile the core objects below with $(RF_2A4M1_CORE_CFLAGS). The
# kernel glue includes rf_2a4m1_core.h without RF_2A4M1_FREESTANDING,
# so the header pulls <linux/types.h> + <linux/string.h> instead.

RF_2A4M1_CORE_OBJS := \
	rf_2a4m1_core.o \
	rf_2a4m1_crypto.o \
	rf_2a4m1_ht.o \
	rf_2a4m1_pmf.o \
	rf_2a4m1_qos.o \
	rf_2a4m1_roam.o \
	rf_2a4m1_sme.o \
	rf_2a4m1_tdls.o \
	rf_2a4m1_usb_hal.o

RF_2A4M1_CORE_CFLAGS := -DRF_2A4M1_FREESTANDING
