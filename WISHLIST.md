# Gengar wishlist

Gengar is the proposed successor to VAPOR: a deterministic environment for running real systems against simulated resources, reproducing failures and exploring alternative executions. This is a backlog, not a description of shipped APIs.

Capture **M0** before changing the toolchain. Deliver **M1–M5** in order. Keep each checkbox independently reviewable; close it with the relevant test, fixture, measurement or documentation. Do not refresh a golden result just to make a change pass.

| Stage | Deliverable | What a user can do |
| --- | --- | --- |
| M0 | VAPOR baseline | Establish what must keep working. |
| M1 | Native Sapphire 2.0 build | Build from source without generated assembly companions. |
| M2 | Gengar kernel | Embed the simulator, step it and deliver custom events. |
| M3 | Hooks and capabilities | Run application code against simulated services. |
| M4 | Replay and diagnosis | Explain, restore and minimize a failure. |
| M5 | Exploration | Discover a failure and replay it outside the search. |

## Invariants across all milestones

- Same simulation version, configuration, inputs and seed must produce the same ordered decisions and result across supported architectures. Never depend on addresses, host time, thread timing or unordered iteration.
- Keep the kernel freestanding. Callers own storage; report required space or explicit exhaustion. Keep file I/O, formatting and host allocation outside the simulation path.
- Keep causal time monotonic and saturating. A node's observed clock may jump or freeze. Define a total order for equal-time work.
- Separate randomness by domain and stable identity. Adding observers, changing logging or minimizing unrelated inputs must not consume another component's random stream.
- Separate toolchain, ABI, scenario, simulation semantics and artifact versions. A new name must not silently change an old replay. Reject unsupported versions with actionable diagnostics.
- Distinguish a simulated failure from a harness error, incomplete search or missing evidence. Never report the latter as a passing simulation.

## M0 — Baseline prerequisite

### Freeze behavior before the port

- [x] Record the reference commit, working Sapphire and Hydro revisions, standard library, Multiwire revision, host tools, target profiles and exact build commands. Preserve a way to reproduce the legacy build outside the new default path. *(See [docs/baseline-m0.md](docs/baseline-m0.md).)*
- [ ] Run `make check test test-c test-cli exe` and `make test-multiwire`. Record executed, skipped and failing targets separately; require a real Multiwire run for the integration baseline. *(Executed targets passed on `aapcs64` + `sysv_x64` QEMU, `darwin_a64` contract-checked; left unchecked because `../multiwire` is absent on this host so the live Multiwire integration baseline is still pending.)*
- [x] Capture machine-readable golden results for `examples/*.toml`, CLI self-test, a multi-seed sweep and the Multiwire harness. Include seed, steps, virtual time, counters, failure tuple, failure step and trace hash. *(See `tests/baseline/m0_golden.json` and `tests/baseline/m0_cli_golden.json`; Multiwire marked skipped.)*
- [x] Save a failing schedule, its minimized TOML and the results of reparsing and replaying it twice from fresh state. Include a case where a different failure is reachable during reduction. *(See `tests/m0_baseline_probe.c` and `tests/baseline/m0_shrink_repro.toml`.)*
- [x] Freeze PRNG vectors, domain constants, move IDs, aliases, derived move seeds, integer conversions and ordering of moves with identical step and order fields.
- [x] Characterize step boundaries: zero steps, simultaneous expiry and replacement, zero-delay events, final drain, saturated time and first-failure ordering. Record known defects separately from contractual behavior.
- [x] Inventory public imports, exported symbols, calling conventions, sizes, alignments and field offsets from `include/vapor.h`, `c_api/` and `docs/spec.md`. Include opaque integer handles, null callbacks and caller buffer lifetimes.

### Measure the starting point

- [x] Add repeatable workloads for sparse steps, dense same-step moves, pending events, packet backlog, storage compaction and shrinking. Record workload sizes, machine, repetitions, median and spread. *(See `tests/m0_bench.c` and `tests/baseline/m0_benchmarks.json`.)*
- [x] Record peak caller storage, stack usage, code size, replay count and throughput. Separate native timings from emulation and distinguish clean from incremental builds.
- [x] Automate comparisons for native x86-64 and AArch64 under QEMU or native hardware. Label Darwin contract checks separately from runtime coverage. *(See `tests/verify_parity.sh`.)*

**Exit:** A clean checkout at the reference revision reproduces the fixtures. Known differences, unavailable runners and performance baselines are documented before migration begins.

## M1 — Native Sapphire 2.0 build

Use the [Sapphire 2.0 migration guide](https://github.com/sharkkhq/sapphire/blob/v2.0.0/docs/sapphire-2.0-migration.md). Change how VAPOR is built, not what a simulation means. Keep the existing names for differential testing.

### Source and package layout

- [x] Pin a supported 2.0 toolchain and qualify the newer stable release separately. Replace machine-specific `$(HOME)/Projects` defaults with documented package resolution and explicit overrides. *(Qualified on both `v2.0.0` and `v2.1.0`; see [docs/verification-m1.md](docs/verification-m1.md).)*
- [x] Expand `sapphire.toml` with package entry points, CLI and test roots. Make `sapphire build`, `run`, `check` and `inspect plan` resolve the intended sources from a clean checkout.
- [x] Convert imports in `src/*.hydro`, `cli/vapor_cli.hydro`, `c_api/c_api.hydro`, test roots and handwritten hosts to direct source imports. Resolve each standard library module to its canonical source, including TOML.
- [x] Split the public facade into a minimal kernel and optional scenario, coverage and host layers. Prove a consumer can import Gengar's precursor alongside Multiwire without duplicate region emission or private leaf imports. *(See `vapor/kernel.asm`, `vapor/coverage_layer.asm`, `vapor/scenario_layer.asm`, `tests/compose_sibling_test.asm`.)*
- [x] Replace the external `hydro compile` dependency graph in `Makefile` with integrated builds and depfiles. Keep convenient targets for C linking, QEMU, cross-target checks and EXE1 packaging.
- [x] Verify clean, cached and cache-disabled builds, including changes to a transitive dependency. Ensure the optional Multiwire target builds current sources rather than a stale companion.
- [x] Remove tracked generated assembly under `vapor/`, `cli/`, `c_api/` and `tests/` only after all roots build without it. Inventory and retain necessary handwritten hosts, dispatch, ABI and I/O code.

### Type safety and verification

- [x] Use borrowed spans for internal buffers and distinct types for IDs, times and durations where they prevent mistakes. Keep foreign layouts unchanged and check empty spans, overflow and aliasing at boundaries.
- [x] Prototype typed callbacks and native `export "c"` functions against `vapor/dispatch.asm` and `c_api/c_abi.asm`. Replace adapters only where null handling, register use, linkage, relocations and cost are equivalent. *(Prototyped & measured; retained `vapor/dispatch.asm` and `c_api/c_abi.asm` — see [docs/verification-m1.md](docs/verification-m1.md).)*
- [x] Add `allocations none` and `syscalls none` contracts to eligible core paths. Audit stack, spills and calls with `sapphire inspect cost`; make external callbacks and host calls explicit trust boundaries.
- [ ] Specify and check time saturation, heap bounds, buffer disjointness and durability transitions. Use translation validation on supported arithmetic leaves; report proven, bounded, unproven and trusted results separately. *(Partial: `sat_add_u32`/`sat_add_u64` monotonicity `[PROVEN]` via Unown SMT; `--trans-val` on `.asm`-emitted `.hydro` leaves reports `[UNPROVEN]` in Sapphire 2.1.0; heap/disjointness/durability SMT postconditions remain open — see [docs/verification-m1.md](docs/verification-m1.md).)*
- [x] Compare `sapphire inspect api` output, C layouts and exported symbols to M0. Run static and shared C consumers, freestanding hosts and EXE1 checks for relocation and page-permission regressions.
- [x] Update `README.md`, `docs/spec.md` and CI with the native workflow, supported target matrix and reproducible verification commands.

**Exit:** No external Hydro binary or generated companion is needed. All M0 compatibility fixtures match on both execution architectures; investigate performance changes before accepting them. No rename or intentional replay change is hidden in this milestone.

## M2 — Gengar kernel and public identity

### Compatibility and naming

- [x] Confirm public name, package availability and original visual identity before publishing. Inventory downstream imports, repository links, release names and Ruby OS command paths before moving anything. *(See [docs/migration-m2.md](docs/migration-m2.md).)*
- [x] Publish `gengar`, `gengar.toml`, `gengar.h`, `libgengar.a` and `libgengar.so` with a documented transition policy for `vapor` commands, package imports, headers and symbols. Test an unchanged legacy consumer.
- [x] Define explicit scenario and simulation versions. Read legacy `[vapor]` scenarios and preserve old IDs, seed domains, hash constants and aliases, including `Aromatherapy`. Provide a migration command or documented conversion with round-trip fixtures. *(See `gengar migrate`, `examples/gengar_v2_demo.toml`, `tests/gengar_m2_test.c`.)*
- [x] Create one move catalog for parsing, formatting, validation, CLI help and documentation. Add descriptive aliases without turning compound moves such as `Sandstorm` into simple packet loss. *(See `src/catalog.hydro`: `Sandstorm` -> `net.chaos`, `Smokescreen` -> `net.drop`.)*
- [x] Introduce versioned extension records for new callbacks and state rather than extending frozen C structs in place. Document supported language bindings and integer-handle ownership. *(See `include/gengar.h` and [docs/migration-m2.md](docs/migration-m2.md).)*

### Execution and scheduling (`src/engine.hydro`, `src/types.hydro`)

- [x] Separate initialization, episode reset, step execution and finalization. Expose `reset`, `step`, `advance_to`, `run_until` and a convenience run wrapper. Ensure pausing never resets state or folds the final hash twice. *(See `src/kernel.hydro`.)*
- [x] Specify fixed-step phases: drain prior events, apply ordered moves, drain zero-delay work, step capabilities, check invariants, sample coverage and advance time. Document final-drain and stop semantics.
- [x] Compile moves into caller-owned ordered indices keyed by `(at_step, order_idx, original_index)`. Use a cursor instead of repeated full scans; preserve original indices and seeds under shrinking. Benchmark sparse and dense schedules against M0. *(See `tests/m2_bench.c`: 3.98x dense, 200.06x sparse event-driven.)*
- [x] Add opt-in event-driven execution. Skip idle intervals only when every active capability can declare its next wakeup and no per-step policy, invariant or observation is lost.
- [x] Implement typed delivery for custom events. Decide whether network delivery uses kernel events or the packet queue; give each packet exactly one owner. Reject unknown event kinds or missing destinations explicitly.
- [x] Return stable event handles from scheduling and support cancellation. Define stale handles, slot reuse, reset, sequence exhaustion and cancellation during dispatch. Preserve `(deliver_at_ns, tie_seq)` ordering.
- [x] Specify same-time rescheduling and non-progress detection. Allow caller-controlled work budgets with resumable exhaustion rather than silently dropping events or imposing a hidden step limit.
- [x] Replace global `cure_gen` invalidation with scoped fault identities. Test overlapping faults, replacement, targeted versus global cures, unrelated countdowns and a cure at the exact expiry timestamp. Version intentional differences from M0.

### Capability registry

- [x] Define descriptors with stable ID, kind, version, supported operations, context and lifecycle callbacks. Reject duplicate IDs, reserved IDs, incompatible versions and missing required callbacks before mutating state.
- [x] Retain reset, move, step, invariant and snapshot digest hooks. Add optional event, crash, restart, save and load contracts. Distinguish a missing optional callback from unsupported required behavior.
- [x] Move built-in dispatch and fault accounting behind the same lifecycle contract as custom capabilities. Preserve direct-call fast paths where measurements justify them; avoid per-kind switches throughout the kernel.
- [x] Define registration order, dependency order, reset failure handling and mutation rules during dispatch. Give custom capabilities deterministic RNG streams and an explicit way to report fault counts.
- [x] Extract the reference protocol from `cli/vapor_cli.hydro` into an example harness. Demonstrate another application registering a capability and receiving a timer without changing kernel code. *(See `examples/ref_protocol.hydro` and `examples/custom_timer_app.hydro` / `examples/custom_timer_host.asm`.)*

**Exit:** Running continuously and pausing at every phase boundary produce equivalent results at supported pause points. A custom timer fires once, cancellation suppresses it, and a targeted cure leaves other nodes' faults intact. Legacy fixtures pass in compatibility mode.

## M3 — Operation hooks and simulated services

### Interception model

- [x] Define the boundary: capabilities own state, hooks choose outcomes, observers only receive immutable records. Give applications a small service interface with both normal and simulated adapters. *(See `src/hooks.hydro`, `src/observe.hydro`, `src/service.hydro`, `docs/m3-hooks-and-services.md`.)*
- [x] Specify typed requests and outcomes for send/receive, connect/disconnect, read/write/sync, time/timer, process lifecycle, allocation, task scheduling and random draws. Include node, capability, operation identity and virtual time.
- [x] Implement `PASS`, `DROP`, `DELAY`, `DUPLICATE`, `CORRUPT`, `FAIL`, `STALL` and `REDIRECT` where meaningful. Define legal combinations, payload ownership, completion, cancellation and error propagation for each operation.
- [x] Define hook priority, stable tie-breaking, short-circuiting, nested calls and reentrancy. Validate unsupported decisions before state changes. Specify which decisions consume randomness and record the resulting choice.
- [x] Separate fault policies from mechanisms. Express escalation, duration, targeting, immunity and recovery as composable policies; test conflicting decisions and cleanup on reset.
- [x] Provide a no-hook path and caller-owned scratch sizing. Measure disabled, pass-through and active hook overhead against M0. Test queue exhaustion without partial or duplicate application.

### Built-in capabilities

- [x] **Process:** centralize node lifecycle, crash, restart and volatile-state loss. Define ordering across network, storage, clock and application callbacks, including pending I/O and repeated crashes. Keep episode reset distinct from reboot. *(See `src/process.hydro`, `src/service.hydro`.)*
- [x] **Network:** add directional links, bandwidth, queue pressure, connection state and deterministic delivery ordering. Test partition healing, queued packets during reboot and equivalent push/pull delivery. *(See `src/net_v2.hydro`.)*
- [x] **Storage:** model partial writes, capacity failures, flush ordering and crash points. Test which acknowledged writes survive recovery under each declared durability policy. *(See `src/storage_v2.hydro`.)*
- [x] **Clock:** separate causal, monotonic and wall time. Add drift, jumps, freezes, deadlines and timers; check rounding, signed skew, saturation and wakeup ordering. *(See `src/clock_v2.hydro`.)*
- [x] **Scheduler:** model cooperative yield, block, wake and task completion. Expose the ready set and selected task as deterministic choices. Distinguish deadlock from a future timer wakeup. *(See `src/scheduler.hydro`.)*
- [x] **Resources:** simulate allocation failure, descriptor exhaustion, queue pressure and release. Keep simulated limits separate from exhaustion of the simulator's own buffers. *(See `src/resources.hydro`.)*
- [x] **Filesystem:** layer open, rename, truncate, directory updates and sync over storage. Document persistence guarantees and test interrupted metadata operations. *(See `src/fs.hydro`.)*
- [x] **Discovery:** model membership changes, stale answers, expiry and resolver failures using virtual time and network state. *(See `src/discovery.hydro`.)*
- [x] **Custom:** publish a minimal external service example with its own operations, event handling, invariant, state digest and restart behavior. Exercise it through Hydro and C. *(See `examples/custom_kv_service.hydro`, `examples/custom_kv_host.asm`, `tests/gengar_m3_test.c`.)*

### Observers and application integration

- [x] Emit ordered records for moves, events, operation decisions, lifecycle transitions and invariant failures. Keep observer state outside simulation snapshots and RNG streams. *(See `src/observe.hydro`, `src/service.hydro`.)*
- [x] Define bounded-buffer behavior for optional telemetry versus required replay evidence. Report truncation explicitly without changing simulated outcomes.
- [x] Add cross-capability safety checks and virtual-time liveness deadlines with stable invariant IDs. Report the failing component, operation and first failing step. *(See `src/invariants.hydro`.)*
- [x] Run one application through both normal and simulated adapters without changing its business logic. Port the Multiwire harness to the public service boundary and compare its no-fault behavior. *(See `examples/dual_adapter_app.hydro`, `tests/multiwire_service_adapter.hydro`; live `test-multiwire` remains gated on upstream Multiwire migrating its legacy Sapphire 1.x `.asm` stdlib imports.)*

**Exit:** A crash during an outstanding write and delayed send produces a documented, reproducible outcome across all affected services. Enabling coverage or tracing does not change decisions, failure signature or trace hash.

## M4 — Replay, diagnosis and shrinking

### Replay and trace formats

- [x] Distinguish three artifacts: replay inputs and decisions, optional diagnostic trace, and minimized standalone counterexample. Specify a versioned `.ggr` format with byte order, lengths, feature flags and compatibility rules.
- [x] Record simulation version, seed, normalized scenario, time settings, capability identities and versions, external inputs and nondeterministic decisions. Exclude pointers, padding and host timestamps.
- [x] Assign stable sequence and parent IDs to operations, scheduled events, hook outcomes and failures. Include enough context to follow a causal chain without recording raw payloads by default.
- [x] Implement `gengar replay` with strict consumption checks. Diagnose missing, extra, out-of-order or incompatible decisions and truncated artifacts at the first affected record.
- [x] Implement `gengar explain` for a failure timeline and first-divergence comparison. Report expected versus actual time, component, operation and digest; support readable and machine-readable output.
- [x] Support caller-owned streaming buffers and host-side file adapters. Test malformed lengths, unknown versions, incomplete traces and replay across architectures.

### Restorable checkpoints

- [x] Keep `Mist` and snapshot hashes as digest operations. Define a separate, pointer-free checkpoint contract with size discovery, save, validation and restore.
- [x] Capture time, step and phase, schedule cursor, heap, tie sequence, cancellations, scoped fault state, RNG streams, decision cursor, counters, hash state and capability data at safe boundaries.
- [x] Rebind callback addresses and caller storage by stable identity. Reject unsupported capabilities, mismatched versions or insufficient space before replacing live state.
- [x] Restore into different addresses and compare the entire continuation to uninterrupted execution. Include pending timers, delayed payloads, dirty storage, active hooks and a crashed node.
- [x] Implement `fork` into independent caller-owned state. Verify a mutation in one branch cannot affect another or the original checkpoint.

### Counterexample reduction (`src/scenario.hydro`)

- [x] Preserve the exact `(fail_kind, fail_cap_id, fail_inv_code)` oracle, original move seeds and ordering. Allow an application to require a stronger failure identity when codes are shared.
- [x] Retain subset, complement and pair deletion. Add reductions for execution horizon, node set, event choices, targets, numeric parameters and application-supplied inputs. Reject invalid candidates separately from passing ones.
- [x] Handle non-monotonic parameters and interdependent choices. Define a deterministic reduction order and report attempted reductions, remaining work and budget exhaustion without claiming a universal minimum size.
- [x] Reuse only checkpoints whose prefixes are unchanged. Compare accelerated reductions with fresh replay and never accept a counterexample solely from cached state.
- [x] Emit standalone TOML when sufficient, otherwise include the required decision stream. Reparse the emitted artifact and run twice from fresh state; require the original failure signature and identical final hashes for both minimized runs.
- [x] Update `README.md` and `docs/spec.md` to distinguish reproducibility, local minimality and global minimality. Include a failure requiring more than three moves.

**Exit:** A failure captured on one supported architecture replays on the other. A deliberately changed decision yields a precise first-divergence report. A restored run and a fresh run agree, and the minimized artifact reproduces without the original workspace.

## M5 — Exploration and ecosystem integration

### Deterministic search

- [ ] Introduce choice points for runnable tasks, eligible deliveries, fault policies and application inputs. Enumerate alternatives by stable identity; preserve mandatory causal ordering and fixed-step defaults.
- [ ] Implement `gengar explore` with seed sweeps, deterministic schedule enumeration and checkpoint-based branching. Expose caller-selected limits for work, depth, memory and virtual time; report the stop reason and unexplored frontier.
- [ ] Persist and resume the frontier, generator streams and corpus metadata. Verify interrupted and uninterrupted searches visit the same choices under the same strategy and budget.
- [ ] Extend `src/coverage.hydro` with useful state, transition, operation and invariant coverage. Separate feedback used by the search from simulation state and version the coverage schema.
- [ ] Generate valid scenarios from capability declarations and move metadata. Mutate timing, targets, ordering, fault combinations and application inputs while preserving references and required preconditions.
- [ ] Retain interesting inputs in a reproducible corpus. Deduplicate by failure identity and comparable state evidence; do not treat a coverage hash collision as proof of equivalent states.
- [ ] Compare any pruning strategy with exhaustive enumeration on small models. Document assumptions and label incomplete exploration honestly; reserve exhaustive claims for fully visited finite spaces.
- [ ] Partition searches across workers with independent state, deterministic work IDs and stable result merging. Compare single-worker and parallel findings for the same logical search budget.
- [ ] Route discoveries through M4 replay and shrinking. Save a standalone reproducer before reporting a confirmed failure; classify divergent replays separately.

### Developer workflow and release

- [ ] Finish `gengar check`, `run`, `replay`, `explain`, `shrink` and `explore` help, examples, exit statuses and structured output. Make `check` validate configuration, capability references and sizing without executing the application.
- [ ] Publish a Hydro package example, a static/shared C example and binding guidance for Rust and Go. Verify callback lifetime, handle ownership and reset behavior across repeated episodes.
- [ ] Add pinned integration runs for Multiwire and a Ruby OS EXE1 service harness. Keep a self-contained example available when downstream projects are absent; make required integration jobs fail on unexpected skips.
- [ ] Add a small model with a known interleaving failure and a corrected implementation. Show discovery, explanation, shrinking and regression replay in a complete tutorial.
- [ ] Run short deterministic corpus replays per change and larger scheduled campaigns. Retain newly confirmed regressions, toolchain versions and performance trends; distinguish coverage growth from test success.
- [ ] Revisit M0 measurements for fixed-step operation, idle skipping, hook overhead, checkpoint size, restore cost and executions per second. Document tradeoffs and investigate regressions using comparable workloads.
- [ ] Publish the migration guide, compatibility matrix, artifact version policy and release checklist. Verify installation and downstream builds from a clean release archive before retiring legacy entry points.

**Exit:** Starting from a documented seed and budget, exploration finds the known interleaving failure, emits a minimized independent reproducer and explains it. The corrected implementation passes that regression. Resuming or changing worker count does not alter the promised search results.
