# SPDX-License-Identifier: GPL-2.0-only
# rf-2a4m1 -- out-of-tree / DKMS build wiring.

obj-m += rf-2a4m1.o

rf-2a4m1-y := \
	src/main.o \
	src/usb.o \
	src/cfg80211.o

include $(src)/src/core/objects.mk
rf-2a4m1-y += $(addprefix src/core/,$(RF_2A4M1_CORE_OBJS))

ccflags-y += -std=gnu11
ccflags-y += -Wno-declaration-after-statement
ccflags-y += -I$(src)/src -I$(src)/src/core -I$(src)/src/compat
ccflags-y += -include $(src)/src/compat/compat.h
