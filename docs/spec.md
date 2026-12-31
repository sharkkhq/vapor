# VAPOR Engineering Specification

Version `1.0.0` — **Verification through Adversarial Perturbation and Operational Replay**.

All in-memory structures are **little-endian**, naturally aligned C-layout structs with compile-time `sizeof` / `offsetof` proofs in both Hydro (`src/*.hydro`) and C (`include/vapor.h`). VAPOR forbids libc, OS syscalls inside core simulation, dynamic heap allocation, floating-point arithmetic, SIMD instructions, and global mutable state so every episode replays **bit-for-bit identically** across `sysv_x64`, `aapcs64`, `darwin_a64`, and freestanding `EXE1` targets.

---

## 1. Determinism & PRNG Architecture

### 1.1 Causal Clock & Discrete-Event Ordering

- **Master Causal Clock (`VaporEngine.now_ns`)**: Strictly monotonic `u64` nanoseconds advancing via `sat_add_u64(now_ns, step_dt_ns)` (default `1,000,000 ns` = `1 ms`). Never wraps and never rewinds — even when `TrickRoom` injects negative per-node skews into `CAP_CLOCK`.
- **Binary Min-Heap Event Queue**: `VaporEvent` entries (`64 B`) are ordered strictly by `(deliver_at_ns, tie_seq)` where `tie_seq` is a monotonically increasing `u64` assigned at `engine_schedule_event`. Equal timestamps always resolve in FIFO insertion order.
- **Step Pipeline (`engine_run_steps`)**: On each discrete step `0 .. steps - 1`:
  1. Dispatch all `VaporMove` entries scheduled at `at_step == step` in strict `(order_idx, array_idx)` order.
  2. Advance `now_ns = sat_add_u64(now_ns, step_dt_ns)` and drain all due discrete events (`deliver_at_ns <= now_ns`), including timed move auto-expiries (`MOVE_FLAG_EXPIRE`) and `PerishSong` kills.
  3. Step every registered capability in registration order (`cap_dispatch_step`).
  4. Enforce every capability invariant (`cap_dispatch_check_inv`). Any non-zero return immediately halts the episode with `FAIL_INVARIANT`.
  5. Record state-space coverage if a `VaporCoverage` tracker is attached.

### 1.2 Domain-Separated Pure-Integer PRNG

VAPOR uses `SplitMix64` seeding into `Xoshiro256**` (`VaporRng`, `32 B`). Independent streams are derived via `rng_derive(rng, master_seed, domain, id)` using frozen 64-bit domain tags:

| Constant | Hex Value | ASCII Tag | Purpose |
| :--- | :---: | :---: | :--- |
| `DOMAIN_ENGINE` | `0x5641504F52454E47` | `VAPORENG` | Engine master stream & initial `trace_hash` seed |
| `DOMAIN_NET` | `0x5641504F524E4554` | `VAPORNET` | Per-packet `CAP_NET` fault rolls (`id = pkt_seq`) |
| `DOMAIN_STORAGE` | `0x5641504F5253544F` | `VAPORSTO` | Storage capability stream |
| `DOMAIN_CLOCK` | `0x5641504F52434C4B` | `VAPORCLK` | Clock capability stream |
| `DOMAIN_SWARM` | `0x5641504F5253574D` | `VAPORSWM` | Deterministic swarm schedule generator |
| `DOMAIN_MOVE` | `0x5641504F524D4F56` | `VAPORMOV` | Fallback per-move seed derivation |

Because `CAP_NET` derives a fresh RNG per packet from `(master_seed, DOMAIN_NET, pkt_seq)` and every `VaporMove` carries its own `move_seed`, deleting unrelated moves during `ddmin` shrinking never shifts PRNG phase for surviving moves.

### 1.3 Zero-Pointer Hashing Rule (ASLR Independence)

`VaporEngine.trace_hash` folds only canonical integer descriptors: `(cur_step, move.kind)`, `now_ns`, `(cap_id, target_node)`, `(intensity_pct, flags)`, event metadata, failure codes, and capability `snap_hash` digests.

> **Invariant:** Built-in and custom `snap_hash_fn` callbacks **MUST NEVER** hash raw memory pointers (`uintptr_t`), stack/heap addresses, or uninitialized struct padding. Only canonical logical state (counters, nonces, bitmasks, payload hashes, protocol phases) may enter `hash_mix_u64` / `hash_bytes`.

---

## 2. Complete Pokemon Move Reference

VAPOR defines **18 canonical moves** (`12` adversarial cause moves + `6` cure/recovery/verification moves) plus **`Aromatherapy`** as an accepted alias for **`HealBell`**. Move name parsing (`move_from_name`) is case-insensitive and ignores `_`, `-`, and spaces (e.g., `WillOWisp`, `will_o_wisp`, `will-o-wisp` all resolve to `MOVE_WILL_O_WISP`).

### 2.1 Adversarial Condition Moves (Cause Faults, `1..12`)

| ID | Canonical Name | `target_node` | `intensity_pct` | `duration_steps` | `param_u32` / `param_i64` | Built-in Capability Semantics |
| :-: | :--- | :--- | :--- | :--- | :--- | :--- |
| `1` | **`Smokescreen`** | Global | `0..100` | `0` = until cured; `>0` = auto-expire | — | `CAP_NET`: drops outgoing packets with probability `intensity_pct`%. |
| `2` | **`ConfuseRay`** | Global | `0..100` | Auto-expire if `>0` | `param_i64` = max jitter ns (default `5 ms`) | `CAP_NET`: adds uniform `[0, jitter_ns]` delay to `intensity_pct`% of packets, causing deterministic out-of-order delivery. |
| `3` | **`DoubleTeam`** | Global | `0..100` | Auto-expire if `>0` | `param_u32` = extra copies (default `1`) | `CAP_NET`: enqueues `copies` uncorrupted duplicate datagrams at `deliver_at + 1 + c` ns for `intensity_pct`% of sends. |
| `4` | **`TrickRoom`** | Node or `NODE_ALL` | — | Auto-expire if `>0` | `param_i64` = signed `skew_ns` | `CAP_CLOCK`: applies saturating signed skew (`sat_add_u64_i64`) to `target_node` or `global_skew_ns`; causal `eng.now_ns` never rewinds. |
| `5` | **`Sandstorm`** | Global | `1..100` (default `50`) | Auto-expire if `>0` | `param_i64` = jitter/spike ns (defaults `3 ms` / `8 ms`) | `CAP_NET`: compound chaos setting `drop = inten/2`, `reorder = inten`, `dup = inten/3` (`1` copy), `spike = inten/2`. |
| `6` | **`Spikes`** | Global | `0..100` | Auto-expire if `>0` | `param_i64` = spike delay ns (default `10 ms`) | `CAP_NET`: adds fixed tail-latency `spike_ns` to `intensity_pct`% of packets. |
| `7` | **`ThunderWave`** | Node or `NODE_ALL` | — | Stall/freeze steps (`0` = until cured) | — | `CAP_NET`: stalls sends from `target_node` (`VAPOR_ERR_STALLED`). `CAP_CLOCK`: freezes `target_node` virtual clock at current reading. |
| `8` | **`Toxic`** | Global | Step delta (default `5`) | Auto-expire if `>0` | — | `CAP_NET`: compounds per-node `toxic_level += delta` (clamped at `100`) each step, adding directly to effective drop probability. |
| `9` | **`WillOWisp`** | Node or `NODE_ALL` | `0..100` (`CAP_NET`) | Auto-expire if `>0` | `param_u32` = `crash_write` (`CAP_STORAGE`) | `CAP_NET`: flips exactly 1 deterministic bit in `intensity_pct`% of primary packet payloads (`PKT_FLAG_CORRUPTED`). `CAP_STORAGE`: arms power-loss crash on the `N`-th subsequent `storage_put` (or crashes immediately if `param_u32 == 0`). |
| `10` | **`Whirlpool`** | Node or `NODE_ALL` | — | Auto-expire if `>0` | `param_i64` = 64-bit node bitmask | `CAP_NET`: if `target != NODE_ALL` and `mask != 0`, blocks `target -> dst` for each bit in `mask` (asymmetric). If `target == NODE_ALL` and `mask != 0`, splits group `mask` vs `~mask`. If `mask == 0`, symmetrically isolates `target`. |
| `11` | **`Disable`** | Node or `NODE_ALL` | `1..100` (default `100`) | Auto-expire if `>0` | `param_i64` = error code (default `VAPOR_ERR_DISABLED`) | `CAP_NET` & `CAP_STORAGE`: injects targeted error returns on sends/writes for `target_node`. |
| `12` | **`PerishSong`** | Node or `NODE_ALL` | — | Countdown steps (`0` = immediate kill) | — | Engine schedules `EVENT_KIND_PERISH_KILL` after `duration_steps`; kills/crashes `target_node` on `CAP_NET` and `CAP_STORAGE` (`VAPOR_ERR_CRASHED`). |

### 2.2 Cure, Recovery & Verification Moves (`101..106`)

| ID | Canonical Name | Alias | `target_node` | `duration_steps` | Semantics |
| :-: | :--- | :--- | :--- | :--- | :--- |
| `101` | **`Refresh`** | — | Node or `NODE_ALL` | — | Clears stall, crash, disable, `toxic_level`, incoming/outgoing partitions, and clock freeze/skew on `target_node`. |
| `102` | **`HealBell`** | **`Aromatherapy`** | Global | — | Clears all per-node status/partition/freeze faults globally across every node and flushes all delayed in-flight `CAP_NET` packets to deliver at `last_now_ns`. |
| `103` | **`Haze`** | — | Global | — | Resets all global environmental modifiers (`drop`, `reorder`, `jitter`, `dup`, `spike`, `corrupt`, `toxic`), clears `CAP_STORAGE` armed crash latches, and zeroes all `CAP_CLOCK` skews & freezes. |
| `104` | **`Safeguard`** | — | Cap / `CAP_ID_ALL` | Immunity window (default `1`) | Immediately invokes `check_inv` on all matching capabilities (failing with `FAIL_INVARIANT` on any non-zero return) and arms a fault-immunity shield for `duration_steps`. |
| `105` | **`Recover`** | — | Node or `NODE_ALL` | — | Intra-episode reboot: clears `crashed` on `CAP_NET`/`CAP_STORAGE` and restores `CAP_STORAGE` `volatile := durable` (discarding unsynced writes while preserving all `storage_sync`'d keys). Distinct from `engine_reset_all` (inter-episode full wipe). |
| `106` | **`Mist`** | — | Global | — | Computes combined `snap_hash` across all registered capabilities and folds it into `engine.trace_hash` as a deterministic checkpoint. |

---

## 3. Declarative `vapor.toml` Schema

Parsed via freestanding `std/toml.asm` (`scenario_parse_toml`) and formatted via `scenario_format_toml`. **Floating-point literals anywhere in the document are rejected with `VAPOR_ERR_FLOAT_REJECTED` (`-5`).**

### 3.1 `[vapor]` Table

| Key | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `name` | string (`<= 32 B`) | `"repro"` | Scenario identifier |
| `seed` | `u64` integer | `1` | Master deterministic simulation seed |
| `seeds` | `u32` integer (`>= 0`) | `1` | Number of consecutive seeds (`seed .. seed + seeds - 1`) for CLI sweeps |
| `steps` | `u32` integer (`>= 0`) | `100` | Total discrete simulation steps |
| `step_ms` | `u32` integer (`> 0`) | `1` | Virtual milliseconds per step (`step_dt_ns = step_ms * 1_000_000`) |
| `shrink` | boolean | `true` | Enable automatic `ddmin` shrinking on failure |

### 3.2 `[[move]]` Array of Tables

| Key | Type | Default | Mapped Field |
| :--- | :--- | :--- | :--- |
| `at_step` | `u32` (`>= 0`) | `0` | `VaporMove.at_step` |
| `name` | string (required) | — | `VaporMove.kind` (`move_from_name`, supports `Aromatherapy`) |
| `target` | `"all"` or `u32` (`<0` -> `all`) | `NODE_ALL` | `VaporMove.target_node` |
| `cap` | `u32` (`>= 0`) | `0` (`CAP_ID_ALL`) | `VaporMove.cap_id` (`1`=Net, `2`=Storage, `3`=Clock, or custom ID) |
| `intensity` | `u32` (`0..100`) | `0` | `VaporMove.intensity_pct` |
| `duration` | `u32` (`>= 0`) | `0` | `VaporMove.duration_steps` |
| `latency_ms` | `u32` (`>= 0`) | `0` | `VaporMove.param_i64 = latency_ms * 1_000_000` |
| `skew_ms` | `i64` (signed) | `0` | `VaporMove.param_i64 = skew_ms * 1_000_000` |
| `crash_write` | `u32` (`>= 0`) | `0` | `VaporMove.param_u32` (`WillOWisp` storage crash-at-write) |
| `copies` | `u32` (`>= 0`) | `0` | `VaporMove.param_u32` (`DoubleTeam` extra copies) |
| `err_code` | `i64` (signed) | `0` | `VaporMove.param_i64` (`Disable` injected error code) |
| `mask` | `i64` (bitmask) | `0` | `VaporMove.param_i64` (`Whirlpool` partition mask) |
| `move_seed` | `u64` | derived | `VaporMove.move_seed` (fallback: `splitmix64_mix((seed ^ DOMAIN_MOVE) + i)`) |

### 3.3 Bundled Examples

- `examples/sandstorm_recovery.toml` — `Sandstorm` + asymmetric `Whirlpool` + negative `TrickRoom` + `HealBell` + `Haze` + `Safeguard` + `Mist`.
- `examples/crash_recovery.toml` — `WillOWisp` (`crash_write`) on `cap = 2` (`CAP_STORAGE`) + intra-episode `Recover` + `Safeguard` + `Mist`.
- `examples/toxic_escalation.toml` — compounding `Toxic` + `Spikes` + `ThunderWave` + per-node `Refresh` + global `Aromatherapy` (`HealBell` alias) + `Haze` + `Safeguard`.

---

## 4. Frozen POD Struct Layouts

All sizes and offsets are proven at compile time (`const assert` in Hydro, `VAPOR_STATIC_ASSERT` in `include/vapor.h`):

| Struct | Size | Purpose |
| :--- | ---: | :--- |
| `VaporRng` / `vapor_rng_t` | `32 B` | `Xoshiro256**` state (`s0..s3`) |
| `VaporMove` / `vapor_move_t` | `64 B` | Move schedule entry with `order_idx` and `move_seed` |
| `VaporEvent` / `vapor_event_t` | `64 B` | Min-heap event `(deliver_at_ns, tie_seq, cap_id, kind, ...)` |
| `VaporCapability` / `vapor_capability_t` | `88 B` | Built-in or custom capability descriptor & callback table |
| `VaporResult` / `vapor_result_t` | `64 B` | Episode summary (`passed`, failure signature, `trace_hash`, telemetry) |
| `VaporEngine` / `vapor_engine_t` | `168 B` | Discrete-event simulation orchestrator |
| `VaporNetNode` / `vapor_net_node_t` | `32 B` | Per-node stall/crash/disable/toxic/asymmetric `partition_mask` |
| `VaporNetPacket` / `vapor_net_packet_t` | `40 B` | In-flight packet slot metadata (`PKT_FLAG_*`) |
| `VaporNet` / `vapor_net_t` | `208 B` | `CAP_NET` virtual packet fabric state |
| `VaporStorageEntry` / `vapor_storage_entry_t` | `64 B` | Volatile + durable key slice & integrity hashes |
| `VaporStorage` / `vapor_storage_t` | `144 B` | `CAP_STORAGE` crashable durable store |
| `VaporClockNode` / `vapor_clock_node_t` | `32 B` | Per-node signed `skew_ns` & `ThunderWave` freeze state |
| `VaporClock` / `vapor_clock_t` | `48 B` | `CAP_CLOCK` virtual clock state |
| `VaporCoverage` / `vapor_coverage_t` | `56 B` | Caller-owned state-space & move-transition bitsets |
| `VaporScenarioConfig` / `vapor_scenario_config_t` | `64 B` | Parsed `[vapor]` metadata |
| `VaporShrinkPlan` / `vapor_shrink_plan_t` | `40 B` | Caller-owned `in_moves`, `out_moves`, `scratch_moves` plan |

---

## 5. Programmable Capability API

Every registered capability implements five lifecycle hooks (all NULL-safe via `vapor/dispatch.asm`):

| Hook | Signature | Contract |
| :--- | :--- | :--- |
| `reset_fn` | `(eng, cap) -> i32` | Inter-episode full reset from `eng.seed`. Must leave zero stale state across `ddmin` replays. |
| `apply_move_fn` | `(eng, cap, mv) -> i32` | Apply a move (or auto-expiry when `mv.flags & MOVE_FLAG_EXPIRE`). Return `0` (`VAPOR_OK`) or negative error (`FAIL_MOVE_ERROR`). |
| `step_fn` | `(eng, cap, now_ns) -> i32` | Advance system-under-test by one simulation step at causal time `now_ns`. Return `0` or error (`FAIL_STEP_ERROR`). |
| `check_inv_fn` | `(eng, cap) -> i32` | Enforce safety/liveness invariants. Return `0` if sound, or a distinct non-zero `inv_code` (`FAIL_INVARIANT`). |
| `snap_hash_fn` | `(eng, cap) -> u64` | Return deterministic, **zero-pointer** state digest for `Mist`, final `trace_hash`, and `VaporCoverage`. |

### 5.1 Hydro & Sapphire Embedding (Zero Relocations)

In freestanding Sapphire / Hydro binaries (`tests/host_test.asm`, `tests/multiwire_vapor_host.asm`), populate callback pointers via PC-relative `addr @reg, symbol` into a callback table (zero dynamic relocations, `EXE1`-compatible):

```asm
import "vapor/lib.asm" as vapor

addr @t0, cb_table
addr @t1, my_mod.my_apply_move
mem64[t0 + my_mod.CbTable.apply_move_fn] = t1
```

> **Multi-Library Composition Note:** Because Sapphire enforces that each `region` is emitted at most once per image, VAPOR splits its public facade into `vapor/kernel.asm`, `vapor/coverage_layer.asm`, and `vapor/scenario_layer.asm` (none of which claim `std/mem.hydro` or `std/toml.hydro`), alongside the batteries-included `vapor/lib.asm` umbrella. Multi-package consumers (e.g., alongside Multiwire) import `vapor/kernel.asm` (and optional layers) and emit `std/mem.hydro` once at the host root — verified in `tests/compose_sibling_test.asm`.

### 5.2 C / C++ / Rust / Go Embedding (`include/vapor.h`)

- Link against `build/libvapor.a` (static) or `build/libvapor.so` (shared) with `#include "vapor.h"`.
- Every exported C function takes `<= 6` scalar/pointer arguments and returns `0` or `1` register value for identical `sysv_x64` and `aapcs64` ABIs.
- **Go `cgo` Safety**: `vapor_capability_t.user_ctx` and `vapor_net_set_deliver_cb(..., ctx)` are opaque `uint64_t` integer handles never dereferenced by VAPOR for `VAPOR_CAP_KIND_CUSTOM`. Go callers safely pass a `uint64(cgo.NewHandle(state))` or integer slab index without violating Go `cgo` pointer-passing rules.
- **Rust FFI**: Bind `vapor.h` directly with `#[repr(C)]` structs verified against the `VAPOR_STATIC_ASSERT` sizes above and `extern "C"` callbacks (`extern "sysv64"` on Windows x86-64).

---

## 6. Zeller `ddmin` Shrinker Guarantees

`scenario_shrink` (`vapor_scenario_shrink`) implements a 4-stage deterministic delta-debugging shrinker:

1. **Exact Failure-Signature Oracle**: Captures `(fail_kind, fail_cap_id, fail_inv_code)` from the failing input schedule. A candidate schedule is accepted **only** if `res.passed == 0` and all three signature fields match identically (preventing the shrinker from drifting into an unrelated failure mode).
2. **Classic Zeller `ddmin` (Subsets + Complements)**: Recursively tests contiguous chunks and complements from granularity `2` up to `cur_n`, preserving original `at_step`, `order_idx`, and `move_seed` on surviving moves.
3. **Pair-Aware Reduction**: Sweeps all `(i, j)` pairs so coupled `(cause, cure)` or `(partition, heal)` move pairs that cannot be deleted individually are removed atomically.
4. **Parameter Minimization & Double-Replay Proof**:
   - Binary-searches `intensity_pct` and `duration_steps` downward toward `0` on every surviving move while preserving the exact failure signature.
   - Re-executes the final minimal schedule **twice from a freshly reset engine** (`engine_run_steps`), asserting both runs reproduce `(fail_kind, fail_cap_id, fail_inv_code)` AND produce **bit-for-bit identical `trace_hash`** (`r1.trace_hash == r2.trace_hash`).
   - Formats the verified counterexample via `scenario_format_toml` into a self-contained `repro.toml` that re-parses and replays to the identical `trace_hash`.

### 6.1 Reproducibility, Local Minimality & Global Minimality (M4 `shrink_v2`)

Gengar M4 (`src/shrink.hydro`) extends shrinking with horizon reduction, target narrowing, non-monotonic numeric parameter probing, optional decision-stream / app-input reduction, stronger custom failure oracles (`match_fn`), separate invalid-candidate tracking (`validate_fn`), and checkpoint-accelerated prefix reuse (always confirmed by fresh replay):

- **Reproducibility** is **guaranteed** for every accepted counterexample: `gengar_shrink_verify_standalone` reparses the emitted artifact and runs it twice from fresh state, requiring identical failure signature and `trace_hash`.
- **Local minimality** is **best-effort within budget**: when `budget_exhausted == 0`, the result is locally minimal with respect to the deterministic reduction stages (deletion, horizon, targets, parameters, decisions, app inputs). When `budget_exhausted == 1`, `remaining_work` reports unattempted reductions honestly.
- **Global minimality** is **never claimed**: interdependent multi-move failures (such as the 4-move compound failure `SMOKESCREEN + CONFUSE_RAY + TRICK_ROOM + WILL_O_WISP` in `tests/gengar_m4_test.c`) and non-monotonic parameter bands can have smaller solutions outside the explored neighborhood.

---

## 7. Cross-Project & Ruby OS Integration

- **Multiwire (`sharkkhq/multiwire`)**: `tests/multiwire_vapor_test.hydro` proves real `Noise_IK`, `ChaCha20-Poly1305` AEAD, 256-bit replay anti-poisoning, 6-channel SACK, directional `BLAKE3` key ratcheting + 5000 ms grace scrub, Westwood+ pacing, and `ddmin` counterexample shrinking under live `CAP_NET` and `CAP_CLOCK` perturbation.
- **Ruby OS (`EXE1`)**: `tests/exe_smoke.asm` compiles to dual-arch W^X freestanding `EXE1` images (`0` RWX pages, `0` dynamic relocations) via `sapphire build --emit exe --prune --target sysv_x64|aapcs64`, ready to run natively as `/System/Commands/vapor.exe` or inside kernel/userspace service harnesses (`storage.exe` GeodeFS crash testing, `network.exe` TCP/IP chaos testing).
