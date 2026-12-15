/* ============================================================================
 * tests/c_api_test.c — VAPOR Milestone 2A Public C ABI Verification Suite
 *
 * Verified against BOTH:
 *   - build/libvapor.a  (static PIE: -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror)
 *   - build/libvapor.so (shared:     -std=c99 -O2 -Wall -Wextra -Werror)
 *
 * Suites:
 *   C1: _Static_assert struct sizes/offsets & move name parsing (all 18 + alias)
 *   C2: Custom C Capability (VAPOR_CAP_KIND_CUSTOM) with Go cgo-safe uint64_t handle
 *   C3: Built-in CAP_NET + CAP_STORAGE + CAP_CLOCK + Coverage driven from C
 *   C4: Declarative vapor.toml parsing + float rejection + format_toml round-trip
 *   C5: Automatic ddmin shrinking (36 -> <= 3 moves) + double-replay + repro.toml
 * ============================================================================ */

#include "vapor.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * C1: Compile-Time Struct Size & Field Offset Proofs
 * ============================================================================ */

_Static_assert(sizeof(vapor_rng_t) == 32, "vapor_rng_t size");
_Static_assert(sizeof(vapor_move_t) == 64, "vapor_move_t size");
_Static_assert(sizeof(vapor_event_t) == 64, "vapor_event_t size");
_Static_assert(sizeof(vapor_capability_t) == 88, "vapor_capability_t size");
_Static_assert(sizeof(vapor_result_t) == 64, "vapor_result_t size");
_Static_assert(sizeof(vapor_run_opts_t) == 24, "vapor_run_opts_t size");
_Static_assert(sizeof(vapor_scenario_config_t) == 64, "vapor_scenario_config_t size");
_Static_assert(sizeof(vapor_shrink_plan_t) == 40, "vapor_shrink_plan_t size");
_Static_assert(sizeof(vapor_shrink_result_t) == 72, "vapor_shrink_result_t size");
_Static_assert(sizeof(vapor_net_node_t) == 32, "vapor_net_node_t size");
_Static_assert(sizeof(vapor_net_packet_t) == 40, "vapor_net_packet_t size");
_Static_assert(sizeof(vapor_net_t) == 208, "vapor_net_t size");
_Static_assert(sizeof(vapor_storage_entry_t) == 64, "vapor_storage_entry_t size");
_Static_assert(sizeof(vapor_storage_t) == 144, "vapor_storage_t size");
_Static_assert(sizeof(vapor_clock_node_t) == 32, "vapor_clock_node_t size");
_Static_assert(sizeof(vapor_clock_t) == 48, "vapor_clock_t size");
_Static_assert(sizeof(vapor_coverage_t) == 56, "vapor_coverage_t size");
_Static_assert(sizeof(vapor_engine_t) == 168, "vapor_engine_t size");

_Static_assert(offsetof(vapor_move_t, param_i64) == 32, "vapor_move_t.param_i64 offset");
_Static_assert(offsetof(vapor_move_t, move_seed) == 40, "vapor_move_t.move_seed offset");
_Static_assert(offsetof(vapor_move_t, extra_u64) == 56, "vapor_move_t.extra_u64 offset");
_Static_assert(offsetof(vapor_capability_t, user_ctx) == 24, "vapor_capability_t.user_ctx offset");
_Static_assert(offsetof(vapor_capability_t, apply_move_fn) == 32, "vapor_capability_t.apply_move_fn offset");
_Static_assert(offsetof(vapor_capability_t, reset_fn) == 64, "vapor_capability_t.reset_fn offset");
_Static_assert(offsetof(vapor_result_t, trace_hash) == 32, "vapor_result_t.trace_hash offset");
_Static_assert(offsetof(vapor_result_t, faults_injected) == 56, "vapor_result_t.faults_injected offset");
_Static_assert(offsetof(vapor_scenario_config_t, seed) == 32, "vapor_scenario_config_t.seed offset");
_Static_assert(offsetof(vapor_scenario_config_t, move_count) == 60, "vapor_scenario_config_t.move_count offset");
_Static_assert(offsetof(vapor_shrink_result_t, original_count) == 64, "vapor_shrink_result_t.original_count offset");
_Static_assert(offsetof(vapor_net_t, in_deliver) == 0xCC, "vapor_net_t.in_deliver offset");
_Static_assert(offsetof(vapor_storage_t, disable_pct) == 0x74, "vapor_storage_t.disable_pct offset");
_Static_assert(offsetof(vapor_storage_t, master_seed) == 0x78, "vapor_storage_t.master_seed offset");
_Static_assert(offsetof(vapor_storage_t, op_seq) == 0x80, "vapor_storage_t.op_seq offset");
_Static_assert(offsetof(vapor_storage_t, cap_id) == 0x88, "vapor_storage_t.cap_id offset");
_Static_assert(offsetof(vapor_engine_t, cure_gen) == 0xA0, "vapor_engine_t.cure_gen offset");
_Static_assert(VAPOR_MOVE_FLAG_EXPIRE == 1u, "VAPOR_MOVE_FLAG_EXPIRE");
_Static_assert(VAPOR_MOVE_FLAG_INTERNAL == 2u, "VAPOR_MOVE_FLAG_INTERNAL");
_Static_assert(VAPOR_MOVE_FLAG_AUTO_SEED == 4u, "VAPOR_MOVE_FLAG_AUTO_SEED");

#define CHECK(cond, msg)                                                      \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
            return 1;                                                         \
        }                                                                     \
    } while (0)

/* ============================================================================
 * C1: Move Name Parsing (All 18 Canonical Moves + Aromatherapy + Case/Sep)
 * ============================================================================ */

static int test_c1_moves_and_types(void) {
    struct move_case {
        const char *name;
        uint32_t    expected_kind;
        const char *canonical;
        uint32_t    is_cause;
        uint32_t    is_cure;
    };

    static const struct move_case cases[] = {
        { "Smokescreen",  VAPOR_MOVE_SMOKESCREEN,  "Smokescreen",  1, 0 },
        { "ConfuseRay",   VAPOR_MOVE_CONFUSE_RAY,  "ConfuseRay",   1, 0 },
        { "DoubleTeam",   VAPOR_MOVE_DOUBLE_TEAM,  "DoubleTeam",   1, 0 },
        { "TrickRoom",    VAPOR_MOVE_TRICK_ROOM,   "TrickRoom",    1, 0 },
        { "Sandstorm",    VAPOR_MOVE_SANDSTORM,    "Sandstorm",    1, 0 },
        { "Spikes",       VAPOR_MOVE_SPIKES,       "Spikes",       1, 0 },
        { "ThunderWave",  VAPOR_MOVE_THUNDER_WAVE, "ThunderWave",  1, 0 },
        { "Toxic",        VAPOR_MOVE_TOXIC,        "Toxic",        1, 0 },
        { "WillOWisp",    VAPOR_MOVE_WILL_O_WISP,  "WillOWisp",    1, 0 },
        { "Whirlpool",    VAPOR_MOVE_WHIRLPOOL,    "Whirlpool",    1, 0 },
        { "Disable",      VAPOR_MOVE_DISABLE,      "Disable",      1, 0 },
        { "PerishSong",   VAPOR_MOVE_PERISH_SONG,  "PerishSong",   1, 0 },
        { "Refresh",      VAPOR_MOVE_REFRESH,      "Refresh",      0, 1 },
        { "HealBell",     VAPOR_MOVE_HEAL_BELL,    "HealBell",     0, 1 },
        { "Haze",         VAPOR_MOVE_HAZE,         "Haze",         0, 1 },
        { "Safeguard",    VAPOR_MOVE_SAFEGUARD,    "Safeguard",    0, 1 },
        { "Recover",      VAPOR_MOVE_RECOVER,      "Recover",      0, 1 },
        { "Mist",         VAPOR_MOVE_MIST,         "Mist",         0, 1 }
    };

    size_t n = sizeof(cases) / sizeof(cases[0]);
    CHECK(n == 18, "must test all 18 canonical moves");

    for (size_t i = 0; i < n; ++i) {
        uint32_t k = vapor_move_from_name(cases[i].name, strlen(cases[i].name));
        CHECK(k == cases[i].expected_kind, "canonical move name mismatch");
        CHECK(vapor_move_is_cause(k) == cases[i].is_cause, "is_cause mismatch");
        CHECK(vapor_move_is_cure(k) == cases[i].is_cure, "is_cure mismatch");

        size_t out_len = 0;
        const char *canon = vapor_move_name(k, &out_len);
        CHECK(canon != NULL, "vapor_move_name returned NULL");
        CHECK(out_len == strlen(cases[i].canonical), "canonical length mismatch");
        CHECK(strcmp(canon, cases[i].canonical) == 0, "canonical string mismatch");
    }

    /* Alias + case-insensitivity + separator normalization */
    CHECK(vapor_move_from_name("Aromatherapy", 12) == VAPOR_MOVE_HEAL_BELL, "Aromatherapy alias");
    CHECK(vapor_move_from_name("aromatherapy", 12) == VAPOR_MOVE_HEAL_BELL, "lowercase aromatherapy");
    CHECK(vapor_move_from_name("AROMA_THERAPY", 13) == VAPOR_MOVE_HEAL_BELL, "uppercase+underscore aromatherapy");
    CHECK(vapor_move_from_name("will-o-wisp", 11) == VAPOR_MOVE_WILL_O_WISP, "kebab will-o-wisp");
    CHECK(vapor_move_from_name("WILL_O_WISP", 11) == VAPOR_MOVE_WILL_O_WISP, "screaming snake WILL_O_WISP");
    CHECK(vapor_move_from_name("thunder wave", 12) == VAPOR_MOVE_THUNDER_WAVE, "space-separated thunder wave");
    CHECK(vapor_move_from_name("confuse_ray", 11) == VAPOR_MOVE_CONFUSE_RAY, "snake confuse_ray");
    CHECK(vapor_move_from_name("perish-song", 11) == VAPOR_MOVE_PERISH_SONG, "kebab perish-song");
    CHECK(vapor_move_from_name("UnknownMove", 11) == VAPOR_MOVE_NONE, "unknown move -> NONE");
    CHECK(vapor_move_from_name("", 0) == VAPOR_MOVE_NONE, "empty name -> NONE");
    CHECK(vapor_move_from_name(NULL, 0) == VAPOR_MOVE_NONE, "NULL name -> NONE");

    printf("[PASS] C1: _Static_assert struct parity + all 18 moves + Aromatherapy + case-insensitivity\n");
    return 0;
}

/* ============================================================================
 * C2 & C5 Shared Go cgo-Safe Handle Table for Custom C Capabilities
 *
 * Demonstrates integer-handle `user_ctx` (never passing raw pointers in
 * `user_ctx` and never hashing memory addresses in `snap_hash_fn`).
 * ============================================================================ */

#define HANDLE_TABLE_CAP 8
#define C5_PLANTED_INV_CODE 777
#define C5_CUSTOM_CAP_ID    99u
#define C5_WHIRLPOOL_MASK   0x12 /* bits 1 and 4: never generated by swarm's 1-bit masks */

typedef struct cgo_safe_cap_state {
    uint32_t mode;             /* 0 = healthy telemetry (C2), 1 = planted 2-move bug (C5) */
    uint32_t reset_calls;
    uint32_t apply_calls;
    uint32_t step_calls;
    uint32_t check_calls;
    uint32_t snap_calls;
    uint32_t whirlpool_seen;
    uint32_t healbell_after;
    uint32_t last_move_kind;
    uint64_t last_now_ns;
    uint64_t logical_accum;
} cgo_safe_cap_state_t;

static cgo_safe_cap_state_t g_handle_table[HANDLE_TABLE_CAP];

static cgo_safe_cap_state_t *lookup_handle(uint64_t handle) {
    if (handle == 0 || handle > HANDLE_TABLE_CAP) {
        return NULL;
    }
    return &g_handle_table[handle - 1];
}

static int32_t VAPOR_ABI cb_custom_reset(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    cgo_safe_cap_state_t *st = lookup_handle(cap->user_ctx);
    if (!st) return VAPOR_ERR_INVAL;
    uint32_t saved_mode = st->mode;
    uint32_t saved_resets = st->reset_calls;
    memset(st, 0, sizeof(*st));
    st->mode = saved_mode;
    st->reset_calls = saved_resets + 1;
    st->logical_accum = UINT64_C(0x43474F48414E444C); /* "CGOHANDL" */
    return VAPOR_OK;
}

static int32_t VAPOR_ABI cb_custom_apply_move(vapor_engine_t *eng, vapor_capability_t *cap, const vapor_move_t *mv) {
    (void)eng;
    cgo_safe_cap_state_t *st = lookup_handle(cap->user_ctx);
    if (!st || !mv) return VAPOR_ERR_INVAL;

    st->apply_calls += 1;
    st->last_move_kind = mv->kind;
    st->logical_accum = vapor_hash_mix_u64(
        st->logical_accum,
        ((uint64_t)mv->kind << 32) | (uint64_t)mv->target_node
    );

    /* Planted 2-move safety violation for C5: Whirlpool(target=2, mask=0x12) -> HealBell */
    if (st->mode == 1) {
        if (mv->kind == VAPOR_MOVE_WHIRLPOOL &&
            mv->target_node == 2u &&
            mv->param_i64 == C5_WHIRLPOOL_MASK) {
            st->whirlpool_seen = 1;
        } else if (mv->kind == VAPOR_MOVE_HEAL_BELL && st->whirlpool_seen != 0) {
            st->healbell_after = 1;
        }
    }

    return VAPOR_OK;
}

static int32_t VAPOR_ABI cb_custom_step(vapor_engine_t *eng, vapor_capability_t *cap, uint64_t now_ns) {
    (void)eng;
    cgo_safe_cap_state_t *st = lookup_handle(cap->user_ctx);
    if (!st) return VAPOR_ERR_INVAL;
    st->step_calls += 1;
    st->last_now_ns = now_ns;
    st->logical_accum = vapor_hash_mix_u64(st->logical_accum, now_ns ^ (uint64_t)st->step_calls);
    return VAPOR_OK;
}

static int32_t VAPOR_ABI cb_custom_check_inv(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    cgo_safe_cap_state_t *st = lookup_handle(cap->user_ctx);
    if (!st) return VAPOR_ERR_INVAL;
    st->check_calls += 1;
    if (st->mode == 1 && st->whirlpool_seen != 0 && st->healbell_after != 0) {
        return C5_PLANTED_INV_CODE;
    }
    return VAPOR_OK;
}

static uint64_t VAPOR_ABI cb_custom_snap_hash(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    cgo_safe_cap_state_t *st = lookup_handle(cap->user_ctx);
    if (!st) return 0;
    st->snap_calls += 1;
    /* Pure logical state hash: ZERO pointer addresses, ZERO handle-slot numbers! */
    uint64_t h = UINT64_C(0x43555354534E4150); /* "CUSTSNAP" */
    h = vapor_hash_mix_u64(h, st->logical_accum);
    h = vapor_hash_mix_u64(h, ((uint64_t)st->apply_calls << 32) | (uint64_t)st->step_calls);
    h = vapor_hash_mix_u64(h, ((uint64_t)st->whirlpool_seen << 8) | (uint64_t)st->healbell_after);
    return h;
}

/* ============================================================================
 * C2: Custom C Capability with Go cgo-Safe Integer Handle
 * ============================================================================ */

static int test_c2_custom_c_capability(void) {
    memset(&g_handle_table[0], 0, sizeof(g_handle_table[0]));
    memset(&g_handle_table[1], 0, sizeof(g_handle_table[1]));
    g_handle_table[0].mode = 0;
    g_handle_table[1].mode = 0;

    vapor_capability_t caps[4];
    vapor_event_t events[32];
    vapor_engine_t eng;
    vapor_engine_init(&eng, caps, 4, events, 32);

    vapor_capability_t cap;
    memset(&cap, 0, sizeof(cap));
    cap.id = 42;
    cap.kind = VAPOR_CAP_KIND_CUSTOM;
    cap.name_hash = vapor_hash_bytes((const uint8_t *)"custom_c_cap", 12);
    cap.user_ctx = 1u; /* Go cgo-safe integer handle #1 */
    cap.apply_move_fn = (uint64_t)(uintptr_t)cb_custom_apply_move;
    cap.step_fn       = (uint64_t)(uintptr_t)cb_custom_step;
    cap.check_inv_fn  = (uint64_t)(uintptr_t)cb_custom_check_inv;
    cap.snap_hash_fn  = (uint64_t)(uintptr_t)cb_custom_snap_hash;
    cap.reset_fn      = (uint64_t)(uintptr_t)cb_custom_reset;

    CHECK(vapor_engine_register_cap(&eng, &cap) == VAPOR_OK, "register custom cap");

    vapor_move_t moves[5];
    for (int i = 0; i < 5; ++i) {
        vapor_move_init(&moves[i]);
        moves[i].order_idx = (uint32_t)i;
    }
    moves[0].kind = VAPOR_MOVE_SMOKESCREEN; moves[0].at_step = 1; moves[0].intensity_pct = 40; moves[0].duration_steps = 3;
    moves[1].kind = VAPOR_MOVE_SANDSTORM;   moves[1].at_step = 3; moves[1].intensity_pct = 60;
    moves[2].kind = VAPOR_MOVE_SAFEGUARD;   moves[2].at_step = 6;
    moves[3].kind = VAPOR_MOVE_HEAL_BELL;   moves[3].at_step = 7;
    moves[4].kind = VAPOR_MOVE_MIST;        moves[4].at_step = 9;

    vapor_run_opts_t opts;
    opts.seed = UINT64_C(0x1337C0DE2026);
    opts.step_dt_ns = 2000000ULL; /* 2 ms */
    opts.steps = 12;
    opts._pad = 0;

    vapor_result_t r1, r2;
    CHECK(vapor_engine_run_steps(&eng, &opts, moves, 5, &r1) == VAPOR_OK, "run 1 ok");
    CHECK(r1.passed == 1, "run 1 passed");
    CHECK(r1.fail_kind == VAPOR_FAIL_NONE, "run 1 fail_kind none");
    CHECK(r1.steps_run == 12, "run 1 steps_run == 12");
    CHECK(r1.moves_applied == 5, "run 1 moves_applied == 5");
    CHECK(r1.final_now_ns == 12ULL * 2000000ULL, "run 1 final_now_ns == 24 ms");
    CHECK(g_handle_table[0].reset_calls == 1, "reset fired once");
    /* 5 moves + 1 auto-expiry for Smokescreen (duration 3) == 6 apply_move calls */
    CHECK(g_handle_table[0].apply_calls == 6, "apply_move fired for 5 moves + 1 expire");
    CHECK(g_handle_table[0].step_calls == 12, "step fired 12 times");
    /* 12 per-step checks + 1 immediate Safeguard check == 13 */
    CHECK(g_handle_table[0].check_calls == 13, "check_inv fired 13 times");
    /* 1 Mist checkpoint + 1 final snapshot fold == 2 */
    CHECK(g_handle_table[0].snap_calls == 2, "snap_hash fired twice");

    /* Run again with a DIFFERENT integer handle slot (#2) -> identical ASLR-free trace_hash */
    vapor_engine_init(&eng, caps, 4, events, 32);
    cap.user_ctx = 2u; /* integer handle #2 */
    CHECK(vapor_engine_register_cap(&eng, &cap) == VAPOR_OK, "register custom cap #2");
    CHECK(vapor_engine_run_steps(&eng, &opts, moves, 5, &r2) == VAPOR_OK, "run 2 ok");
    CHECK(r2.passed == 1, "run 2 passed");
    CHECK(r1.trace_hash == r2.trace_hash, "ASLR/handle-independent identical trace_hash");
    CHECK(g_handle_table[1].reset_calls == 1, "handle #2 reset fired");

    printf("[PASS] C2: Custom C capability (Go cgo-safe handle, callbacks, trace_hash=0x%016llx)\n",
           (unsigned long long)r1.trace_hash);
    return 0;
}

/* ============================================================================
 * C3: Built-in CAP_NET + CAP_STORAGE + CAP_CLOCK + Coverage Driven from C
 * ============================================================================ */

static int test_c3_builtin_capabilities(void) {
    vapor_capability_t caps[8];
    vapor_event_t events[64];
    vapor_engine_t eng;
    vapor_engine_init(&eng, caps, 8, events, 64);

    vapor_net_node_t net_nodes[4];
    vapor_net_packet_t net_pkts[64];
    uint8_t net_payload[4096];
    vapor_net_t net;
    vapor_net_init(&net, net_nodes, 4, net_pkts, 64);
    vapor_net_set_payload_buf(&net, net_payload, sizeof(net_payload));
    vapor_net_set_base_latency(&net, 1000000ULL);

    vapor_storage_entry_t st_entries[16];
    uint8_t st_data[4096];
    vapor_storage_t st;
    vapor_storage_init(&st, st_entries, 16, st_data, sizeof(st_data));

    vapor_clock_node_t clk_nodes[4];
    vapor_clock_t clk;
    vapor_clock_init(&clk, clk_nodes, 4);

    uint64_t state_bits[16];
    uint64_t trans_bits[16];
    vapor_coverage_t cov;
    vapor_coverage_init(&cov, state_bits, 16, trans_bits, 16);

    CHECK(vapor_engine_register_net(&eng, 1, &net) == VAPOR_OK, "register net");
    CHECK(vapor_engine_register_storage(&eng, 2, &st) == VAPOR_OK, "register storage");
    CHECK(vapor_engine_register_clock(&eng, 3, &clk) == VAPOR_OK, "register clock");
    vapor_engine_set_coverage(&eng, &cov);

    CHECK(vapor_engine_reset_all(&eng, UINT64_C(0xCAFEBABE2026)) == VAPOR_OK, "reset_all");

    /* 3a. Sandstorm on CAP_NET */
    vapor_move_t mv;
    vapor_move_init(&mv);
    mv.kind = VAPOR_MOVE_SANDSTORM;
    mv.cap_id = 1;
    mv.intensity_pct = 80;
    mv.param_i64 = 4000000; /* 4 ms jitter/spike */
    CHECK(vapor_engine_apply_move(&eng, &mv) == VAPOR_OK, "apply Sandstorm");

    const uint8_t msg[] = "VAPOR-PKT";
    for (uint32_t i = 0; i < 20; ++i) {
        CHECK(vapor_net_send(&net, 1000000ULL * (i + 1), 0, 1, msg, sizeof(msg) - 1) == VAPOR_OK, "net_send under Sandstorm");
    }
    CHECK(net.sent_count == 20, "20 packets sent");
    CHECK(net.faults_injected > 0, "Sandstorm injected faults");
    CHECK(net.dropped_count > 0 || net.duplicated_count > 0, "Sandstorm dropped or duplicated packets");

    /* Clear environmental modifiers with Haze and drain */
    vapor_move_init(&mv);
    mv.kind = VAPOR_MOVE_HAZE;
    mv.cap_id = VAPOR_CAP_ID_ALL;
    CHECK(vapor_engine_apply_move(&eng, &mv) == VAPOR_OK, "apply Haze");
    CHECK(net.drop_pct == 0 && net.reorder_pct == 0 && net.dup_pct == 0, "Haze cleared net modifiers");

    vapor_net_packet_t meta;
    uint8_t rx_buf[64];
    int32_t rx_count = 0;
    while (vapor_net_recv(&net, 100000000ULL, &meta, rx_buf, sizeof(rx_buf)) >= 0) {
        rx_count++;
    }
    CHECK(rx_count > 0, "drained packets via vapor_net_recv");

    /* 3b. Whirlpool asymmetric partition + HealBell */
    vapor_move_init(&mv);
    mv.kind = VAPOR_MOVE_WHIRLPOOL;
    mv.cap_id = 1;
    mv.target_node = 0;
    mv.param_i64 = (1LL << 1); /* block 0 -> 1 only */
    CHECK(vapor_engine_apply_move(&eng, &mv) == VAPOR_OK, "apply Whirlpool");
    CHECK(vapor_net_is_partitioned(&net, 0, 1) == 1, "0 -> 1 partitioned");
    CHECK(vapor_net_is_partitioned(&net, 1, 0) == 0, "1 -> 0 NOT partitioned (asymmetric)");

    uint64_t pdrop_before = net.partition_dropped;
    CHECK(vapor_net_send(&net, 200000000ULL, 0, 1, msg, sizeof(msg) - 1) == VAPOR_OK, "send across blocked link");
    CHECK(net.partition_dropped == pdrop_before + 1, "partition dropped 0->1");
    CHECK(vapor_net_send(&net, 200000000ULL, 1, 0, msg, sizeof(msg) - 1) == VAPOR_OK, "send across open reverse link");
    CHECK(vapor_net_recv(&net, 205000000ULL, &meta, rx_buf, sizeof(rx_buf)) == (int32_t)(sizeof(msg) - 1), "1->0 delivered");
    CHECK(memcmp(rx_buf, msg, sizeof(msg) - 1) == 0, "payload intact");

    vapor_move_init(&mv);
    mv.kind = VAPOR_MOVE_HEAL_BELL;
    mv.cap_id = VAPOR_CAP_ID_ALL;
    CHECK(vapor_engine_apply_move(&eng, &mv) == VAPOR_OK, "apply HealBell");
    CHECK(vapor_net_is_partitioned(&net, 0, 1) == 0, "HealBell cured Whirlpool partition");

    /* 3c. CAP_STORAGE: durable vs volatile + WillOWisp crash-on-write + Recover */
    const uint8_t dur_val[] = "COMMITTED-EPOCH-1";
    const uint8_t vol_val[] = "UNSYNCED-DRAFT-2";
    CHECK(vapor_storage_put(&st, 0, 100, dur_val, sizeof(dur_val) - 1) == VAPOR_OK, "storage_put durable key");
    CHECK(vapor_storage_sync(&st, 0) == VAPOR_OK, "storage_sync node 0");

    /* Arm WillOWisp to crash node 0 on the 2nd subsequent write */
    vapor_move_init(&mv);
    mv.kind = VAPOR_MOVE_WILL_O_WISP;
    mv.cap_id = 2;
    mv.target_node = 0;
    mv.param_u32 = 2;
    CHECK(vapor_engine_apply_move(&eng, &mv) == VAPOR_OK, "apply WillOWisp crash_write=2");

    CHECK(vapor_storage_put(&st, 0, 200, vol_val, sizeof(vol_val) - 1) == VAPOR_OK, "write #1 succeeds");
    CHECK(vapor_storage_put(&st, 0, 201, vol_val, sizeof(vol_val) - 1) == VAPOR_ERR_CRASHED, "write #2 crashes node 0");
    CHECK(vapor_storage_is_crashed(&st, 0) == 1, "node 0 storage is crashed");
    CHECK(vapor_storage_get(&st, 0, 100, rx_buf, sizeof(rx_buf)) == VAPOR_ERR_CRASHED, "get fails while crashed");

    vapor_move_init(&mv);
    mv.kind = VAPOR_MOVE_RECOVER;
    mv.cap_id = 2;
    mv.target_node = 0;
    CHECK(vapor_engine_apply_move(&eng, &mv) == VAPOR_OK, "apply Recover on node 0");
    CHECK(vapor_storage_is_crashed(&st, 0) == 0, "node 0 recovered");

    int32_t gl = vapor_storage_get(&st, 0, 100, rx_buf, sizeof(rx_buf));
    CHECK(gl == (int32_t)(sizeof(dur_val) - 1), "synced key 100 survived crash+Recover");
    CHECK(memcmp(rx_buf, dur_val, (size_t)gl) == 0, "synced key 100 bytes exact");
    CHECK(vapor_storage_get(&st, 0, 200, rx_buf, sizeof(rx_buf)) == VAPOR_ERR_NOT_FOUND, "unsynced key 200 vanished");

    /* 3d. CAP_CLOCK: TrickRoom skew + Haze reset */
    uint64_t base_ns = 10000000ULL;
    CHECK(vapor_clock_now_ns(&clk, base_ns, 1) == base_ns, "clean clock matches causal time");

    vapor_move_init(&mv);
    mv.kind = VAPOR_MOVE_TRICK_ROOM;
    mv.cap_id = 3;
    mv.target_node = 1;
    mv.param_i64 = -3000000; /* -3 ms skew on node 1 */
    CHECK(vapor_engine_apply_move(&eng, &mv) == VAPOR_OK, "apply TrickRoom");
    CHECK(vapor_clock_now_ns(&clk, base_ns, 1) == 7000000ULL, "node 1 skewed by -3 ms");
    CHECK(vapor_clock_now_ns(&clk, base_ns, 0) == base_ns, "node 0 unaffected");
    /* Negative skew saturates at 0 (never underflows) */
    CHECK(vapor_clock_now_ns(&clk, 1000000ULL, 1) == 0ULL, "negative skew saturates at 0");

    vapor_move_init(&mv);
    mv.kind = VAPOR_MOVE_HAZE;
    mv.cap_id = VAPOR_CAP_ID_ALL;
    CHECK(vapor_engine_apply_move(&eng, &mv) == VAPOR_OK, "apply Haze to reset clock");
    CHECK(vapor_clock_now_ns(&clk, base_ns, 1) == base_ns, "Haze cleared TrickRoom skew");

    /* Verify coverage recorded transitions during C3 */
    CHECK(cov.unique_transitions > 0, "coverage tracked move transitions");

    printf("[PASS] C3: CAP_NET + CAP_STORAGE + CAP_CLOCK + Coverage (transitions=%llu)\n",
           (unsigned long long)cov.unique_transitions);
    return 0;
}

/* ============================================================================
 * C4: Declarative vapor.toml Parsing + Float Rejection + format_toml Round-Trip
 * ============================================================================ */

static int test_c4_toml_and_roundtrip(void) {
    static const char good_toml[] =
        "[vapor]\n"
        "name = \"raft_chaos\"\n"
        "seed = 987654321\n"
        "seeds = 4\n"
        "steps = 40\n"
        "step_ms = 2\n"
        "shrink = true\n"
        "\n"
        "[[move]]\n"
        "at_step = 3\n"
        "name = \"Sandstorm\"\n"
        "intensity = 65\n"
        "duration = 5\n"
        "latency_ms = 7\n"
        "\n"
        "[[move]]\n"
        "at_step = 10\n"
        "name = \"Whirlpool\"\n"
        "target = 1\n"
        "mask = 6\n"
        "\n"
        "[[move]]\n"
        "at_step = 16\n"
        "name = \"Aromatherapy\"\n"
        "\n"
        "[[move]]\n"
        "at_step = 20\n"
        "name = \"TrickRoom\"\n"
        "target = 2\n"
        "skew_ms = -15\n"
        "\n"
        "[[move]]\n"
        "at_step = 30\n"
        "name = \"Mist\"\n";

    vapor_scenario_config_t cfg1, cfg2;
    vapor_move_t moves1[16], moves2[16];

    CHECK(vapor_scenario_parse_toml(good_toml, strlen(good_toml), &cfg1, moves1, 16) == VAPOR_OK,
          "parse valid vapor.toml");
    CHECK(cfg1.name_len == 10 && memcmp(cfg1.name, "raft_chaos", 10) == 0, "parsed name");
    CHECK(cfg1.seed == 987654321ULL, "parsed seed");
    CHECK(cfg1.seeds == 4, "parsed seeds");
    CHECK(cfg1.steps == 40, "parsed steps");
    CHECK(cfg1.step_ms == 2, "parsed step_ms");
    CHECK(cfg1.shrink == 1, "parsed shrink");
    CHECK(cfg1.move_count == 5, "parsed 5 moves");

    CHECK(moves1[0].kind == VAPOR_MOVE_SANDSTORM && moves1[0].intensity_pct == 65 && moves1[0].param_i64 == 7000000,
          "move 0 Sandstorm");
    CHECK(moves1[1].kind == VAPOR_MOVE_WHIRLPOOL && moves1[1].target_node == 1 && moves1[1].param_i64 == 6,
          "move 1 Whirlpool");
    CHECK(moves1[2].kind == VAPOR_MOVE_HEAL_BELL, "move 2 Aromatherapy -> HealBell");
    CHECK(moves1[3].kind == VAPOR_MOVE_TRICK_ROOM && moves1[3].target_node == 2 && moves1[3].param_i64 == -15000000,
          "move 3 TrickRoom -15 ms");
    CHECK(moves1[4].kind == VAPOR_MOVE_MIST, "move 4 Mist");

    /* Hard float rejection for strict integer determinism */
    static const char float_toml[] =
        "[vapor]\n"
        "name = \"bad_float\"\n"
        "seed = 1\n"
        "steps = 10\n"
        "\n"
        "[[move]]\n"
        "at_step = 2\n"
        "name = \"Smokescreen\"\n"
        "intensity = 12.5\n";

    vapor_scenario_config_t bad_cfg;
    vapor_move_t bad_moves[4];
    CHECK(vapor_scenario_parse_toml(float_toml, strlen(float_toml), &bad_cfg, bad_moves, 4) == VAPOR_ERR_FLOAT_REJECTED,
          "float literal MUST be rejected with VAPOR_ERR_FLOAT_REJECTED");

    /* Round-trip: format_toml -> re-parse -> verify exact parity */
    char formatted[2048];
    size_t flen = vapor_scenario_format_toml(&cfg1, moves1, cfg1.move_count, formatted, sizeof(formatted));
    CHECK(flen > 0 && flen < sizeof(formatted), "format_toml wrote non-empty TOML");

    CHECK(vapor_scenario_parse_toml(formatted, flen, &cfg2, moves2, 16) == VAPOR_OK,
          "re-parse formatted TOML");
    CHECK(cfg2.seed == cfg1.seed && cfg2.steps == cfg1.steps && cfg2.step_ms == cfg1.step_ms,
          "round-trip config fields identical");
    CHECK(cfg2.move_count == cfg1.move_count, "round-trip move_count identical");
    for (uint32_t i = 0; i < cfg1.move_count; ++i) {
        CHECK(moves2[i].kind == moves1[i].kind, "round-trip move kind");
        CHECK(moves2[i].at_step == moves1[i].at_step, "round-trip at_step");
        CHECK(moves2[i].target_node == moves1[i].target_node, "round-trip target_node");
        CHECK(moves2[i].intensity_pct == moves1[i].intensity_pct, "round-trip intensity_pct");
        CHECK(moves2[i].duration_steps == moves1[i].duration_steps, "round-trip duration_steps");
        CHECK(moves2[i].param_i64 == moves1[i].param_i64, "round-trip param_i64");
        CHECK(moves2[i].move_seed == moves1[i].move_seed, "round-trip move_seed");
    }

    printf("[PASS] C4: vapor.toml parse + float rejection + format_toml round-trip (%zu bytes)\n", flen);
    return 0;
}

/* ============================================================================
 * C5: Automatic ddmin Shrinking from C (36 -> <= 3 moves + Double-Replay + repro.toml)
 * ============================================================================ */

static int test_c5_ddmin_shrink_and_repro(void) {
    memset(&g_handle_table[2], 0, sizeof(g_handle_table[2]));
    g_handle_table[2].mode = 1; /* armed planted 2-move Whirlpool + HealBell bug */

    vapor_capability_t caps[8];
    vapor_event_t events[128];
    vapor_engine_t eng;
    vapor_engine_init(&eng, caps, 8, events, 128);

    vapor_net_node_t net_nodes[4];
    vapor_net_packet_t net_pkts[64];
    uint8_t net_payload[2048];
    vapor_net_t net;
    vapor_net_init(&net, net_nodes, 4, net_pkts, 64);
    vapor_net_set_payload_buf(&net, net_payload, sizeof(net_payload));

    vapor_capability_t custom_cap;
    memset(&custom_cap, 0, sizeof(custom_cap));
    custom_cap.id = C5_CUSTOM_CAP_ID;
    custom_cap.kind = VAPOR_CAP_KIND_CUSTOM;
    custom_cap.name_hash = vapor_hash_bytes((const uint8_t *)"split_brain_sut", 15);
    custom_cap.user_ctx = 3u; /* Go cgo-safe handle #3 */
    custom_cap.apply_move_fn = (uint64_t)(uintptr_t)cb_custom_apply_move;
    custom_cap.step_fn       = (uint64_t)(uintptr_t)cb_custom_step;
    custom_cap.check_inv_fn  = (uint64_t)(uintptr_t)cb_custom_check_inv;
    custom_cap.snap_hash_fn  = (uint64_t)(uintptr_t)cb_custom_snap_hash;
    custom_cap.reset_fn      = (uint64_t)(uintptr_t)cb_custom_reset;

    CHECK(vapor_engine_register_net(&eng, 1, &net) == VAPOR_OK, "register net");
    CHECK(vapor_engine_register_cap(&eng, &custom_cap) == VAPOR_OK, "register custom SUT cap");

    /* Build a 36-move schedule: 34 deterministic swarm noise moves + 2 planted fault moves */
    const uint64_t seed = UINT64_C(0x5641504F5200C5);
    const uint32_t steps = 80;
    vapor_move_t sched[36];
    vapor_move_t shrunk[36];
    vapor_move_t scratch[36];

    uint32_t gen = vapor_scenario_generate_swarm(seed, steps, 4, sched, 34);
    CHECK(gen == 34, "generated 34 swarm noise moves");

    /* Plant Move #34: Whirlpool(target=2, mask=0x12) at step 18 */
    vapor_move_init(&sched[34]);
    sched[34].kind = VAPOR_MOVE_WHIRLPOOL;
    sched[34].at_step = 18;
    sched[34].target_node = 2;
    sched[34].param_i64 = C5_WHIRLPOOL_MASK;
    sched[34].intensity_pct = 85;
    sched[34].duration_steps = 6;
    sched[34].order_idx = 34;
    sched[34].move_seed = UINT64_C(0xAA0001);

    /* Plant Move #35: HealBell at step 42 */
    vapor_move_init(&sched[35]);
    sched[35].kind = VAPOR_MOVE_HEAL_BELL;
    sched[35].at_step = 42;
    sched[35].order_idx = 35;
    sched[35].move_seed = UINT64_C(0xAA0002);

    /* Verify initial 36-move schedule reproduces the planted bug */
    vapor_run_opts_t opts;
    opts.seed = seed;
    opts.step_dt_ns = 1000000ULL; /* 1 ms */
    opts.steps = steps;
    opts._pad = 0;

    vapor_result_t orig_res;
    CHECK(vapor_engine_run_steps(&eng, &opts, sched, 36, &orig_res) == VAPOR_OK, "orig 36-move run ok");
    CHECK(orig_res.passed == 0, "orig 36-move schedule failed as expected");
    CHECK(orig_res.fail_kind == VAPOR_FAIL_INVARIANT, "orig fail_kind == INVARIANT");
    CHECK(orig_res.fail_cap_id == C5_CUSTOM_CAP_ID, "orig fail_cap_id == 99");
    CHECK(orig_res.fail_inv_code == C5_PLANTED_INV_CODE, "orig fail_inv_code == 777");

    /* Run automatic ddmin shrinker */
    vapor_shrink_plan_t plan;
    memset(&plan, 0, sizeof(plan));
    plan.in_moves = sched;
    plan.out_moves = shrunk;
    plan.scratch_moves = scratch;
    plan.in_count = 36;

    vapor_shrink_result_t sres;
    memset(&sres, 0, sizeof(sres));
    CHECK(vapor_scenario_shrink(&eng, seed, steps, &plan, &sres) == VAPOR_OK, "vapor_scenario_shrink ok");
    CHECK(sres.original_count == 36, "original_count == 36");
    CHECK(sres.shrunk_count == plan.out_count, "shrunk_count matches plan.out_count");
    CHECK(sres.shrunk_count <= 3, "ddmin shrank 36 moves to <= 3 moves");
    CHECK(sres.shrunk_count == 2, "ddmin found exact 2-move minimal counterexample");
    CHECK(sres.result.passed == 0, "shrunk schedule still fails");
    CHECK(sres.result.fail_kind == VAPOR_FAIL_INVARIANT, "shrunk fail_kind preserved");
    CHECK(sres.result.fail_cap_id == C5_CUSTOM_CAP_ID, "shrunk fail_cap_id preserved");
    CHECK(sres.result.fail_inv_code == C5_PLANTED_INV_CODE, "shrunk fail_inv_code preserved");

    /* Explicit double-replay determinism verification from C */
    vapor_result_t replay1, replay2;
    CHECK(vapor_engine_run_steps(&eng, &opts, shrunk, sres.shrunk_count, &replay1) == VAPOR_OK, "replay 1 ok");
    CHECK(vapor_engine_run_steps(&eng, &opts, shrunk, sres.shrunk_count, &replay2) == VAPOR_OK, "replay 2 ok");
    CHECK(replay1.trace_hash == replay2.trace_hash, "double-replay identical trace_hash");
    CHECK(replay1.trace_hash == sres.result.trace_hash, "replay matches shrinker trace_hash");

    /* Format reproducible repro.toml -> re-parse -> replay -> verify exact trace_hash */
    vapor_scenario_config_t repro_cfg;
    vapor_scenario_config_init(&repro_cfg);
    memcpy(repro_cfg.name, "c5_split_brain", 14);
    repro_cfg.name_len = 14;
    repro_cfg.seed = seed;
    repro_cfg.steps = steps;
    repro_cfg.step_ms = 1;

    char repro_toml[2048];
    size_t rlen = vapor_scenario_format_toml(&repro_cfg, shrunk, sres.shrunk_count, repro_toml, sizeof(repro_toml));
    CHECK(rlen > 0 && rlen < sizeof(repro_toml), "format repro.toml ok");

    vapor_scenario_config_t parsed_cfg;
    vapor_move_t parsed_moves[8];
    CHECK(vapor_scenario_parse_toml(repro_toml, rlen, &parsed_cfg, parsed_moves, 8) == VAPOR_OK,
          "re-parse repro.toml ok");
    CHECK(parsed_cfg.move_count == sres.shrunk_count, "repro.toml move_count matches");
    CHECK(parsed_moves[0].kind == VAPOR_MOVE_WHIRLPOOL, "repro move 0 is Whirlpool");
    CHECK(parsed_moves[1].kind == VAPOR_MOVE_HEAL_BELL, "repro move 1 is HealBell");

    vapor_run_opts_t repro_opts;
    repro_opts.seed = parsed_cfg.seed;
    repro_opts.step_dt_ns = (uint64_t)parsed_cfg.step_ms * 1000000ULL;
    repro_opts.steps = parsed_cfg.steps;
    repro_opts._pad = 0;

    vapor_result_t repro_res;
    CHECK(vapor_engine_run_steps(&eng, &repro_opts, parsed_moves, parsed_cfg.move_count, &repro_res) == VAPOR_OK,
          "replay parsed repro.toml ok");
    CHECK(repro_res.passed == 0, "repro.toml reproduces failure");
    CHECK(repro_res.fail_kind == VAPOR_FAIL_INVARIANT &&
          repro_res.fail_cap_id == C5_CUSTOM_CAP_ID &&
          repro_res.fail_inv_code == C5_PLANTED_INV_CODE,
          "repro.toml exact failure signature");
    CHECK(repro_res.trace_hash == sres.result.trace_hash, "repro.toml exact trace_hash parity");

    printf("[PASS] C5: ddmin shrunk %u -> %u moves, double-replay & repro.toml verified (trace_hash=0x%016llx)\n",
           sres.original_count, sres.shrunk_count, (unsigned long long)repro_res.trace_hash);
    return 0;
}

/* ============================================================================
 * C6: Public PRNG, Event Queue Peek/Pop & NULL-Buffer Safety (#16, #17)
 * ============================================================================ */

static int test_c6_rng_events_and_null_safety(void) {
    /* 6a. Deterministic PRNG API (vapor_rng_seed, derive, next_u64, range) */
    vapor_rng_t r1, r2, r3;
    vapor_rng_seed(&r1, UINT64_C(0x123456789ABCDEF0));
    vapor_rng_seed(&r2, UINT64_C(0x123456789ABCDEF0));
    vapor_rng_seed(&r3, 0);
    CHECK((r3.s0 | r3.s1 | r3.s2 | r3.s3) != 0, "seed 0 produces non-zero RNG state");

    for (int i = 0; i < 16; ++i) {
        uint64_t v1 = vapor_rng_next_u64(&r1);
        uint64_t v2 = vapor_rng_next_u64(&r2);
        CHECK(v1 == v2, "vapor_rng_next_u64 deterministic for identical seed");
    }

    vapor_rng_derive(&r1, UINT64_C(0xCAFE), VAPOR_DOMAIN_NET, 7);
    vapor_rng_derive(&r2, UINT64_C(0xCAFE), VAPOR_DOMAIN_NET, 7);
    vapor_rng_derive(&r3, UINT64_C(0xCAFE), VAPOR_DOMAIN_STORAGE, 7);
    uint64_t d1 = vapor_rng_next_u64(&r1);
    uint64_t d2 = vapor_rng_next_u64(&r2);
    uint64_t d3 = vapor_rng_next_u64(&r3);
    CHECK(d1 == d2, "vapor_rng_derive deterministic");
    CHECK(d1 != d3, "vapor_rng_derive domain-separated");

    CHECK(vapor_rng_range(&r1, 0) == 0, "vapor_rng_range bound 0 -> 0");
    CHECK(vapor_rng_range(&r1, 1) == 0, "vapor_rng_range bound 1 -> 0");
    for (int i = 0; i < 32; ++i) {
        CHECK(vapor_rng_range(&r1, 17) < 17, "vapor_rng_range strictly < bound");
    }

    /* NULL RNG guards */
    vapor_rng_seed(NULL, 42);
    vapor_rng_derive(NULL, 42, VAPOR_DOMAIN_ENGINE, 1);
    CHECK(vapor_rng_next_u64(NULL) == 0, "vapor_rng_next_u64(NULL) == 0");
    CHECK(vapor_rng_range(NULL, 100) == 0, "vapor_rng_range(NULL, 100) == 0");

    /* 6b. Engine Event Queue Peek & Pop (vapor_engine_peek_ns, vapor_engine_pop_event) */
    vapor_capability_t caps[2];
    vapor_event_t events[8];
    vapor_engine_t eng;
    vapor_engine_init(&eng, caps, 2, events, 8);

    CHECK(vapor_engine_peek_ns(NULL) == UINT64_MAX, "peek_ns(NULL) == UINT64_MAX");
    CHECK(vapor_engine_pop_event(NULL, NULL) == 0, "pop_event(NULL) == 0");
    CHECK(vapor_engine_peek_ns(&eng) == UINT64_MAX, "empty engine peek_ns == UINT64_MAX");
    vapor_event_t popped;
    CHECK(vapor_engine_pop_event(&eng, &popped) == 0, "empty engine pop_event == 0");

    vapor_event_t ev;
    memset(&ev, 0, sizeof(ev));
    ev.kind = VAPOR_EVENT_KIND_CUSTOM;
    ev.a0 = 500;
    CHECK(vapor_engine_schedule_event(&eng, 500, &ev) == VAPOR_OK, "schedule delay 500");
    ev.a0 = 1001;
    CHECK(vapor_engine_schedule_event(&eng, 100, &ev) == VAPOR_OK, "schedule delay 100 (#1)");
    ev.a0 = 1002;
    CHECK(vapor_engine_schedule_event(&eng, 100, &ev) == VAPOR_OK, "schedule delay 100 (#2)");
    ev.a0 = 300;
    CHECK(vapor_engine_schedule_event(&eng, 300, &ev) == VAPOR_OK, "schedule delay 300");

    CHECK(vapor_engine_peek_ns(&eng) == 100, "peek_ns returns earliest 100");
    CHECK(vapor_engine_pop_event(&eng, &popped) == 1 && popped.deliver_at_ns == 100 && popped.a0 == 1001,
          "pop 1st earliest (tie_seq order)");
    CHECK(vapor_engine_pop_event(&eng, &popped) == 1 && popped.deliver_at_ns == 100 && popped.a0 == 1002,
          "pop 2nd earliest (tie_seq order)");
    CHECK(vapor_engine_peek_ns(&eng) == 300, "peek_ns advances to 300");
    CHECK(vapor_engine_pop_event(&eng, NULL) == 1, "pop with out_ev=NULL drops event safely");
    CHECK(vapor_engine_peek_ns(&eng) == 500, "peek_ns advances to 500");
    CHECK(vapor_engine_pop_event(&eng, &popped) == 1 && popped.deliver_at_ns == 500 && popped.a0 == 500,
          "pop final event 500");
    CHECK(vapor_engine_peek_ns(&eng) == UINT64_MAX, "queue empty after draining");
    CHECK(vapor_engine_pop_event(&eng, &popped) == 0, "pop on drained queue returns 0");

    /* 6c. NULL Buffer + Nonzero Cap Safety (#16) */
    vapor_engine_t null_eng;
    vapor_engine_init(&null_eng, NULL, 16, NULL, 32);
    CHECK(null_eng.cap_cap == 0 && null_eng.event_cap == 0, "engine_init clamps NULL buffer caps to 0");
    vapor_capability_t dummy_cap;
    memset(&dummy_cap, 0, sizeof(dummy_cap));
    CHECK(vapor_engine_register_cap(&null_eng, &dummy_cap) == VAPOR_ERR_FULL, "NULL caps rejects register");
    CHECK(vapor_engine_schedule_event(&null_eng, 10, &ev) == VAPOR_ERR_FULL, "NULL events rejects schedule");

    vapor_net_t null_net;
    vapor_net_init(&null_net, NULL, 8, NULL, 16);
    CHECK(null_net.node_cap == 0 && null_net.pkt_cap == 0, "net_init clamps NULL buffer caps to 0");
    vapor_net_set_payload_buf(&null_net, NULL, 4096);
    CHECK(null_net.payload_cap == 0, "net_set_payload_buf clamps NULL buffer cap to 0");
    CHECK(vapor_net_send(&null_net, 0, 0, 0, (const uint8_t *)"x", 1) == VAPOR_ERR_INVAL, "NULL net rejects send");

    vapor_storage_t null_st;
    vapor_storage_init(&null_st, NULL, 16, NULL, 4096);
    CHECK(null_st.entry_cap == 0 && null_st.data_cap == 0, "storage_init clamps NULL buffer caps to 0");
    CHECK(vapor_storage_put(&null_st, 0, 1, (const uint8_t *)"x", 1) == VAPOR_ERR_FULL, "NULL storage rejects put");

    vapor_clock_t null_clk;
    vapor_clock_init(&null_clk, NULL, 8);
    CHECK(null_clk.node_cap == 0, "clock_init clamps NULL buffer cap to 0");
    CHECK(vapor_clock_now_ns(&null_clk, 9999ULL, 0) == 9999ULL, "NULL clock nodes safe in now_ns");

    vapor_coverage_t null_cov;
    vapor_coverage_init(&null_cov, NULL, 16, NULL, 16);
    CHECK(null_cov.state_words == 0 && null_cov.trans_words == 0, "coverage_init clamps NULL buffer words to 0");
    vapor_coverage_reset(&null_cov);

    /* NULL moves + nonzero count/cap safety */
    vapor_scenario_config_t scfg;
    vapor_scenario_config_init(&scfg);
    char tbuf[256];
    CHECK(vapor_scenario_format_toml(&scfg, NULL, 5, tbuf, sizeof(tbuf)) > 0, "format_toml clamps NULL moves");
    CHECK(vapor_move_from_name(NULL, 10) == VAPOR_MOVE_NONE, "move_from_name(NULL, 10) == NONE");

    printf("[PASS] C6: Public PRNG + engine peek/pop + NULL-buffer safety verified\n");
    return 0;
}

int main(void) {
    if (test_c1_moves_and_types() != 0) return 1;
    if (test_c2_custom_c_capability() != 0) return 1;
    if (test_c3_builtin_capabilities() != 0) return 1;
    if (test_c4_toml_and_roundtrip() != 0) return 1;
    if (test_c5_ddmin_shrink_and_repro() != 0) return 1;
    if (test_c6_rng_events_and_null_safety() != 0) return 1;

    printf("ALL 6 C ABI SUITES PASSED (C1..C6)!\n");
    return 0;
}
