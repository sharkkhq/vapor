# Gengar M3 — Operation Hooks, Observers & Simulated Services

## 1. Architectural Boundary

Gengar M3 separates deterministic simulation into three strictly isolated roles:

| Layer | Responsibility | State & RNG Rules |
|---|---|---|
| **Capabilities** (`src/process.hydro`, `src/net_v2.hydro`, `src/storage_v2.hydro`, `src/clock_v2.hydro`, `src/scheduler.hydro`, `src/resources.hydro`, `src/fs.hydro`, `src/discovery.hydro`) | Own deterministic simulated resource state. | Caller-owned buffers, zero heap, zero libc, zero float/SIMD. |
| **Hooks & Policies** (`src/hooks.hydro`) | Intercept typed operations (`GengarOpReq`) and choose deterministic outcomes (`GengarHookDecision`). | Dedicated per-hook and per-policy RNG streams; RNG draws recorded in `GengarHookDecision.rng_draw` and `DECISION_FLAG_CONSUMED_RNG`. |
| **Observers** (`src/observe.hydro`) | Receive immutable 64-byte `GengarObsRecord` entries. | **Zero side effects**: excluded from `sim_env_snap_hash`, never consume simulation RNG, guarded against callback reentrancy (`in_emit`). |

Applications target the small `GengarService` interface (`src/service.hydro`) and run unchanged against either:
- **Normal Adapter (`GengarNormalEnv`)**: direct in-memory loopback/KV/counter/PRNG with zero simulation hooks.
- **Simulated Adapter (`GengarSimEnv`)**: full hook interception, built-in capabilities, coordinated lifecycle, and optional observers.

## 2. Interception, Decisions & Fault Policies

- **8 Decisions**: `PASS`, `DROP`, `DELAY`, `DUPLICATE`, `CORRUPT`, `FAIL`, `STALL`, `REDIRECT`.
- **Legal Matrix Validation**: `hook_legal_decisions(op_kind)` validates both `action` and explicit `DEC_MOD_*` modifier flags **before** any capability state is mutated (`GENGAR_ERR_UNSUPPORTED_DECISION`).
- **Deterministic Ordering & Tie-Breaking**: Policies and hooks evaluate in `(priority ASC, reg_order ASC)` order. Terminal actions (`DROP`, `FAIL`, `STALL`) and `POLICY_FLAG_IMMUNITY` short-circuit cleanly; non-terminal modifiers (`DELAY`, `DUPLICATE`, `CORRUPT`, `REDIRECT`) compose deterministically.
- **Reentrancy Safety**: `GengarHookRegistry.in_eval` rejects nested `hooks_eval`, `hooks_register`, `hooks_set_enabled`, `hooks_add_policy`, `hooks_reset`, `hooks_clear_policies`, `hooks_step`, and `hooks_cure_policies`, and remains set across `obs_emit`.
- **No-Hook Fast Path**: When `reg == NULL` or `active_hooks == 0 && active_policies == 0`, `hooks_eval` returns `PASS` immediately without touching RNG or invoking callbacks.

## 3. Built-in Capabilities & Coordinated Crash Semantics

### Coordinated Crash Order (`sim_env_crash_node` / `sim_env_restart_node`)
1. **Network (`src/net_v2.hydro`)**: directional links with bandwidth pacing, queue pressure, connection state, and equivalent push (`net_v2_deliver_due`) / pull (`net_v2_recv`) delivery in `(deliver_at_ns, link_seq, pkt_seq)` order. On crash: connections touching `node_id` close, inbound queued packets destined for `node_id` are dropped, and **already-in-flight outbound packets from `node_id` remain on the wire**.
2. **Storage (`src/storage_v2.hydro`)**: models partial writes, capacity exhaustion (`GENGAR_ERR_NO_SPACE`), flush ordering, crash points (`BEFORE_WRITE`, `MID_WRITE`, `AFTER_WRITE_BEFORE_SYNC`, `DURING_SYNC`), and declared durability policies (`DUR_STRICT_FSYNC`, `DUR_REORDERED_WRITEBACK`, `DUR_PARTIAL_WRITE`).
3. **Clock (`src/clock_v2.hydro`)**: separates causal time, monotonic time (non-decreasing, drift ppm, freeze), and wall time (signed skew, drift ppm, forward/backward jumps, freeze), with deterministic `(fire_at_ns, timer_id)` timers.
4. **Scheduler (`src/scheduler.hydro`)**: cooperative yield/block/wake/complete, hookable ready-set selection, and explicit separation of `GENGAR_ERR_DEADLOCK` vs `GENGAR_ERR_NOT_READY` (waiting on a future virtual timer).
5. **Resources (`src/resources.hydro`)**: simulated memory (`GENGAR_ERR_NO_MEM`), FD (`GENGAR_ERR_NO_FD`), and queue quotas strictly separate from simulator buffer exhaustion (`VAPOR_ERR_FULL`), with live FD tracking and full volatile release on crash.
6. **Filesystem (`src/fs.hydro`)**: `mkdir`, `open`, `close`, `write`, `read`, `truncate`, `rename`, `unlink`, and `fsync` layered over `StorageV2`. Interrupted unsynced creates/renames/truncates roll back to their durable snapshot on crash; synced operations survive.
7. **Discovery (`src/discovery.hydro`)**: virtual-time TTL expiry, network partition modeling, and per-node resolver caches serving stale answers only when `allow_stale != 0`.
8. **Process (`src/process.hydro`)**: centralized node lifecycle (`UP`, `CRASHED`, `RESTARTING`, `DEAD`), pending I/O tracking, idempotent repeated crashes, tier-ordered listener notifications, and strict separation of inter-episode `reset` (`incarnation = 1`) vs intra-episode `restart` (`incarnation += 1`).

## 4. M3 Exit Gate Outcome

Verified in `tests/gengar_m3_test.c` (`test_s9_exit_gate`):
- Node 0 syncs `key=1` (`0x1111`), allocates 128 B, begins an unsynced write to `key=2` (`0x2222`), and sends `"PING"` to Node 1 under a `+5000ns` `DELAY` policy.
- Node 0 crashes at `t=2000ns`:
  - `StorageV2` (`DUR_STRICT_FSYNC`) preserves durable `key=1` and discards unsynced `key=2`.
  - `Resources` releases all volatile allocations (`res_is_clean == 1`).
  - `InvTracker` fires `INV_LIVENESS_DEADLINE_EXCEEDED` at `t=5000ns` (deadline `4000ns`).
  - `NetV2` delivers the already-in-flight delayed outbound packet to Node 1 at `t=6000ns`.
- Running with `obs=off`, `obs=on` (64-record replay buffer), and `obs=truncated+coverage` (2-record buffer reporting `truncated=1`) yields the exact same failure signature and `snap_hash=0x77ca51f02e7ac5a0`.

## 5. Performance Benchmarks (Native Linux `aarch64`, 500,000 iterations)

| Mode (`tests/m3_bench.c`) | Latency |
|---|---|
| Disabled (no-hook fast path) | ~8.15 ns/op |
| Pass-through hook | ~29.80 ns/op |
| Active `DELAY` + RNG draw hook | ~40.91 ns/op |

## 6. Multiwire Integration Note

`tests/multiwire_service_adapter.hydro` ports Multiwire's frame transport boundary onto `GengarService` for no-fault Normal vs Simulated comparison. Live end-to-end `make test-multiwire` against `/home/sky/projects/multiwire` remains gated on upstream Multiwire migrating its legacy Sapphire 1.x `.asm` stdlib imports (`std/mem.asm`, `std/crypto/*.asm`) to Sapphire 2.0 `.hydro`.
