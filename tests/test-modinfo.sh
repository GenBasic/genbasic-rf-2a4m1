#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
#
# test-modinfo.sh — module-invariant ship gate.
#
# Asserts the two invariants a broken build or a regression could silently violate:
#   1. license == GPL. The driver is all-GPL source (no linked proprietary object); the modinfo
#      license string is what the kernel enforces at load (a non-GPL string taints + blocks GPL-only
#      symbol use). This must never drift.
#   2. firmware == rf-2a4m1/rf-2a4m1.bin. The adapter runs the GenBasic image and nothing else, so a
#      MODULE_FIRMWARE line naming some other adapter's image would make the driver request a blob it
#      cannot operate on. The gate fails hard if the firmware path is another image or missing.
# Also reports depends (expects usbcore + cfg80211).
#
# Usage: test-modinfo.sh [KDIR]   (KDIR default: /lib/modules/$(uname -r)/build)
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly here
repo="$(cd "${here}/.." && pwd)"
readonly repo
KDIR="${1:-/lib/modules/$(uname -r)/build}"
readonly KDIR
MODINFO="${MODINFO:-modinfo}"

die() { printf 'test-modinfo: FAIL: %s\n' "$*" >&2; exit 1; }

[ -d "${KDIR}" ] || die "kernel build dir not found: ${KDIR} (set KDIR=…)"

make -C "${KDIR}" M="${repo}" modules >/dev/null || die "module build failed"
ko="${repo}/rf-2a4m1.ko"
[ -f "${ko}" ] || die "no ${ko} produced"

license="$("${MODINFO}" -F license "${ko}")"
firmware="$("${MODINFO}" -F firmware "${ko}")"
depends="$("${MODINFO}" -F depends "${ko}")"

[ "${license}" = "GPL" ] || die "license is '${license}', must be 'GPL' (all-GPL source invariant)"

case "${firmware}" in
	mt7601u*|*/mt7601u*) die "firmware '${firmware}' belongs to another adapter — this driver must load rf-2a4m1/rf-2a4m1.bin";;
	rf-2a4m1/rf-2a4m1.bin) : ;;
	"") die "no firmware declared — the driver must request rf-2a4m1/rf-2a4m1.bin";;
	*) die "firmware '${firmware}' is not the expected rf-2a4m1/rf-2a4m1.bin";;
esac

printf 'test-modinfo: PASS — license=GPL, firmware=%s, depends=%s\n' \
	"${firmware}" "${depends}"
