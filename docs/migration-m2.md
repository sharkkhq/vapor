# M2 — Gengar Kernel, Public Identity & Compatibility Guide

## 1. Public Identity, Inventory & Transition Policy

- **Public name:** **Gengar** — *Deterministic simulation and fault injection for systems software.*
- **Visual identity:** Original text/ASCII identity only; no third-party trademarks or artwork are bundled. Trademark/registry clearance should be reviewed before a public package release outside `sharkkhq`.
- **Downstream inventory before retirement:**
  - Sapphire facades: `vapor/lib.asm`, `vapor/kernel.asm`, `vapor/coverage_layer.asm`, `vapor/scenario_layer.asm`, `vapor/dispatch.asm`
  - Hydro facade: `src/lib.hydro`
  - C ABI & header: `include/vapor.h`, `c_api/c_abi.asm`, `libvapor.a`, `libvapor.so` (47 frozen M0 symbols)
  - CLI & Ruby OS EXE1 paths: `build/vapor`, `build/vapor_smoke_*.exe`
  - Downstream sibling integration: `../multiwire` (`tests/multiwire_vapor_host.asm`; Multiwire currently still imports Sapphire 1.x `.asm` stdlib paths and will integrate live once Multiwire migrates to Sapphire 2.0 `.hydro` imports)
- **Transition policy:**
  - All new Gengar surfaces are published alongside legacy VAPOR surfaces: `gengar.toml`, `gengar/*.asm`, `src/gengar.hydro`, `include/gengar.h`, `c_api/gengar_abi.asm`, `libgengar.a`, `libgengar.so` (66 `gengar_*` symbols), and `build/gengar`.
  - Unchanged legacy VAPOR consumers continue to compile, link, and pass all M0 golden baselines (`make test-c test-baseline test-cli`).

## 2. Explicit Scenario & Simulation Versions

| Constant | Value | Meaning |
| --- | --- | --- |
| `SCENARIO_VERSION_V1` | `1` | Legacy `[vapor]` scenario table (default when `schema_version` omitted). |
| `SCENARIO_VERSION_V2` | `2` | Gengar `[gengar]` scenario table with explicit `schema_version` and `sim_version`. |
| `SIM_VERSION_VAPOR_V1` | `1` | M0/M1 compatibility mode (global `cure_gen`, legacy event drain). |
| `SIM_VERSION_GENGAR_V2` | `2` | Gengar v2 semantics (scoped fault lifetimes, typed custom events, handle cancellation). |

- Conflicting `[vapor]` + `[gengar]` tables in one file are rejected (`VAPOR_ERR_PARSE`).
- Unsupported `schema_version` / `sim_version` values (or `schema_version = 1` with `sim_version = 2`) are rejected with `GENGAR_ERR_UNSUPPORTED_VERSION` (`-9`).
- **Migration command:** `gengar migrate <in.toml> [--out <out.toml>] [--compat] [--descriptive]` converts `[vapor]` scenarios to `[gengar]` v2, preserving `MOVE_FLAG_AUTO_SEED` on multi-seed scenarios and pinning `move_seed` on single-seed repros.

## 3. Single Move Catalog (`src/catalog.hydro`)

One catalog drives TOML parsing, formatting, validation, `gengar moves`, and C ABI queries. Compound moves keep accurate descriptive names (`Sandstorm` -> `net.chaos`, never `net.drop`). Legacy names and `Aromatherapy` remain first-class aliases.

| ID | Legacy Name | Descriptive Alias | Role |
| --- | --- | --- | --- |
| 1 | `Smokescreen` | `net.drop` | packet drop / visibility loss |
| 2 | `ConfuseRay` | `net.reorder` | packet reorder and jitter |
| 3 | `DoubleTeam` | `net.duplicate` | packet duplication storm |
| 4 | `TrickRoom` | `clock.skew` | clock skew / time warp |
| 5 | `Sandstorm` | `net.chaos` | compound chaos: drop + reorder + dup + latency burst |
| 6 | `Spikes` | `net.latency_spike` | tail latency spikes |
| 7 | `ThunderWave` | `node.stall` | node stall / freeze / EAGAIN backpressure |
| 8 | `Toxic` | `fault.escalate` | escalating fault intensity per step |
| 9 | `WillOWisp` | `data.corrupt` | payload bit-flip corruption or torn write / crash |
| 10 | `Whirlpool` | `net.partition` | asymmetric network partition |
| 11 | `Disable` | `cap.disable` | targeted capability / syscall error injection |
| 12 | `PerishSong` | `node.crash_after` | bounded countdown to forced node kill / crash |
| 101 | `Refresh` | `node.cure` | cure faults on single `target_node` |
| 102 | `HealBell` (`Aromatherapy`) | `global.cure` | cure node status/partition faults globally |
| 103 | `Haze` | `env.reset` | reset global environmental modifiers |
| 104 | `Safeguard` | `inv.check` | enforce invariants immediately + arm immunity shield |
| 105 | `Recover` | `node.restart` | reboot crashed `target_node` from durable storage |
| 106 | `Mist` | `state.checkpoint` | fold capability `snapshot_hash` digests into `trace_hash` |

## 4. Gengar Simulation Kernel (`src/kernel.hydro`)

### Fixed-Step Phases & Composable Execution

Each simulation step executes 7 deterministic phases (`GENGAR_PHASE_*`):
0. `DRAIN_PRIOR` — drain discrete events with `deliver_at_ns <= now_ns` (expiries/kills from prior steps).
1. `APPLY_MOVES` — apply compiled schedule moves for `cur_step` in `(at_step, order_idx, original_index)` order via O(1) cursor.
2. `DRAIN_ZERO` — drain zero-delay events scheduled during Phase 1.
3. `STEP_CAPS` — step all registered capabilities in registration order.
4. `CHECK_INV` — check invariants across all capabilities.
5. `SAMPLE_COV` — record state coverage snapshot if coverage tracker attached.
6. `ADVANCE_TIME` — `now_ns = sat_add_u64(now_ns, step_dt_ns)`, `cur_step = sat_add_u32(cur_step, 1)`.

- Lifecycle APIs: `kernel_init`, `kernel_reset`, `kernel_step_phase`, `kernel_step`, `kernel_advance_to`, `kernel_run_until`, `kernel_finalize`, and convenience `kernel_run_steps`.
- Pausing at any phase boundary never resets state; `kernel_finalize` drains final due events and folds the final snapshot hash **exactly once** (idempotent).
- Re-entrant stepping/finalization or mid-episode capability registration returns `GENGAR_ERR_BUSY` (`-18`).

### Compiled Schedules & Opt-In Event-Driven Idle Skipping

- `schedule_compile` sorts caller-owned `order_buf[0..move_count]` in-place (iterative O(N log N) heapsort, zero recursion, zero heap) keyed by `(at_step, order_idx, original_index)`, leaving `moves[]` and `move_seed`s untouched.
- `kernel_set_event_driven(k, true)` skips idle intervals only when `cov == NULL`, `phase == DRAIN_PRIOR`, and **every** registered capability advertises `GENGAR_CAP_OP_NEXT_WAKEUP`. Custom capabilities opting into `NEXT_WAKEUP` must base deadlines on `now_ns` rather than per-step counters.

### Event Handles, Cancellation, Typed Delivery & Work Budgets

- `kernel_schedule_event` returns a stable `u64` handle `((gen << 32) | slot_idx)` (`0` = invalid) backed by an O(log N) indexed min-heap ordered by `(deliver_at_ns, tie_seq)`.
- `kernel_cancel_event` invalidates handles in O(log N), bumps slot generation on reuse/pop/cancel/reset, and works safely during event dispatch. Exhausting `tie_seq` returns `GENGAR_ERR_SEQ_EXHAUSTED` (`-17`).
- In `SIM_VERSION_GENGAR_V2`, unknown event kinds return `GENGAR_ERR_UNKNOWN_EVENT`, missing targets return `VAPOR_ERR_NOT_FOUND`, and targets without `GENGAR_CAP_OP_ON_EVENT` return `GENGAR_ERR_UNSUPPORTED_OP`. Network packets remain solely owned by `VaporNet`'s packet queue.
- `kernel_set_work_budget(k, max_events_per_drain, same_time_limit)` returns resumable `GENGAR_ERR_BUDGET` (`-15`) without dropping events.

### Scoped Fault Lifetimes (`SIM_VERSION_GENGAR_V2`)

- Replaces global `cure_gen` with caller-owned `GengarFaultScope` entries keyed by `(cap_id, target_node, move_kind, fault_token, event_handle)`.
- Re-injecting a timed fault with the same scope cancels the prior expiry handle before replacing it.
- `Refresh` / `Recover` cancel only matching `(cap_id, target_node)` scopes (never cancelling `CAP_ID_ALL` scopes from a single-capability cure).
- `HealBell` cancels non-environmental node/partition/countdown scopes; `Haze` cancels global environmental modifier scopes (`NODE_ALL`) without cancelling per-node `PerishSong` or `ThunderWave`.

### Capability Registry & FFI Ownership

- `GengarCapDesc` (`struct_size = 152`, `abi_version = 2`) is validated completely before mutating kernel state (rejects bad version, reserved IDs `0` / `>= 0xFFFF0000`, duplicates, and missing callbacks for declared `ops_mask` bits).
- Each slot gets an isolated deterministic RNG (`kernel_cap_rng`) derived on `reset`, plus explicit fault reporting (`kernel_cap_report_fault` and `fault_count_fn`).
- `user_ctx` is an opaque `uint64_t` integer/pointer handle (Go cgo-safe and Rust FFI-safe without pinning managed pointers).

## 5. M2 vs M0 Schedule Benchmarks (`make bench-m2`, native Linux `aarch64`)

| Workload | M0 `VaporEngine` (median) | M2 `GengarKernel` (median) | Speedup | Trace Hash Match |
| --- | ---: | ---: | ---: | --- |
| `dense_same_step` (256 moves @ step 5, 20 steps) | 104,200 ns | 26,200 ns | **3.98x** | Yes (`hash_match=1`) |
| `sparse_steps` (10,000 steps, 2 moves, event-driven) | 320,100 ns | 1,600 ns | **200.06x** (`skipped=9998`) | Yes (`hash_match=1`) |
