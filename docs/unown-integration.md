# Gengar <-> Unown Freestanding Integration Guide

This document describes the freestanding, multi-architecture (`sysv_x64`, `aapcs64`, `darwin_a64`) **Gengar <-> Unown** integration layer and prototype harness. It exercises both directions of integration in a single zero-libc, zero-global-state binary:

1. **Unown -> Gengar (Symbolic Synthesis & Proof Checking)**: Synthesizing adversarial interleaving schedules in 16-bit `QF_BV` (`LocalBvBlaster` -> Unown `AstContext` + `SatSolver`), independently certifying witnesses via `model_check.verify_bv_assertions`, verifying base encoding non-vacuity and UNSAT proofs via `drat.verify`, cross-checking all 6 legal schedules concretely in both buggy and fixed modes, and gating symbolic bug reports behind concrete `GengarKernel` replay + `explore_confirm_failure` double-replay confirmation (verifying real bank `snap_hash` and `trace_hash` separately).
2. **Gengar -> Unown (Deterministic Fault Injection & Fuzzing)**: Driving Unown's CDCL solver with Gengar's `VaporRng`, `GengarResources` memory quotas (`2048 B` node limit triggering `GENGAR_ERR_NO_MEM`), and `std/alloc/seg.hydro` `SegHooks` callbacks (`res_alloc` / `res_free`) to verify fail-closed `STATUS_UNKNOWN` OOM handling, constrained-arena bit-blaster OOM handling, conflict-budget exhaustion, single and nested incremental `scope_push`/`scope_pop` rollback soundness (checking both opposite-literal SAT and base-clause preservation), and zero memory/resource leaks (`bytes_used == 0` and `res_is_clean == 1`).

---

## 1. Architecture & File Layout

| File | Role |
|---|---|
| `gengar/smt_layer.asm` | Optional freestanding SMT package layer. Emits **0 bytes on import**; callers emit `smt.text` and `smt.rodata` alongside `gengar.text` and `gengar.rodata`. Bundles Unown's core/SAT/proof modules plus extra Sapphire stdlib dependencies (`seg`, `fmt`, `hashmap`, `fnv`, `atomic`) without duplicating `std/mem.hydro`. |
| `examples/unown_harness.hydro` | Pure-integer, `syscalls none` harness implementing all 4 self-verifying scenarios and accumulating a deterministic 64-bit FNV-1a parity hash (`UNOWN_HARNESS_HASH`). Prints `UNOWN_HARNESS_ERR=<signed rc>` on failure. |
| `examples/unown_harness_host.asm` | Minimal W^X ELF64 / Mach-O executable host for `sysv_x64`, `aapcs64`, and `darwin_a64`. Owns all solver/OOM/output arenas in BSS, flushes formatted output via `std/os/io.asm` (failing closed on short/failed writes), and normalizes any non-zero harness error to exit status `1`. |

### Boundary Guarantees

- **Zero overhead on the Gengar kernel**: `gengar/lib.asm` and `src/*.hydro` are untouched. Binaries that do not import `gengar/smt_layer.asm` pay 0 bytes.
- **Zero OS syscalls inside solver & model**: Unown runs 100% over caller-owned BSS arenas via `std/alloc/seg.hydro` (`SegAlloc` + `SegHooks`), with zero `mmap`/libc dependencies.
- **RNG & trace-hash isolation**: Unown never shares PRNG state with `GengarKernel`. Concrete replay executes in a fresh `GengarKernel` with explicit seed and decoded `VaporMove` actions.
- **Concrete confirmation gate**: A symbolic `STATUS_SAT` witness is never trusted on its own; it must pass (a) Unown's independent `model_check.verify_bv_assertions`, (b) concrete `GengarKernel` execution reproducing the invariant failure, and (c) fresh double-replay confirmation via `explore_confirm_failure` (`EXPLORE_FAIL_CONFIRMED`) checking both `snap_hash` and `trace_hash`.
- **Fail-closed resource bounds**: Under `GengarResources`-enforced OOM injection or tiny `conflict_budget`, Unown returns `STATUS_UNKNOWN` (never `STATUS_SAT`/`STATUS_UNSAT`), and releases all `SegAlloc` and `GengarResources` allocations (`alloc.bytes_used == 0`, `res_is_clean == 1`, `frees == grants_used`). Under mid-encoding bit-blaster pool exhaustion (`LocalBvBlaster` with `uast.init` + `bv_init_with_caps` succeeding), `encode_bank_qfbv` fails closed (`false`, `bv.oom != 0`) with zero leaks.

### Scope & Honest Verification Boundaries

- The prototype harness uses a compact, fail-closed 16-bit `QF_BV` bit-blaster (`LocalBvBlaster`) over Unown's `AstContext` / `SatSolver` / `BvModelView` / `model_check` / `drat` modules for the 4-step bank model, rather than invoking `bv_blast.hydro` directly (see Section 2 below).
- Scenario 2 proves UNSAT of the fixed-model bit-blasted CNF (verified non-vacuous via a base-SAT check and certified via `drat.verify`), and independently validates model-vs-implementation fidelity by exhaustively executing all `C(4,2) = 6` legal schedules concretely in both buggy (`4/6` fail) and fixed (`6/6` pass) modes.
- Static contract verification covers `sysv_x64`, `aapcs64`, and `darwin_a64`; runtime cross-arch parity runs natively on the Linux host architecture (`aarch64` or `x86_64`) and under QEMU user emulation for the sibling Linux architecture (`darwin_a64` executes natively on macOS Apple Silicon hosts and is contract-checked elsewhere).

---

## 2. Subtle Unown & Sapphire 2.1.0 Integration Details

1. **`.asm` Trampolines for `drat.hydro` (Zero Modifications to Sapphire)**:
   `third_party/unown/unown/proof/drat.hydro` defines `alias proof_del = _proof_remove` inside an inline `asm` block targeting a non-exported Hydro function. Sapphire 2.1.0's assembler compiles `drat.hydro` cleanly when imported from `.asm`, whereas Hydro's `.hydro -> .hydro` import scanner rejects that private alias (which also affects `bv_blast.hydro` and `array.hydro`).
   - `gengar/smt_layer.asm` imports `drat.hydro` directly in `.asm` and exposes contract-checked trampolines (`drat_proof_init`, `drat_proof_free`, `drat_log_init`, `drat_log_free`, `drat_log_add_clause`, `drat_verify`), plus both `text` and `rodata` regions (verified for both pruned and unpruned builds).
   - `examples/unown_harness_host.asm` binds those function pointers into the `Callbacks` table passed to `unown_harness.hydro`, allowing Hydro code to invoke Unown's real DRAT recorder and independent verifier with zero modifications to Sapphire.
2. **Constant `LIT_TRUE = 0` / `LIT_FALSE = 1` Convention**:
   Unown's `BvModelView` / `model_check` bit-vector evaluator expects variable `0` (`lit 0 = LIT_TRUE`) to be pinned true in the `SatSolver` (and recorded in `ClauseLog` when DRAT verification is enabled).
3. **Fail-Closed OOM & Budget Return Status**:
   In `third_party/unown/unown/sat/cdcl.hydro`, both `s.oom != 0` and `conflict_budget` exhaustion return `STATUS_UNKNOWN` (`2`), strictly refusing to emit `STATUS_SAT` (`1`) or `STATUS_UNSAT` (`0`).

---

## 3. Build, Static Contract Check & Cross-Arch Verification

Requires a Sapphire `>= 2.1.0` checkout containing `third_party/unown` (e.g. `../sapphire`, or override via `SAPPHIRE=/path/to/sapphire` and `SAPPHIRE_DIR=/path/to/sapphire`; CI pins `sharkkhq/sapphire@dc8760fa82e0d7af08c95a33a949a4db4dc12e27`).

### Recommended Make Target

```sh
# Auto-discovers Sapphire & third_party/unown; fails if absent when REQUIRE_UNOWN=1
REQUIRE_UNOWN=1 make test-unown

# Or pass explicit overrides
make SAPPHIRE=../sapphire/sapphire SAPPHIRE_DIR=../sapphire REQUIRE_UNOWN=1 test-unown
```

### Direct Sapphire Commands (Linux `aarch64` host + `qemu-x86_64`)

```sh
SAPPHIRE_DIR="${SAPPHIRE_DIR:-../sapphire}"
SAPPHIRE="${SAPPHIRE:-$SAPPHIRE_DIR/sapphire}"

# 1. Static contract verification across all 3 canonical targets
"$SAPPHIRE" check --prune \
  -I . -I "$SAPPHIRE_DIR" \
  --target sysv_x64,aapcs64,darwin_a64 \
  --contracts --failures-only \
  examples/unown_harness_host.asm

# 2. Build freestanding x86_64 and ARM64 binaries
mkdir -p build
"$SAPPHIRE" build --prune \
  -I . -I "$SAPPHIRE_DIR" \
  --target sysv_x64 -o build/unown_harness_x64 \
  examples/unown_harness_host.asm

"$SAPPHIRE" build --prune \
  -I . -I "$SAPPHIRE_DIR" \
  --target aapcs64 -o build/unown_harness_arm64 \
  examples/unown_harness_host.asm

# 3. Execute native and emulated Linux binaries and verify bit-identical output
chmod +x build/unown_harness_x64 build/unown_harness_arm64
./build/unown_harness_arm64 > build/unown_harness_arm64.out
qemu-x86_64 ./build/unown_harness_x64 > build/unown_harness_x64.out
diff -u build/unown_harness_arm64.out build/unown_harness_x64.out
```

---

## 4. Measured Results

### Static Contract Proofs (`sapphire 2.1.0`)
- `sysv_x64`: `449 proven, 0 violated, 0 unproven, 0 findings`
- `aapcs64`: `449 proven, 0 violated, 0 unproven, 0 findings`
- `darwin_a64`: `449 proven, 0 violated, 0 unproven, 0 findings`

### Binary Sizes (Pruned, Zero-Libc, Standalone)
- `build/unown_harness_x64`: `176 KiB`
- `build/unown_harness_arm64`: `192 KiB`
- Unpruned `aapcs64` build also verified to link cleanly (emitting `smt.rodata`) and produce the exact same hash.

### Bit-Identical Cross-Architecture Output (`aarch64` native == `qemu-x86_64`)

```text
SCENARIO_1_SYNTH_CONFIRM: status=SAT model_check=OK witness=0,1,1,0 inv=3001 total=260 confirm=CONFIRMED
SCENARIO_2_DRAT_FIXED: base=SAT status=UNSAT drat_verify=OK proof_words=223 clauses=3050 fixed_pass=6/6 buggy_fail=4/6
SCENARIO_3_UNSAT_CORE: input_assumps=6 core_len=3 core_mask=0x000000000000002a minimal=3/3_OK
SCENARIO_4_FAULT_FUZZ: oom_fail_closed=OK res_denials=1 res_clean=1 bv_oom=OK budget_unknown=OK scopes_sat=8 scopes_unsat=8 nested=OK leaks=0
UNOWN_HARNESS_HASH=0x2eb83209ec903af9
UNOWN_HARNESS_OK
```
