# M4 — Replay, Restorable Checkpoints, and Counterexample Shrinking

Milestone 4 adds three deterministic post-failure and state-management layers to Gengar (`src/replay.hydro`, `src/checkpoint.hydro`, `src/shrink.hydro`) without modifying the frozen M0 `libvapor` ABI (`47` symbols) or `Mist` digest semantics.

## 1. Versioned `.ggr` Format (`src/replay.hydro`)

Gengar distinguishes three `.ggr` artifact classes:

| Constant | Value | Purpose |
| --- | :---: | --- |
| `GGR_ARTIFACT_REPLAY` | `1` | Minimum inputs, capability manifest, and decision stream required for strict deterministic replay. |
| `GGR_ARTIFACT_TRACE` | `2` | Optional diagnostic timeline carrying monotonic `seq` and causal `parent_seq` IDs without raw payloads by default. |
| `GGR_ARTIFACT_COUNTEREXAMPLE` | `3` | Minimized standalone counterexample (normalized TOML + optional decision stream when non-TOML choices are required). |

### Wire Layout & Compatibility
- **Byte order**: Explicit little-endian on all architectures (`le_put_*` / `le_get_*`); zero host pointers, zero struct padding, and zero host timestamps on wire.
- **Header (`64` bytes)**: `magic` (`"GGR\0"`), `format_major` (`1`), `format_minor` (`0`), `artifact_kind`, `feature_flags`, `req_flags`, `sim_version`, `seed`, `steps`, `time_flags`, `step_dt_ns`, `payload_len`, `section_count`, `integrity_hash`.
- **Tagged sections** (`sec_type: u32`, `sec_len: u32`, payload):
  - `1` (`GGR_SEC_SCENARIO`), `2` (`GGR_SEC_CAP_MANIFEST`), `3` (`GGR_SEC_DECISIONS`), `4` (`GGR_SEC_TRACE`), `5` (`GGR_SEC_RESULT`).
- **Compatibility & validation**:
  - Unknown `format_major` or unknown bits in `req_flags` return `GENGAR_ERR_UNSUPPORTED_VERSION`.
  - Unknown optional sections are skipped safely via `sec_len`.
  - Duplicate known sections, integrity hash mismatch, or record-size misalignment return `GENGAR_ERR_CORRUPT`.
  - Short reads or out-of-bounds section lengths return `GENGAR_ERR_TRUNCATED` with `err_offset` populated.
- **Streaming I/O**: `GgrStreamWriter` and `GgrStreamReader` operate over caller-owned bounded buffers with optional flush/fill callbacks (`ggr_encode_stream` produces the exact same `integrity_hash` as `ggr_encode`).

### Strict Replay & Explain
- `ggr_replayer_check_caps`, `ggr_replayer_consume`, and `ggr_replayer_finish` verify capability identities/versions, every decision record in order, and all final result counters + `trace_hash`, reporting the exact first divergence (`GgrDivergence`) across `missing_decision`, `extra_decision`, `order_mismatch`, `action_mismatch`, `digest_mismatch`, `incompatible_cap`, and `result_mismatch`.
- `ggr_explain_timeline` and `ggr_explain_divergence` emit both human-readable text and JSON (also exposed via `gengar replay` and `gengar explain` in the freestanding CLI).

## 2. Restorable Checkpoints & `fork` (`src/checkpoint.hydro`)

`Mist` and `snap_hash` remain pure digest operations. Restorable checkpoints use a separate pointer-free little-endian format (`"GCKP"`, version `1`, 48-byte header + integrity hash):

- **Kernel checkpoints**: `ckpt_kernel_size`, `ckpt_kernel_save`, `ckpt_kernel_validate`, `ckpt_kernel_load`, `ckpt_kernel_fork`.
  - Enforces safe boundaries (`in_dispatch == 0`, else `GENGAR_ERR_BUSY`).
  - Captures time, step, phase, schedule cursor, indexed event heap & slots (generations, cancellations, fault tokens), tie sequence, scoped faults, RNG streams, decision cursor, counters, `trace_hash`, per-capability RNG/fault counts, and custom capability state via `save_state_fn` / `load_state_fn`.
  - Validates magic, version, integrity hash, capacities, and capability `(id, kind, cap_version, abi_version, struct_size, ops_mask)` **before** mutating live state, and rolls back kernel scalar state if a capability `load_state_fn` fails.
  - Preserves caller-owned backing pointers and rebinds capability callbacks and `user_ctx` by stable `cap_id` when restoring into different memory addresses.
- **Simulated environment checkpoints (`GengarSimEnv`)**: `ckpt_env_size`, `ckpt_env_save`, `ckpt_env_validate`, `ckpt_env_load`, `ckpt_env_fork`.
  - Captures all logical state across `Process`, `NetV2` (including delayed packets & payload arena), `StorageV2` (volatile & durable entries), `ClockV2` (clock domains & pending timers), `HookRegistry` (active policies & hooks rebound by `hook_id`), `Scheduler`, `Resources`, `Discovery`, `Fs`, and `InvTracker`.
  - Verified in `tests/gengar_m4_test.c` by restoring into distinct heap addresses with pending timers, delayed network payloads, dirty storage, active hooks, and a crashed node, then matching uninterrupted continuation bit-for-bit and verifying `fork` isolation.

## 3. Expanded Counterexample Reduction (`src/shrink.hydro`)

`shrink_v2` extends `scenario_shrink` while keeping `scenario_shrink` untouched for M0 parity:
- **Oracle**: Requires exact `(fail_kind, fail_cap_id, fail_inv_code)` plus optional stronger application predicate (`match_fn`), preserving original `move_seed`s and relative move ordering.
- **Validation**: Invalid candidates (`validate_fn` or structural checks) are counted in `invalid_candidates` separately from `passing_candidates` and `other_fail_candidates`.
- **Deterministic 6-stage reduction**:
  1. Move deletion (ddmin subset, complement, single, and pair deletion).
  2. Execution horizon (`steps`) reduction.
  3. Target / node-set narrowing.
  4. Numeric parameter reduction (`intensity_pct`, `duration_steps`, `param_i64`, `param_u32`) with non-monotonic-safe probing.
  5. Optional decision-stream reduction.
  6. Optional application-input reduction (`app_reduce_fn`).
- **Checkpoint prefix reuse**: Only reuses a cached prefix when leading moves are unchanged and `at_step <= steps`, and **always** confirms every candidate via fresh replay before acceptance (`checkpoint_hits` vs `fresh_verifications`).
- **Verification**: `shrink_verify_standalone` emits v2 TOML (or rejects TOML-only emission with `GENGAR_ERR_INCOMPATIBLE` when `needs_decision_stream` is set), reparses it, and runs twice from fresh state requiring identical oracle and `trace_hash`.

## 4. Verification Results (`make test-m4`)

- **Static contracts (`sysv_x64`, `aapcs64`, `darwin_a64`)**: `0` violated, `0` unproven, `0` findings (`c_api/gengar_abi.asm`: `818` proven; `cli/vapor_host.asm`: `262` proven).
- **M4 C ABI suite (`tests/gengar_m4_test.c`)**: T1..T5 pass on both `libgengar.a` and `libgengar.so`, including a **4-move interdependent failure** (`10 -> 4` moves, horizon `100 -> 12`, non-monotonic intensity `58 -> 40` within `[40..60]`, `invalid=1`, `ckpt_hits=4`, `fresh=4`, `verified_twice=1`).
- **Cross-arch Exit Gate (`tests/verify_m4_parity.sh`)**:
  - `.ggr` failure artifact (`1789` bytes) is byte-for-byte identical across native `aapcs64` and `qemu-x86_64`.
  - Cross-arch `replay` and `explain` (readable + JSON) match bit-for-bit (`TRACE_HASH=0x9253D3E7D67B1099`).
  - Deliberate divergence yields identical first-divergence JSON on both architectures (`record_idx=4`, `order_mismatch`).
  - Minimized standalone counterexample reproduces cleanly outside the workspace in an isolated `/tmp` directory.
