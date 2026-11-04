# SPDX-License-Identifier: GPL-2.0-only
# rf-2a4m1 — out-of-tree / DKMS build wiring.
#
# The module is built from two object sets: the kernel-facing code in src/ (module lifecycle,
# USB transport, cfg80211) and the protocol core in src/core/, whose object list comes from
# src/core/objects.mk. With the core absent, src/ still links against a weak-symbol floor that
# refuses every device at the identity handshake.

obj-m += rf-2a4m1.o

rf-2a4m1-y := \
	src/main.o \
	src/usb.o \
	src/usb_hal.o \
	src/cfg80211.o

# The protocol-core objects (src/core/rf_2a4m1_*.o). The fragment defines RF_2A4M1_CORE_OBJS
# (the object list) and RF_2A4M1_CORE_CFLAGS (-DRF_2A4M1_FREESTANDING, for a libc build).
include $(src)/src/core/objects.mk
rf-2a4m1-y += $(addprefix src/core/,$(RF_2A4M1_CORE_OBJS))
# Here the core compiles KERNEL-NATIVE: rf_2a4m1_core.h WITHOUT RF_2A4M1_FREESTANDING pulls
# <linux/types.h>/<linux/string.h> (uint8_t..uint64_t + memcpy from the kernel), the SAME type
# source as the rest of the module. A -nostdinc kernel build has no libc <stdint.h>, so
# RF_2A4M1_CORE_CFLAGS is deliberately NOT applied here.

ccflags-y += -I$(src)/src -I$(src)/src/core -I$(src)/src/compat
