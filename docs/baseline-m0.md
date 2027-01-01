# VAPOR M0 Baseline Report

Captured prior to the Sapphire 2.0 native build migration (M1). All golden fixtures live under [tests/baseline/](file:///home/sky/projects/vapor/tests/baseline/) and are used as differential regression gates for M1+.

## 1. Environment & Reference Revisions

| Component | Value |
| --- | --- |
| VAPOR reference commit | `4949619c2f787c31e7828238ef037e8078bd2a44` (core code at `6da2a6a087fa84ff006e29f2c294f19a712e93c0`) |
| Legacy Sapphire compiler (M0 reproduction) | `sapphire 0.29.0 (dev)` from tag `v0.30.0` (`2f36fa19`, `bootstrap/sapphire-aapcs64`, blake3 `88ce7acfff2982cb1e4ae91be9db150dd1331d973f2346feffdf304ef132551a`) |
| Legacy stdlib matching `6da2a6a` | Sapphire commit `bcf0cbea` (2026-12-16, pre-strict-TOML-i64 `std/toml.asm`) |
| Target Sapphire 2.x toolchain (for M1) | `sapphire 2.1.0 (dev)` (`v2.1.0-3-g4cc48565`, blake3 `c7263eee0a0841eda8aab7e2abf9a7332270f33628bcdd352407c4f9aaf8a7b6`, stdlib `1.1.0` merkle `17cdf0f5c8ff677335f07a4745e1a9da54a7d131f2d25c492a892c7df2f3ddf1`); `v2.0.0` tag also available |
| Host OS / CPU | Linux `6.18.64.2-microsoft-standard-WSL2` `aarch64` (12 CPUs) |
| Host C compiler | `cc (GCC) 14.4.1 20260724 (Red Hat 14.4.1-5)` |
| Cross-arch runner | Native `aarch64` + `/usr/local/bin/qemu-x86_64` for `sysv_x64` |
| Multiwire (`../multiwire`) | `42c555fca343fbf5317dd0ce701a2c3e6e0d64be` (live `src/*.hydro` staged with canonical Sapphire 2.1 `std/*.hydro` imports; `../multiwire` left unmodified) |

### Reproducing the Legacy M0 Build

The legacy `.asm` companions at `4949619` import `std/mem.asm` and `std/toml.asm`, which were retired in Sapphire 2.0. To reproduce the legacy build outside the M1 default path:

```sh
git -C /home/sky/projects/sapphire worktree add --detach /tmp/sapphire-v0.30.0 v0.30.0
git -C /home/sky/projects/sapphire worktree add --detach /tmp/sapphire-bcf0cbea bcf0cbea
SAP=/tmp/sapphire-v0.30.0/bootstrap/sapphire-aapcs64
SINC=/tmp/sapphire-bcf0cbea
$SAP check --target sysv_x64,aapcs64,darwin_a64 --contracts -S $SINC/std tests/host_test.asm
$SAP build --target aapcs64  -S $SINC/std -o build/m0_legacy/vapor_test_arm64 tests/host_test.asm
$SAP build --target sysv_x64 -S $SINC/std -o build/m0_legacy/vapor_test_x64   tests/host_test.asm
```

## 2. Target Execution Matrix

| Target / Suite | `sysv_x64` (QEMU) | `aapcs64` (Native) | `darwin_a64` | Notes |
| --- | --- | --- | --- | --- |
| `check` (all 5 roots, `--contracts`) | PASS (0 violated) | PASS (0 violated) | PASS (static contract check only) | 277 proven on `vapor_host.asm`; 0 findings |
| `host_test` (9 core suites) | PASS (`0xAFBFCD2E300DC1F3`) | PASS (`0xAFBFCD2E300DC1F3`) | N/A (no macOS runner) | Bit-identical stdout & `TRACE_HASH` |
| `lib` + `test-c` (`libvapor.a` & `libvapor.so`, C1..C6) | Build PASS (`vapor_c_x64.o`, 0 undefined syms) | PASS (static + shared, C1..C6) | N/A | 47 `STB_GLOBAL` `vapor_*` symbols identical across x64 & arm64 |
| `cli` + `test-cli` (`self-test`, 3 examples, `shrink`) | PASS | PASS | N/A | Bit-identical outputs on all 5 commands |
| `exe` (`vapor_smoke_*.exe`) | PASS (43,306 B) | PASS (43,306 B) | N/A | Freestanding EXE1 |
| `test-multiwire` (6 encrypted MWR1 tests) | PASS (`0xBA1D5603EBE6DEF6`) | PASS (`0xBA1D5603EBE6DEF6`) | PASS (static contract check only) | 288 proven, 0 violated, 0 unproven, 0 findings across all 3 ABIs; bit-identical stdout & `TRACE_HASH` (recorded in [m0_multiwire_baseline.json](file:///home/sky/projects/vapor/tests/baseline/m0_multiwire_baseline.json)) |

## 3. Contractual Behavior vs. Known M0 Defects

### Contractual Behavior (Frozen in [m0_golden.json](file:///home/sky/projects/vapor/tests/baseline/m0_golden.json))
- **PRNG & Hashing:** `vapor_rng_seed`, `vapor_rng_derive` across all 6 `VAPOR_DOMAIN_*` constants, `vapor_rng_range` edge bounds (`0`, `1`, `2`, `7`, `100`, `UINT64_MAX`), `vapor_hash_mix_u64`, and `vapor_hash_bytes`.
- **Move Catalog:** All 18 moves (`1..12` causes + `101..106` cures), canonical names, `Aromatherapy` -> `HealBell` alias, case-insensitive lookup, `is_cause`/`is_cure` predicates, and derived `move_seed` formula.
- **Same-Step Tie-Breaking:** Moves sharing `at_step` are ordered by `(order_idx, original_array_index)` — verified `[102, 103, 100, 101]` (`0x895cb41f4eff370c`).
- **Step Boundaries:**
  - `steps = 0`: succeeds with `steps_run = 0`, `final_now_ns = 0`, `trace_hash = 0x5f5ad7b13c10a37b`.
  - Simultaneous expiry & replacement at exact expiry step (`step 1 + duration 3 == step 4`): replacement wins (`final_drop_pct = 80`, `events_processed = 1`).
  - Zero-delay & final-drain events: `schedule_event(delay=0)` schedules at `now_ns`, `peek_ns` returns `0`, `pop_event` pops it; scheduling a zero-delay event and a final-drain event at `steps * step_dt_ns` (`5000000 ns`) during step 0 processes both (`events_processed = 2`, `final_now_ns = 5000000`, `trace_hash = 0x0d606b435687e159`).
  - Saturated time: `now_ns` saturates cleanly at `0xFFFFFFFFFFFFFFFF` without wrapping.
  - First-failure ordering: lowest-registered failing capability wins (`cap 201`, `fail_inv_code = 111`, `fail_step = 3`, `steps_run = 4`).
  - Null callbacks: `CAP_KIND_CUSTOM` with all-zero function pointers executes safely as no-ops.
- **Shrinking with Alternate Reachable Failure:** 24-move schedule with primary 2-move failure (`777`) and alternate 1-move failure (`888`) shrinks to 2 moves preserving `777`, reparses (`rc = 0`), and double-replays identically (`0x87682ec649a2fb43`).

### Known M0 Defects (Recorded Separately)
1. **TOML v1.0 `u64` `move_seed` round-trip defect with `std/toml` >= 2026-12-21 (`41f03fd`):** `src/scenario.hydro:format_toml` emits `move_seed` with `fw_u64`. When bit 63 is set (`> INT64_MAX`), strict TOML v1.0 parsers (Sapphire `v0.30.0`, `v2.0.0`, `v2.1.0`) reject the decimal literal, causing `test_core` #7/#8 and `c_api_test` C4 to fail when linked against `v0.30.0` `std/toml.asm` (they pass against `bcf0cbea` `std/toml.asm`).
2. **Global `cure_gen` invalidation:** `HealBell`/`Aromatherapy` bumps a global `cure_gen` that can invalidate unrelated pending expiries (tracked for M2).
3. **Quadratic same-step move scan:** `engine_run_steps` scans the full move slice per step (tracked for M2).
4. **Makefile x86-64 host assumption:** Legacy `Makefile` hardcoded `$(HOME)/Projects/sapphire` and built `libvapor.a` from `vapor_c_x64.o` even on `aarch64` hosts.

## 4. ABI & Artifact Inventory

- **Structs:** All 18 public structs, sizes, alignments, and field offsets frozen in [m0_golden.json](file:///home/sky/projects/vapor/tests/baseline/m0_golden.json) (`abi.structs`).
- **Exported C symbols:** 47 `STB_GLOBAL` `vapor_*` symbols frozen in [m0_symbols_arm64.txt](file:///home/sky/projects/vapor/tests/baseline/m0_symbols_arm64.txt) and [m0_symbols_x64.txt](file:///home/sky/projects/vapor/tests/baseline/m0_symbols_x64.txt) (0 undefined symbols).
- **Code & Binary Sizes (M0 legacy):**
  - `vapor_c_arm64.o`: `text = 66,654 B`, `data = 0`, `bss = 0`
  - `vapor_c_x64.o`: `text = 71,853 B`, `data = 0`, `bss = 0`
  - `libvapor.a`: `84,464 B` · `libvapor.so`: `146,904 B`
  - `vapor_arm64`: `102,400 B` · `vapor_x64`: `110,592 B`
  - `vapor_test_arm64`: `90,112 B` · `vapor_test_x64`: `98,304 B`
  - `vapor_smoke_arm64.exe` / `vapor_smoke_x64.exe`: `43,306 B` each

## 5. Performance Baseline (Native `aarch64`, GCC 14.4.1 `-O2`, 3 warmups / 15 reps)

Full machine-readable measurements in [m0_benchmarks.json](file:///home/sky/projects/vapor/tests/baseline/m0_benchmarks.json):

| Workload | Size | Median | IQR | Throughput | Peak Caller Storage | Trace Hash |
| --- | --- | --- | --- | --- | --- | --- |
| `sparse_steps` | 2000 steps, 4 moves | 84.0 µs | 0.2 µs | 23.81M steps/s | 1,504 B | `0x1af7424a7ce210ea` |
| `dense_same_step_moves` | 100 steps, 64 moves | 17.6 µs | 0.1 µs | 5.68M steps/s | 4,352 B | `0x09fb592aeda7ade2` |
| `pending_events` | 200 steps, 256 events | 53.7 µs | 0.2 µs | 3.72M steps/s | 16,880 B | `0x1554a069412e1c11` |
| `packet_backlog` | 200 steps, 128 pkts | 105.7 µs | 0.5 µs | 1.89M steps/s | 19,384 B | `0xd387e252b7fd4ea1` |
| `storage_compaction` | 200 steps, 20 moves | 2,380.6 µs | 243.9 µs | 84.0k steps/s | 3,000 B | `0xe45fb8f53d0e9017` |
| `shrinking` | 36->2 moves (79 replays) | 147.4 µs | 0.6 µs | 6,784 shrinks/s | 7,376 B | `0x0f8518711b174138` |

- **CLI `self-test` wall time:** native `aarch64` `11.7 ms` vs emulated `qemu-x86_64` `66.1 ms` (~5.6x QEMU overhead).
