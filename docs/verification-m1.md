# VAPOR M1 Verification & Sapphire 2.0/2.1 Migration Report

## 1. Toolchain Qualification

| Toolchain | Revision / Blake3 | Status |
| --- | --- | --- |
| Sapphire `v2.0.0` (compatibility baseline) | `3c2b6eab` · blake3 `9e555618a395955beaf14c1d48f733690688de29052ffcc1038d7f9180998bba` | **PASS** — `check`, `test`, `lib`, `test-c`, `cli`, `test-cli`, `test-baseline`, `exe` (0 violated, 0 findings, 100% M0 golden parity) |
| Sapphire `v2.1.0` (development toolchain) | `v2.1.0-3-g4cc48565` · blake3 `c7263eee0a0841eda8aab7e2abf9a7332270f33628bcdd352407c4f9aaf8a7b6` | **PASS** — `make all` clean, cached, `--no-cache`, transitive depfile rebuild, `sapphire inspect plan/cost/api`, `sapphire prove` |

- **External `hydro` binary:** Eliminated. All `.hydro` sources are lowered in-process (`hydro_frontend: embedded (in-process)`, `lowering_mode: direct`).
- **Generated `.asm` companions:** All 11 tracked generated `.asm` files removed (`vapor/{types,net,storage,clock,coverage,engine,scenario}.asm`, `c_api/c_api.asm`, `cli/vapor_cli.asm`, `tests/test_core.asm`, `tests/multiwire_vapor_test.asm`).

## 2. Retained Handwritten Assembly Inventory

| File | Role | Why Retained |
| --- | --- | --- |
| `vapor/dispatch.asm` | Portable indirect callback trampolines (`call_*`) | NULL-safe, zero `if_arch`, `stack peak = 8 B` (`sysv_x64`) / `16 B` (`aapcs64`) vs `56 B` / `48 B` for Hydro typed callback prototype (7x / 3x smaller stack). |
| `vapor/kernel.asm` | Minimal kernel region facade | Emits `dispatch`, `types`, `net`, `storage`, `clock`, `engine` without claiming `std/mem` or `std/toml`, enabling multi-package composition. |
| `vapor/coverage_layer.asm` | Optional coverage layer facade | Emits `coverage.text` independently. |
| `vapor/scenario_layer.asm` | Optional scenario layer facade | Emits `scenario.text` and `scenario.rodata` without claiming `std/toml`. |
| `vapor/lib.asm` | Batteries-included umbrella | Composes `std/mem.hydro`, `std/toml.hydro`, `kernel`, `coverage_layer`, `scenario_layer`. |
| `c_api/c_abi.asm` | ELF64 C ABI object root (`--emit obj --prune`) | Zero-byte `alias` + `export ... function` over `c_api/c_api.hydro` while emitting `vapor.rodata`, `vapor.text`, `capi.text`. Hydro `export "c"` prototype verified 0 relocs / clean `T` symbols, but `.hydro` roots cannot directly `emit` `.asm` facade regions yet. |
| `cli/host_io.asm` | Cross-OS freestanding syscalls | Direct OS I/O, FS, and process primitives across `sysv_x64`, `aapcs64`, `darwin_a64`. |
| `cli/vapor_host.asm` | Freestanding CLI executable spine | ELF64 / Mach-O entry point, W^X headers, PC-relative callback table init. |
| `tests/host_test.asm`, `tests/exe_smoke.asm`, `tests/compose_sibling_test.asm`, `tests/multiwire_vapor_host.asm` | Test & EXE1 host spines | Freestanding binary / EXE1 harnesses. |

## 3. Verification & Proof Classification

### Proven (`sapphire check --contracts` & `sapphire prove`)
- **`make check` (`sysv_x64`, `aapcs64`, `darwin_a64`):** 8,312 proven across 13 roots and three targets; 0 violated, unproven or findings. Selected per-target counts:
  - `tests/exe_smoke.asm`: **89 proven**, 0 violated, 0 unproven, 0 findings.
  - `tests/compose_sibling_test.asm`: **6 proven**, 0 violated, 0 unproven, 0 findings (proves `vapor/kernel.asm` + `vapor/coverage_layer.asm` compose with a sibling package using `std/mem.hydro` without duplicate region emission).
  - `tests/host_test.asm`: **388 proven** (`sysv_x64`/`aapcs64`), **387 proven** (`darwin_a64`), 0 violated, 0 unproven, 0 findings.
  - `c_api/c_abi.asm`: **200 proven**, 0 violated, 0 unproven, 0 findings.
  - `c_api/gengar_abi.asm`: **939 proven**, 0 violated, 0 unproven, 0 findings.
  - `cli/vapor_host.asm`: **332 proven**, 0 violated, 0 unproven, 0 findings.
- **Resource & Effect Contracts (`allocations none`, `syscalls none`, `calls none`):**
  - Verified across `src/types.hydro`, `src/clock.hydro`, `src/coverage.hydro`, `src/storage.hydro`, non-callback paths of `src/net.hydro` & `src/engine.hydro`, and pure helpers in `src/scenario.hydro`.
- **Compile-Time Span Bounds Proofs:**
  - `hash_bytes_span(data: []const u8)` in `src/types.hydro`, and `span_eq_bytes` / `norm_eq_lower_span` in `src/scenario.hydro` use `[]const u8` spans with compile-time bounds-proof elimination.

### Functional proofs and translation validation

Run `bash scripts/verify_proofs.sh` with Sapphire 2.1.0 (embedded Unown `de40a0d3`; set `SAPPHIRE` to override the binary). The script checks the named inventory on `sysv_x64` and `aapcs64` without cached proofs. It rejects missing results, violations and unexpected diagnostics.

| Source | Proven Hydro leaves | Property |
| --- | --- | --- |
| `src/types.hydro` | `sat_add_u32`, `sat_add_u64`, `sat_add_i64`, `sat_add_u64_i64` | Exact sum or endpoint clamp; direction follows the addend, including `INT64_MIN`. |
| `src/clock_v2.hydro` | `clock_v2_clamp_mono` | Maximum of raw and previous readings. |
| `src/kernel.hydro` | `event_heap_parent`, `event_heap_left`, `event_heap_right`, `event_heap_pos_valid` | Parent decreases for nonzero positions; widened children increase for u32 positions; valid candidates fit below count before narrowing. |
| `src/kernel.hydro` | `make_event_handle`, `event_handle_slot`, `event_handle_gen` | Exact low slot and high generation halves. |
| `src/types.hydro` | `buf_range_valid`, `buf_ranges_disjoint` | Representable exclusive ends; valid half-open intervals may touch, and empty intervals overlap nothing. Wrapping ranges are rejected. |
| `src/storage_v2.hydro` | `storage_v2_flush_flags`, `storage_v2_crash_entry_flags` | Flush sets durable and clears dirty. Crash clears dirty/volatile and retains durability. Strict adds no durability; reordered persists even dirty ordinals; partial persists nonempty dirty prefixes with the partial bit. |

These are leaf contracts, not proofs of heap loops, caller allocations, clock drift arithmetic or durable payloads. `tests/prove_transval.asm` independently validates `tv_sat_add`, `tv_heap_left`, `tv_copy_disjoint` (one 8-byte copy with declared reads, writes and disjoint slices, preserving the source), and `tv_flush_flags`. They do not validate the Hydro machine code.

| Check | PROVEN | UNPROVEN |
| --- | ---: | ---: |
| Functional, `tests/host_test.asm` (13 leaves per target) | 26 | 0 |
| Functional, `c_api/gengar_abi.asm --emit obj` | 0 | 32 |
| Functional, `examples/custom_kv_host.asm` (all 16 leaves) | 32 | 0 |
| Hydro `--opt-equiv safe` (none vs safe) | 32 | 0 |
| Hydro `--equiv` (one ABI pair per leaf) | 16 | 0 |
| Hydro `--trans-val` | 0 | 32 |
| Portable `--check-mem` | 8 | 0 |
| Portable `--check-mem --trans-val` | 8 | 0 |
| **Total checks, not unique routines** | **122** | **64** |

**BOUNDED: 0. Violated: 0. TRUSTED: 0 solver results; 2 external boundaries below.** The 20 distinct proven routines are counted again for each root, mode and target as applicable. The separate `make check` counts are not included.

### Unproven / Tooling Boundaries

- The C object root reports `routine label not found` for all 16 leaves on both targets. The executable `examples/custom_kv_host.asm` emits the same `gengar/lib.asm` and is required to pass functional and equivalence checks. This does not prove the object root.
- The executable root reports `IrPlannedCost has no pre-optimization IrFunc` for each Hydro `--trans-val` selection. Neither optimizer nor cross-architecture equivalence substitutes for source-to-machine validation.

`make test`, `make test-c`, `make test-gengar`, `make test-m3` and `make test-baseline` passed, including byte-identical M0 JSON and 47/47 exported M0 C symbols.

### Explicit Trust Boundaries (`[TRUSTED]` / External)
- **External user callbacks (`vapor/dispatch.asm`, `net_step` -> `call_net_deliver`, `engine.cap_dispatch_*`):** Indirect calls into caller-supplied C/Hydro/Go/Rust callbacks are outside `allocations none` / `syscalls none` and are bounded by explicit `cb_*` ABI contracts.
- **Host OS syscalls (`cli/host_io.asm`, `cli/vapor_host.asm`):** Confined strictly to the CLI host layer, never reachable from the simulation kernel or `libvapor`.

## 4. `sapphire inspect cost` Audit (`sysv_x64`)

Raw column order from `sapphire inspect cost`: `target routine code_bytes stack_peak stack_net saves spills calls syscalls allocations abi budget`.

| Routine | Code (B) | Stack Peak (B) | Stack Net | Saves | Spills | Calls | Syscalls | Allocations | ABI / Budget |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :---: |
| `sat_add_u64` | 39 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | proven / proven |
| `rng_next_u64` | 249 | 16 | 0 | 0 | 1 | 0 | 0 | 0 | proven / proven |
| `hash_bytes_span` | 86 | 40 | 0 | 0 | 3 | 1 | 0 | 0 | proven / proven |
| `call_apply_move` | 29 | 8 | 0 | 0 | 0 | 1 | 1* | 1* | proven / proven |
| `clock_now_ns` | 112 | 88 | 0 | 1 | 2 | 1 | 0 | 0 | proven / proven |
| `net_send` | 165 | 352 | 0 | 5 | 4 | 0 | 0 | 0 | proven / proven |
| `net_step` | 211 | 168 | 0 | 4 | 1 | 1 | 0 | 0 | proven / proven |
| `storage_put` | 714 | 248 | 0 | 5 | 6 | 5 | 0 | 0 | proven / proven |
| `storage_sync` | 182 | 232 | 0 | 5 | 0 | 0 | 0 | 0 | proven / proven |
| `engine_schedule_event` | 302 | 136 | 0 | 3 | 2 | 2 | 0 | 0 | proven / proven |
| `engine_pop_event` | 202 | 184 | 0 | 5 | 1 | 0 | 0 | 0 | proven / proven |
| `engine_run_steps` | 342 | 200 | 0 | 5 | 8 | 4 | 0 | 0 | proven / proven |

*\*Note: `call_apply_move` invokes an indirect user callback (`invoke_ind`), conservatively flagged as a potential syscall/allocation trust boundary.*

## 5. TOML v1.0 Signed-Integer Compatibility Note

- In M1, `src/scenario.hydro:scenario_format_toml` formats `cfg.seed` and `mv.move_seed` with `fw_i64` (two's-complement signed 64-bit decimal) instead of `fw_u64`.
- For values `<= INT64_MAX`, output is byte-for-byte identical to M0; for values with bit 63 set (`>= 2^63`), emitted `repro.toml` uses a valid TOML v1.0 signed `i64` literal which `scenario_parse_toml` casts back via `ev.int_val as u64`, preserving exact 64-bit seed identity under strict TOML v1.0 parsers (`std/toml.hydro`).
- This resolves Known M0 Defect #1 recorded in [docs/baseline-m0.md](docs/baseline-m0.md).

## 6. M0 vs. M1 Regression, Size & Performance Comparison

- **Golden JSON parity:** `diff -u tests/baseline/m0_golden.json build/current_golden.json` — **0 diffs** (100% bit-for-bit match across ABI, PRNG, moves, boundaries, 20-seed sweep, and shrinking).
- **Exported C symbols:** **47/47 `STB_GLOBAL` `vapor_*` symbols** identical on `aapcs64` and `sysv_x64`; **0 undefined symbols** (`nm -u`); **0 `DT_TEXTREL`** in `libvapor.so`; strict W^X (`LOAD` segments + non-exec `GNU_STACK`).
- **Object text size:**
  - `vapor_c_x64.o`: `71,853 B` (M0) -> **`61,880 B`** (M1, **-13.9%**).
  - `vapor_c_arm64.o`: `66,654 B` (M0) -> **`67,790 B`** (M1, +1.7%).
- **Native `aarch64` Benchmarks (`--opt safe`, 15 reps, bit-identical `trace_hash` on all 6):**

| Workload | M0 Median | M1 Median (`--opt safe`) | Delta | Notes |
| --- | ---: | ---: | ---: | --- |
| `sparse_steps` (2000 steps) | 84.0 µs | 111.0 µs | +32% | 18.0M steps/s; legacy M0 used external `hydro`'s cross-module leaf inliner (`6da2a6a`). |
| `dense_same_step_moves` (64 moves) | 17.6 µs | 21.8 µs | +24% | 4.59M steps/s; quadratic scan replaced in M2. |
| `pending_events` (256 events) | 53.7 µs | 74.7 µs | +39% | 2.68M steps/s; same cross-module inlining difference. |
| `packet_backlog` (128 pkts) | 105.7 µs | 121.9 µs | +15% | 1.64M steps/s. |
| `storage_compaction` | 2,380.6 µs | 2,447.3 µs | +2.8% | Within measurement IQR noise. |
| `shrinking` (36->2, 79 replays) | 147.4 µs | **139.7 µs** | **-5.2%** | Faster under Sapphire 2.1 direct lowering. |

- **Build timings (`make all`):** Clean build `13.6 s`; cached incremental build `5.4 s` (2.5x speedup); depfiles (`*.d`) verified to trigger rebuilds on transitive `.hydro` edits (`src/types.hydro`).
