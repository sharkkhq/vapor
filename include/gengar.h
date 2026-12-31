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

#define GENGAR_SIM_VERSION_VAPOR_V1      1u
#define GENGAR_SIM_VERSION_GENGAR_V2     2u
#define GENGAR_SCENARIO_VERSION_V1       1u
#define GENGAR_SCENARIO_VERSION_V2       2u
#define GENGAR_CAP_ABI_VERSION           2u
#define GENGAR_CAP_ID_RESERVED_MIN       0xFFFF0000u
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

#ifdef __cplusplus
}
#endif

#endif /* GENGAR_H */
