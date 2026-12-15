/* ============================================================================
 * vapor.h — Portable, Zero-Malloc, Zero-Libc Public C ABI for VAPOR
 * (Verification through Adversarial Perturbation and Operational Replay)
 *
 * Architecture & Determinism Contract:
 *   - Freestanding dual-arch library (x86_64 SysV ABI + AArch64 AAPCS64):
 *     zero libc calls, zero OS syscalls, zero heap allocations, zero float/SIMD,
 *     and zero global mutable state.
 *   - 100% caller-owned memory: all engine, capability, event, network, storage,
 *     clock, coverage, and move buffers are owned and sized by the caller.
 *   - Every exported function accepts <= 6 scalar/pointer arguments and returns
 *     0 or 1 value for identical register-only calling conventions across
 *     sysv_x64 and aapcs64.
 *
 * Go cgo & FFI Safety (`user_ctx`):
 *   - `vapor_capability_t.user_ctx` and `vapor_net_set_deliver_cb(..., ctx)`
 *     are plain `uint64_t` integer handles — never dereferenced by VAPOR for
 *     `VAPOR_CAP_KIND_CUSTOM` capabilities. Go cgo callers can safely pass a
 *     `cgo.Handle` / integer table index without violating Go pointer rules.
 *
 * Zero-Pointer-Hashing Determinism Rule:
 *   - VAPOR's `trace_hash` and built-in `snap_hash` functions NEVER hash raw
 *     memory addresses or pointers. Custom capability `snap_hash_fn` callbacks
 *     MUST likewise hash only canonical logical state (never `uintptr_t` /
 *     pointer addresses or uninitialized padding) so `trace_hash` remains
 *     bit-for-bit identical across ASLR, OSes, and CPU architectures.
 *
 * License: MIT
 * ============================================================================ */

#ifndef VAPOR_H
#define VAPOR_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) && defined(__x86_64__)
#define VAPOR_ABI __attribute__((sysv_abi))
#elif defined(_WIN32) && defined(_M_X64)
#error "MSVC x64 lacks __attribute__((sysv_abi)); use clang-cl or MinGW/Clang on Windows x86_64"
#else
#define VAPOR_ABI
#endif

#if defined(__cplusplus)
#define VAPOR_STATIC_ASSERT(cond, msg) static_assert((cond), msg)
#elif (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L) || defined(__GNUC__) || defined(__clang__)
#define VAPOR_STATIC_ASSERT(cond, msg) _Static_assert((cond), msg)
#else
#define VAPOR_STATIC_ASSERT(cond, msg) typedef char vapor_static_assert_##__LINE__[(cond) ? 1 : -1]
#endif

/* ============================================================================
 * 18 Canonical Pokemon Move IDs (Orthogonal, Zero-Bloat Set)
 * ============================================================================ */

/* Adversarial Condition Moves (Cause Faults) */
enum {
    VAPOR_MOVE_NONE         = 0,
    VAPOR_MOVE_SMOKESCREEN  = 1,   /* packet drop / visibility loss (intensity_pct 0..100) */
    VAPOR_MOVE_CONFUSE_RAY  = 2,   /* packet reorder & jitter (intensity_pct, param_i64 = max jitter ns) */
    VAPOR_MOVE_DOUBLE_TEAM  = 3,   /* packet duplication storm (intensity_pct, param_u32 = extra copies) */
    VAPOR_MOVE_TRICK_ROOM   = 4,   /* clock skew / time warp (target_node or NODE_ALL, param_i64 = skew_ns) */
    VAPOR_MOVE_SANDSTORM    = 5,   /* compound chaos: drop + reorder + dup + latency burst */
    VAPOR_MOVE_SPIKES       = 6,   /* tail latency spikes (intensity_pct, param_i64 = spike delay ns) */
    VAPOR_MOVE_THUNDER_WAVE = 7,   /* node stall / freeze / backpressure (target_node, duration_steps) */
    VAPOR_MOVE_TOXIC        = 8,   /* escalating fault intensity compounding each step (intensity_pct delta) */
    VAPOR_MOVE_WILL_O_WISP  = 9,   /* bit-flip payload corruption OR torn write / power-loss crash at param_u32 */
    VAPOR_MOVE_WHIRLPOOL    = 10,  /* asymmetric network partition isolating target_node or group_mask in param_i64 */
    VAPOR_MOVE_DISABLE      = 11,  /* targeted capability/syscall error injection (param_i64 = err_code, intensity_pct) */
    VAPOR_MOVE_PERISH_SONG  = 12,  /* bounded countdown duration_steps to forced node kill/crash */

    /* Cure, Recovery & Verification Moves (Heal & Prove Invariants) */
    VAPOR_MOVE_REFRESH      = 101, /* cure all faults on single target_node */
    VAPOR_MOVE_HEAL_BELL    = 102, /* cure all node status/partition faults globally & flush delayed queues */
    VAPOR_MOVE_HAZE         = 103, /* reset all global environmental modifiers */
    VAPOR_MOVE_SAFEGUARD    = 104, /* enforce all capability invariants now + arm fault-immunity shield */
    VAPOR_MOVE_RECOVER      = 105, /* reboot crashed target_node from durable storage snapshot */
    VAPOR_MOVE_MIST         = 106  /* commit all capability snapshot_hash digests into trace_hash checkpoint */
};

/* ============================================================================
 * Sentinel IDs, Capability Kinds, Flags, Error & Failure Codes
 * ============================================================================ */

#define VAPOR_CAP_ID_ALL           0u
#define VAPOR_NODE_ALL             0xFFFFFFFFu

enum {
    VAPOR_CAP_KIND_CUSTOM  = 0u,
    VAPOR_CAP_KIND_NET     = 1u,
    VAPOR_CAP_KIND_STORAGE = 2u,
    VAPOR_CAP_KIND_CLOCK   = 3u
};

#define VAPOR_MOVE_FLAG_EXPIRE     1u
#define VAPOR_MOVE_FLAG_INTERNAL   2u
#define VAPOR_MOVE_FLAG_AUTO_SEED  4u

enum {
    VAPOR_EVENT_KIND_CUSTOM      = 0u,
    VAPOR_EVENT_KIND_MOVE_EXPIRE = 1u,
    VAPOR_EVENT_KIND_NET_DELIVER = 2u,
    VAPOR_EVENT_KIND_PERISH_KILL = 3u
};

enum {
    VAPOR_OK                 =  0,
    VAPOR_ERR_INVAL          = -1,
    VAPOR_ERR_FULL           = -2,
    VAPOR_ERR_NOT_FOUND      = -3,
    VAPOR_ERR_PARSE          = -4,
    VAPOR_ERR_FLOAT_REJECTED = -5,
    VAPOR_ERR_DISABLED       = -6,
    VAPOR_ERR_CRASHED        = -7,
    VAPOR_ERR_STALLED        = -8
};

enum {
    VAPOR_FAIL_NONE        = 0u,
    VAPOR_FAIL_INVARIANT   = 1u,
    VAPOR_FAIL_STEP_ERROR  = 2u,
    VAPOR_FAIL_MOVE_ERROR  = 3u,
    VAPOR_FAIL_CONVERGENCE = 4u
};

/* Built-in CAP_NET packet flags */
enum {
    VAPOR_PKT_FLAG_OCCUPIED  = 1u,
    VAPOR_PKT_FLAG_CORRUPTED = 2u,
    VAPOR_PKT_FLAG_DUP       = 4u
};

/* Built-in CAP_STORAGE entry flags & invariant error codes */
enum {
    VAPOR_ST_ENTRY_OCCUPIED = 1u,
    VAPOR_ST_HAS_VOL        = 2u,
    VAPOR_ST_HAS_DUR        = 4u,
    VAPOR_ST_CORRUPTED      = 8u
};

enum {
    VAPOR_ST_INV_DURABLE_CORRUPT = 201,
    VAPOR_ST_INV_BOUNDS          = 202
};

#define VAPOR_SCENARIO_NAME_CAP    32u

/* Domain separation constants for independent deterministic PRNG streams */
#define VAPOR_DOMAIN_ENGINE        UINT64_C(0x5641504F52454E47)
#define VAPOR_DOMAIN_NET           UINT64_C(0x5641504F524E4554)
#define VAPOR_DOMAIN_STORAGE       UINT64_C(0x5641504F5253544F)
#define VAPOR_DOMAIN_CLOCK         UINT64_C(0x5641504F52434C4B)
#define VAPOR_DOMAIN_SWARM         UINT64_C(0x5641504F5253574D)
#define VAPOR_DOMAIN_MOVE          UINT64_C(0x5641504F524D4F56)

/* ============================================================================
 * Frozen POD Structs (Byte-for-Byte Parity with src Hydro Modules)
 * ============================================================================ */

typedef struct vapor_engine vapor_engine_t;

typedef struct vapor_rng {
    uint64_t s0; /* +0x00 */
    uint64_t s1; /* +0x08 */
    uint64_t s2; /* +0x10 */
    uint64_t s3; /* +0x18 */
} vapor_rng_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_rng_t) == 32, "vapor_rng_t must be 32 bytes");

typedef struct vapor_move {
    uint32_t kind;           /* +0x00 VAPOR_MOVE_* */
    uint32_t cap_id;         /* +0x04 VAPOR_CAP_ID_ALL (0) or specific capability ID */
    uint32_t at_step;        /* +0x08 simulation step at which to apply move */
    uint32_t duration_steps; /* +0x0C 0 = until cured, >0 = auto-expire after duration_steps */
    uint32_t target_node;    /* +0x10 VAPOR_NODE_ALL or specific node index */
    uint32_t intensity_pct;  /* +0x14 0..100 */
    uint32_t param_u32;      /* +0x18 extra copies / crash_write / misc u32 */
    uint32_t order_idx;      /* +0x1C deterministic tie-breaker preserving original order */
    int64_t  param_i64;      /* +0x20 skew_ns / latency_ns / err_code / group_mask */
    uint64_t move_seed;      /* +0x28 explicit per-move seed so ddmin never shifts PRNG phase */
    uint32_t flags;          /* +0x30 VAPOR_MOVE_FLAG_* */
    uint32_t _pad;           /* +0x34 reserved zero */
    uint64_t extra_u64;      /* +0x38 extension field */
} vapor_move_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_move_t) == 64, "vapor_move_t must be 64 bytes");

typedef struct vapor_event {
    uint64_t deliver_at_ns; /* +0x00 */
    uint64_t tie_seq;       /* +0x08 */
    uint32_t cap_id;        /* +0x10 */
    uint32_t kind;          /* +0x14 VAPOR_EVENT_KIND_* */
    uint32_t src_node;      /* +0x18 */
    uint32_t dst_node;      /* +0x1C */
    uint64_t a0;            /* +0x20 */
    uint64_t a1;            /* +0x28 */
    uint64_t a2;            /* +0x30 */
    uint64_t a3;            /* +0x38 */
} vapor_event_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_event_t) == 64, "vapor_event_t must be 64 bytes");

typedef struct vapor_capability {
    uint32_t id;            /* +0x00 */
    uint32_t kind;          /* +0x04 VAPOR_CAP_KIND_* */
    uint32_t flags;         /* +0x08 */
    uint32_t _pad;          /* +0x0C */
    uint64_t name_hash;     /* +0x10 */
    uint64_t user_ctx;      /* +0x18 opaque uint64_t handle or pointer (Go cgo-safe) */
    uint64_t apply_move_fn; /* +0x20 (uint64_t)(uintptr_t)vapor_cap_apply_move_fn */
    uint64_t step_fn;       /* +0x28 (uint64_t)(uintptr_t)vapor_cap_step_fn */
    uint64_t check_inv_fn;  /* +0x30 (uint64_t)(uintptr_t)vapor_cap_check_inv_fn */
    uint64_t snap_hash_fn;  /* +0x38 (uint64_t)(uintptr_t)vapor_cap_snap_hash_fn */
    uint64_t reset_fn;      /* +0x40 (uint64_t)(uintptr_t)vapor_cap_reset_fn */
    uint64_t reserved0;     /* +0x48 reserved zero */
    uint64_t reserved1;     /* +0x50 reserved zero */
} vapor_capability_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_capability_t) == 88, "vapor_capability_t must be 88 bytes");

/* Callback signatures for VAPOR_CAP_KIND_CUSTOM and CAP_NET push delivery.
 * Store callback addresses in vapor_capability_t / vapor_net_set_deliver_cb via
 * `(uint64_t)(uintptr_t)fn`. NULL (0) callbacks are safely treated as no-ops. */
typedef int32_t  (VAPOR_ABI *vapor_cap_apply_move_fn)(vapor_engine_t *eng, vapor_capability_t *cap, const vapor_move_t *mv);
typedef int32_t  (VAPOR_ABI *vapor_cap_step_fn)(vapor_engine_t *eng, vapor_capability_t *cap, uint64_t now_ns);
typedef int32_t  (VAPOR_ABI *vapor_cap_check_inv_fn)(vapor_engine_t *eng, vapor_capability_t *cap);
typedef uint64_t (VAPOR_ABI *vapor_cap_snap_hash_fn)(vapor_engine_t *eng, vapor_capability_t *cap);
typedef int32_t  (VAPOR_ABI *vapor_cap_reset_fn)(vapor_engine_t *eng, vapor_capability_t *cap);
typedef int32_t  (VAPOR_ABI *vapor_net_deliver_fn)(uint64_t user_ctx, uint64_t packed_src_dst, const uint8_t *data, uint32_t len);

typedef struct vapor_result {
    uint32_t passed;           /* +0x00 1 = passed, 0 = failed */
    uint32_t fail_kind;        /* +0x04 VAPOR_FAIL_* */
    uint32_t fail_cap_id;      /* +0x08 failing capability ID */
    int32_t  fail_inv_code;    /* +0x0C failing invariant or error code */
    uint32_t fail_step;        /* +0x10 step at which failure occurred */
    uint32_t steps_run;        /* +0x14 total steps executed */
    uint32_t moves_applied;    /* +0x18 total moves dispatched */
    uint32_t events_processed; /* +0x1C total discrete events processed */
    uint64_t trace_hash;       /* +0x20 deterministic ASLR-independent trace digest */
    uint64_t final_now_ns;     /* +0x28 final causal simulation clock */
    uint64_t seed;             /* +0x30 master simulation seed */
    uint64_t faults_injected;  /* +0x38 total faults injected across episode */
} vapor_result_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_result_t) == 64, "vapor_result_t must be 64 bytes");

typedef struct vapor_run_opts {
    uint64_t seed;       /* +0x00 master simulation seed */
    uint64_t step_dt_ns; /* +0x08 step duration in ns (0 = keep engine default / 1 ms) */
    uint32_t steps;      /* +0x10 total discrete steps to run */
    uint32_t _pad;       /* +0x14 reserved zero */
} vapor_run_opts_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_run_opts_t) == 24, "vapor_run_opts_t must be 24 bytes");

typedef struct vapor_scenario_config {
    uint8_t  name[32];   /* +0x00 */
    uint64_t seed;       /* +0x20 */
    uint32_t name_len;   /* +0x28 */
    uint32_t seeds;      /* +0x2C */
    uint32_t steps;      /* +0x30 */
    uint32_t step_ms;    /* +0x34 */
    uint32_t shrink;     /* +0x38 */
    uint32_t move_count; /* +0x3C */
} vapor_scenario_config_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_scenario_config_t) == 64, "vapor_scenario_config_t must be 64 bytes");

typedef struct vapor_shrink_plan {
    const vapor_move_t *in_moves;      /* +0x00 input schedule */
    vapor_move_t       *out_moves;     /* +0x08 caller buffer receiving minimal schedule (>= in_count) */
    vapor_move_t       *scratch_moves; /* +0x10 caller scratch buffer (>= in_count) */
    uint32_t            in_count;      /* +0x18 input move count */
    uint32_t            out_count;     /* +0x1C populated with minimal surviving move count */
    uint32_t            max_iters;     /* +0x20 optional iteration budget (0 = default) */
    uint32_t            _pad;          /* +0x24 reserved zero */
} vapor_shrink_plan_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_shrink_plan_t) == 40, "vapor_shrink_plan_t must be 40 bytes");

typedef struct vapor_shrink_result {
    vapor_result_t result;         /* +0x00 double-replayed minimal run result */
    uint32_t       original_count; /* +0x40 original move count */
    uint32_t       shrunk_count;   /* +0x44 minimal surviving move count */
} vapor_shrink_result_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_shrink_result_t) == 72, "vapor_shrink_result_t must be 72 bytes");

/* ---- Built-in CAP_NET ---- */

typedef struct vapor_net_node {
    uint8_t  stalled;          /* +0x00 */
    uint8_t  crashed;          /* +0x01 */
    uint8_t  disabled;         /* +0x02 */
    uint8_t  _pad0;            /* +0x03 */
    uint32_t toxic_level;      /* +0x04 */
    uint64_t partition_mask;   /* +0x08 bit (dst & 63) set => src -> dst blocked */
    int32_t  disable_err;      /* +0x10 */
    uint32_t disable_pct;      /* +0x14 */
    uint32_t perish_at_step;   /* +0x18 */
    uint32_t stall_until_step; /* +0x1C */
} vapor_net_node_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_net_node_t) == 32, "vapor_net_node_t must be 32 bytes");

typedef struct vapor_net_packet {
    uint64_t deliver_at_ns; /* +0x00 */
    uint64_t pkt_seq;       /* +0x08 */
    uint32_t src_node;      /* +0x10 */
    uint32_t dst_node;      /* +0x14 */
    uint32_t payload_off;   /* +0x18 */
    uint32_t payload_len;   /* +0x1C */
    uint32_t flags;         /* +0x20 VAPOR_PKT_FLAG_* */
    uint32_t _pad;          /* +0x24 */
} vapor_net_packet_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_net_packet_t) == 40, "vapor_net_packet_t must be 40 bytes");

typedef struct vapor_net {
    vapor_net_node_t   *nodes;                /* +0x00 */
    vapor_net_packet_t *pkts;                 /* +0x08 */
    uint8_t            *payload_buf;          /* +0x10 */
    uint64_t            deliver_fn;           /* +0x18 */
    uint64_t            deliver_ctx;          /* +0x20 */
    uint64_t            master_seed;          /* +0x28 */
    uint64_t            pkt_seq;              /* +0x30 */
    uint64_t            last_now_ns;          /* +0x38 */
    uint64_t            base_latency_ns;      /* +0x40 */
    uint64_t            jitter_ns;            /* +0x48 */
    uint64_t            spike_ns;             /* +0x50 */
    uint64_t            sent_count;           /* +0x58 */
    uint64_t            delivered_count;      /* +0x60 */
    uint64_t            dropped_count;        /* +0x68 */
    uint64_t            duplicated_count;     /* +0x70 */
    uint64_t            corrupted_count;      /* +0x78 */
    uint64_t            partition_dropped;    /* +0x80 */
    uint64_t            faults_injected;      /* +0x88 */
    uint32_t            node_cap;             /* +0x90 */
    uint32_t            pkt_cap;              /* +0x94 */
    uint32_t            pkt_in_flight;        /* +0x98 */
    uint32_t            payload_cap;          /* +0x9C */
    uint32_t            payload_used;         /* +0xA0 */
    uint32_t            cur_step;             /* +0xA4 */
    uint32_t            safeguard_until_step; /* +0xA8 */
    uint32_t            drop_pct;             /* +0xAC */
    uint32_t            reorder_pct;          /* +0xB0 */
    uint32_t            dup_pct;              /* +0xB4 */
    uint32_t            dup_copies;           /* +0xB8 */
    uint32_t            spike_pct;            /* +0xBC */
    uint32_t            corrupt_pct;          /* +0xC0 */
    uint32_t            toxic_delta;          /* +0xC4 */
    uint32_t            toxic_active;         /* +0xC8 */
    uint32_t            in_deliver;           /* +0xCC */
} vapor_net_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_net_t) == 208, "vapor_net_t must be 208 bytes");

/* ---- Built-in CAP_STORAGE ---- */

typedef struct vapor_storage_entry {
    uint32_t node_id;  /* +0x00 */
    uint32_t flags;    /* +0x04 VAPOR_ST_* */
    uint64_t key;      /* +0x08 */
    uint32_t vol_off;  /* +0x10 */
    uint32_t vol_len;  /* +0x14 */
    uint32_t dur_off;  /* +0x18 */
    uint32_t dur_len;  /* +0x1C */
    uint64_t dur_hash; /* +0x20 */
    uint64_t vol_hash; /* +0x28 */
    uint64_t sync_gen; /* +0x30 */
    uint64_t _pad;     /* +0x38 */
} vapor_storage_entry_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_storage_entry_t) == 64, "vapor_storage_entry_t must be 64 bytes");

typedef struct vapor_storage {
    vapor_storage_entry_t *entries;              /* +0x00 */
    uint8_t               *data_buf;             /* +0x08 */
    uint64_t               write_count;          /* +0x10 */
    uint64_t               sync_count;           /* +0x18 */
    uint64_t               crash_count;          /* +0x20 */
    uint64_t               recover_count;        /* +0x28 */
    uint64_t               crash_on_write;       /* +0x30 */
    uint64_t               crashed_mask;         /* +0x38 */
    uint64_t               faults_injected;      /* +0x40 */
    uint32_t               entry_cap;            /* +0x48 */
    uint32_t               entry_count;          /* +0x4C */
    uint32_t               data_cap;             /* +0x50 */
    uint32_t               data_used;            /* +0x54 */
    uint32_t               crash_target_node;    /* +0x58 */
    uint32_t               crashed_all;          /* +0x5C */
    uint32_t               disable_node;         /* +0x60 */
    int32_t                disable_err;          /* +0x64 */
    uint32_t               disable_active;       /* +0x68 */
    uint32_t               safeguard_until_step; /* +0x6C */
    uint32_t               cur_step;             /* +0x70 */
    uint32_t               disable_pct;          /* +0x74 */
    uint64_t               master_seed;          /* +0x78 */
    uint64_t               op_seq;               /* +0x80 */
    uint32_t               cap_id;               /* +0x88 */
    uint32_t               _pad;                 /* +0x8C */
} vapor_storage_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_storage_t) == 144, "vapor_storage_t must be 144 bytes");

/* ---- Built-in CAP_CLOCK ---- */

typedef struct vapor_clock_node {
    int64_t  skew_ns;           /* +0x00 */
    uint64_t frozen_ns;         /* +0x08 */
    uint8_t  frozen;            /* +0x10 */
    uint8_t  _pad0[3];          /* +0x11 */
    uint32_t freeze_until_step; /* +0x14 */
    uint64_t _pad1;             /* +0x18 */
} vapor_clock_node_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_clock_node_t) == 32, "vapor_clock_node_t must be 32 bytes");

typedef struct vapor_clock {
    vapor_clock_node_t *nodes;                /* +0x00 */
    int64_t             global_skew_ns;       /* +0x08 */
    uint64_t            last_now_ns;          /* +0x10 */
    uint64_t            faults_injected;      /* +0x18 */
    uint32_t            node_cap;             /* +0x20 */
    uint32_t            cur_step;             /* +0x24 */
    uint32_t            safeguard_until_step; /* +0x28 */
    uint32_t            _pad;                 /* +0x2C */
} vapor_clock_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_clock_t) == 48, "vapor_clock_t must be 48 bytes");

/* ---- Coverage Tracker ---- */

typedef struct vapor_coverage {
    uint64_t *state_bits;         /* +0x00 */
    uint64_t *trans_bits;         /* +0x08 */
    uint64_t  unique_states;      /* +0x10 */
    uint64_t  unique_transitions; /* +0x18 */
    uint64_t  total_samples;      /* +0x20 */
    uint32_t  state_words;        /* +0x28 */
    uint32_t  trans_words;        /* +0x2C */
    uint32_t  last_move_kind;     /* +0x30 */
    uint32_t  _pad;               /* +0x34 */
} vapor_coverage_t;
VAPOR_STATIC_ASSERT(sizeof(vapor_coverage_t) == 56, "vapor_coverage_t must be 56 bytes");

/* ---- Simulation Engine ---- */

struct vapor_engine {
    vapor_capability_t *caps;             /* +0x00 */
    vapor_event_t      *events;           /* +0x08 */
    vapor_coverage_t   *cov;              /* +0x10 */
    vapor_rng_t         rng;              /* +0x18 (32 bytes) */
    uint64_t            seed;             /* +0x38 */
    uint64_t            now_ns;           /* +0x40 */
    uint64_t            next_tie_seq;     /* +0x48 */
    uint64_t            step_dt_ns;       /* +0x50 */
    uint64_t            trace_hash;       /* +0x58 */
    uint64_t            events_processed; /* +0x60 */
    uint64_t            moves_applied;    /* +0x68 */
    uint64_t            faults_injected;  /* +0x70 */
    uint32_t            cap_cap;          /* +0x78 */
    uint32_t            cap_count;        /* +0x7C */
    uint32_t            event_cap;        /* +0x80 */
    uint32_t            event_count;      /* +0x84 */
    uint32_t            cur_step;         /* +0x88 */
    uint32_t            last_move_kind;   /* +0x8C */
    uint32_t            fail_kind;        /* +0x90 */
    uint32_t            fail_cap_id;      /* +0x94 */
    int32_t             fail_inv_code;    /* +0x98 */
    uint32_t            fail_step;        /* +0x9C */
    uint64_t            cure_gen;         /* +0xA0 */
};
VAPOR_STATIC_ASSERT(sizeof(vapor_engine_t) == 168, "vapor_engine_t must be 168 bytes");

/* ============================================================================
 * Public C ABI Functions (Strictly <= 6 Scalar/Pointer Args, 0..1 Return)
 * ============================================================================ */

/* ---- Engine Orchestrator ---- */

VAPOR_ABI void vapor_engine_init(
    vapor_engine_t     *eng,
    vapor_capability_t *caps,
    uint32_t            cap_cap,
    vapor_event_t      *events,
    uint32_t            event_cap
);

VAPOR_ABI void vapor_engine_set_coverage(
    vapor_engine_t   *eng,
    vapor_coverage_t *cov
);

VAPOR_ABI void vapor_engine_set_step_dt(
    vapor_engine_t *eng,
    uint64_t        step_dt_ns
);

VAPOR_ABI int32_t vapor_engine_register_cap(
    vapor_engine_t           *eng,
    const vapor_capability_t *cap
);

VAPOR_ABI int32_t vapor_engine_register_net(
    vapor_engine_t *eng,
    uint32_t        id,
    vapor_net_t    *net
);

VAPOR_ABI int32_t vapor_engine_register_storage(
    vapor_engine_t  *eng,
    uint32_t         id,
    vapor_storage_t *st
);

VAPOR_ABI int32_t vapor_engine_register_clock(
    vapor_engine_t *eng,
    uint32_t        id,
    vapor_clock_t  *clk
);

VAPOR_ABI int32_t vapor_engine_schedule_event(
    vapor_engine_t      *eng,
    uint64_t             delay_ns,
    const vapor_event_t *ev
);

/* Returns earliest scheduled event timestamp in ns, or UINT64_MAX if empty/NULL. */
VAPOR_ABI uint64_t vapor_engine_peek_ns(
    const vapor_engine_t *eng
);

/* Pops earliest scheduled event into `out_ev` (if non-NULL).
 * Returns 1 if an event was popped, 0 if empty or `eng` is NULL. */
VAPOR_ABI uint32_t vapor_engine_pop_event(
    vapor_engine_t *eng,
    vapor_event_t  *out_ev
);

VAPOR_ABI int32_t vapor_engine_reset_all(
    vapor_engine_t *eng,
    uint64_t        seed
);

VAPOR_ABI int32_t vapor_engine_apply_move(
    vapor_engine_t     *eng,
    const vapor_move_t *mv
);

VAPOR_ABI int32_t vapor_engine_run_steps(
    vapor_engine_t         *eng,
    const vapor_run_opts_t *opts,
    const vapor_move_t     *moves,
    uint32_t                move_count,
    vapor_result_t         *out_result
);

/* ---- Built-in CAP_NET Virtual Packet Fabric ---- */

VAPOR_ABI void vapor_net_init(
    vapor_net_t        *net,
    vapor_net_node_t   *nodes,
    uint32_t            node_cap,
    vapor_net_packet_t *pkts,
    uint32_t            pkt_cap
);

VAPOR_ABI void vapor_net_set_payload_buf(
    vapor_net_t *net,
    uint8_t     *payload_buf,
    uint32_t     payload_cap
);

VAPOR_ABI void vapor_net_set_deliver_cb(
    vapor_net_t *net,
    uint64_t     fn_ptr,
    uint64_t     ctx
);

VAPOR_ABI void vapor_net_set_base_latency(
    vapor_net_t *net,
    uint64_t     base_latency_ns
);

VAPOR_ABI int32_t vapor_net_send(
    vapor_net_t   *net,
    uint64_t       now_ns,
    uint32_t       src,
    uint32_t       dst,
    const uint8_t *data,
    uint32_t       len
);

VAPOR_ABI int32_t vapor_net_recv(
    vapor_net_t        *net,
    uint64_t            now_ns,
    vapor_net_packet_t *out_meta,
    uint8_t            *out_buf,
    uint32_t            out_cap
);

VAPOR_ABI uint32_t vapor_net_is_partitioned(
    const vapor_net_t *net,
    uint32_t           src,
    uint32_t           dst
);

VAPOR_ABI uint32_t vapor_net_node_is_crashed(
    const vapor_net_t *net,
    uint32_t           node
);

VAPOR_ABI uint32_t vapor_net_node_is_stalled(
    const vapor_net_t *net,
    uint32_t           node
);

/* ---- Built-in CAP_STORAGE Crashable Durable Storage ---- */

VAPOR_ABI void vapor_storage_init(
    vapor_storage_t       *st,
    vapor_storage_entry_t *entries,
    uint32_t               entry_cap,
    uint8_t               *data_buf,
    uint32_t               data_cap
);

VAPOR_ABI int32_t vapor_storage_put(
    vapor_storage_t *st,
    uint32_t         node,
    uint64_t         key,
    const uint8_t   *data,
    uint32_t         len
);

VAPOR_ABI int32_t vapor_storage_sync(
    vapor_storage_t *st,
    uint32_t         node
);

VAPOR_ABI int32_t vapor_storage_get(
    const vapor_storage_t *st,
    uint32_t               node,
    uint64_t               key,
    uint8_t               *out_buf,
    uint32_t               out_cap
);

VAPOR_ABI uint32_t vapor_storage_is_crashed(
    const vapor_storage_t *st,
    uint32_t               node
);

/* ---- Built-in CAP_CLOCK Per-Node Skewed & Freezable Clock ---- */

VAPOR_ABI void vapor_clock_init(
    vapor_clock_t      *clk,
    vapor_clock_node_t *nodes,
    uint32_t            node_cap
);

VAPOR_ABI uint64_t vapor_clock_now_ns(
    const vapor_clock_t *clk,
    uint64_t             causal_now_ns,
    uint32_t             node
);

/* ---- Coverage Telemetry ---- */

VAPOR_ABI void vapor_coverage_init(
    vapor_coverage_t *cov,
    uint64_t         *state_bits,
    uint32_t          state_words,
    uint64_t         *trans_bits,
    uint32_t          trans_words
);

VAPOR_ABI void vapor_coverage_reset(
    vapor_coverage_t *cov
);

/* ---- Moves, Declarative Scenarios, Swarm Generator & ddmin Shrinker ---- */

VAPOR_ABI void vapor_move_init(vapor_move_t *mv);

VAPOR_ABI uint32_t vapor_move_from_name(
    const char *name,
    size_t      len
);

VAPOR_ABI const char *vapor_move_name(
    uint32_t kind,
    size_t  *out_len
);

VAPOR_ABI uint32_t vapor_move_is_cause(uint32_t kind);
VAPOR_ABI uint32_t vapor_move_is_cure(uint32_t kind);

VAPOR_ABI void vapor_scenario_config_init(vapor_scenario_config_t *cfg);

VAPOR_ABI int32_t vapor_scenario_parse_toml(
    const char              *src,
    size_t                   slen,
    vapor_scenario_config_t *cfg,
    vapor_move_t            *moves,
    uint32_t                 move_cap
);

VAPOR_ABI uint32_t vapor_scenario_generate_swarm(
    uint64_t      seed,
    uint32_t      steps,
    uint32_t      node_count,
    vapor_move_t *out_moves,
    uint32_t      move_cap
);

VAPOR_ABI int32_t vapor_scenario_shrink(
    vapor_engine_t        *eng,
    uint64_t               seed,
    uint32_t               steps,
    vapor_shrink_plan_t   *plan,
    vapor_shrink_result_t *out_shrink
);

/* Formats a reproducible TOML scenario into `dst[0..cap)`.
 * Returns exact byte count written (<= cap); does not append a NUL byte. */
VAPOR_ABI size_t vapor_scenario_format_toml(
    const vapor_scenario_config_t *cfg,
    const vapor_move_t            *moves,
    uint32_t                       move_count,
    char                          *dst,
    size_t                         cap
);

/* ---- Deterministic Pure-Integer PRNG & Hash Helpers (ASLR-Free) ---- */

VAPOR_ABI void vapor_rng_seed(
    vapor_rng_t *rng,
    uint64_t     seed
);

VAPOR_ABI void vapor_rng_derive(
    vapor_rng_t *rng,
    uint64_t     master_seed,
    uint64_t     domain,
    uint64_t     id
);

VAPOR_ABI uint64_t vapor_rng_next_u64(vapor_rng_t *rng);
VAPOR_ABI uint64_t vapor_rng_range(vapor_rng_t *rng, uint64_t bound);

VAPOR_ABI uint64_t vapor_hash_mix_u64(uint64_t acc, uint64_t val);
VAPOR_ABI uint64_t vapor_hash_bytes(const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* VAPOR_H */
