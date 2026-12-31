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
- **Contract checks (`sysv_x64`, `aapcs64`, `darwin_a64`, `--profile strict`):**
  - `tests/exe_smoke.asm`: **89 proven**, 0 violated, 0 unproven, 0 findings.
  - `tests/compose_sibling_test.asm`: **6 proven**, 0 violated, 0 unproven, 0 findings (proves `vapor/kernel.asm` + `vapor/coverage_layer.asm` compose with a sibling package using `std/mem.hydro` without duplicate region emission).
  - `tests/host_test.asm`: **253 proven** (`sysv_x64`/`aapcs64`), **252 proven** (`darwin_a64`), 0 violated, 0 unproven, 0 findings.
  - `c_api/c_abi.asm`: **192 proven**, 0 violated, 0 unproven, 0 findings.
  - `cli/vapor_host.asm`: **202 proven**, 0 violated, 0 unproven, 0 findings.
- **Resource & Effect Contracts (`allocations none`, `syscalls none`, `calls none`):**
  - Verified across `src/types.hydro`, `src/clock.hydro`, `src/coverage.hydro`, `src/storage.hydro`, non-callback paths of `src/net.hydro` & `src/engine.hydro`, and pure helpers in `src/scenario.hydro`.
- **SMT Functional Proofs (`sapphire prove`, embedded Unown `de40a0d3`):**
  - `[PROVEN]` `sat_add_u32`: `ensures result >= a and result >= b` (`sysv_x64`, `aapcs64`).
  - `[PROVEN]` `sat_add_u64`: `ensures result >= a and result >= b` (`sysv_x64`, `aapcs64`).
- **Compile-Time Span Bounds Proofs:**
  - `hash_bytes_span(data: []const u8)` in `src/types.hydro`, and `span_eq_bytes` / `norm_eq_lower_span` in `src/scenario.hydro` use `[]const u8` spans with compile-time bounds-proof elimination.

### Unproven / Tooling Boundary (Reported Separately)
- **`--trans-val` on `.asm`-emitted `.hydro` leaves:** Running `sapphire prove --no-cache --trans-val` on `.asm` roots (`tests/host_test.asm`) reports `[UNPROVEN] ... IrPlannedCost has no pre-optimization IrFunc` in Sapphire 2.1.0 for transitive `.hydro` modules imported through `.asm` facades. Functional SMT contracts (`sapphire prove`) and ABI/stack/effect contracts (`sapphire check --contracts`) are `[PROVEN]`.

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
