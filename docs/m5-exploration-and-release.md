# Gengar M5 — Deterministic Exploration, Ecosystem Integration & Release Guide

## 1. Deterministic Exploration Architecture

Gengar M5 builds a zero-libc, zero-heap deterministic exploration engine on top of the M2 kernel, M3 simulated services, and M4 replay/checkpoint/shrink pipeline:

- **Coverage v2 ([src/coverage.hydro](file:///home/sky/projects/vapor/src/coverage.hydro)):** Versioned schema (`GENGAR_COV_SCHEMA_V2 = 2`, `"GCOV"` wire format) tracking four caller-owned bitsets — **state**, **transition**, **operation**, and **invariant** coverage — strictly isolated from simulation RNG and snapshot hashes, with bitwise-OR deterministic worker merging (`cov_v2_merge`).
- **Choice Points & Valid Scenario Generation ([src/choice.hydro](file:///home/sky/projects/vapor/src/choice.hydro)):**
  - Enumerates runnable tasks (`choice_enum_tasks`), head-of-line per-link deliveries (`choice_enum_deliveries`, strictly preserving mandatory per-link causal ordering), fault policies, and application inputs sorted by `(causal_key ASC, option_id ASC)` so index `0` always preserves fixed-step defaults.
  - Generates and mutates valid v2 scenarios (`gen_scenario`, `gen_mutate_scenario`) from `src/catalog.hydro` move metadata and capability masks, validating every candidate with `gen_validate_scenario` and rolling back invalid mutations.
- **Exploration Engine ([src/explore.hydro](file:///home/sky/projects/vapor/src/explore.hydro)):**
  - Strategies: `EXPLORE_STRAT_SEED_SWEEP`, `EXPLORE_STRAT_SCHED_ENUM`, `EXPLORE_STRAT_CKPT_BRANCH`, and `EXPLORE_STRAT_COV_GUIDED`.
  - Caller-selected limits: `max_executions`, `max_depth`, `max_frontier_bytes`, `max_virtual_time_ns`, `stop_on_first_fail`.
  - **Honest Completeness & Pruning:** `exhaustive_claim` is set to `1` **only** when `stop_reason == EXPLORE_STOP_EXHAUSTED`, `pruned_count == 0`, `unexplored_frontier == 0`, and `truncated == 0`. Enabling `EXPLORE_PRUNE_EXACT_EVIDENCE` compares full 48-byte `GengarStateEvidence` tuples (never treating a hash collision as state equivalence) and explicitly clears `exhaustive_claim`.
  - **Persist & Resume (`"GEXP"` v1):** Little-endian integrity-hashed serialization of config, stats, full 256-bit `VaporRng`, FIFO frontier, corpus, visited evidence, and Coverage v2 bitsets. Interrupted and resumed searches visit the exact same choices in the exact same order.
  - **Deterministic Parallel Workers:** `explore_partition_work` + `explore_work_id` partition logical work independently of worker count; `explore_merge_results` + `explore_sort_corpus` produce canonical merged findings identical to single-worker execution.
  - **M4 Confirmation Pipeline:** Discovered failures are confirmed via deterministic replay (`explore_confirm_failure`), classifying `CONFIRMED` vs `DIVERGENT` separately and emitting standalone `.ggr` / `.toml` reproducers.

---

## 2. Continuous Corpus & Performance Trends (M0–M5)

Measured on native Linux `aarch64` (`make bench-m5`, `make bench-m3`):

| Workload | Measurement | Notes |
| --- | --- | --- |
| Fixed-step 10,000 steps | `97.45 ns/step` (`974.5 µs` total) | M2 kernel (`SIM_VERSION_GENGAR_V2`) |
| Event-driven 10,000 steps (2 moves) | `3.20 µs` total (**304.53x** speedup) | Bit-identical `trace_hash` (`hash_match=1`) |
| M3 Hook fast path (no hooks) | `7.21 ns/op` | Zero-overhead bypass |
| M3 Hook active `DELAY` + RNG | `39.63 ns/op` | Full policy + RNG draw |
| M4 Kernel checkpoint size | `10,464 bytes` | Pointer-free little-endian `"GCKP"` v1 |
| M4 Kernel checkpoint save / load | `33.79 µs` / `44.99 µs` | Full integrity validation before mutation |
| M5 Exploration sweep (50k execs) | **2,036,038 execs/sec** | Includes Coverage v2 + corpus retention |

**Continuous Corpus Policy:**
- Run short deterministic corpus & parity checks per commit (`make test-m4 test-m5 test-cli test-examples test-ruby-exe1`).
- Run larger scheduled seed sweeps and retain any confirmed regressions as standalone `.ggr` + `.toml` artifacts alongside the Sapphire toolchain version.
- Always distinguish **coverage growth** (`cov_digest` / `unique_*`) from **test pass/fail** (`failures_confirmed == 0`).

---

## 3. Compatibility Matrix & Artifact Version Policy

| Surface | Format / ABI Version | Compatibility Guarantee |
| --- | --- | --- |
| `libvapor.a` / `libvapor.so` (`include/vapor.h`) | M0 Frozen (47 symbols) | Frozen bit-identical parity with `tests/baseline/m0_golden.json` |
| `libgengar.a` / `libgengar.so` (`include/gengar.h`) | Gengar v2.0 (298 symbols) | Additive-only evolution within v2.x; `<= 6` register args across `sysv_x64`, `aapcs64`, `darwin_a64` |
| Scenario TOML (`[vapor]` / `[gengar]`) | `v1` and `v2` | Explicit `version` / `sim_version`; unsupported versions fail with `GENGAR_ERR_UNSUPPORTED_VERSION` |
| Replay / Trace / Counterexample (`.ggr`) | `"GGR\0"` v1.0 | Tagged sections + `req_flags` / `feature_flags` + 64-bit integrity hash |
| Checkpoint (`"GCKP"`) | v1 | Pointer-free, little-endian, validated before mutation |
| Explorer State (`"GEXP"`) | v1 | Pointer-free, little-endian, integrity-hashed frontier + RNG + corpus + Coverage v2 |
| Coverage (`"GCOV"`) | Schema v2 | Versioned 4-bitset wire format |

---

## 4. Release Checklist

- [x] `make check` passes with 0 violated, 0 unproven, 0 findings across `sysv_x64`, `aapcs64`, `darwin_a64`
- [x] `make test test-c test-gengar test-m3 test-m4 test-m5 test-cli test-examples test-ruby-exe1 test-baseline exe` all pass
- [x] Clean release archive build (`make verify-release` / [scripts/verify_release_archive.sh](file:///home/sky/projects/vapor/scripts/verify_release_archive.sh)) compiles `lib`, `cli`, C static/shared examples, and runs `gengar check` + `gengar explore` from an isolated `git archive`
- [x] Migration guides ([docs/migration-m2.md](file:///home/sky/projects/vapor/docs/migration-m2.md), [docs/bindings-rust-go.md](file:///home/sky/projects/vapor/docs/bindings-rust-go.md), [docs/tutorial-interleaving.md](file:///home/sky/projects/vapor/docs/tutorial-interleaving.md)) published
- [x] Legacy `vapor` entry points remain intact until a formal deprecation window after clean-archive downstream verification
