# Changelog

All notable changes to Gengar (formerly VAPOR) are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [2.0.0] - 2026-12-31

First complete Gengar v2 release on native Sapphire 2.0/2.1, preserving full frozen
VAPOR M0 compatibility (`libvapor.a` / `libvapor.so`, 47 symbols, exact `m0_golden.json`).

### Added
- **M0–M1 (Sapphire 2.0/2.1 Migration & Rebrand):**
  - Native Sapphire 2.0/2.1 build with multi-target static contract proofs (`sysv_x64`, `aapcs64`, `darwin_a64`).
  - Dual-brand `gengar` / `vapor` libraries (`libgengar` + frozen `libvapor`) and CLI binaries.
  - Declarative `[gengar]` v2 TOML schema with `gengar migrate` from legacy `[vapor]` v1 scenarios.
- **M2 (Deterministic Kernel & Capabilities):**
  - Event-driven idle-skipping `GengarKernel` (`kernel_run_event_driven` matching `kernel_run_fixed_step` bit-for-bit).
  - Versioned capability registry (`CAP_NET`, `CAP_STORAGE`, `CAP_CLOCK`, `CAP_CUSTOM`) with generational event handles and caller-owned buffers.
- **M3 (Operation Hooks & Simulated Services):**
  - Typed operation hooks (`PASS`, `DROP`, `DELAY`, `DUPLICATE`, `CORRUPT`, `FAIL`, `STALL`, `REDIRECT`), legality validation, reentrancy guards, composable fault policies, and zero-overhead no-hook fast path.
  - Pointer-free 64-byte observer records (`GengarObsRecord`) and invariant tracker (`src/invariants.hydro`).
  - All 8 built-in simulated services: `Process`, `NetV2`, `StorageV2`, `ClockV2`, `Scheduler`, `Resources`, `Fs`, and `Discovery`, plus unified `GengarService` dual-adapter (`GengarNormalEnv` / `GengarSimEnv`).
- **M4 (Replay, Checkpoints & Shrinking):**
  - Versioned `.ggr` (`"GGR\0"` v1.0) replay/trace/counterexample artifacts with `gengar replay` and `gengar explain` first-divergence diagnosis.
  - Pointer-free `"GCKP"` v1 restorable checkpoints and `fork` for `GengarKernel` and `GengarSimEnv`.
  - `shrink_v2` multi-stage counterexample reduction with checkpoint prefix caching and standalone double-run verification.
- **M5 (Exploration & Ecosystem Integration):**
  - Coverage v2 (`"GCOV"` schema v2), deterministic choice points, valid scenario generator/mutator, and exploration engine (`src/explore.hydro`) with `"GEXP"` v1 persist/resume, canonical multi-worker merging, and honest exhaustiveness claims.
  - `gengar check`, `gengar explore`, `gengar version` CLI commands, 298-symbol `libgengar` C ABI, Hydro/C examples, Rust/Go binding guide, interleaving tutorial, and Ruby OS EXE1 + Multiwire integration harnesses.
- **Dogfooding Regression Suite & CI/CD:**
  - Gengar-on-Gengar self-verification suite (`tests/dogfood/`) covering differential execution, checkpoint/fork metamorphism, StorageV2+FS crash consistency, hook legality/reentrancy, wire-format adversarial fuzzing, meta-explore/shrink consistency, canary fault detection, and cross-arch regression corpus replay.
  - GitHub Actions CI (`ci.yml`) with fast per-commit checks, scheduled deep dogfooding, and tag-driven release packaging (`release.yml`).
