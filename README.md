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
- **Declarative `vapor.toml` Scenarios**: Strict integer-only TOML schema parsed via freestanding `std/toml.asm` (floating-point values are hard-rejected with `VAPOR_ERR_FLOAT_REJECTED`).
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
sapphire.toml                  Package manifest (vapor = "vapor")
Makefile                       Build, static contracts, dual-arch tests, EXE1 smoke
README.md                      Overview & quick reference
docs/spec.md                   Complete VAPOR architecture, ABI, TOML & shrinker spec
include/vapor.h                Zero-malloc, zero-libc C/Rust/Go public header
src/                           Authoritative Hydro sources
  types.hydro                  Move IDs, frozen POD structs, SplitMix64/Xoshiro256**, integer hashing
  net.hydro                    CAP_NET virtual packet fabric
  storage.hydro                CAP_STORAGE crashable durable KV store
  clock.hydro                  CAP_CLOCK per-node skewed & freezable virtual clock
  coverage.hydro               Caller-owned state-space & transition coverage bitsets
  engine.hydro                 Binary min-heap discrete-event orchestrator
  scenario.hydro               TOML parser, swarm generator, Zeller ddmin shrinker, repro formatter
vapor/                         Reproducible portable Sapphire assembly (0 B emitted on import)
  lib.asm                      Umbrella package module (emits vapor.rodata + vapor.text)
  dispatch.asm                 Portable indirect callback trampolines (zero if_arch, NULL-safe)
  *.asm                        Generated from src/*.hydro
c_api/                         Portable C ABI wrapper (c_api.hydro -> c_api.asm + c_abi.asm)
cli/                           Standalone freestanding CLI (help, moves, self-test, run, shrink)
examples/                      Declarative TOML scenarios
  sandstorm_recovery.toml      Compound Sandstorm + Whirlpool + TrickRoom + HealBell/Haze/Safeguard/Mist
  crash_recovery.toml          WillOWisp crash-at-write + Recover + Safeguard + Mist
  toxic_escalation.toml        Toxic + Spikes + ThunderWave + Refresh + Aromatherapy + Safeguard
tests/
  test_core.hydro/.asm         9 core dual-arch unit & determinism tests
  host_test.asm                Native x86-64 / QEMU AArch64 / macOS runner
  exe_smoke.asm                Freestanding EXE1 W^X smoke binary
  c_api_test.c                 C ABI static & shared library verification suite
  multiwire_vapor_test.hydro   Real cross-project Multiwire (MWR1) x VAPOR adversarial suite
  multiwire_vapor_host.asm     Dual-arch cross-project host runner
```

## Quick Start

### Building & Core Verification

Requires `hydro` and `sapphire` (defaulting to `~/Projects/sapphire/`) and `qemu-aarch64` for ARM64 verification on x86-64 hosts:

```sh
make hydro   # Recompile src/*.hydro -> vapor/*.asm (reproducible)
make check   # Static Sapphire contract verification (sysv_x64, aapcs64, darwin_a64)
make test    # Run native x86-64 & QEMU AArch64 suites and assert bit-identical TRACE_HASH
make exe     # Build dual-arch freestanding EXE1 smoke binaries (Ruby OS)
make all     # check + test + exe
```

### Standalone CLI

```sh
./build/vapor moves
./build/vapor self-test
./build/vapor run examples/sandstorm_recovery.toml
./build/vapor run examples/crash_recovery.toml
./build/vapor run examples/toxic_escalation.toml
./build/vapor shrink examples/sandstorm_recovery.toml --target split-brain --out repro.toml
```

### Cross-Project `sharkkhq/multiwire` (`MWR1`) Verification

`tests/multiwire_vapor_test.hydro` wraps a real two-peer **Multiwire (`MWR1`)** session pair (`Noise_IK` handshake, ChaCha20-Poly1305 AEAD, 256-bit replay window, 6-channel SACK multiplexer, Westwood+ congestion pacer) as a `CAP_KIND_CUSTOM` capability communicating exclusively through VAPOR's `CAP_NET` and `CAP_CLOCK`:

```sh
~/Projects/sapphire/hydro compile -t portable --reproducible -I . -I ../multiwire -I ~/Projects/sapphire \
    tests/multiwire_vapor_test.hydro -o tests/multiwire_vapor_test.asm
~/Projects/sapphire/sapphire check --prune -I . -I ../multiwire --target sysv_x64,aapcs64 --contracts tests/multiwire_vapor_host.asm
~/Projects/sapphire/sapphire build -I . -I ../multiwire --target sysv_x64 -o build/multiwire_vapor_test_x64 tests/multiwire_vapor_host.asm
~/Projects/sapphire/sapphire build -I . -I ../multiwire --target aapcs64  -o build/multiwire_vapor_test_arm64 tests/multiwire_vapor_host.asm
./build/multiwire_vapor_test_x64
qemu-aarch64 ./build/multiwire_vapor_test_arm64
```

## License

See [LICENSE](LICENSE).
