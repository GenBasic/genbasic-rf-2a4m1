<!-- SPDX-License-Identifier: GPL-2.0-only -->

# `tests/` — build-time ship gates

Static, no-hardware gates that guard what a build or source mistake could ship. Each builds the
module against a kernel and asserts an invariant; they run in the `ci/` build matrix and locally.

| Gate | Asserts |
|---|---|
| [`test-symbols.sh`](test-symbols.sh) | Every defined symbol in `rf-2a4m1.ko` is `rf_2a4m1_` / `RF_2A4M1_` / `rf2a4m1_`-namespaced (or a compiler/kernel artifact), so the module exports no un-prefixed name that could collide with another module at link. |
| [`test-modinfo.sh`](test-modinfo.sh) | `license == GPL` (the load-time enforced invariant) and `firmware == rf-2a4m1/rf-2a4m1.bin`, so the module never requests some other adapter's image. |
| [`test-compile-matrix.sh`](test-compile-matrix.sh) | The module builds against EVERY kernel-headers tree present (`/lib/modules/*/build`), not just the running one — catches cfg80211/USB API drift a single-kernel build would miss. |

Run a gate: `bash tests/<gate>.sh [KDIR]` (KDIR default `/lib/modules/$(uname -r)/build`; the
matrix sweeps all installed headers trees when given no args).
