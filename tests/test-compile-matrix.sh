#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
#
# test-compile-matrix.sh — cross-kernel compile gate (D3).
#
# The driver is architecture-independent GPL source compiled per-kernel by DKMS, so it must build
# against every supported kernel's headers, not just the running one. This gate compiles the module
# against each kernel-headers tree it finds and fails if ANY build errors — catching cfg80211 / USB
# API drift (a struct field renamed, an op signature changed) that a single-kernel build would miss.
# The per-kernel compat shims live in src/compat/ (keyed by LINUX_VERSION_CODE).
#
# By default it sweeps every /lib/modules/*/build present; pass explicit KDIRs to restrict.
# Usage: test-compile-matrix.sh [KDIR ...]
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly here
repo="$(cd "${here}/.." && pwd)"
readonly repo

die() { printf 'test-compile-matrix: FAIL: %s\n' "$*" >&2; exit 1; }

kdirs=("$@")
if [ "${#kdirs[@]}" -eq 0 ]; then
	# Only real headers trees (a build/ symlink with a Makefile), newest first is irrelevant here.
	for d in /lib/modules/*/build; do
		[ -f "${d}/Makefile" ] && kdirs+=("${d}")
	done
fi
[ "${#kdirs[@]}" -gt 0 ] || die "no kernel-headers trees found (pass KDIRs, or install linux-headers-*)"

fail=0
built=0
for kdir in "${kdirs[@]}"; do
	kver="$(basename "$(dirname "${kdir}")")"
	log="$(mktemp)"
	# Clean per-kernel so a stale .o from another kernel can never mask a break.
	make -C "${kdir}" M="${repo}" clean >/dev/null 2>&1 || true
	if make -C "${kdir}" M="${repo}" modules >"${log}" 2>&1; then
		printf '  %-24s OK\n' "${kver}"
		built=$((built + 1))
	else
		printf '  %-24s FAIL\n' "${kver}"
		grep -E "error:" "${log}" | sed 's/^/      /' | head -8
		fail=1
	fi
	rm -f "${log}"
done
make -C "${kdirs[0]}" M="${repo}" clean >/dev/null 2>&1 || true

[ "${fail}" -eq 0 ] || die "the module failed to build against ${fail} kernel(s) above"
printf 'test-compile-matrix: PASS — built against %d kernel(s)\n' "${built}"
