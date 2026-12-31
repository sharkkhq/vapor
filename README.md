# VAPOR

**Verification through Adversarial Perturbation and Operational Replay** — a freestanding, 100% deterministic simulation testing and fault-injection engine written in [Hydro](https://github.com/sharkkhq/sapphire) and compiled to reproducible, dual-architecture portable [Sapphire](https://github.com/sharkkhq/sapphire) assembly (`sysv_x64`, `aapcs64`, `darwin_a64`, `EXE1`).

VAPOR has **zero libc dependencies, zero OS syscalls in core simulation, zero heap allocations, zero floating-point/SIMD instructions, and zero mutable globals**. Callers own all engine, capability, event, packet, storage, clock, coverage, and move buffers. Every simulation produces a bit-for-bit identical ASLR-independent `trace_hash` across `x86_64` and `aarch64`.

## Key Properties

- **18 Orthogonal Pokemon Condition & Cure Moves (+ `Aromatherapy` Alias)**: Expressive, zero-bloat vocabulary spanning network loss/reorder/duplication/corruption/partitions, tail-latency spikes, node stalls, compounding fault escalation, clock skew, syscall error injection, bounded crash countdowns, targeted/global cures, durable reboot recovery, invariant shields, and deterministic snapshot checkpoints.
- **Deterministic Discrete-Event Orchestrator**: Binary min-heap strictly ordered by `(deliver_at_ns, tie_seq)` with saturating `u64` causal time (`engine.now_ns` never rewinds, even under negative `TrickRoom` skew) and domain-separated `SplitMix64` + `Xoshiro256**` PRNG streams (`DOMAIN_ENGINE`, `DOMAIN_NET`, `DOMAIN_STORAGE`, `DOMAIN_CLOCK`, `DOMAIN_SWARM`, `DOMAIN_MOVE`).
- **Three Built-In Capabilities + Deep Programmable `CAP_KIND_CUSTOM` API**:
  - `CAP_NET` (`VaporNet`): Asymmetric per-node packet fabric with in-place payload compaction, pull (`net_recv`) or push (`net_set_deliver_cb`) delivery, 1-bit payload corruption, duplication storms, and delayed queue flushing.
  - `CAP_STORAGE` (`VaporStorage`): Crashable key-value store strictly separating volatile vs. durable (`storage_sync`) state, `WillOWisp` crash-at-write, intra-episode `Recover` (`volatile := durable`), and inter-episode `Reset` (full wipe).
  - `CAP_CLOCK` (`VaporClock`): Per-node signed skew and `ThunderWave` clock freezes without ever rewinding causal simulation time.
  - `CAP_KIND_CUSTOM`: Register any protocol, state machine, or distributed service via portable indirect callbacks (`apply_move_fn`, `step_fn`, `check_inv_fn`, `snap_hash_fn`, `reset_fn`) with Go `cgo`-safe `uint64_t user_ctx`.
- **Declarative `vapor.toml` Scenarios**: Strict integer-only TOML schema parsed via freestanding `std/toml.hydro` (floating-point values are hard-rejected with `VAPOR_ERR_FLOAT_REJECTED`).
- **Automatic Zeller `ddmin` Counterexample Shrinker**: Minimizes failing schedules down to minimal counterexamples (`<= 3` moves) using domain-separated `move_seed`, exact failure-signature matching `(fail_kind, fail_cap_id, fail_inv_code)`, pair-aware deletion, intensity/duration binary search, double-replay `trace_hash` verification, and reproducible `repro.toml` emission.
- **Universal Embeddings**: Native Hydro & Sapphire (`vapor/lib.asm`), zero-malloc C/C++/Rust/Go ABI (`include/vapor.h`, `libvapor.a`, `libvapor.so`), freestanding standalone CLI (`vapor`), and dual-arch `EXE1` binaries for Ruby OS.

## Pokemon Move Quick Reference

### Adversarial Cause Moves (`1..12`)

| ID | Move | Target | Key Parameters | Semantics |
| :-: | :--- | :--- | :--- | :--- |
| `1` | **`Smokescreen`** | Global | `intensity` (`0..100`) | Packet drop / visibility loss |
| `2` | **`ConfuseRay`** | Global | `intensity`, `latency_ms` (`param_i64` ns) | Packet reorder & random jitter |
| `3` | **`DoubleTeam`** | Global | `intensity`, `copies` (`param_u32`) | Packet duplication storm (extra uncorrupted copies) |
| `4` | **`TrickRoom`** | Node / `all` | `skew_ms` (`param_i64` signed ns) | Virtual clock skew (causal `now_ns` never rewinds) |
| `5` | **`Sandstorm`** | Global | `intensity`, `latency_ms` | Compound chaos: drop + reorder + dup + latency spikes |
| `6` | **`Spikes`** | Global | `intensity`, `latency_ms` | Tail-latency spike injection |
| `7` | **`ThunderWave`** | Node / `all` | `duration` | Node stall / backpressure (`VAPOR_ERR_STALLED`) + clock freeze |
| `8` | **`Toxic`** | Global | `intensity` (step delta) | Escalating fault intensity compounding every step |
| `9` | **`WillOWisp`** | Node / `all` | `intensity` (net) / `crash_write` (storage) | 1-bit packet corruption on `CAP_NET`; crash-at-write `#N` on `CAP_STORAGE` |
| `10` | **`Whirlpool`** | Node / `all` | `mask` (`param_i64` bitmask) | Asymmetric partition (`src -> dst` blocked per bit) or group split |
| `11` | **`Disable`** | Node / `all` | `err_code` (`param_i64`), `intensity` | Targeted capability/syscall error injection |
| `12` | **`PerishSong`** | Node / `all` | `duration` | Bounded countdown (`duration_steps`) to forced node crash |

### Cure, Recovery & Verification Moves (`101..106`)

| ID | Move | Alias | Target | Semantics |
| :-: | :--- | :--- | :--- | :--- |
| `101` | **`Refresh`** | — | Node / `all` | Cure all status, stall, partition, disable, and clock faults on `target` |
| `102` | **`HealBell`** | `Aromatherapy` | Global | Cure all node status/partition faults globally & flush delayed net queues |
| `103` | **`Haze`** | — | Global | Reset all global environmental modifiers & clock skews |
| `104` | **`Safeguard`** | — | Cap / `all` | Immediately enforce all capability invariants & arm fault-immunity shield (`duration`) |
| `105` | **`Recover`** | — | Node / `all` | Intra-episode reboot of crashed node (`volatile := durable`) |
| `106` | **`Mist`** | — | Global | Fold all capability `snap_hash` digests into deterministic `trace_hash` checkpoint |

See [`docs/spec.md`](docs/spec.md) for the complete wire/struct layout, TOML grammar, capability lifecycle, and `ddmin` shrinker proofs.

## Repository Layout

```text
sapphire.toml                  Sapphire 2.0/2.1 package manifest ([project], [package], [bin.*], [check])
Makefile                       Native Sapphire 2.0/2.1 builds with depfiles, contracts, dual-arch tests, EXE1
README.md                      Overview & quick reference
docs/spec.md                   Complete VAPOR architecture, ABI, TOML & shrinker spec
docs/baseline-m0.md            Frozen M0 baseline report (revisions, ABI, boundaries, benchmarks)
docs/verification-m1.md        M1 Sapphire 2.0/2.1 verification, cost audit, proofs & M0-vs-M1 diff
include/vapor.h                Zero-malloc, zero-libc C/Rust/Go public header
src/                           Canonical Hydro 2.0 sources (lowered directly in-process by Sapphire)
  lib.hydro                    Public Hydro re-export facade
  types.hydro                  Move IDs, distinct types, frozen POD structs, PRNG, saturating math
  net.hydro                    CAP_NET virtual packet fabric
  storage.hydro                CAP_STORAGE crashable durable KV store
  clock.hydro                  CAP_CLOCK per-node skewed & freezable virtual clock
  coverage.hydro               Caller-owned state-space & transition coverage bitsets
  engine.hydro                 Binary min-heap discrete-event orchestrator
  scenario.hydro               TOML parser, swarm generator, Zeller ddmin shrinker, repro formatter
vapor/                         Handwritten Sapphire facades & portable dispatch (0 B emitted on import)
  lib.asm                      Batteries-included umbrella (emits std/mem, std/toml, kernel, coverage, scenario)
  kernel.asm                   Minimal kernel layer (no std/mem or std/toml claims; multi-package safe)
  coverage_layer.asm           Optional coverage layer
  scenario_layer.asm           Optional scenario layer
  dispatch.asm                 Portable indirect callback trampolines (zero if_arch, NULL-safe)
c_api/                         Portable C ABI wrapper (c_api.hydro + c_abi.asm object root)
cli/                           Standalone freestanding CLI (vapor_cli.hydro + vapor_host.asm + host_io.asm)
examples/                      TOML scenarios, CLI reference protocol and Gengar custom timer app
tests/
  baseline/                    Frozen M0 golden JSON, symbol tables, shrink repro & benchmarks
  test_core.hydro              9 core dual-arch unit & determinism tests
  host_test.asm                Native / QEMU cross-arch host runner
  exe_smoke.asm                Freestanding EXE1 W^X smoke binary
  compose_sibling_test.asm     Multi-package composition test (vapor/kernel.asm + sibling std/mem consumer)
  c_api_test.c                 C ABI static & shared library verification suite
  m0_baseline_probe.c          Automated M0 ABI, PRNG, boundary, sweep & shrink differential probe
  m0_bench.c                   Repeatable 6-workload benchmark suite
  verify_parity.sh             Automated native vs QEMU cross-arch parity runner
  multiwire_vapor_test.hydro   Optional cross-project Multiwire (MWR1) x VAPOR adversarial suite
```

## Quick Start

### Building & Core Verification

Requires `sapphire` `>= 2.0.0` (auto-discovered from `PATH`, `../sapphire/sapphire`, or override via `SAPPHIRE=/path/to/sapphire`) and QEMU (`qemu-x86_64` on ARM64 hosts, or `qemu-aarch64` on x86-64 hosts) for cross-arch parity. No external `hydro` binary or generated `.asm` companions are needed:

```sh
sapphire inspect plan    # Inspect resolved native build plan from sapphire.toml
make check               # Static Sapphire contract verification (sysv_x64, aapcs64, darwin_a64)
make test                # Run native & QEMU cross-arch suites and assert bit-identical TRACE_HASH
make test-c              # Build & test static (libvapor.a) and shared (libvapor.so) C ABI suites
make test-baseline       # Verify 100% bit-for-bit parity against M0 golden JSON & 47 C symbols
make test-cli            # Verify CLI self-test, examples/*.toml, and shrink across x86_64 & aarch64
make exe                 # Build dual-arch freestanding EXE1 smoke binaries (Ruby OS)
make bench               # Run repeatable 6-workload performance benchmark suite
make all                 # Full check + test + lib + test-c + cli + test-cli + test-baseline + exe
```

### Standalone CLI

```sh
./build/vapor moves
./build/vapor migrate examples/sandstorm_recovery.toml --descriptive
./build/vapor migrate examples/gengar_v2_demo.toml --compat --out compat.toml
./build/vapor self-test
./build/vapor run examples/sandstorm_recovery.toml
./build/vapor run examples/crash_recovery.toml
./build/vapor run examples/toxic_escalation.toml
./build/vapor shrink examples/sandstorm_recovery.toml --target split-brain --out repro.toml
./build/gengar run examples/sandstorm_recovery.toml --target split-brain --record-ggr fail.ggr
./build/gengar replay fail.ggr --target split-brain
./build/gengar explain fail.ggr --json
```

`migrate` writes a normalized `[gengar]` schema v2 scenario to stdout unless `--out` is given. It defaults to simulation v2 and canonical move names; `--compat` selects simulation v1 and `--descriptive` selects descriptive aliases.

`replay` strictly replays a versioned `.ggr` artifact (verifying capability manifest, decisions, and final result) and diagnoses any first divergence; `explain` prints the causal timeline or compares two `.ggr` artifacts (`--compare`).

### Reproducibility vs. Local Minimality vs. Global Minimality

- **Reproducibility**: A saved `.ggr` artifact or standalone TOML counterexample replays to the exact same failure signature and `trace_hash` across fresh runs and supported architectures (`x86_64` and `aarch64`).
- **Local minimality**: `scenario_shrink` and `gengar_shrink_v2` guarantee that no single attempted reduction within the configured stage order and evaluation budget produces a smaller reproducing counterexample. Budget exhaustion is reported explicitly (`budget_exhausted`, `remaining_work`).
- **Global minimality**: Neither ddmin nor multi-stage shrinking claims a universal global minimum across arbitrary interdependent or non-monotonic fault schedules (e.g., a 4-move interdependent failure exercised in `tests/gengar_m4_test.c` reduces from 10 moves to the 4 required moves and narrows a non-monotonic intensity band `[40..60]` from `58` to `40`, without claiming optimality over all unvisited parameter combinations). See [docs/m4-replay-checkpoints-shrinking.md](docs/m4-replay-checkpoints-shrinking.md).

### Custom timer application

`examples/custom_timer_app.hydro` registers event and crash callbacks with `GengarKernel`. It cancels one of two timers and verifies that refreshing node 0 leaves node 1's countdown intact.

```sh
sapphire build --prune --target aapcs64 -o build/custom_timer examples/custom_timer_host.asm
chmod +x build/custom_timer
./build/custom_timer  # CUSTOM_TIMER_OK and TRACE_HASH (use sysv_x64 on Linux x86-64)
```

### Cross-Project `sharkkhq/multiwire` (`MWR1`) Verification

`tests/multiwire_vapor_test.hydro` wraps a real two-peer **Multiwire (`MWR1`)** session pair (`Noise_IK` handshake, ChaCha20-Poly1305 AEAD, 256-bit replay window, 6-channel SACK multiplexer, Westwood+ congestion pacer) as a `CAP_KIND_CUSTOM` capability communicating exclusively through VAPOR's `CAP_NET` and `CAP_CLOCK`:

```sh
make MULTIWIRE_DIR=../multiwire test-multiwire
```

## License

See [LICENSE](LICENSE).
