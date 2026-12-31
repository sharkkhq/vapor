/* include/gengar.h — Gengar M2 Freestanding Deterministic Simulation C99 ABI
 *
 * Zero libc, zero heap allocation, zero float/SIMD, zero global mutable state.
 * Callers own all storage buffers; all sizes and layouts are identical across
 * Linux x86-64 (sysv_x64) and AArch64 (aapcs64).
 *
 * Transition & compatibility:
 *   - Existing VAPOR consumers can continue including `vapor.h` and linking
 *     `libvapor.a` / `libvapor.so` (47 frozen M0 symbols).
 *   - New consumers should include `gengar.h` and link `libgengar.a` /
 *     `libgengar.so`.
 *   - Frozen M0 POD structs are reused directly via typedefs; M2 extensions
 *     live in versioned descriptors (`gengar_cap_desc_t`,
 *     `gengar_kernel_buffers_t`, `gengar_run_opts_t`, `gengar_scenario_meta_t`).
 *
 * Language bindings & handle ownership:
 *   - `user_ctx` fields are opaque `uint64_t` values (pointer OR integer handle),
 *     safe for Go cgo handle tables and Rust FFI without pinning Go pointers.
 *   - Callback fields (`*_fn`) are plain `uint64_t` function addresses cast via
 *     `(uint64_t)(uintptr_t)fn`. `0` means no callback; for `GENGAR_CAP_KIND_CUSTOM`,
 *     every bit set in `ops_mask` MUST have a non-zero callback address.
 *   - Event handles (`gengar_event_handle_t`) pack `(generation << 32) | slot_idx`.
 *     `0` is invalid; handles are invalidated on delivery, cancellation, or reset.
 */

#ifndef GENGAR_H
#define GENGAR_H

#include <stddef.h>
#include <stdint.h>

#include "vapor.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Version Constants, Error Codes, States & Capability Operations
 * ============================================================================ */

#define GENGAR_VERSION_MAJOR             2u
#define GENGAR_VERSION_MINOR             0u
#define GENGAR_VERSION_PATCH             0u
#define GENGAR_VERSION_STRING            "2.0.0"

#define GENGAR_SIM_VERSION_VAPOR_V1      1u
#define GENGAR_SIM_VERSION_GENGAR_V2     2u
#define GENGAR_SCENARIO_VERSION_V1       1u
#define GENGAR_SCENARIO_VERSION_V2       2u
#define GENGAR_CAP_ABI_VERSION           2u
#define GENGAR_CAP_ID_RESERVED_MIN       0xFFFF0000u
#define GENGAR_NODE_ALL                  VAPOR_NODE_ALL
#define GENGAR_EVENT_HANDLE_INVALID      0ULL

#define GENGAR_OK                        VAPOR_OK
#define GENGAR_ERR_INVAL                 VAPOR_ERR_INVAL
#define GENGAR_ERR_FULL                  VAPOR_ERR_FULL
#define GENGAR_ERR_NOT_FOUND             VAPOR_ERR_NOT_FOUND
#define GENGAR_ERR_PARSE                 VAPOR_ERR_PARSE
#define GENGAR_ERR_FLOAT_REJECTED        VAPOR_ERR_FLOAT_REJECTED
#define GENGAR_ERR_DISABLED              VAPOR_ERR_DISABLED
#define GENGAR_ERR_CRASHED               VAPOR_ERR_CRASHED
#define GENGAR_ERR_STALLED               VAPOR_ERR_STALLED
#define GENGAR_ERR_UNSUPPORTED_VERSION   (-9)
#define GENGAR_ERR_DUPLICATE_ID          (-10)
#define GENGAR_ERR_RESERVED_ID           (-11)
#define GENGAR_ERR_UNSUPPORTED_OP        (-12)
#define GENGAR_ERR_UNKNOWN_EVENT         (-13)
#define GENGAR_ERR_INVALID_HANDLE        (-14)
#define GENGAR_ERR_BUDGET                (-15)
#define GENGAR_ERR_NOT_READY             (-16)
#define GENGAR_ERR_SEQ_EXHAUSTED         (-17)
#define GENGAR_ERR_BUSY                  (-18)

#define GENGAR_STATE_UNINIT              0u
#define GENGAR_STATE_INIT                1u
#define GENGAR_STATE_RUNNING             2u
#define GENGAR_STATE_PAUSED_BUDGET       3u
#define GENGAR_STATE_FAILED              4u
#define GENGAR_STATE_FINALIZED           5u

#define GENGAR_PHASE_DRAIN_PRIOR         0u
#define GENGAR_PHASE_APPLY_MOVES         1u
#define GENGAR_PHASE_DRAIN_ZERO          2u
#define GENGAR_PHASE_STEP_CAPS           3u
#define GENGAR_PHASE_CHECK_INV           4u
#define GENGAR_PHASE_SAMPLE_COV          5u
#define GENGAR_PHASE_ADVANCE_TIME        6u

#define GENGAR_CAP_OP_RESET              (1u << 0)
#define GENGAR_CAP_OP_APPLY_MOVE         (1u << 1)
#define GENGAR_CAP_OP_STEP               (1u << 2)
#define GENGAR_CAP_OP_CHECK_INV          (1u << 3)
#define GENGAR_CAP_OP_SNAP_HASH          (1u << 4)
#define GENGAR_CAP_OP_ON_EVENT           (1u << 5)
#define GENGAR_CAP_OP_ON_CRASH           (1u << 6)
#define GENGAR_CAP_OP_ON_RESTART         (1u << 7)
#define GENGAR_CAP_OP_SAVE_STATE         (1u << 8)
#define GENGAR_CAP_OP_LOAD_STATE         (1u << 9)
#define GENGAR_CAP_OP_NEXT_WAKEUP        (1u << 10)
#define GENGAR_CAP_OP_FAULT_COUNT        (1u << 11)

#define GENGAR_CAP_DOMAIN_CUSTOM         0x47454E4743415032ULL

/* ============================================================================
 * Reused Frozen POD Types + Versioned M2 Kernel Types
 * ============================================================================ */

typedef uint64_t                gengar_event_handle_t;
typedef vapor_rng_t             gengar_rng_t;
typedef vapor_move_t            gengar_move_t;
typedef vapor_event_t           gengar_event_t;
typedef vapor_result_t          gengar_result_t;
typedef vapor_net_node_t        gengar_net_node_t;
typedef vapor_net_packet_t      gengar_net_packet_t;
typedef vapor_net_t             gengar_net_t;
typedef vapor_storage_entry_t   gengar_storage_entry_t;
typedef vapor_storage_t         gengar_storage_t;
typedef vapor_clock_node_t      gengar_clock_node_t;
typedef vapor_clock_t           gengar_clock_t;
typedef vapor_coverage_t        gengar_coverage_t;
typedef vapor_scenario_config_t gengar_scenario_config_t;

/* Versioned capability descriptor (152 bytes) */
typedef struct gengar_cap_desc {
    uint32_t struct_size;    /* +0x00: sizeof(gengar_cap_desc_t) == 152 */
    uint32_t abi_version;    /* +0x04: GENGAR_CAP_ABI_VERSION (2) */
    uint32_t id;             /* +0x08: unique non-zero, non-reserved ID */
    uint32_t kind;           /* +0x0C: VAPOR_CAP_KIND_* */
    uint32_t cap_version;    /* +0x10: capability implementation version */
    uint32_t ops_mask;       /* +0x14: bitmask of GENGAR_CAP_OP_* */
    uint32_t flags;          /* +0x18: reserved flags */
    uint32_t dep_order;      /* +0x1C: informational dependency tier */
    uint64_t name_hash;      /* +0x20: stable capability name hash */
    uint64_t rng_domain;     /* +0x28: RNG domain (0 -> GENGAR_CAP_DOMAIN_CUSTOM) */
    uint64_t user_ctx;       /* +0x30: opaque integer handle or pointer */
    uint64_t reset_fn;       /* +0x38: int32_t (*)(gengar_kernel_t*, gengar_cap_desc_t*) */
    uint64_t apply_move_fn;  /* +0x40: int32_t (*)(gengar_kernel_t*, gengar_cap_desc_t*, const gengar_move_t*) */
    uint64_t step_fn;        /* +0x48: int32_t (*)(gengar_kernel_t*, gengar_cap_desc_t*, uint64_t now_ns) */
    uint64_t check_inv_fn;   /* +0x50: int32_t (*)(gengar_kernel_t*, gengar_cap_desc_t*) */
    uint64_t snap_hash_fn;   /* +0x58: uint64_t (*)(gengar_kernel_t*, gengar_cap_desc_t*) */
    uint64_t on_event_fn;    /* +0x60: int32_t (*)(gengar_kernel_t*, gengar_cap_desc_t*, const gengar_event_t*) */
    uint64_t on_crash_fn;    /* +0x68: int32_t (*)(gengar_kernel_t*, gengar_cap_desc_t*, uint32_t node_id) */
    uint64_t on_restart_fn;  /* +0x70: int32_t (*)(gengar_kernel_t*, gengar_cap_desc_t*, uint32_t node_id) */
    uint64_t save_state_fn;  /* +0x78: int32_t (*)(gengar_kernel_t*, gengar_cap_desc_t*, uint8_t*, uint32_t, uint32_t*) */
    uint64_t load_state_fn;  /* +0x80: int32_t (*)(gengar_kernel_t*, gengar_cap_desc_t*, const uint8_t*, uint32_t) */
    uint64_t next_wakeup_fn; /* +0x88: uint64_t (*)(gengar_kernel_t*, gengar_cap_desc_t*, uint64_t now_ns) */
    uint64_t fault_count_fn; /* +0x90: uint64_t (*)(gengar_kernel_t*, gengar_cap_desc_t*) */
} gengar_cap_desc_t;

/* Caller-owned capability slot (192 bytes) */
typedef struct gengar_cap_slot {
    gengar_cap_desc_t desc;
    gengar_rng_t      rng;
    uint64_t          reported_faults;
} gengar_cap_slot_t;

/* Caller-owned indexed event slot (88 bytes) */
typedef struct gengar_event_slot {
    gengar_event_t ev;
    uint32_t       gen;
    uint32_t       heap_pos;
    uint32_t       state;
    uint32_t       _pad;
    uint64_t       fault_token;
} gengar_event_slot_t;

/* Caller-owned scoped fault lifetime entry (32 bytes) */
typedef struct gengar_fault_scope {
    uint32_t active;
    uint32_t cap_id;
    uint32_t target_node;
    uint32_t move_kind;
    uint64_t fault_token;
    uint64_t event_handle;
} gengar_fault_scope_t;

/* Compiled move schedule cursor (24 bytes) */
typedef struct gengar_schedule {
    const gengar_move_t *moves;
    uint32_t            *order_buf;
    uint32_t             move_count;
    uint32_t             cursor;
} gengar_schedule_t;

/* Versioned kernel buffer attachment record (64 bytes) */
typedef struct gengar_kernel_buffers {
    uint32_t              struct_size; /* sizeof(gengar_kernel_buffers_t) == 64 */
    uint32_t              abi_version; /* GENGAR_CAP_ABI_VERSION (2) */
    gengar_cap_slot_t    *caps;
    uint32_t              cap_cap;
    uint32_t              _pad0;
    gengar_event_slot_t  *event_slots;
    uint32_t             *event_heap;
    uint32_t              event_cap;
    uint32_t              _pad1;
    gengar_fault_scope_t *faults;
    uint32_t              fault_cap;
    uint32_t              _pad2;
} gengar_kernel_buffers_t;

/* Versioned convenience run options (40 bytes) */
typedef struct gengar_run_opts {
    uint32_t  struct_size; /* sizeof(gengar_run_opts_t) == 40 */
    uint32_t  abi_version; /* GENGAR_CAP_ABI_VERSION (2) */
    uint64_t  seed;
    uint64_t  step_dt_ns;
    uint32_t  steps;
    uint32_t  order_cap;
    uint32_t *order_buf;
} gengar_run_opts_t;

/* Versioned scenario metadata (16 bytes) */
typedef struct gengar_scenario_meta {
    uint32_t schema_version;    /* 1 = [vapor], 2 = [gengar] */
    uint32_t sim_version;       /* 1 = VAPOR v1 compat, 2 = Gengar v2 */
    uint32_t source_table_kind; /* 0 = [vapor], 1 = [gengar] */
    uint32_t use_descriptive;   /* 0 = legacy names, 1 = descriptive aliases */
} gengar_scenario_meta_t;

/* Gengar simulation kernel state (280 bytes) */
typedef struct gengar_kernel {
    gengar_cap_slot_t    *caps;
    gengar_event_slot_t  *event_slots;
    uint32_t             *event_heap;
    gengar_fault_scope_t *faults;
    gengar_coverage_t    *cov;
    gengar_schedule_t     sched;
    gengar_rng_t          rng;
    uint64_t              seed;
    uint64_t              now_ns;
    uint64_t              next_tie_seq;
    uint64_t              step_dt_ns;
    uint64_t              trace_hash;
    uint64_t              events_processed;
    uint64_t              moves_applied;
    uint64_t              faults_injected;
    uint64_t              cure_gen;
    uint64_t              next_fault_token;
    uint64_t              last_event_ns;
    uint64_t              idle_steps_skipped;
    uint32_t              cap_cap;
    uint32_t              cap_count;
    uint32_t              event_cap;
    uint32_t              event_count;
    uint32_t              free_event_head;
    uint32_t              fault_cap;
    uint32_t              sim_version;
    uint32_t              state;
    uint32_t              phase;
    uint32_t              cur_step;
    uint32_t              steps_done;
    uint32_t              last_move_kind;
    uint32_t              fail_kind;
    uint32_t              fail_cap_id;
    int32_t               fail_inv_code;
    uint32_t              fail_step;
    uint32_t              finalized;
    uint32_t              in_dispatch;
    uint32_t              event_driven;
    uint32_t              max_events_per_drain;
    uint32_t              same_time_limit;
    uint32_t              same_time_count;
} gengar_kernel_t;

/* ============================================================================
 * Public Gengar C ABI Functions (66 symbols in libgengar.a / libgengar.so)
 * ============================================================================ */

/* Move Catalog */
uint32_t    gengar_catalog_move_count(void);
uint32_t    gengar_catalog_move_kind_at(uint32_t idx);
uint32_t    gengar_move_from_name(const char *name, size_t len);
const char *gengar_move_name(uint32_t kind, size_t *out_len);
const char *gengar_move_descriptive_name(uint32_t kind, size_t *out_len);
const char *gengar_move_summary(uint32_t kind, size_t *out_len);
void        gengar_move_init(gengar_move_t *mv);
uint32_t    gengar_move_is_cause(uint32_t kind);
uint32_t    gengar_move_is_cure(uint32_t kind);

/* Compiled Schedule */
int32_t gengar_schedule_compile(
    const gengar_move_t *moves,
    uint32_t             move_count,
    uint32_t            *order_buf,
    uint32_t             order_cap,
    gengar_schedule_t   *out_sched);

/* Kernel Lifecycle, Registry, Events & Execution */
void          gengar_cap_desc_init(gengar_cap_desc_t *desc);
int32_t       gengar_kernel_init(gengar_kernel_t *k, const gengar_kernel_buffers_t *bufs);
int32_t       gengar_kernel_set_sim_version(gengar_kernel_t *k, uint32_t sim_version);
void          gengar_kernel_set_step_dt(gengar_kernel_t *k, uint64_t step_dt_ns);
void          gengar_kernel_set_coverage(gengar_kernel_t *k, gengar_coverage_t *cov);
void          gengar_kernel_set_event_driven(gengar_kernel_t *k, uint32_t enabled);
void          gengar_kernel_set_work_budget(gengar_kernel_t *k, uint32_t max_events_per_drain, uint32_t same_time_limit);
int32_t       gengar_kernel_set_schedule(gengar_kernel_t *k, const gengar_schedule_t *sched);
int32_t       gengar_kernel_register_cap(gengar_kernel_t *k, const gengar_cap_desc_t *desc);
int32_t       gengar_kernel_register_net(gengar_kernel_t *k, uint32_t id, gengar_net_t *net);
int32_t       gengar_kernel_register_storage(gengar_kernel_t *k, uint32_t id, gengar_storage_t *st);
int32_t       gengar_kernel_register_clock(gengar_kernel_t *k, uint32_t id, gengar_clock_t *clk);
gengar_rng_t *gengar_kernel_cap_rng(gengar_kernel_t *k, uint32_t cap_id);
int32_t       gengar_kernel_cap_report_fault(gengar_kernel_t *k, uint32_t cap_id, uint64_t delta);
int32_t       gengar_kernel_cap_save_state(gengar_kernel_t *k, uint32_t cap_id, uint8_t *buf, uint32_t cap_bytes, uint32_t *out_written);
int32_t       gengar_kernel_cap_load_state(gengar_kernel_t *k, uint32_t cap_id, const uint8_t *buf, uint32_t len_bytes);
int32_t       gengar_kernel_schedule_event(gengar_kernel_t *k, uint64_t delay_ns, const gengar_event_t *ev, gengar_event_handle_t *out_handle);
uint64_t      gengar_kernel_peek_ns(const gengar_kernel_t *k);
uint32_t      gengar_kernel_pop_event(gengar_kernel_t *k, gengar_event_t *out_ev);
int32_t       gengar_kernel_cancel_event(gengar_kernel_t *k, gengar_event_handle_t handle);
int32_t       gengar_kernel_reset(gengar_kernel_t *k, uint64_t seed);
int32_t       gengar_kernel_apply_move(gengar_kernel_t *k, const gengar_move_t *mv);
int32_t       gengar_kernel_step_phase(gengar_kernel_t *k);
int32_t       gengar_kernel_step(gengar_kernel_t *k);
int32_t       gengar_kernel_advance_to(gengar_kernel_t *k, uint64_t target_ns);
int32_t       gengar_kernel_run_until(gengar_kernel_t *k, uint32_t max_steps, uint64_t max_ns, uint64_t pred_fn, uint64_t pred_ctx);
int32_t       gengar_kernel_finalize(gengar_kernel_t *k, gengar_result_t *out_result);
int32_t       gengar_kernel_run_steps(
    gengar_kernel_t       *k,
    const gengar_run_opts_t *opts,
    const gengar_move_t   *moves,
    uint32_t               move_count,
    gengar_result_t       *out_result);

/* Built-in Capabilities */
void     gengar_net_init(gengar_net_t *net, gengar_net_node_t *nodes, uint32_t node_cap, gengar_net_packet_t *pkts, uint32_t pkt_cap);
void     gengar_net_set_payload_buf(gengar_net_t *net, uint8_t *payload_buf, uint32_t payload_cap);
void     gengar_net_set_deliver_cb(gengar_net_t *net, uint64_t fn_ptr, uint64_t ctx);
void     gengar_net_set_base_latency(gengar_net_t *net, uint64_t base_latency_ns);
int32_t  gengar_net_send(gengar_net_t *net, uint64_t now_ns, uint32_t src, uint32_t dst, const uint8_t *data, uint32_t len);
int32_t  gengar_net_recv(gengar_net_t *net, uint64_t now_ns, gengar_net_packet_t *out_meta, uint8_t *out_buf, uint32_t out_cap);
uint32_t gengar_net_is_partitioned(const gengar_net_t *net, uint32_t src, uint32_t dst);
uint32_t gengar_net_node_is_crashed(const gengar_net_t *net, uint32_t node);
uint32_t gengar_net_node_is_stalled(const gengar_net_t *net, uint32_t node);

void     gengar_storage_init(gengar_storage_t *st, gengar_storage_entry_t *entries, uint32_t entry_cap, uint8_t *data_buf, uint32_t data_cap);
int32_t  gengar_storage_put(gengar_storage_t *st, uint32_t node, uint64_t key, const uint8_t *data, uint32_t len);
int32_t  gengar_storage_sync(gengar_storage_t *st, uint32_t node);
int32_t  gengar_storage_get(const gengar_storage_t *st, uint32_t node, uint64_t key, uint8_t *out_buf, uint32_t out_cap);
uint32_t gengar_storage_is_crashed(const gengar_storage_t *st, uint32_t node);

void     gengar_clock_init(gengar_clock_t *clk, gengar_clock_node_t *nodes, uint32_t node_cap);
uint64_t gengar_clock_now_ns(const gengar_clock_t *clk, uint64_t causal_now_ns, uint32_t node);

void     gengar_coverage_init(gengar_coverage_t *cov, uint64_t *state_bits, uint32_t state_words, uint64_t *trans_bits, uint32_t trans_words);
void     gengar_coverage_reset(gengar_coverage_t *cov);

/* Versioned Scenarios */
void    gengar_scenario_config_init(gengar_scenario_config_t *cfg);
void    gengar_scenario_meta_init(gengar_scenario_meta_t *meta);
int32_t gengar_scenario_parse_toml(
    const char              *src,
    size_t                   slen,
    gengar_scenario_config_t *cfg,
    gengar_scenario_meta_t  *meta,
    gengar_move_t           *moves,
    uint32_t                 move_cap);
size_t  gengar_scenario_format_toml(
    const gengar_scenario_config_t *cfg,
    const gengar_scenario_meta_t   *meta,
    const gengar_move_t            *moves,
    uint32_t                        move_count,
    char                           *dst,
    size_t                          cap);

/* Deterministic PRNG & Hashing */
void     gengar_rng_seed(gengar_rng_t *rng, uint64_t seed);
void     gengar_rng_derive(gengar_rng_t *rng, uint64_t master_seed, uint64_t domain, uint64_t id);
uint64_t gengar_rng_next_u64(gengar_rng_t *rng);
uint64_t gengar_rng_range(gengar_rng_t *rng, uint64_t bound);
uint64_t gengar_hash_mix_u64(uint64_t acc, uint64_t val);
uint64_t gengar_hash_bytes(const uint8_t *data, size_t len);

/* ============================================================================
 * M3 — Operation Hooks, Observers, Invariants, Simulated Services & Adapters
 * ============================================================================ */

#define GENGAR_CAP_KIND_PROCESS          4u
#define GENGAR_CAP_KIND_SCHEDULER        5u
#define GENGAR_CAP_KIND_RESOURCES        6u
#define GENGAR_CAP_KIND_FILESYSTEM       7u
#define GENGAR_CAP_KIND_DISCOVERY        8u

#define GENGAR_ERR_UNSUPPORTED_DECISION  (-19)
#define GENGAR_ERR_REENTRANT             (-20)
#define GENGAR_ERR_DEADLOCK              (-21)
#define GENGAR_ERR_NO_SPACE              (-22)
#define GENGAR_ERR_NO_FD                 (-23)
#define GENGAR_ERR_NO_MEM                (-24)
#define GENGAR_ERR_EXISTS                (-25)
#define GENGAR_ERR_IS_DIR                (-26)
#define GENGAR_ERR_NOT_DIR               (-27)
#define GENGAR_ERR_NOT_EMPTY             (-28)
#define GENGAR_ERR_CLOSED                (-29)
#define GENGAR_ERR_STALE                 (-30)
#define GENGAR_ERR_TIMEOUT               (-31)

/* Observer kinds & modes */
#define GENGAR_OBS_KIND_NONE             0u
#define GENGAR_OBS_KIND_MOVE             1u
#define GENGAR_OBS_KIND_EVENT            2u
#define GENGAR_OBS_KIND_OP_DECISION      3u
#define GENGAR_OBS_KIND_LIFECYCLE        4u
#define GENGAR_OBS_KIND_INV_FAIL         5u
#define GENGAR_OBS_KIND_CUSTOM           6u

#define GENGAR_OBS_MODE_TELEMETRY        0u
#define GENGAR_OBS_MODE_REPLAY           1u
#define GENGAR_OBS_MODE_RING             2u

/* Operation IDs */
#define GENGAR_OP_NONE                   0u
#define GENGAR_OP_NET_SEND               1u
#define GENGAR_OP_NET_RECV               2u
#define GENGAR_OP_NET_CONNECT            3u
#define GENGAR_OP_NET_DISCONNECT         4u
#define GENGAR_OP_STORAGE_READ           10u
#define GENGAR_OP_STORAGE_WRITE          11u
#define GENGAR_OP_STORAGE_SYNC           12u
#define GENGAR_OP_TIME_NOW               20u
#define GENGAR_OP_TIME_TIMER_SET         21u
#define GENGAR_OP_TIME_TIMER_CANCEL      22u
#define GENGAR_OP_PROC_CRASH             30u
#define GENGAR_OP_PROC_RESTART           31u
#define GENGAR_OP_RES_ALLOC              40u
#define GENGAR_OP_RES_FREE               41u
#define GENGAR_OP_RES_FD_OPEN            42u
#define GENGAR_OP_RES_FD_CLOSE           43u
#define GENGAR_OP_SCHED_YIELD            50u
#define GENGAR_OP_SCHED_BLOCK            51u
#define GENGAR_OP_SCHED_WAKE             52u
#define GENGAR_OP_SCHED_COMPLETE         53u
#define GENGAR_OP_RNG_DRAW               60u
#define GENGAR_OP_FS_OPEN                70u
#define GENGAR_OP_FS_RENAME              71u
#define GENGAR_OP_FS_TRUNCATE            72u
#define GENGAR_OP_FS_SYNC                73u
#define GENGAR_OP_FS_MKDIR               74u
#define GENGAR_OP_FS_UNLINK              75u
#define GENGAR_OP_DISC_REGISTER          80u
#define GENGAR_OP_DISC_RESOLVE           81u
#define GENGAR_OP_DISC_UNREGISTER        82u
#define GENGAR_OP_CUSTOM_BASE            1000u

/* Hook Decisions & Flags */
#define GENGAR_DECISION_PASS             0u
#define GENGAR_DECISION_DROP             1u
#define GENGAR_DECISION_DELAY            2u
#define GENGAR_DECISION_DUPLICATE        3u
#define GENGAR_DECISION_CORRUPT          4u
#define GENGAR_DECISION_FAIL             5u
#define GENGAR_DECISION_STALL            6u
#define GENGAR_DECISION_REDIRECT         7u

#define GENGAR_DECISION_FLAG_SHORT_CIRCUIT (1u << 0)
#define GENGAR_DECISION_FLAG_CONSUMED_RNG  (1u << 1)
#define GENGAR_DECISION_FLAG_COMPOSED      (1u << 2)
#define GENGAR_DECISION_FLAG_FROM_POLICY   (1u << 3)
#define GENGAR_DEC_MOD_DELAY               (1u << 8)
#define GENGAR_DEC_MOD_CORRUPT             (1u << 9)
#define GENGAR_DEC_MOD_DUPLICATE           (1u << 10)
#define GENGAR_DEC_MOD_REDIRECT            (1u << 11)

#define GENGAR_POLICY_FLAG_ACTIVE        (1u << 0)
#define GENGAR_POLICY_FLAG_IMMUNITY      (1u << 1)
#define GENGAR_POLICY_FLAG_ESCALATE      (1u << 2)

/* Invariant IDs */
#define GENGAR_INV_NONE                           0u
#define GENGAR_INV_DURABLE_ACK_SURVIVES_CRASH     1001u
#define GENGAR_INV_NO_DELIVERY_TO_CRASHED         1002u
#define GENGAR_INV_MONOTONIC_CLOCK_NONDECREASING  1003u
#define GENGAR_INV_RESOURCE_NO_LEAK_AFTER_REBOOT  1004u
#define GENGAR_INV_FS_SYNCED_META_INTACT          1005u
#define GENGAR_INV_SCHED_NO_DEADLOCK              1006u
#define GENGAR_INV_LIVENESS_DEADLINE_EXCEEDED     2001u

/* Capability Constants */
#define GENGAR_PROC_STATE_UP             0u
#define GENGAR_PROC_STATE_CRASHED        1u
#define GENGAR_PROC_STATE_RESTARTING     2u
#define GENGAR_PROC_STATE_DEAD           3u
#define GENGAR_PROC_EVT_CRASH            1u
#define GENGAR_PROC_EVT_RESTART          2u
#define GENGAR_PROC_EVT_RESET            3u
#define GENGAR_PROC_TIER_NET             10u
#define GENGAR_PROC_TIER_STORAGE         20u
#define GENGAR_PROC_TIER_CLOCK           30u
#define GENGAR_PROC_TIER_SCHED           40u
#define GENGAR_PROC_TIER_RES             50u
#define GENGAR_PROC_TIER_FS              60u
#define GENGAR_PROC_TIER_DISC            70u
#define GENGAR_PROC_TIER_APP             80u

#define GENGAR_CONN_CLOSED               0u
#define GENGAR_CONN_CONNECTING           1u
#define GENGAR_CONN_ESTABLISHED          2u
#define GENGAR_CONN_HALF_CLOSED          3u

#define GENGAR_DUR_STRICT_FSYNC          0u
#define GENGAR_DUR_REORDERED_WRITEBACK   1u
#define GENGAR_DUR_PARTIAL_WRITE         2u
#define GENGAR_CRASH_PT_NONE             0u
#define GENGAR_CRASH_PT_BEFORE_WRITE     1u
#define GENGAR_CRASH_PT_MID_WRITE        2u
#define GENGAR_CRASH_PT_AFTER_WRITE_BEFORE_SYNC 3u
#define GENGAR_CRASH_PT_DURING_SYNC      4u

#define GENGAR_CLK_DOMAIN_CAUSAL         0u
#define GENGAR_CLK_DOMAIN_MONO           1u
#define GENGAR_CLK_DOMAIN_WALL           2u

#define GENGAR_TASK_FREE                 0u
#define GENGAR_TASK_READY                1u
#define GENGAR_TASK_RUNNING              2u
#define GENGAR_TASK_BLOCKED_WAIT         3u
#define GENGAR_TASK_BLOCKED_TIMER        4u
#define GENGAR_TASK_COMPLETED            5u

#define GENGAR_FS_KIND_FILE              1u
#define GENGAR_FS_KIND_DIR               2u

/* M3 POD Structs */

typedef struct gengar_obs_record {
    uint64_t seq;
    uint64_t now_ns;
    uint32_t step;
    uint32_t kind;
    uint32_t cap_id;
    uint32_t node_id;
    uint32_t op_or_code;
    int32_t  action_or_status;
    uint64_t a0;
    uint64_t a1;
    uint64_t a2;
} gengar_obs_record_t;

typedef struct gengar_observer {
    gengar_obs_record_t *buf;
    uint32_t cap;
    uint32_t count;
    uint32_t write_idx;
    uint32_t mode;
    uint32_t enabled;
    uint32_t truncated;
    uint32_t kind_mask;
    uint32_t _pad;
    uint64_t total_emitted;
    uint64_t dropped_count;
    uint64_t first_truncated_seq;
    uint64_t emit_fn;
    uint64_t emit_ctx;
} gengar_observer_t;

typedef struct gengar_op_req {
    uint64_t op_id;
    uint64_t parent_op_id;
    uint64_t now_ns;
    uint32_t op_kind;
    uint32_t cap_id;
    uint32_t node_id;
    uint32_t peer_node;
    uint64_t handle_or_key;
    uint64_t size_or_len;
    uint32_t flags;
    uint32_t aux_u32;
    uint64_t payload_ptr;
    uint32_t payload_len;
    uint32_t payload_cap;
} gengar_op_req_t;

typedef struct gengar_hook_decision {
    uint32_t action;
    uint32_t flags;
    uint64_t delay_ns;
    uint32_t redirect_node;
    uint32_t dup_count;
    int32_t  err_code;
    uint32_t corrupt_byte_idx;
    uint32_t corrupt_xor_mask;
    uint32_t matched_hook_id;
    uint64_t rng_draw;
} gengar_hook_decision_t;

typedef struct gengar_hook_entry {
    uint32_t     hook_id;
    int32_t      priority;
    uint32_t     reg_order;
    uint32_t     enabled;
    uint32_t     op_kind_filter;
    uint32_t     cap_id_filter;
    uint32_t     node_filter;
    uint32_t     _pad;
    uint64_t     eval_fn;
    uint64_t     user_ctx;
    gengar_rng_t rng;
} gengar_hook_entry_t;

typedef struct gengar_policy {
    uint32_t     policy_id;
    int32_t      priority;
    uint32_t     reg_order;
    uint32_t     flags;
    uint32_t     op_kind_filter;
    uint32_t     cap_id_filter;
    uint32_t     node_filter;
    uint32_t     action;
    uint32_t     start_step;
    uint32_t     end_step;
    uint32_t     base_prob_pct;
    uint32_t     cur_prob_pct;
    uint32_t     escalate_delta_pct;
    uint32_t     max_prob_pct;
    uint32_t     dup_count;
    uint32_t     redirect_node;
    int32_t      err_code;
    uint32_t     corrupt_byte_idx;
    uint32_t     corrupt_xor_mask;
    uint32_t     _pad;
    uint64_t     delay_ns;
    gengar_rng_t rng;
} gengar_policy_t;

typedef struct gengar_hook_registry {
    gengar_hook_entry_t *hooks;
    gengar_policy_t     *policies;
    gengar_observer_t   *obs;
    uint32_t hook_cap;
    uint32_t hook_count;
    uint32_t active_hooks;
    uint32_t policy_cap;
    uint32_t policy_count;
    uint32_t active_policies;
    uint32_t next_reg_order;
    uint32_t cur_step;
    uint32_t in_eval;
    uint32_t _pad;
    uint64_t master_seed;
    uint64_t next_op_id;
    uint64_t eval_count;
    uint64_t fault_decisions;
} gengar_hook_registry_t;

typedef struct gengar_liveness_watch {
    uint32_t watch_id;
    uint32_t inv_id;
    uint32_t cap_id;
    uint32_t node_id;
    uint64_t op_id;
    uint64_t deadline_ns;
    uint32_t armed;
    uint32_t satisfied;
} gengar_liveness_watch_t;

typedef struct gengar_inv_report {
    uint32_t failed;
    uint32_t inv_id;
    uint32_t cap_id;
    uint32_t node_id;
    uint32_t first_fail_step;
    uint32_t op_kind;
    uint64_t op_id;
    uint64_t first_fail_ns;
    uint64_t detail_u64;
} gengar_inv_report_t;

typedef struct gengar_inv_tracker {
    gengar_liveness_watch_t *watches;
    gengar_observer_t       *obs;
    uint32_t                 watch_cap;
    uint32_t                 watch_count;
    gengar_inv_report_t      report;
} gengar_inv_tracker_t;

typedef struct gengar_proc_node {
    uint32_t state;
    uint32_t pending_io_count;
    uint64_t incarnation;
    uint64_t volatile_gen;
    uint64_t crash_count;
    uint64_t restart_count;
    uint64_t last_crash_ns;
    uint64_t last_restart_ns;
} gengar_proc_node_t;

typedef struct gengar_proc_listener {
    uint32_t listener_id;
    uint32_t tier;
    uint32_t reg_order;
    uint32_t enabled;
    uint64_t notify_fn;
    uint64_t user_ctx;
} gengar_proc_listener_t;

typedef struct gengar_process {
    gengar_proc_node_t     *nodes;
    gengar_proc_listener_t *listeners;
    gengar_hook_registry_t *hooks;
    gengar_observer_t      *obs;
    uint32_t node_cap;
    uint32_t listener_cap;
    uint32_t listener_count;
    uint32_t next_reg_order;
    uint32_t cap_id;
    uint32_t cur_step;
    uint64_t total_crashes;
    uint64_t total_restarts;
    uint64_t faults_injected;
} gengar_process_t;

typedef struct gengar_net_link {
    uint32_t src_node;
    uint32_t dst_node;
    uint32_t partitioned;
    uint32_t max_queue_pkts;
    uint32_t max_queue_bytes;
    uint32_t queued_pkts;
    uint32_t queued_bytes;
    uint32_t conn_state;
    uint64_t base_latency_ns;
    uint64_t bandwidth_bps;
    uint64_t next_free_tx_ns;
    uint64_t link_seq;
} gengar_net_link_t;

typedef struct gengar_net_v2_pkt {
    uint64_t deliver_at_ns;
    uint64_t link_seq;
    uint64_t pkt_seq;
    uint64_t op_id;
    uint32_t src_node;
    uint32_t dst_node;
    uint32_t payload_off;
    uint32_t payload_len;
    uint32_t flags;
    uint32_t _pad;
} gengar_net_v2_pkt_t;

typedef struct gengar_net_v2 {
    gengar_net_link_t      *links;
    gengar_net_v2_pkt_t    *pkts;
    uint8_t                *payload_buf;
    gengar_hook_registry_t *hooks;
    gengar_observer_t      *obs;
    uint64_t deliver_fn;
    uint64_t deliver_ctx;
    uint32_t link_cap;
    uint32_t link_count;
    uint32_t pkt_cap;
    uint32_t pkt_in_flight;
    uint32_t payload_cap;
    uint32_t payload_used;
    uint32_t node_cap;
    uint32_t cap_id;
    uint32_t cur_step;
    uint32_t _pad;
    uint64_t crashed_mask;
    uint64_t last_now_ns;
    uint64_t pkt_seq;
    uint64_t sent_count;
    uint64_t delivered_count;
    uint64_t dropped_count;
    uint64_t queue_drop_count;
    uint64_t corrupted_count;
    uint64_t faults_injected;
} gengar_net_v2_t;

typedef struct gengar_storage_v2_entry {
    uint32_t node_id;
    uint32_t flags;
    uint64_t key;
    uint64_t vol_val;
    uint64_t dur_val;
    uint32_t vol_len;
    uint32_t dur_len;
    uint32_t partial_len;
    uint32_t flush_order;
    uint64_t write_seq;
} gengar_storage_v2_entry_t;

typedef struct gengar_storage_v2 {
    gengar_storage_v2_entry_t *entries;
    gengar_hook_registry_t    *hooks;
    gengar_observer_t         *obs;
    uint32_t entry_cap;
    uint32_t entry_count;
    uint32_t durability_policy;
    uint32_t crash_point;
    uint32_t crash_target_node;
    uint32_t crash_after_ops;
    uint32_t cap_id;
    uint32_t cur_step;
    uint64_t capacity_bytes;
    uint64_t used_bytes;
    uint64_t crashed_mask;
    uint64_t write_seq;
    uint64_t op_count;
    uint64_t sync_count;
    uint64_t partial_write_count;
    uint64_t faults_injected;
} gengar_storage_v2_t;

typedef struct gengar_fs_node {
    uint32_t inode_id;
    uint32_t parent_id;
    uint32_t node_id;
    uint32_t kind;
    uint64_t name_hash;
    uint32_t size_bytes;
    uint32_t open_count;
    uint32_t flags;
    uint64_t data_val;
    uint32_t dur_parent_id;
    uint64_t dur_name_hash;
    uint32_t dur_size_bytes;
    uint64_t dur_data_val;
    uint32_t dur_active;
    uint32_t _pad;
} gengar_fs_node_t;

typedef struct gengar_fs {
    gengar_fs_node_t       *inodes;
    gengar_storage_v2_t    *st;
    gengar_hook_registry_t *hooks;
    gengar_observer_t      *obs;
    uint32_t inode_cap;
    uint32_t inode_count;
    uint32_t next_inode_id;
    uint32_t cap_id;
    uint32_t cur_step;
    uint64_t faults_injected;
} gengar_fs_t;

typedef struct gengar_clock_v2_node {
    int64_t  mono_drift_ppm;
    uint64_t last_mono_ns;
    int64_t  wall_skew_ns;
    int64_t  wall_drift_ppm;
    int64_t  wall_jump_ns;
    uint64_t frozen_wall_ns;
    uint32_t mono_frozen;
    uint32_t wall_frozen;
    uint32_t crashed;
    uint32_t _pad;
} gengar_clock_v2_node_t;

typedef struct gengar_clock_timer {
    uint32_t timer_id;
    uint32_t node_id;
    uint32_t clock_domain;
    uint32_t active;
    uint64_t fire_at_ns;
    uint32_t fired;
    uint32_t _pad;
    uint64_t user_ctx;
} gengar_clock_timer_t;

typedef struct gengar_clock_v2 {
    gengar_clock_v2_node_t *nodes;
    gengar_clock_timer_t   *timers;
    gengar_hook_registry_t *hooks;
    gengar_observer_t      *obs;
    uint64_t causal_now_ns;
    uint32_t node_cap;
    uint32_t timer_cap;
    uint32_t cap_id;
    uint32_t cur_step;
} gengar_clock_v2_t;

typedef struct gengar_task {
    uint32_t task_id;
    uint32_t node_id;
    uint32_t state;
    int32_t  priority;
    uint64_t wait_key;
    uint64_t wake_at_ns;
    uint64_t yield_count;
    uint64_t run_count;
    uint64_t user_ctx;
} gengar_task_t;

typedef struct gengar_scheduler {
    gengar_task_t          *tasks;
    gengar_hook_registry_t *hooks;
    gengar_observer_t      *obs;
    uint32_t task_cap;
    uint32_t task_count;
    uint32_t cap_id;
    uint32_t current_task_id;
    uint32_t cur_step;
    uint32_t _pad;
    uint64_t last_now_ns;
    uint64_t pick_count;
    uint64_t deadlock_count;
    uint64_t faults_injected;
} gengar_scheduler_t;

typedef struct gengar_res_node {
    uint64_t mem_limit;
    uint64_t mem_used;
    uint64_t mem_peak;
    uint32_t fd_limit;
    uint32_t fd_used;
    uint32_t fd_peak;
    uint32_t queue_limit;
    uint32_t queue_used;
    uint32_t next_fd;
    uint64_t alloc_count;
    uint64_t alloc_fail_count;
    uint64_t fd_open_count;
    uint64_t fd_fail_count;
} gengar_res_node_t;

typedef struct gengar_res_alloc {
    uint64_t alloc_id;
    uint64_t bytes;
    uint32_t node_id;
    uint32_t active;
} gengar_res_alloc_t;

typedef struct gengar_resources {
    gengar_res_node_t      *nodes;
    gengar_res_alloc_t     *allocs;
    gengar_hook_registry_t *hooks;
    gengar_observer_t      *obs;
    uint32_t node_cap;
    uint32_t alloc_cap;
    uint32_t cap_id;
    uint32_t cur_step;
    uint64_t next_alloc_id;
    uint64_t faults_injected;
} gengar_resources_t;

typedef struct gengar_disc_record {
    uint32_t service_id;
    uint32_t node_id;
    uint32_t port;
    uint32_t active;
    uint64_t version;
    uint64_t registered_at_ns;
    uint64_t ttl_ns;
} gengar_disc_record_t;

typedef struct gengar_disc_cache_entry {
    uint32_t client_node;
    uint32_t service_id;
    uint32_t target_node;
    uint32_t port;
    uint32_t valid;
    uint32_t _pad;
    uint64_t version;
    uint64_t cached_at_ns;
    uint64_t expires_at_ns;
} gengar_disc_cache_entry_t;

typedef struct gengar_discovery {
    gengar_disc_record_t      *records;
    gengar_disc_cache_entry_t *cache;
    gengar_hook_registry_t    *hooks;
    gengar_observer_t         *obs;
    uint32_t record_cap;
    uint32_t cache_cap;
    uint32_t cap_id;
    uint32_t cur_step;
    uint64_t partition_mask;
    uint64_t next_version;
    uint64_t resolve_count;
    uint64_t stale_count;
    uint64_t fail_count;
    uint64_t faults_injected;
} gengar_discovery_t;

typedef struct gengar_service {
    uint64_t ctx;
    uint32_t node_id;
    uint32_t is_simulated;
    uint64_t net_send_fn;
    uint64_t net_recv_fn;
    uint64_t storage_write_fn;
    uint64_t storage_read_fn;
    uint64_t storage_sync_fn;
    uint64_t clock_now_fn;
    uint64_t rng_u64_fn;
    uint64_t alloc_fn;
    uint64_t free_fn;
} gengar_service_t;

typedef struct gengar_sim_env {
    gengar_process_t       *proc;
    gengar_net_v2_t        *net;
    gengar_storage_v2_t    *storage;
    gengar_clock_v2_t      *clock;
    gengar_scheduler_t     *sched;
    gengar_resources_t     *res;
    gengar_fs_t            *fs;
    gengar_discovery_t     *disc;
    gengar_hook_registry_t *hooks;
    gengar_observer_t      *obs;
    gengar_inv_tracker_t   *inv;
    gengar_rng_t            app_rng;
    uint64_t                now_ns;
    uint32_t                cur_step;
    uint32_t                _pad;
} gengar_sim_env_t;

typedef struct gengar_normal_msg {
    uint32_t src_node;
    uint32_t dst_node;
    uint32_t len;
    uint32_t occupied;
    uint8_t  data[64];
} gengar_normal_msg_t;

typedef struct gengar_normal_kv {
    uint32_t node_id;
    uint32_t byte_len;
    uint64_t key;
    uint64_t val;
    uint32_t occupied;
    uint32_t _pad;
} gengar_normal_kv_t;

typedef struct gengar_normal_env {
    gengar_normal_msg_t *msgs;
    gengar_normal_kv_t  *kvs;
    uint32_t             msg_cap;
    uint32_t             kv_cap;
    uint64_t             now_ns;
    uint64_t             next_alloc_id;
    gengar_rng_t         rng;
} gengar_normal_env_t;

/* Compact C ABI Request/Descriptor Structs (all C ABI calls <= 6 register args) */
typedef struct gengar_hook_desc {
    uint32_t hook_id;
    int32_t  priority;
    uint32_t op_kind_filter;
    uint32_t cap_id_filter;
    uint32_t node_filter;
    uint32_t _pad;
    uint64_t eval_fn;
    uint64_t user_ctx;
} gengar_hook_desc_t;

typedef struct gengar_net_v2_buffers {
    gengar_net_link_t   *links;
    gengar_net_v2_pkt_t *pkts;
    uint8_t             *payload_buf;
    uint32_t             link_cap;
    uint32_t             pkt_cap;
    uint32_t             payload_cap;
    uint32_t             node_cap;
    uint32_t             cap_id;
    uint32_t             _pad;
} gengar_net_v2_buffers_t;

typedef struct gengar_net_link_cfg {
    uint32_t src;
    uint32_t dst;
    uint32_t max_queue_pkts;
    uint32_t max_queue_bytes;
    uint64_t base_latency_ns;
    uint64_t bandwidth_bps;
} gengar_net_link_cfg_t;

typedef struct gengar_net_recv_meta {
    uint32_t src_node;
    uint32_t len;
} gengar_net_recv_meta_t;

typedef struct gengar_storage_write_req {
    uint32_t node_id;
    uint32_t byte_len;
    uint64_t key;
    uint64_t val;
    uint64_t now_ns;
} gengar_storage_write_req_t;

typedef struct gengar_fs_open_req {
    uint32_t node_id;
    uint32_t parent_id;
    uint32_t create;
    uint32_t _pad;
    uint64_t name_hash;
    uint64_t now_ns;
} gengar_fs_open_req_t;

typedef struct gengar_fs_rename_req {
    uint32_t node_id;
    uint32_t old_parent;
    uint32_t new_parent;
    uint32_t _pad;
    uint64_t old_name_hash;
    uint64_t new_name_hash;
    uint64_t now_ns;
} gengar_fs_rename_req_t;

typedef struct gengar_disc_answer {
    uint32_t node_id;
    uint32_t port;
    uint32_t is_stale;
    uint32_t _pad;
    uint64_t version;
} gengar_disc_answer_t;

/* M3 Function Prototypes */
size_t   gengar_obs_scratch_bytes(uint32_t record_cap);
void     gengar_obs_init(gengar_observer_t *obs, gengar_obs_record_t *buf, uint32_t cap, uint32_t mode);
void     gengar_obs_reset(gengar_observer_t *obs);
void     gengar_obs_set_enabled(gengar_observer_t *obs, uint32_t enabled);
void     gengar_obs_set_filter(gengar_observer_t *obs, uint32_t kind_mask);
void     gengar_obs_set_callback(gengar_observer_t *obs, uint64_t emit_fn, uint64_t emit_ctx);
uint32_t gengar_obs_is_truncated(const gengar_observer_t *obs);
int32_t  gengar_obs_record_at(const gengar_observer_t *obs, uint32_t index, gengar_obs_record_t *out_rec);

size_t   gengar_hooks_scratch_bytes(uint32_t hook_cap, uint32_t policy_cap);
uint32_t gengar_hooks_legal_decisions(uint32_t op_kind);
void     gengar_hooks_init(gengar_hook_registry_t *reg, gengar_hook_entry_t *hooks, uint32_t hook_cap, gengar_policy_t *policies, uint32_t policy_cap, uint64_t master_seed);
void     gengar_hooks_set_observer(gengar_hook_registry_t *reg, gengar_observer_t *obs);
void     gengar_hooks_reset(gengar_hook_registry_t *reg, uint64_t master_seed);
void     gengar_hooks_step(gengar_hook_registry_t *reg, uint32_t cur_step);
int32_t  gengar_hooks_register(gengar_hook_registry_t *reg, const gengar_hook_desc_t *desc);
int32_t  gengar_hooks_set_enabled(gengar_hook_registry_t *reg, uint32_t hook_id, uint32_t enabled);
int32_t  gengar_hooks_add_policy(gengar_hook_registry_t *reg, const gengar_policy_t *pol);
uint32_t gengar_hooks_cure_policies(gengar_hook_registry_t *reg, uint32_t cap_id, uint32_t target_node);
void     gengar_hooks_clear_policies(gengar_hook_registry_t *reg);
int32_t  gengar_hooks_eval(gengar_hook_registry_t *reg, const gengar_op_req_t *req, gengar_hook_decision_t *out_dec);

void     gengar_inv_init(gengar_inv_tracker_t *tr, gengar_liveness_watch_t *watches, uint32_t watch_cap);
void     gengar_inv_set_observer(gengar_inv_tracker_t *tr, gengar_observer_t *obs);
void     gengar_inv_reset(gengar_inv_tracker_t *tr);
void     gengar_inv_record_failure(gengar_inv_tracker_t *tr, const gengar_inv_report_t *rep);
int32_t  gengar_inv_arm_liveness(gengar_inv_tracker_t *tr, const gengar_liveness_watch_t *w);
int32_t  gengar_inv_satisfy_liveness(gengar_inv_tracker_t *tr, uint32_t watch_id);
uint32_t gengar_inv_check_liveness(gengar_inv_tracker_t *tr, uint32_t step, uint64_t now_ns);

void     gengar_proc_init(gengar_process_t *proc, gengar_proc_node_t *nodes, uint32_t node_cap, gengar_proc_listener_t *listeners, uint32_t listener_cap, uint32_t cap_id);
void     gengar_proc_set_hooks(gengar_process_t *proc, gengar_hook_registry_t *hooks);
void     gengar_proc_set_observer(gengar_process_t *proc, gengar_observer_t *obs);
int32_t  gengar_proc_reset(gengar_process_t *proc);
int32_t  gengar_proc_register_listener(gengar_process_t *proc, uint32_t listener_id, uint32_t tier, uint64_t notify_fn, uint64_t user_ctx);
uint32_t gengar_proc_is_up(const gengar_process_t *proc, uint32_t node_id);
uint32_t gengar_proc_is_crashed(const gengar_process_t *proc, uint32_t node_id);
uint64_t gengar_proc_incarnation(const gengar_process_t *proc, uint32_t node_id);
int32_t  gengar_proc_io_begin(gengar_process_t *proc, uint32_t node_id);
int32_t  gengar_proc_io_end(gengar_process_t *proc, uint32_t node_id);
int32_t  gengar_proc_crash(gengar_process_t *proc, uint32_t node_id, uint64_t now_ns);
int32_t  gengar_proc_restart(gengar_process_t *proc, uint32_t node_id, uint64_t now_ns);
uint64_t gengar_proc_snap_hash(const gengar_process_t *proc);

void     gengar_net_v2_init(gengar_net_v2_t *net, const gengar_net_v2_buffers_t *bufs);
void     gengar_net_v2_set_hooks(gengar_net_v2_t *net, gengar_hook_registry_t *hooks);
void     gengar_net_v2_set_observer(gengar_net_v2_t *net, gengar_observer_t *obs);
void     gengar_net_v2_set_deliver_cb(gengar_net_v2_t *net, uint64_t deliver_fn, uint64_t deliver_ctx);
int32_t  gengar_net_v2_reset(gengar_net_v2_t *net);
int32_t  gengar_net_v2_config_link(gengar_net_v2_t *net, const gengar_net_link_cfg_t *cfg);
int32_t  gengar_net_v2_set_partition(gengar_net_v2_t *net, uint32_t src, uint32_t dst, uint32_t partitioned);
int32_t  gengar_net_v2_connect(gengar_net_v2_t *net, uint32_t src, uint32_t dst, uint64_t now_ns);
int32_t  gengar_net_v2_disconnect(gengar_net_v2_t *net, uint32_t src, uint32_t dst, uint64_t now_ns);
uint32_t gengar_net_v2_conn_state(const gengar_net_v2_t *net, uint32_t src, uint32_t dst);
int32_t  gengar_net_v2_send(gengar_net_v2_t *net, uint32_t src, uint32_t dst, const uint8_t *data, uint32_t len, uint64_t now_ns);
int32_t  gengar_net_v2_deliver_due(gengar_net_v2_t *net, uint64_t now_ns);
int32_t  gengar_net_v2_recv(gengar_net_v2_t *net, uint32_t dst, uint64_t now_ns, uint8_t *out_buf, uint32_t buf_cap, gengar_net_recv_meta_t *out_meta);
uint32_t gengar_net_v2_on_node_crash(gengar_net_v2_t *net, uint32_t node_id, uint64_t now_ns);
uint32_t gengar_net_v2_on_node_restart(gengar_net_v2_t *net, uint32_t node_id, uint64_t now_ns);
uint64_t gengar_net_v2_next_wakeup_ns(const gengar_net_v2_t *net, uint64_t now_ns);
uint64_t gengar_net_v2_snap_hash(const gengar_net_v2_t *net);

void     gengar_storage_v2_init(gengar_storage_v2_t *st, gengar_storage_v2_entry_t *entries, uint32_t entry_cap);
void     gengar_storage_v2_set_hooks(gengar_storage_v2_t *st, gengar_hook_registry_t *hooks);
void     gengar_storage_v2_set_observer(gengar_storage_v2_t *st, gengar_observer_t *obs);
int32_t  gengar_storage_v2_set_policy(gengar_storage_v2_t *st, uint32_t durability_policy, uint64_t capacity_bytes);
int32_t  gengar_storage_v2_arm_crash_point(gengar_storage_v2_t *st, uint32_t target_node, uint32_t crash_point, uint32_t after_ops);
void     gengar_storage_v2_reset(gengar_storage_v2_t *st);
int32_t  gengar_storage_v2_write(gengar_storage_v2_t *st, const gengar_storage_write_req_t *req, uint32_t *out_bytes_written);
int32_t  gengar_storage_v2_read(gengar_storage_v2_t *st, uint32_t node_id, uint64_t key, uint64_t now_ns, uint64_t *out_val, uint32_t *out_len);
int32_t  gengar_storage_v2_sync(gengar_storage_v2_t *st, uint32_t node_id, uint64_t now_ns);
uint32_t gengar_storage_v2_on_node_crash(gengar_storage_v2_t *st, uint32_t node_id, uint64_t now_ns);
uint32_t gengar_storage_v2_on_node_restart(gengar_storage_v2_t *st, uint32_t node_id, uint64_t now_ns);
uint32_t gengar_storage_v2_has_durable(const gengar_storage_v2_t *st, uint32_t node_id, uint64_t key, uint64_t *out_val, uint32_t *out_len);
uint64_t gengar_storage_v2_snap_hash(const gengar_storage_v2_t *st);

void     gengar_fs_init(gengar_fs_t *fs, gengar_fs_node_t *inodes, uint32_t inode_cap, gengar_storage_v2_t *st);
void     gengar_fs_set_hooks(gengar_fs_t *fs, gengar_hook_registry_t *hooks);
void     gengar_fs_set_observer(gengar_fs_t *fs, gengar_observer_t *obs);
void     gengar_fs_reset(gengar_fs_t *fs);
int32_t  gengar_fs_mkdir(gengar_fs_t *fs, uint32_t node_id, uint32_t parent_id, uint64_t name_hash, uint64_t now_ns, uint32_t *out_inode);
int32_t  gengar_fs_open(gengar_fs_t *fs, const gengar_fs_open_req_t *req, uint32_t *out_inode);
int32_t  gengar_fs_close(gengar_fs_t *fs, uint32_t node_id, uint32_t inode_id);
int32_t  gengar_fs_write(gengar_fs_t *fs, uint32_t node_id, uint32_t inode_id, uint64_t data_val, uint32_t byte_len, uint64_t now_ns);
int32_t  gengar_fs_read(gengar_fs_t *fs, uint32_t node_id, uint32_t inode_id, uint64_t now_ns, uint64_t *out_val, uint32_t *out_size);
int32_t  gengar_fs_truncate(gengar_fs_t *fs, uint32_t node_id, uint32_t inode_id, uint32_t new_size, uint64_t now_ns);
int32_t  gengar_fs_rename(gengar_fs_t *fs, const gengar_fs_rename_req_t *req);
int32_t  gengar_fs_unlink(gengar_fs_t *fs, uint32_t node_id, uint32_t parent_id, uint64_t name_hash, uint64_t now_ns);
int32_t  gengar_fs_sync(gengar_fs_t *fs, uint32_t node_id, uint32_t inode_id, uint64_t now_ns);
int32_t  gengar_fs_lookup(gengar_fs_t *fs, uint32_t node_id, uint32_t parent_id, uint64_t name_hash, uint32_t *out_inode);
uint32_t gengar_fs_on_node_crash(gengar_fs_t *fs, uint32_t node_id, uint64_t now_ns);
uint32_t gengar_fs_on_node_restart(gengar_fs_t *fs, uint32_t node_id, uint64_t now_ns);
uint64_t gengar_fs_snap_hash(const gengar_fs_t *fs);

void     gengar_clock_v2_init(gengar_clock_v2_t *clk, gengar_clock_v2_node_t *nodes, uint32_t node_cap, gengar_clock_timer_t *timers, uint32_t timer_cap);
void     gengar_clock_v2_set_hooks(gengar_clock_v2_t *clk, gengar_hook_registry_t *hooks);
void     gengar_clock_v2_set_observer(gengar_clock_v2_t *clk, gengar_observer_t *obs);
void     gengar_clock_v2_reset(gengar_clock_v2_t *clk);
int32_t  gengar_clock_v2_set_mono_drift(gengar_clock_v2_t *clk, uint32_t node, int64_t ppm);
int32_t  gengar_clock_v2_set_wall_skew(gengar_clock_v2_t *clk, uint32_t node, int64_t skew_ns);
int32_t  gengar_clock_v2_set_wall_drift(gengar_clock_v2_t *clk, uint32_t node, int64_t ppm);
int32_t  gengar_clock_v2_wall_jump(gengar_clock_v2_t *clk, uint32_t node, int64_t delta_ns);
int32_t  gengar_clock_v2_freeze(gengar_clock_v2_t *clk, uint32_t node, uint32_t domain);
int32_t  gengar_clock_v2_unfreeze(gengar_clock_v2_t *clk, uint32_t node, uint32_t domain);
int32_t  gengar_clock_v2_mono_ns(gengar_clock_v2_t *clk, uint32_t node, uint64_t *out_ns);
int32_t  gengar_clock_v2_wall_ns(gengar_clock_v2_t *clk, uint32_t node, uint64_t *out_ns);
int32_t  gengar_clock_v2_timer_set(gengar_clock_v2_t *clk, uint32_t node, uint32_t timer_id, uint32_t domain, uint64_t fire_at_ns, uint64_t user_ctx);
int32_t  gengar_clock_v2_timer_cancel(gengar_clock_v2_t *clk, uint32_t timer_id);
int32_t  gengar_clock_v2_poll_timer(gengar_clock_v2_t *clk, gengar_clock_timer_t *out_timer);
uint64_t gengar_clock_v2_next_wakeup_ns(const gengar_clock_v2_t *clk);
int32_t  gengar_clock_v2_on_node_crash(gengar_clock_v2_t *clk, uint32_t node);
int32_t  gengar_clock_v2_on_node_restart(gengar_clock_v2_t *clk, uint32_t node);
uint64_t gengar_clock_v2_snap_hash(const gengar_clock_v2_t *clk);

void     gengar_sched_init(gengar_scheduler_t *sched, gengar_task_t *tasks, uint32_t task_cap, uint32_t cap_id);
void     gengar_sched_set_hooks(gengar_scheduler_t *sched, gengar_hook_registry_t *hooks);
void     gengar_sched_set_observer(gengar_scheduler_t *sched, gengar_observer_t *obs);
int32_t  gengar_sched_reset(gengar_scheduler_t *sched);
int32_t  gengar_sched_spawn(gengar_scheduler_t *sched, uint32_t task_id, uint32_t node_id, int32_t priority, uint64_t user_ctx);
int32_t  gengar_sched_yield(gengar_scheduler_t *sched, uint32_t task_id, uint64_t now_ns);
int32_t  gengar_sched_block_wait(gengar_scheduler_t *sched, uint32_t task_id, uint64_t wait_key, uint64_t now_ns);
int32_t  gengar_sched_block_timer(gengar_scheduler_t *sched, uint32_t task_id, uint64_t wake_at_ns, uint64_t now_ns);
uint32_t gengar_sched_wake_key(gengar_scheduler_t *sched, uint64_t wait_key, uint64_t now_ns);
int32_t  gengar_sched_wake_task(gengar_scheduler_t *sched, uint32_t task_id, uint64_t now_ns);
int32_t  gengar_sched_complete(gengar_scheduler_t *sched, uint32_t task_id, uint64_t now_ns);
uint32_t gengar_sched_on_node_crash(gengar_scheduler_t *sched, uint32_t node_id, uint64_t now_ns);
uint32_t gengar_sched_ready_count(const gengar_scheduler_t *sched);
uint32_t gengar_sched_ready_list(const gengar_scheduler_t *sched, uint32_t *out_ids, uint32_t cap);
uint64_t gengar_sched_next_wakeup_ns(const gengar_scheduler_t *sched, uint64_t now_ns);
int32_t  gengar_sched_select_next(gengar_scheduler_t *sched, uint64_t now_ns, uint32_t *out_task_id);
uint64_t gengar_sched_snap_hash(const gengar_scheduler_t *sched);

void     gengar_res_init(gengar_resources_t *res, gengar_res_node_t *nodes, uint32_t node_cap, gengar_res_alloc_t *allocs, uint32_t alloc_cap, uint32_t cap_id);
void     gengar_res_set_hooks(gengar_resources_t *res, gengar_hook_registry_t *hooks);
void     gengar_res_set_observer(gengar_resources_t *res, gengar_observer_t *obs);
int32_t  gengar_res_reset(gengar_resources_t *res);
int32_t  gengar_res_set_limits(gengar_resources_t *res, uint32_t node_id, uint64_t mem_limit, uint32_t fd_limit, uint32_t queue_limit);
int32_t  gengar_res_alloc(gengar_resources_t *res, uint32_t node_id, uint64_t bytes, uint64_t now_ns, uint64_t *out_alloc_id);
int32_t  gengar_res_free(gengar_resources_t *res, uint32_t node_id, uint64_t alloc_id, uint64_t now_ns);
int32_t  gengar_res_fd_open(gengar_resources_t *res, uint32_t node_id, uint64_t now_ns, uint32_t *out_fd);
int32_t  gengar_res_fd_close(gengar_resources_t *res, uint32_t node_id, uint32_t fd, uint64_t now_ns);
int32_t  gengar_res_queue_acquire(gengar_resources_t *res, uint32_t node_id, uint32_t count);
int32_t  gengar_res_queue_release(gengar_resources_t *res, uint32_t node_id, uint32_t count);
uint32_t gengar_res_on_node_crash(gengar_resources_t *res, uint32_t node_id, uint64_t now_ns);
uint32_t gengar_res_is_clean(const gengar_resources_t *res, uint32_t node_id);
uint64_t gengar_res_snap_hash(const gengar_resources_t *res);

void     gengar_disc_init(gengar_discovery_t *disc, gengar_disc_record_t *records, uint32_t record_cap, gengar_disc_cache_entry_t *cache, uint32_t cache_cap, uint32_t cap_id);
void     gengar_disc_set_hooks(gengar_discovery_t *disc, gengar_hook_registry_t *hooks);
void     gengar_disc_set_observer(gengar_discovery_t *disc, gengar_observer_t *obs);
int32_t  gengar_disc_reset(gengar_discovery_t *disc);
void     gengar_disc_set_partition(gengar_discovery_t *disc, uint32_t node_id, uint32_t partitioned);
int32_t  gengar_disc_register(gengar_discovery_t *disc, uint32_t service_id, uint32_t node_id, uint32_t port, uint64_t ttl_ns, uint64_t now_ns);
int32_t  gengar_disc_unregister(gengar_discovery_t *disc, uint32_t service_id, uint32_t node_id, uint64_t now_ns);
uint32_t gengar_disc_expire(gengar_discovery_t *disc, uint64_t now_ns);
uint32_t gengar_disc_on_node_crash(gengar_discovery_t *disc, uint32_t node_id, uint64_t now_ns);
int32_t  gengar_disc_resolve(gengar_discovery_t *disc, uint32_t client_node, uint32_t service_id, uint64_t now_ns, uint32_t allow_stale, gengar_disc_answer_t *out_ans);
uint64_t gengar_disc_snap_hash(const gengar_discovery_t *disc);

void     gengar_sim_env_init(gengar_sim_env_t *env, uint64_t master_seed);
void     gengar_sim_env_set_time(gengar_sim_env_t *env, uint64_t now_ns, uint32_t cur_step);
int32_t  gengar_sim_env_crash_node(gengar_sim_env_t *env, uint32_t node_id, uint64_t now_ns);
int32_t  gengar_sim_env_restart_node(gengar_sim_env_t *env, uint32_t node_id, uint64_t now_ns);
uint64_t gengar_sim_env_snap_hash(const gengar_sim_env_t *env);
void     gengar_normal_env_init(gengar_normal_env_t *env, gengar_normal_msg_t *msgs, uint32_t msg_cap, gengar_normal_kv_t *kvs, uint32_t kv_cap, uint64_t seed);
void     gengar_svc_init_simulated(gengar_service_t *svc, gengar_sim_env_t *env, uint32_t node_id);
void     gengar_svc_init_normal(gengar_service_t *svc, gengar_normal_env_t *env, uint32_t node_id);
int32_t  gengar_svc_net_send(const gengar_service_t *svc, uint32_t dst_node, const uint8_t *data, uint32_t len);
int32_t  gengar_svc_net_recv(const gengar_service_t *svc, uint32_t *out_src, uint8_t *out_buf, uint32_t buf_cap, uint32_t *out_len);
int32_t  gengar_svc_storage_write(const gengar_service_t *svc, uint64_t key, uint64_t val, uint32_t byte_len);
int32_t  gengar_svc_storage_read(const gengar_service_t *svc, uint64_t key, uint64_t *out_val, uint32_t *out_len);
int32_t  gengar_svc_storage_sync(const gengar_service_t *svc);
uint64_t gengar_svc_clock_now(const gengar_service_t *svc);
uint64_t gengar_svc_rng_u64(const gengar_service_t *svc);

/* ============================================================================
 * M4 — Replay (.ggr), Explain, Restorable Checkpoints, Fork & Shrink v2
 * ============================================================================ */

#define GENGAR_ERR_TRUNCATED          (-32)
#define GENGAR_ERR_CORRUPT            (-33)
#define GENGAR_ERR_DIVERGENCE         (-34)
#define GENGAR_ERR_INCOMPATIBLE       (-35)
#define GENGAR_ERR_BUF_TOO_SMALL      (-36)
#define GENGAR_ERR_INVALID_CANDIDATE  (-37)

#define GGR_MAGIC                     0x00524747u
#define GGR_FORMAT_MAJOR              1u
#define GGR_FORMAT_MINOR              0u

#define GGR_ARTIFACT_REPLAY           1u
#define GGR_ARTIFACT_TRACE            2u
#define GGR_ARTIFACT_COUNTEREXAMPLE   3u

#define GGR_FEAT_DECISIONS            (1u << 0)
#define GGR_FEAT_TRACE                (1u << 1)
#define GGR_FEAT_SCENARIO             (1u << 2)
#define GGR_FEAT_CAP_MANIFEST         (1u << 3)
#define GGR_FEAT_CHECKSUM             (1u << 4)
#define GGR_FEAT_TRUNCATED            (1u << 5)
#define GGR_FEAT_EXTERNAL_INPUTS      (1u << 6)
#define GGR_KNOWN_REQ_FLAGS           0x7Fu

#define GGR_SEC_SCENARIO              1u
#define GGR_SEC_CAP_MANIFEST          2u
#define GGR_SEC_DECISIONS             3u
#define GGR_SEC_TRACE                 4u
#define GGR_SEC_RESULT                5u

#define GGR_REC_NONE                  0u
#define GGR_REC_MOVE                  1u
#define GGR_REC_EVENT                 2u
#define GGR_REC_OP_DECISION           3u
#define GGR_REC_EXT_INPUT             4u
#define GGR_REC_LIFECYCLE             5u
#define GGR_REC_CHECKPOINT            6u
#define GGR_REC_FAILURE               7u

#define GGR_DIV_NONE                  0u
#define GGR_DIV_MISSING_DECISION      1u
#define GGR_DIV_EXTRA_DECISION        2u
#define GGR_DIV_ORDER_MISMATCH        3u
#define GGR_DIV_ACTION_MISMATCH       4u
#define GGR_DIV_DIGEST_MISMATCH       5u
#define GGR_DIV_INCOMPATIBLE_CAP      6u
#define GGR_DIV_TRUNCATED             7u
#define GGR_DIV_RESULT_MISMATCH       8u

#define GENGAR_CKPT_MAGIC             0x504B4347u
#define GENGAR_CKPT_VERSION           1u
#define GENGAR_CKPT_KIND_KERNEL       1u
#define GENGAR_CKPT_KIND_SIM_ENV      2u

#define GENGAR_SHRINK_STAGE_DELETION    (1u << 0)
#define GENGAR_SHRINK_STAGE_HORIZON     (1u << 1)
#define GENGAR_SHRINK_STAGE_TARGETS     (1u << 2)
#define GENGAR_SHRINK_STAGE_PARAMS      (1u << 3)
#define GENGAR_SHRINK_STAGE_DECISIONS   (1u << 4)
#define GENGAR_SHRINK_STAGE_APP_INPUTS  (1u << 5)
#define GENGAR_SHRINK_FLAG_VERIFY_TWICE    (1u << 0)
#define GENGAR_SHRINK_FLAG_USE_CKPT_PREFIX (1u << 1)

typedef struct gengar_ggr_header {
	uint32_t magic;
	uint16_t format_major;
	uint16_t format_minor;
	uint32_t artifact_kind;
	uint32_t feature_flags;
	uint32_t req_flags;
	uint32_t sim_version;
	uint64_t seed;
	uint32_t steps;
	uint32_t time_flags;
	uint64_t step_dt_ns;
	uint32_t payload_len;
	uint32_t section_count;
	uint64_t integrity_hash;
} gengar_ggr_header_t;

typedef struct gengar_ggr_cap_entry {
	uint32_t cap_id;
	uint32_t kind;
	uint32_t cap_version;
	uint32_t abi_version;
	uint64_t name_hash;
} gengar_ggr_cap_entry_t;

typedef struct gengar_ggr_record {
	uint64_t seq;
	uint64_t parent_seq;
	uint64_t now_ns;
	uint32_t step;
	uint32_t rec_kind;
	uint32_t cap_id;
	uint32_t node_id;
	uint32_t op_kind;
	int32_t  action_or_status;
	uint64_t arg0;
	uint64_t arg1;
	uint64_t digest;
} gengar_ggr_record_t;

typedef struct gengar_ggr_result {
	uint32_t passed;
	uint32_t fail_kind;
	uint32_t fail_cap_id;
	int32_t  fail_inv_code;
	uint32_t fail_step;
	uint32_t steps_done;
	uint64_t trace_hash;
	uint64_t events_processed;
	uint64_t moves_applied;
	uint64_t faults_injected;
} gengar_ggr_result_t;

typedef struct gengar_ggr_bundle {
	gengar_ggr_header_t           hdr;
	const uint8_t                *scenario_ptr;
	const gengar_ggr_cap_entry_t *caps_ptr;
	const gengar_ggr_record_t    *decisions_ptr;
	const gengar_ggr_record_t    *trace_ptr;
	uint32_t                      scenario_len;
	uint32_t                      cap_count;
	uint32_t                      decision_count;
	uint32_t                      trace_count;
	uint32_t                      has_result;
	uint32_t                      _pad;
	gengar_ggr_result_t           result;
} gengar_ggr_bundle_t;

typedef struct gengar_ggr_decode_out {
	gengar_ggr_header_t     hdr;
	uint8_t                *scenario_buf;
	gengar_ggr_cap_entry_t *caps_buf;
	gengar_ggr_record_t    *decisions_buf;
	gengar_ggr_record_t    *trace_buf;
	uint32_t                scenario_cap;
	uint32_t                scenario_len;
	uint32_t                cap_cap;
	uint32_t                cap_count;
	uint32_t                decision_cap;
	uint32_t                decision_count;
	uint32_t                trace_cap;
	uint32_t                trace_count;
	uint32_t                has_result;
	uint32_t                err_offset;
	uint32_t                err_record_idx;
	uint32_t                _pad;
	gengar_ggr_result_t     result;
} gengar_ggr_decode_out_t;

typedef struct gengar_ggr_stream_writer {
	uint8_t *buf;
	size_t   cap;
	size_t   pos;
	uint64_t total_written;
	uint64_t flush_fn;
	uint64_t flush_ctx;
	uint32_t failed;
	uint32_t _pad;
} gengar_ggr_stream_writer_t;

typedef struct gengar_ggr_stream_reader {
	uint8_t *buf;
	size_t   cap;
	size_t   pos;
	size_t   avail;
	uint64_t total_read;
	uint64_t fill_fn;
	uint64_t fill_ctx;
	uint32_t eof;
	uint32_t failed;
} gengar_ggr_stream_reader_t;

typedef struct gengar_ggr_recorder {
	gengar_ggr_record_t *buf;
	uint32_t             cap;
	uint32_t             count;
	uint64_t             next_seq;
	uint64_t             cur_parent_seq;
	uint64_t             dropped_count;
	uint32_t             truncated;
	uint32_t             _pad;
} gengar_ggr_recorder_t;

typedef struct gengar_ggr_divergence {
	uint32_t kind;
	uint32_t record_idx;
	uint64_t expected_seq;
	uint64_t actual_seq;
	uint64_t expected_time_ns;
	uint64_t actual_time_ns;
	uint32_t expected_step;
	uint32_t actual_step;
	uint32_t expected_cap_id;
	uint32_t actual_cap_id;
	uint32_t expected_op;
	uint32_t actual_op;
	int32_t  expected_action;
	int32_t  actual_action;
	uint64_t expected_digest;
	uint64_t actual_digest;
} gengar_ggr_divergence_t;

typedef struct gengar_ggr_replayer {
	const gengar_ggr_record_t *expected;
	uint32_t                   count;
	uint32_t                   cursor;
	uint32_t                   diverged;
	uint32_t                   _pad;
	gengar_ggr_divergence_t    div;
} gengar_ggr_replayer_t;

typedef struct gengar_shrink_decision {
	uint64_t seq;
	uint32_t step;
	uint32_t cap_id;
	uint32_t op_kind;
	int32_t  action;
	uint64_t arg0;
} gengar_shrink_decision_t;

typedef struct gengar_shrink_plan {
	const vapor_scenario_config_t  *orig_cfg;
	vapor_scenario_config_t        *out_cfg;
	const vapor_move_t             *in_moves;
	vapor_move_t                   *out_moves;
	vapor_move_t                   *scratch_moves;
	uint32_t                       *order_buf;
	const gengar_shrink_decision_t *in_decisions;
	gengar_shrink_decision_t       *out_decisions;
	gengar_shrink_decision_t       *scratch_decisions;
	uint32_t                        in_count;
	uint32_t                        out_count;
	uint32_t                        in_decision_count;
	uint32_t                        out_decision_count;
	uint32_t                        max_evals;
	uint32_t                        stages_mask;
	uint32_t                        max_node_id;
	uint32_t                        flags;
	uint64_t                        user_ctx;
	uint64_t                        eval_fn;
	uint64_t                        match_fn;
	uint64_t                        validate_fn;
	uint64_t                        app_reduce_fn;
	uint64_t                        ckpt_prefix_fn;
} gengar_shrink_plan_t;

typedef struct gengar_shrink_report {
	uint32_t       orig_move_count;
	uint32_t       final_move_count;
	uint32_t       orig_steps;
	uint32_t       final_steps;
	uint32_t       orig_decision_count;
	uint32_t       final_decision_count;
	uint32_t       attempted_reductions;
	uint32_t       accepted_reductions;
	uint32_t       passing_candidates;
	uint32_t       invalid_candidates;
	uint32_t       other_fail_candidates;
	uint32_t       remaining_work;
	uint32_t       budget_exhausted;
	uint32_t       checkpoint_hits;
	uint32_t       fresh_verifications;
	uint32_t       verified_twice;
	uint32_t       needs_decision_stream;
	uint32_t       _pad;
	uint64_t       final_trace_hash;
	vapor_result_t orig_result;
	vapor_result_t final_result;
} gengar_shrink_report_t;

int32_t  gengar_ggr_stream_writer_init(gengar_ggr_stream_writer_t *w, uint8_t *buf, size_t cap, uint64_t flush_fn, uint64_t flush_ctx);
int32_t  gengar_ggr_stream_write(gengar_ggr_stream_writer_t *w, const uint8_t *src, size_t len);
int32_t  gengar_ggr_stream_flush(gengar_ggr_stream_writer_t *w);
int32_t  gengar_ggr_stream_reader_init(gengar_ggr_stream_reader_t *r, uint8_t *buf, size_t cap, size_t initial_avail, uint64_t fill_fn, uint64_t fill_ctx);
int32_t  gengar_ggr_stream_read_exact(gengar_ggr_stream_reader_t *r, uint8_t *dst, size_t len);
size_t   gengar_ggr_encoded_size(const gengar_ggr_bundle_t *b);
int32_t  gengar_ggr_encode(const gengar_ggr_bundle_t *b, uint8_t *dst, size_t cap, size_t *out_len);
int32_t  gengar_ggr_encode_stream(const gengar_ggr_bundle_t *b, gengar_ggr_stream_writer_t *w);
int32_t  gengar_ggr_decode(const uint8_t *src, size_t len, gengar_ggr_decode_out_t *out);
void     gengar_ggr_recorder_init(gengar_ggr_recorder_t *rec, gengar_ggr_record_t *buf, uint32_t cap);
uint64_t gengar_ggr_recorder_set_parent(gengar_ggr_recorder_t *rec, uint64_t parent_seq);
uint64_t gengar_ggr_recorder_emit(gengar_ggr_recorder_t *rec, const gengar_ggr_record_t *tmpl);
void     gengar_ggr_replayer_init(gengar_ggr_replayer_t *rep, const gengar_ggr_record_t *expected, uint32_t count);
int32_t  gengar_ggr_replayer_check_caps(gengar_ggr_replayer_t *rep, const gengar_ggr_cap_entry_t *exp_caps, uint32_t exp_count, const gengar_ggr_cap_entry_t *act_caps, uint32_t act_count);
int32_t  gengar_ggr_replayer_consume(gengar_ggr_replayer_t *rep, const gengar_ggr_record_t *actual);
int32_t  gengar_ggr_replayer_finish(gengar_ggr_replayer_t *rep, const gengar_ggr_result_t *exp_res, const gengar_ggr_result_t *act_res);
int32_t  gengar_ggr_compare_traces(const gengar_ggr_record_t *exp, uint32_t exp_count, const gengar_ggr_record_t *act, uint32_t act_count, gengar_ggr_divergence_t *out_div);
size_t   gengar_ggr_explain_divergence(const gengar_ggr_divergence_t *div, uint32_t json_mode, uint8_t *dst, size_t cap);
size_t   gengar_ggr_explain_timeline(const gengar_ggr_record_t *records, uint32_t count, const gengar_ggr_result_t *res, uint32_t json_mode, uint8_t *dst, size_t cap);

int32_t  gengar_ckpt_kernel_size(const gengar_kernel_t *k, uint32_t cap_state_budget, size_t *out_bytes);
int32_t  gengar_ckpt_kernel_save(const gengar_kernel_t *k, uint64_t decision_cursor, uint8_t *dst, size_t cap, size_t *out_len);
int32_t  gengar_ckpt_kernel_validate(const gengar_kernel_t *k, const uint8_t *src, size_t len);
int32_t  gengar_ckpt_kernel_load(gengar_kernel_t *k, const uint8_t *src, size_t len, uint64_t *out_decision_cursor);
int32_t  gengar_ckpt_kernel_fork(const gengar_kernel_t *src, gengar_kernel_t *dst, uint8_t *scratch, size_t scratch_cap);
int32_t  gengar_ckpt_env_size(const gengar_sim_env_t *env, size_t *out_bytes);
int32_t  gengar_ckpt_env_save(const gengar_sim_env_t *env, uint8_t *dst, size_t cap, size_t *out_len);
int32_t  gengar_ckpt_env_validate(const gengar_sim_env_t *env, const uint8_t *src, size_t len);
int32_t  gengar_ckpt_env_load(gengar_sim_env_t *env, const uint8_t *src, size_t len);
int32_t  gengar_ckpt_env_fork(const gengar_sim_env_t *src, gengar_sim_env_t *dst, uint8_t *scratch, size_t scratch_cap);

int32_t  gengar_shrink_v2(gengar_kernel_t *k, gengar_shrink_plan_t *plan, gengar_shrink_report_t *report);
int32_t  gengar_shrink_verify_standalone(gengar_kernel_t *k, const gengar_shrink_plan_t *plan, uint8_t *toml_buf, size_t toml_cap, size_t *out_toml_len, gengar_shrink_report_t *report);

/* ============================================================================
 * M5 — Coverage v2, Choice Points, Scenario Generator & Exploration Engine
 * ============================================================================ */

#define GENGAR_COV_SCHEMA_V2            2u
#define GENGAR_COV_MAGIC                0x564F4347u
#define GENGAR_COV_HDR_SIZE             48u

#define GENGAR_CHOICE_DOMAIN_TASK       1u
#define GENGAR_CHOICE_DOMAIN_DELIVERY   2u
#define GENGAR_CHOICE_DOMAIN_FAULT      3u
#define GENGAR_CHOICE_DOMAIN_APP_INPUT  4u
#define GENGAR_CHOICE_MAX_OPTIONS       64u

#define GENGAR_GEN_MUT_TIMING           1u
#define GENGAR_GEN_MUT_TARGET           2u
#define GENGAR_GEN_MUT_ORDER            3u
#define GENGAR_GEN_MUT_ADD_MOVE         4u
#define GENGAR_GEN_MUT_DEL_MOVE         5u
#define GENGAR_GEN_MUT_SWAP_KIND        6u
#define GENGAR_GEN_MUT_PARAMS           7u
#define GENGAR_GEN_MUT_APP_INPUT        8u

#define GENGAR_EXPLORE_MAGIC            0x50584547u
#define GENGAR_EXPLORE_VERSION          1u
#define GENGAR_EXPLORE_MAX_PATH         16u

#define GENGAR_EXPLORE_STRAT_SEED_SWEEP  1u
#define GENGAR_EXPLORE_STRAT_SCHED_ENUM  2u
#define GENGAR_EXPLORE_STRAT_CKPT_BRANCH 3u
#define GENGAR_EXPLORE_STRAT_COV_GUIDED  4u

#define GENGAR_EXPLORE_PRUNE_NONE           0u
#define GENGAR_EXPLORE_PRUNE_EXACT_EVIDENCE 1u

#define GENGAR_EXPLORE_STOP_RUNNING     0u
#define GENGAR_EXPLORE_STOP_EXHAUSTED   1u
#define GENGAR_EXPLORE_STOP_WORK_LIMIT  2u
#define GENGAR_EXPLORE_STOP_DEPTH_LIMIT 3u
#define GENGAR_EXPLORE_STOP_MEM_LIMIT   4u
#define GENGAR_EXPLORE_STOP_VTIME_LIMIT 5u
#define GENGAR_EXPLORE_STOP_FIRST_FAIL  6u
#define GENGAR_EXPLORE_STOP_ERROR       7u

#define GENGAR_EXPLORE_FAIL_UNVERIFIED  0u
#define GENGAR_EXPLORE_FAIL_CONFIRMED   1u
#define GENGAR_EXPLORE_FAIL_DIVERGENT   2u

#define GENGAR_EXPLORE_NEXT_ITEM        0
#define GENGAR_EXPLORE_DONE             1

typedef struct gengar_cov_v2_config {
    uint64_t *state_bits;
    uint64_t *trans_bits;
    uint64_t *op_bits;
    uint64_t *inv_bits;
    uint32_t  state_words;
    uint32_t  trans_words;
    uint32_t  op_words;
    uint32_t  inv_words;
} gengar_cov_v2_config_t;

typedef struct gengar_cov_v2 {
    uint64_t *state_bits;
    uint64_t *trans_bits;
    uint64_t *op_bits;
    uint64_t *inv_bits;
    uint64_t  unique_states;
    uint64_t  unique_transitions;
    uint64_t  unique_ops;
    uint64_t  unique_invs;
    uint64_t  total_samples;
    uint32_t  schema_version;
    uint32_t  state_words;
    uint32_t  trans_words;
    uint32_t  op_words;
    uint32_t  inv_words;
    uint32_t  last_move_kind;
} gengar_cov_v2_t;

typedef struct gengar_choice_option {
    uint64_t option_id;
    uint64_t causal_key;
    uint32_t tag;
    uint32_t flags;
} gengar_choice_option_t;

typedef struct gengar_choice_point {
    uint32_t               domain;
    uint32_t               count;
    uint32_t               default_index;
    uint32_t               step;
    uint64_t               virtual_time_ns;
    gengar_choice_option_t options[64];
} gengar_choice_point_t;

typedef struct gengar_choice_record {
    uint64_t seq;
    uint32_t domain;
    uint32_t step;
    uint32_t chosen_index;
    uint32_t option_count;
    uint64_t chosen_option_id;
} gengar_choice_record_t;

typedef struct gengar_choice_log {
    gengar_choice_record_t *records;
    uint32_t                cap;
    uint32_t                len;
    uint32_t                dropped;
    uint32_t                _pad;
    uint64_t                next_seq;
} gengar_choice_log_t;

typedef struct gengar_gen_config {
    uint64_t seed;
    uint64_t step_dt_ns;
    uint64_t app_input_seed;
    uint32_t node_count;
    uint32_t max_steps;
    uint32_t cap_mask;
    uint32_t min_moves;
    uint32_t max_moves;
    uint32_t flags;
} gengar_gen_config_t;

typedef struct gengar_gen_result {
    uint32_t move_count;
    uint32_t mutations_applied;
    uint32_t invalid_rejected;
    uint32_t last_mutation;
    uint64_t app_input_seed;
} gengar_gen_result_t;

typedef struct gengar_gen_scenario {
    uint32_t schema_version;
    uint32_t sim_version;
    uint64_t seed;
    uint64_t step_dt_ns;
    uint64_t app_input_seed;
    uint32_t node_count;
    uint32_t max_steps;
} gengar_gen_scenario_t;

typedef struct gengar_state_evidence {
    uint32_t step;
    uint32_t live_nodes;
    uint32_t pending_io;
    uint32_t faults;
    uint64_t events;
    uint64_t virtual_time_ns;
    uint64_t snap_hash;
    uint64_t app_digest;
} gengar_state_evidence_t;

typedef struct gengar_frontier_item {
    uint64_t work_id;
    uint64_t seed;
    uint64_t virtual_time_ns;
    uint32_t depth;
    uint32_t path_len;
    uint32_t choices[16];
} gengar_frontier_item_t;

typedef struct gengar_corpus_entry {
    uint64_t                work_id;
    uint64_t                seed;
    uint64_t                cov_gain;
    gengar_state_evidence_t evidence;
    uint32_t                fail_kind;
    uint32_t                fail_cap_id;
    uint32_t                fail_inv_code;
    uint32_t                confirm_status;
    uint32_t                path_len;
    uint32_t                depth;
    uint32_t                choices[16];
} gengar_corpus_entry_t;

typedef struct gengar_explore_config {
    uint32_t strategy;
    uint32_t prune_mode;
    uint32_t stop_on_first_fail;
    uint32_t worker_id;
    uint32_t worker_count;
    uint32_t max_depth;
    uint64_t max_executions;
    uint64_t max_frontier_bytes;
    uint64_t max_virtual_time_ns;
    uint64_t base_seed;
    uint32_t branch_factor;
    uint32_t total_work;
    uint32_t flags;
    uint32_t _pad;
} gengar_explore_config_t;

typedef struct gengar_explore_stats {
    uint64_t executions;
    uint64_t failures_found;
    uint64_t failures_confirmed;
    uint64_t failures_divergent;
    uint64_t corpus_count;
    uint64_t pruned_count;
    uint64_t unexplored_frontier;
    uint32_t max_depth_reached;
    uint32_t stop_reason;
    uint32_t exhaustive_claim;
    uint32_t dedup_dropped;
    uint64_t virtual_time_ns;
    uint64_t cov_digest;
    uint64_t work_cursor;
} gengar_explore_stats_t;

typedef struct gengar_explore_eval_out {
    uint32_t                passed;
    uint32_t                fail_kind;
    uint32_t                fail_cap_id;
    uint32_t                fail_inv_code;
    uint32_t                next_choices_count;
    uint32_t                cov_new_hits;
    gengar_state_evidence_t evidence;
    uint64_t                next_option_mask;
} gengar_explore_eval_out_t;

typedef struct gengar_explorer {
    gengar_explore_config_t  cfg;
    gengar_explore_stats_t   stats;
    vapor_rng_t              rng;
    gengar_frontier_item_t  *frontier;
    gengar_corpus_entry_t   *corpus;
    gengar_state_evidence_t *visited;
    gengar_cov_v2_t         *cov;
    uint32_t                 frontier_cap;
    uint32_t                 frontier_head;
    uint32_t                 frontier_tail;
    uint32_t                 frontier_len;
    uint32_t                 corpus_cap;
    uint32_t                 corpus_len;
    uint32_t                 visited_cap;
    uint32_t                 visited_len;
    uint64_t                 work_start;
    uint64_t                 work_end;
    uint64_t                 next_work_idx;
    uint32_t                 truncated;
    uint32_t                 seeded;
} gengar_explorer_t;

typedef struct gengar_confirm_replay {
    uint32_t passed;
    uint32_t fail_kind;
    uint32_t fail_cap_id;
    uint32_t fail_inv;
    uint64_t snap_hash;
} gengar_confirm_replay_t;

int32_t  gengar_cov_v2_init(gengar_cov_v2_t *cov, const gengar_cov_v2_config_t *cfg);
void     gengar_cov_v2_reset(gengar_cov_v2_t *cov);
uint32_t gengar_cov_v2_record_state(gengar_cov_v2_t *cov, uint64_t state_hash);
uint32_t gengar_cov_v2_record_transition(gengar_cov_v2_t *cov, uint32_t prev_kind, uint32_t cur_kind, uint64_t state_hash);
uint32_t gengar_cov_v2_record_op(gengar_cov_v2_t *cov, uint32_t op_kind, uint32_t op_subkind, uint32_t decision_action, int32_t outcome_status);
uint32_t gengar_cov_v2_record_inv(gengar_cov_v2_t *cov, uint32_t inv_id, int32_t inv_status, uint32_t component_id);
int32_t  gengar_cov_v2_merge(gengar_cov_v2_t *dst, const gengar_cov_v2_t *src);
uint64_t gengar_cov_v2_digest(const gengar_cov_v2_t *cov);
size_t   gengar_cov_v2_serialized_size(const gengar_cov_v2_t *cov);
int32_t  gengar_cov_v2_serialize(const gengar_cov_v2_t *cov, uint8_t *out_buf, size_t out_cap, size_t *out_written);
int32_t  gengar_cov_v2_deserialize(gengar_cov_v2_t *cov, const uint8_t *data, size_t data_len);

void     gengar_choice_point_init(gengar_choice_point_t *cp, uint32_t domain, uint32_t step, uint64_t vtime_ns);
int32_t  gengar_choice_point_add(gengar_choice_point_t *cp, uint64_t option_id, uint64_t causal_key, uint32_t tag, uint32_t flags);
int32_t  gengar_choice_enum_tasks(const gengar_scheduler_t *sched, uint32_t step, uint64_t vtime_ns, gengar_choice_point_t *out_cp);
int32_t  gengar_choice_enum_deliveries(const gengar_net_v2_t *net, uint64_t now_ns, uint32_t step, gengar_choice_point_t *out_cp);
void     gengar_choice_log_init(gengar_choice_log_t *log, gengar_choice_record_t *records, uint32_t cap);
void     gengar_choice_log_reset(gengar_choice_log_t *log);
int32_t  gengar_choice_select(const gengar_choice_point_t *cp, uint32_t index, gengar_choice_log_t *log, gengar_choice_option_t *out_opt);
int32_t  gengar_choice_select_prng(const gengar_choice_point_t *cp, vapor_rng_t *rng, gengar_choice_log_t *log, gengar_choice_option_t *out_opt);
int32_t  gengar_gen_validate_move(const vapor_move_t *mv, uint32_t node_count, uint32_t max_steps, uint32_t cap_mask);
int32_t  gengar_gen_validate_scenario(const gengar_gen_scenario_t *scn, const vapor_move_t *moves, uint32_t move_count, uint32_t cap_mask);
int32_t  gengar_gen_scenario(const gengar_gen_config_t *cfg, gengar_gen_scenario_t *out_scn, vapor_move_t *out_moves, uint32_t moves_cap, gengar_gen_result_t *out_res);
int32_t  gengar_gen_mutate_scenario(gengar_gen_scenario_t *scn, vapor_move_t *moves, uint32_t *move_count, uint32_t moves_cap, const gengar_gen_config_t *cfg, vapor_rng_t *rng);

uint64_t gengar_explore_work_id(uint64_t base_seed, uint64_t work_idx);
int32_t  gengar_explore_partition_work(uint64_t total_work, uint32_t worker_id, uint32_t worker_count, uint64_t *out_start, uint64_t *out_count);
uint32_t gengar_explore_evidence_eq(const gengar_state_evidence_t *a, const gengar_state_evidence_t *b);
int32_t  gengar_explore_init(gengar_explorer_t *exp, const gengar_explore_config_t *cfg, gengar_frontier_item_t *frontier, uint32_t frontier_cap, gengar_corpus_entry_t *corpus, uint32_t corpus_cap);
void     gengar_explore_attach_cov(gengar_explorer_t *exp, gengar_cov_v2_t *cov);
void     gengar_explore_attach_visited(gengar_explorer_t *exp, gengar_state_evidence_t *visited, uint32_t visited_cap);
int32_t  gengar_explore_seed_frontier(gengar_explorer_t *exp);
int32_t  gengar_explore_next_item(gengar_explorer_t *exp, gengar_frontier_item_t *out_item);
int32_t  gengar_explore_report_result(gengar_explorer_t *exp, const gengar_frontier_item_t *item, const gengar_explore_eval_out_t *ev);
int32_t  gengar_explore_confirm_failure(gengar_explorer_t *exp, gengar_corpus_entry_t *entry, const gengar_confirm_replay_t *rep);
void     gengar_explore_sort_corpus(gengar_explorer_t *exp);
int32_t  gengar_explore_merge_results(gengar_explorer_t *dst, const gengar_explorer_t *src);
size_t   gengar_explore_state_serialized_size(const gengar_explorer_t *exp);
int32_t  gengar_explore_state_save(const gengar_explorer_t *exp, uint8_t *out_buf, size_t out_cap, size_t *out_written);
int32_t  gengar_explore_state_load(gengar_explorer_t *exp, const uint8_t *data, size_t data_len);

#ifdef __cplusplus
}
#endif

#endif /* GENGAR_H */
