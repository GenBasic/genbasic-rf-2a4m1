#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
#
# test-symbols.sh — namespace / symbol-allowlist ship gate.
#
# Every identifier in the rf-2a4m1 core is in the rf_2a4m1_ / RF_2A4M1_ namespace, and the
# kernel-facing code in src/ is rf2a4m1_-prefixed. This gate builds the module and asserts that
# EVERY defined symbol in the .ko is either in that namespace or a known compiler/kernel artifact,
# so a generic name (sme_*, fw_*, aes_*, a helper like wr_le16, or an un-namespaced enum constant
# such as FW_RULE_ACT_WAKE) can never reach the module's global symbol table and collide with
# another module at link. A single un-prefixed symbol fails the gate.
#
# Usage: test-symbols.sh [KDIR]   (KDIR default: /lib/modules/$(uname -r)/build)
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly here
repo="$(cd "${here}/.." && pwd)"
readonly repo
KDIR="${1:-/lib/modules/$(uname -r)/build}"
readonly KDIR
NM="${NM:-nm}"

die() { printf 'test-symbols: FAIL: %s\n' "$*" >&2; exit 1; }

[ -d "${KDIR}" ] || die "kernel build dir not found: ${KDIR} (set KDIR=…)"

# 1. Build the module (out-of-tree; the core builds kernel-native, the glue is rf2a4m1_-prefixed).
make -C "${KDIR}" M="${repo}" modules >/dev/null || die "module build failed"
ko="${repo}/rf-2a4m1.ko"
[ -f "${ko}" ] || die "no ${ko} produced"

# 2. Every GLOBAL (external-linkage) defined symbol must match the allowlist. A "leak" is a symbol
#    with EXTERNAL linkage — those are what collide at link and pollute the public module; nm marks
#    them with an UPPERCASE code (T/D/B/R/C). Local statics (lowercase t/d/b/r) are file-scoped and
#    can never collide, so they are exempt (a file-scoped helper may legitimately use a
#    recognizable name like the mt76 mt_wr/mt_rr register idiom). Undefined (U) refs are kernel
#    imports, also exempt. The allowlist for globals:
#      rf_2a4m1_ / RF_2A4M1_ / rf2a4m1_   — this module's namespace
#      __ / .L / _note / orc_             — compiler + kernel-build metadata (this_module, ORC, labels)
#      {init,cleanup}_module              — the module entry points (module_usb_driver)
allow='^(rf_2a4m1_|rf2a4m1_|RF_2A4M1_|__|\.L|_note|orc_|init_module|cleanup_module)'
leaks="$("${NM}" "${ko}" | awk '$2 ~ /^[TDBRC]$/ {print $3}' | grep -vE "${allow}" || true)"

if [ -n "${leaks}" ]; then
	printf 'test-symbols: FAIL — %d un-namespaced symbol(s) leaked into rf-2a4m1.ko:\n' \
		"$(printf '%s\n' "${leaks}" | grep -c .)"
	printf '%s\n' "${leaks}" | sed 's/^/  /'
	exit 1
fi

printf 'test-symbols: PASS — every defined symbol is rf_2a4m1_/RF_2A4M1_/rf2a4m1_-namespaced (%s)\n' \
	"$(basename "${ko}")"
