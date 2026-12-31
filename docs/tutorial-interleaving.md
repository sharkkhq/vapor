# Tutorial: Discovering, Explaining, and Fixing an Interleaving Failure with Gengar

This tutorial walks through the complete M5 workflow using the built-in concurrent-transfer model ([examples/interleaving_bank.hydro](file:///home/sky/projects/vapor/examples/interleaving_bank.hydro)):

1. **Discover** an interleaving bug with `gengar explore`
2. **Explain** the exact causal schedule with `gengar explain`
3. **Reproduce** the standalone counterexample with `gengar replay`
4. **Verify the fix** by replaying the counterexample and exhaustively exploring the fixed implementation

---

## The Model

Initial state: Account `A = 100`, `B = 100`, `C = 0` (`total = 200`).
Two concurrent tasks run cooperatively across 3 phases separated by deterministic yield/choice points:
- **Task 1:** transfer `60` from `A` to `B`
- **Task 2:** transfer `60` from `A` to `C`

Each task executes:
1. `READ_CHECK`: read `bal_a` into local `cached_a`; abort if `cached_a < 60`.
2. `DEBIT_A`: write `bal_a = cached_a - 60`.
3. `CREDIT_DST`: add `60` to `B` (Task 1) or `C` (Task 2).

- Under the **default sequential schedule** (`[0, 0, 0, 0]`), Task 1 completes (`A=40, B=160`), then Task 2 sees `A=40 < 60` and aborts cleanly (`total = 200`, PASS).
- Under **interleaved schedules** in `buggy` mode (no lock), both Task 1 and Task 2 pass `READ_CHECK` seeing `A = 100`, then both overwrite `bal_a = 40` and credit `B` and `C` -> `A=40, B=160, C=60` (`total = 260 != 200`, violating `INV_BANK_CONSERVATION = 3001`).
- In `fixed` mode, `lock_owner` serializes `READ_CHECK..CREDIT_DST` so every schedule preserves `total = 200`.

---

## Step 1: Discover the Failure (`gengar explore`)

```sh
./build/gengar explore \
  --model buggy \
  --strategy enum \
  --seed 42 \
  --budget 64 \
  --out-ggr /tmp/bank_fail.ggr \
  --out-toml /tmp/bank_fail.toml \
  --json
```

Output (exit code `1` because a confirmed failure was discovered):
```json
{"model":"buggy","workers":1,"executions":51,"failures_found":12,"failures_confirmed":1,"failures_divergent":0,"corpus_count":20,"stop_reason":1,"exhaustive":1,"cov_digest":"0x133A2B05562419B5"}
```

Gengar exhaustively explored all 51 reachable states (`exhaustive: 1`), confirmed the failure via double-replay (`failures_confirmed: 1, failures_divergent: 0`), and emitted both `/tmp/bank_fail.ggr` (binary counterexample) and `/tmp/bank_fail.toml` (standalone reproducer).

---

## Step 2: Explain the Failure (`gengar explain`)

```sh
./build/gengar explain /tmp/bank_fail.ggr --json
```

This prints the exact 6-step decision timeline (`action = 0, 1, 0, 0, 0, 0`) showing Task 1 running `READ_CHECK` at step 0, Task 2 interleaving `READ_CHECK` at step 1 before Task 1 debits `A`, and the resulting `INV_BANK_CONSERVATION (3001)` failure (`trace_hash = 0xC0B7330A38DA4539`).

---

## Step 3: Replay Against Buggy vs. Fixed (`gengar replay`)

```sh
# Reproduces the exact failure on the buggy model (exit 1):
./build/gengar replay /tmp/bank_fail.ggr --model buggy --json
# {"status":"fail","model":"buggy","passed":0,"fail_inv":3001,"total":260,"snap_hash":"0xC0B7330A38DA4539"}

# Passes cleanly on the corrected implementation (exit 0):
./build/gengar replay /tmp/bank_fail.ggr --model fixed --json
# {"status":"pass","model":"fixed","passed":1,"fail_inv":0,"total":200,"snap_hash":"0x546836DBDB36678F"}
```

---

## Step 4: Exhaustively Verify the Fix & Test Persist/Resume + Multi-Worker Parity

```sh
# Exhaustively explore the fixed implementation (exit 0, 0 failures):
./build/gengar explore --model fixed --strategy enum --seed 42 --budget 64 --json
# {"model":"fixed","workers":1,"executions":9,"failures_found":0,...,"exhaustive":1,...}

# Interrupted + resumed exploration visits the exact same space:
./build/gengar explore --model buggy --strategy enum --seed 42 --budget 20 --state /tmp/s.gexp --json
./build/gengar explore --model buggy --strategy enum --seed 42 --budget 64 --state /tmp/s.gexp --json

# Multi-worker exploration (--workers 2) matches single-worker coverage and failure findings:
./build/gengar explore --model buggy --strategy enum --seed 42 --budget 64 --workers 2 --json
```
