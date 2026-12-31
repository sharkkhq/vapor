/* tests/gengar_m2_test.c — Comprehensive M2 Gengar Kernel & C ABI Verification Suite
 * Tests: ABI layouts, move catalog, scenario v1/v2 round-trip, M0 compat mode,
 * phase-boundary pausing & idempotent finalize, compiled schedules, opt-in idle
 * skipping, typed custom events & handle cancellation, resumable work budgets,
 * scoped fault lifetimes, and capability registry validation/hooks.
 */

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gengar.h"

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

/* ============================================================================
 * 1. ABI Layout Verification
 * ============================================================================ */
static void test_abi_layouts(void) {
    CHECK(sizeof(gengar_cap_desc_t) == 152);
    CHECK(offsetof(gengar_cap_desc_t, id) == 8);
    CHECK(offsetof(gengar_cap_desc_t, ops_mask) == 20);
    CHECK(offsetof(gengar_cap_desc_t, user_ctx) == 48);
    CHECK(offsetof(gengar_cap_desc_t, on_event_fn) == 96);
    CHECK(offsetof(gengar_cap_desc_t, fault_count_fn) == 144);

    CHECK(sizeof(gengar_cap_slot_t) == 192);
    CHECK(offsetof(gengar_cap_slot_t, rng) == 152);
    CHECK(offsetof(gengar_cap_slot_t, reported_faults) == 184);

    CHECK(sizeof(gengar_event_slot_t) == 88);
    CHECK(offsetof(gengar_event_slot_t, gen) == 64);
    CHECK(offsetof(gengar_event_slot_t, fault_token) == 80);

    CHECK(sizeof(gengar_fault_scope_t) == 32);
    CHECK(sizeof(gengar_schedule_t) == 24);
    CHECK(sizeof(gengar_kernel_buffers_t) == 64);
    CHECK(sizeof(gengar_run_opts_t) == 40);
    CHECK(sizeof(gengar_scenario_meta_t) == 16);
    CHECK(sizeof(gengar_kernel_t) == 280);
    CHECK(offsetof(gengar_kernel_t, sim_version) == 216);
}

/* ============================================================================
 * 2. Move Catalog & Descriptive Aliases
 * ============================================================================ */
static void test_catalog(void) {
    uint32_t n = gengar_catalog_move_count();
    CHECK(n == 18);
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t kind = gengar_catalog_move_kind_at(i);
        CHECK(kind != VAPOR_MOVE_NONE);
        size_t llen = 0, dlen = 0, slen = 0;
        const char *lname = gengar_move_name(kind, &llen);
        const char *dname = gengar_move_descriptive_name(kind, &dlen);
        const char *summ  = gengar_move_summary(kind, &slen);
        CHECK(lname != NULL && llen > 0);
        CHECK(dname != NULL && dlen > 0);
        CHECK(summ  != NULL && slen > 0);
        CHECK(gengar_move_from_name(lname, llen) == kind);
        CHECK(gengar_move_from_name(dname, dlen) == kind);
    }
    /* Sandstorm is compound chaos, NOT simple packet drop */
    CHECK(gengar_move_from_name("net.chaos", 9) == VAPOR_MOVE_SANDSTORM);
    CHECK(gengar_move_from_name("net.drop", 8) == VAPOR_MOVE_SMOKESCREEN);
    CHECK(gengar_move_from_name("Aromatherapy", 12) == VAPOR_MOVE_HEAL_BELL);
    CHECK(gengar_move_from_name("global.cure", 11) == VAPOR_MOVE_HEAL_BELL);
}

/* ============================================================================
 * 3. Versioned Scenario Parse, Format & Round-Trip
 * ============================================================================ */
static void test_scenario_versioning(void) {
    const char *v1_toml =
        "[vapor]\n"
        "name = \"compat_test\"\n"
        "seed = 12345\n"
        "steps = 40\n"
        "step_ms = 2\n"
        "[[move]]\n"
        "at_step = 5\n"
        "name = \"Sandstorm\"\n"
        "intensity = 30\n"
        "duration = 10\n"
        "[[move]]\n"
        "at_step = 20\n"
        "name = \"Aromatherapy\"\n";

    gengar_scenario_config_t cfg1, cfg2;
    gengar_scenario_meta_t meta1, meta2;
    gengar_move_t moves1[8], moves2[8];
    CHECK(gengar_scenario_parse_toml(v1_toml, strlen(v1_toml), &cfg1, &meta1, moves1, 8) == GENGAR_OK);
    CHECK(meta1.schema_version == GENGAR_SCENARIO_VERSION_V1);
    CHECK(meta1.sim_version == GENGAR_SIM_VERSION_VAPOR_V1);
    CHECK(meta1.source_table_kind == 0);
    CHECK(cfg1.move_count == 2);
    CHECK(moves1[0].kind == VAPOR_MOVE_SANDSTORM);
    CHECK(moves1[1].kind == VAPOR_MOVE_HEAL_BELL);

    /* Convert to [gengar] v2 with descriptive aliases and round-trip */
    meta1.schema_version = GENGAR_SCENARIO_VERSION_V2;
    meta1.sim_version = GENGAR_SIM_VERSION_GENGAR_V2;
    meta1.use_descriptive = 1;
    char out_buf[4096];
    size_t out_len = gengar_scenario_format_toml(&cfg1, &meta1, moves1, cfg1.move_count, out_buf, sizeof(out_buf));
    CHECK(out_len > 0);
    CHECK(strstr(out_buf, "[gengar]") != NULL);
    CHECK(strstr(out_buf, "net.chaos") != NULL);
    CHECK(strstr(out_buf, "global.cure") != NULL);

    CHECK(gengar_scenario_parse_toml(out_buf, out_len, &cfg2, &meta2, moves2, 8) == GENGAR_OK);
    CHECK(meta2.schema_version == GENGAR_SCENARIO_VERSION_V2);
    CHECK(meta2.sim_version == GENGAR_SIM_VERSION_GENGAR_V2);
    CHECK(meta2.source_table_kind == 1);
    CHECK(cfg2.move_count == 2);
    CHECK(moves2[0].kind == VAPOR_MOVE_SANDSTORM);
    CHECK(moves2[0].move_seed == moves1[0].move_seed);
    CHECK(moves2[1].kind == VAPOR_MOVE_HEAL_BELL);

    /* Reject unsupported versions & conflicting tables */
    const char *bad_ver = "[gengar]\nschema_version = 99\nname = \"bad\"\n";
    CHECK(gengar_scenario_parse_toml(bad_ver, strlen(bad_ver), &cfg2, &meta2, moves2, 8) == GENGAR_ERR_UNSUPPORTED_VERSION);
    const char *bad_sim = "[gengar]\nsim_version = 42\nname = \"bad\"\n";
    CHECK(gengar_scenario_parse_toml(bad_sim, strlen(bad_sim), &cfg2, &meta2, moves2, 8) == GENGAR_ERR_UNSUPPORTED_VERSION);
    const char *bad_combo = "[vapor]\nschema_version = 1\nsim_version = 2\nname = \"bad\"\n";
    CHECK(gengar_scenario_parse_toml(bad_combo, strlen(bad_combo), &cfg2, &meta2, moves2, 8) == GENGAR_ERR_UNSUPPORTED_VERSION);
    const char *conflict = "[vapor]\nname = \"a\"\n[gengar]\nname = \"b\"\n";
    CHECK(gengar_scenario_parse_toml(conflict, strlen(conflict), &cfg2, &meta2, moves2, 8) == GENGAR_ERR_PARSE);
}

/* ============================================================================
 * Helper: Build a standard kernel + built-ins fixture
 * ============================================================================ */
typedef struct test_fixture {
    gengar_kernel_t       k;
    gengar_cap_slot_t     caps[8];
    gengar_event_slot_t   ev_slots[64];
    uint32_t              ev_heap[64];
    gengar_fault_scope_t  faults[32];
    gengar_net_t          net;
    gengar_net_node_t     net_nodes[4];
    gengar_net_packet_t   net_pkts[16];
    uint8_t               net_payload[1024];
    gengar_storage_t      sto;
    gengar_storage_entry_t sto_entries[16];
    uint8_t               sto_data[1024];
    gengar_clock_t        clk;
    gengar_clock_node_t   clk_nodes[4];
} test_fixture_t;

static void fixture_init(test_fixture_t *f, uint32_t sim_version) {
    memset(f, 0, sizeof(*f));
    gengar_kernel_buffers_t bufs;
    memset(&bufs, 0, sizeof(bufs));
    bufs.struct_size = sizeof(bufs);
    bufs.abi_version = GENGAR_CAP_ABI_VERSION;
    bufs.caps = f->caps;
    bufs.cap_cap = 8;
    bufs.event_slots = f->ev_slots;
    bufs.event_heap = f->ev_heap;
    bufs.event_cap = 64;
    bufs.faults = f->faults;
    bufs.fault_cap = 32;
    CHECK(gengar_kernel_init(&f->k, &bufs) == GENGAR_OK);
    CHECK(gengar_kernel_set_sim_version(&f->k, sim_version) == GENGAR_OK);

    gengar_net_init(&f->net, f->net_nodes, 4, f->net_pkts, 16);
    gengar_net_set_payload_buf(&f->net, f->net_payload, sizeof(f->net_payload));
    gengar_storage_init(&f->sto, f->sto_entries, 16, f->sto_data, sizeof(f->sto_data));
    gengar_clock_init(&f->clk, f->clk_nodes, 4);

    CHECK(gengar_kernel_register_net(&f->k, 1, &f->net) == GENGAR_OK);
    CHECK(gengar_kernel_register_storage(&f->k, 2, &f->sto) == GENGAR_OK);
    CHECK(gengar_kernel_register_clock(&f->k, 3, &f->clk) == GENGAR_OK);
}

/* ============================================================================
 * 4. Phase-Boundary Pausing, Compiled Schedules & Idempotent Finalize
 * ============================================================================ */
static int32_t stop_at_step_10(gengar_kernel_t *k, uint64_t ctx) {
    (void)ctx;
    return k->cur_step >= 10 ? 1 : 0;
}

static void test_lifecycle_and_pausing(void) {
    gengar_move_t moves[4];
    /* Intentionally unsorted by at_step and order_idx */
    gengar_move_init(&moves[0]);
    moves[0].kind = VAPOR_MOVE_MIST; moves[0].at_step = 18; moves[0].order_idx = 1;
    gengar_move_init(&moves[1]);
    moves[1].kind = VAPOR_MOVE_SANDSTORM; moves[1].at_step = 4; moves[1].duration_steps = 6; moves[1].intensity_pct = 25; moves[1].order_idx = 2;
    gengar_move_init(&moves[2]);
    moves[2].kind = VAPOR_MOVE_TRICK_ROOM; moves[2].at_step = 4; moves[2].param_i64 = 5000000; moves[2].order_idx = 1;
    gengar_move_init(&moves[3]);
    moves[3].kind = VAPOR_MOVE_HEAL_BELL; moves[3].at_step = 14; moves[3].order_idx = 0;

    uint32_t order_buf[4];
    gengar_schedule_t sched;
    CHECK(gengar_schedule_compile(moves, 4, order_buf, 4, &sched) == GENGAR_OK);
    /* Expected sorted order: idx 2 (step 4, ord 1), idx 1 (step 4, ord 2), idx 3 (step 14), idx 0 (step 18) */
    CHECK(order_buf[0] == 2 && order_buf[1] == 1 && order_buf[2] == 3 && order_buf[3] == 0);

    /* Continuous run */
    test_fixture_t f_cont;
    fixture_init(&f_cont, GENGAR_SIM_VERSION_GENGAR_V2);
    gengar_run_opts_t opts;
    memset(&opts, 0, sizeof(opts));
    opts.struct_size = sizeof(opts);
    opts.abi_version = GENGAR_CAP_ABI_VERSION;
    opts.seed = 0xCAFEBABEULL;
    opts.step_dt_ns = 1000000ULL;
    opts.steps = 25;
    opts.order_buf = order_buf;
    opts.order_cap = 4;
    gengar_result_t r_cont;
    CHECK(gengar_kernel_run_steps(&f_cont.k, &opts, moves, 4, &r_cont) == GENGAR_OK);
    CHECK(r_cont.passed == 1 && r_cont.steps_run == 25);

    /* Phase-by-phase paused run */
    test_fixture_t f_phase;
    fixture_init(&f_phase, GENGAR_SIM_VERSION_GENGAR_V2);
    CHECK(gengar_kernel_set_schedule(&f_phase.k, &sched) == GENGAR_OK);
    CHECK(gengar_kernel_reset(&f_phase.k, 0xCAFEBABEULL) == GENGAR_OK);
    while (f_phase.k.cur_step < 25) {
        CHECK(gengar_kernel_step_phase(&f_phase.k) == GENGAR_OK);
    }
    gengar_result_t r_phase1, r_phase2;
    CHECK(gengar_kernel_finalize(&f_phase.k, &r_phase1) == GENGAR_OK);
    /* Second finalize must be idempotent (no double-fold!) */
    CHECK(gengar_kernel_finalize(&f_phase.k, &r_phase2) == GENGAR_OK);
    CHECK(memcmp(&r_cont, &r_phase1, sizeof(r_cont)) == 0);
    CHECK(memcmp(&r_phase1, &r_phase2, sizeof(r_phase1)) == 0);

    /* Mixed run_until (with predicate) + advance_to + step */
    test_fixture_t f_mix;
    fixture_init(&f_mix, GENGAR_SIM_VERSION_GENGAR_V2);
    CHECK(gengar_kernel_set_schedule(&f_mix.k, &sched) == GENGAR_OK);
    CHECK(gengar_kernel_reset(&f_mix.k, 0xCAFEBABEULL) == GENGAR_OK);
    CHECK(gengar_kernel_run_until(&f_mix.k, 25, 0, (uint64_t)(uintptr_t)stop_at_step_10, 0) == GENGAR_OK);
    CHECK(f_mix.k.cur_step == 10);
    CHECK(gengar_kernel_advance_to(&f_mix.k, 20000000ULL) == GENGAR_OK);
    CHECK(f_mix.k.cur_step == 20);
    while (f_mix.k.cur_step < 25) {
        CHECK(gengar_kernel_step(&f_mix.k) == GENGAR_OK);
    }
    gengar_result_t r_mix;
    CHECK(gengar_kernel_finalize(&f_mix.k, &r_mix) == GENGAR_OK);
    CHECK(memcmp(&r_cont, &r_mix, sizeof(r_cont)) == 0);
}

/* ============================================================================
 * 5. Opt-in Event-Driven Idle Skipping
 * ============================================================================ */
static void test_event_driven_skip(void) {
    gengar_move_t moves[2];
    gengar_move_init(&moves[0]);
    moves[0].kind = VAPOR_MOVE_MIST; moves[0].at_step = 0;
    gengar_move_init(&moves[1]);
    moves[1].kind = VAPOR_MOVE_MIST; moves[1].at_step = 500;
    uint32_t order_buf[2];
    gengar_run_opts_t opts;
    memset(&opts, 0, sizeof(opts));
    opts.struct_size = sizeof(opts);
    opts.abi_version = GENGAR_CAP_ABI_VERSION;
    opts.seed = 42;
    opts.step_dt_ns = 1000000ULL;
    opts.steps = 1000;
    opts.order_buf = order_buf;
    opts.order_cap = 2;

    test_fixture_t f_fixed, f_skip;
    fixture_init(&f_fixed, GENGAR_SIM_VERSION_GENGAR_V2);
    fixture_init(&f_skip, GENGAR_SIM_VERSION_GENGAR_V2);
    gengar_kernel_set_event_driven(&f_skip.k, 1);

    gengar_result_t r_fixed, r_skip;
    CHECK(gengar_kernel_run_steps(&f_fixed.k, &opts, moves, 2, &r_fixed) == GENGAR_OK);
    CHECK(gengar_kernel_run_steps(&f_skip.k, &opts, moves, 2, &r_skip) == GENGAR_OK);

    CHECK(f_fixed.k.idle_steps_skipped == 0);
    CHECK(f_skip.k.idle_steps_skipped > 900);
    CHECK(r_fixed.final_now_ns == r_skip.final_now_ns);
    CHECK(r_fixed.trace_hash == r_skip.trace_hash);
}

/* ============================================================================
 * 6. Custom Events, Handles, Cancellation, Work Budget & Registry Hooks
 * ============================================================================ */
typedef struct custom_state {
    uint32_t events_fired;
    uint32_t crashes;
    uint32_t restarts;
    uint32_t resched_zero;
    uint32_t try_register_in_dispatch;
    int32_t  busy_rc;
    gengar_event_handle_t cancel_on_first;
    uint32_t saved_val;
} custom_state_t;

static int32_t custom_reset(gengar_kernel_t *k, gengar_cap_desc_t *desc) {
    (void)k;
    custom_state_t *st = (custom_state_t *)(uintptr_t)desc->user_ctx;
    st->events_fired = 0;
    st->crashes = 0;
    st->restarts = 0;
    st->busy_rc = 0;
    return GENGAR_OK;
}

static int32_t custom_on_event(gengar_kernel_t *k, gengar_cap_desc_t *desc, const gengar_event_t *ev) {
    custom_state_t *st = (custom_state_t *)(uintptr_t)desc->user_ctx;
    st->events_fired += 1;
    if (st->cancel_on_first != GENGAR_EVENT_HANDLE_INVALID) {
        gengar_event_handle_t h = st->cancel_on_first;
        st->cancel_on_first = GENGAR_EVENT_HANDLE_INVALID;
        CHECK(gengar_kernel_cancel_event(k, h) == GENGAR_OK);
    }
    if (st->try_register_in_dispatch) {
        gengar_cap_desc_t dummy;
        gengar_cap_desc_init(&dummy);
        dummy.id = 99;
        st->busy_rc = gengar_kernel_register_cap(k, &dummy);
    }
    if (st->resched_zero) {
        gengar_event_t next = *ev;
        gengar_event_handle_t h = 0;
        CHECK(gengar_kernel_schedule_event(k, 0, &next, &h) == GENGAR_OK);
    }
    return GENGAR_OK;
}

static int32_t custom_on_crash(gengar_kernel_t *k, gengar_cap_desc_t *desc, uint32_t node_id) {
    (void)k; (void)node_id;
    custom_state_t *st = (custom_state_t *)(uintptr_t)desc->user_ctx;
    st->crashes += 1;
    return GENGAR_OK;
}

static int32_t custom_on_restart(gengar_kernel_t *k, gengar_cap_desc_t *desc, uint32_t node_id) {
    (void)k; (void)node_id;
    custom_state_t *st = (custom_state_t *)(uintptr_t)desc->user_ctx;
    st->restarts += 1;
    return GENGAR_OK;
}

static int32_t custom_save(gengar_kernel_t *k, gengar_cap_desc_t *desc, uint8_t *buf, uint32_t cap, uint32_t *out_n) {
    (void)k;
    if (cap < 4) return GENGAR_ERR_FULL;
    custom_state_t *st = (custom_state_t *)(uintptr_t)desc->user_ctx;
    memcpy(buf, &st->saved_val, 4);
    *out_n = 4;
    return GENGAR_OK;
}

static int32_t custom_load(gengar_kernel_t *k, gengar_cap_desc_t *desc, const uint8_t *buf, uint32_t len) {
    (void)k;
    if (len != 4) return GENGAR_ERR_INVAL;
    custom_state_t *st = (custom_state_t *)(uintptr_t)desc->user_ctx;
    memcpy(&st->saved_val, buf, 4);
    return GENGAR_OK;
}

static uint64_t custom_faults(gengar_kernel_t *k, gengar_cap_desc_t *desc) {
    (void)k; (void)desc;
    return 7;
}

static void test_events_registry_and_budget(void) {
    test_fixture_t f;
    fixture_init(&f, GENGAR_SIM_VERSION_GENGAR_V2);

    /* Registry validation before mutation */
    uint32_t before_caps = f.k.cap_count;
    gengar_cap_desc_t bad;
    gengar_cap_desc_init(&bad);
    bad.struct_size = 4;
    CHECK(gengar_kernel_register_cap(&f.k, &bad) == GENGAR_ERR_UNSUPPORTED_VERSION);
    gengar_cap_desc_init(&bad);
    bad.id = 0;
    CHECK(gengar_kernel_register_cap(&f.k, &bad) == GENGAR_ERR_RESERVED_ID);
    bad.id = GENGAR_CAP_ID_RESERVED_MIN + 1;
    CHECK(gengar_kernel_register_cap(&f.k, &bad) == GENGAR_ERR_RESERVED_ID);
    bad.id = 1; /* duplicate of net */
    CHECK(gengar_kernel_register_cap(&f.k, &bad) == GENGAR_ERR_DUPLICATE_ID);
    bad.id = 50;
    bad.ops_mask = GENGAR_CAP_OP_ON_EVENT; /* missing on_event_fn */
    CHECK(gengar_kernel_register_cap(&f.k, &bad) == GENGAR_ERR_INVAL);
    CHECK(f.k.cap_count == before_caps);

    /* Register valid custom capability (ID 10) */
    custom_state_t cst;
    memset(&cst, 0, sizeof(cst));
    cst.saved_val = 0x11223344u;
    gengar_cap_desc_t cd;
    gengar_cap_desc_init(&cd);
    cd.id = 10;
    cd.kind = VAPOR_CAP_KIND_CUSTOM;
    cd.user_ctx = (uint64_t)(uintptr_t)&cst;
    cd.ops_mask = GENGAR_CAP_OP_RESET | GENGAR_CAP_OP_ON_EVENT | GENGAR_CAP_OP_ON_CRASH
                | GENGAR_CAP_OP_ON_RESTART | GENGAR_CAP_OP_SAVE_STATE | GENGAR_CAP_OP_LOAD_STATE
                | GENGAR_CAP_OP_FAULT_COUNT;
    cd.reset_fn = (uint64_t)(uintptr_t)custom_reset;
    cd.on_event_fn = (uint64_t)(uintptr_t)custom_on_event;
    cd.on_crash_fn = (uint64_t)(uintptr_t)custom_on_crash;
    cd.on_restart_fn = (uint64_t)(uintptr_t)custom_on_restart;
    cd.save_state_fn = (uint64_t)(uintptr_t)custom_save;
    cd.load_state_fn = (uint64_t)(uintptr_t)custom_load;
    cd.fault_count_fn = (uint64_t)(uintptr_t)custom_faults;
    CHECK(gengar_kernel_register_cap(&f.k, &cd) == GENGAR_OK);

    /* Save/load supported on custom cap 10, rejected on net cap 1 */
    uint8_t sb[8];
    uint32_t sw = 0;
    CHECK(gengar_kernel_cap_save_state(&f.k, 1, sb, sizeof(sb), &sw) == GENGAR_ERR_UNSUPPORTED_OP);
    CHECK(gengar_kernel_cap_save_state(&f.k, 10, sb, sizeof(sb), &sw) == GENGAR_OK && sw == 4);
    cst.saved_val = 0;
    CHECK(gengar_kernel_cap_load_state(&f.k, 10, sb, sw) == GENGAR_OK && cst.saved_val == 0x11223344u);

    CHECK(gengar_kernel_reset(&f.k, 999) == GENGAR_OK);
    /* Mid-episode registration must be rejected with GENGAR_ERR_BUSY */
    gengar_cap_desc_t mid;
    gengar_cap_desc_init(&mid);
    mid.id = 88;
    CHECK(gengar_kernel_register_cap(&f.k, &mid) == GENGAR_ERR_BUSY);
    CHECK(gengar_kernel_cap_rng(&f.k, 10) != NULL);
    CHECK(gengar_kernel_cap_report_fault(&f.k, 10, 3) == GENGAR_OK);

    /* Reject unknown event kind, missing destination, unsupported ON_EVENT */
    gengar_event_t ev;
    memset(&ev, 0, sizeof(ev));
    ev.kind = 99; ev.cap_id = 10;
    CHECK(gengar_kernel_schedule_event(&f.k, 1000000ULL, &ev, NULL) == GENGAR_ERR_UNKNOWN_EVENT);
    ev.kind = VAPOR_EVENT_KIND_CUSTOM; ev.cap_id = 777;
    CHECK(gengar_kernel_schedule_event(&f.k, 1000000ULL, &ev, NULL) == GENGAR_ERR_NOT_FOUND);
    ev.cap_id = 1; /* net does not declare ON_EVENT */
    CHECK(gengar_kernel_schedule_event(&f.k, 1000000ULL, &ev, NULL) == GENGAR_ERR_UNSUPPORTED_OP);

    /* Schedule A (2ms), B (3ms), C (4ms); cancel B, reuse slot, cancel C during A dispatch */
    ev.cap_id = 10;
    gengar_event_handle_t hA = 0, hB = 0, hC = 0, hD = 0;
    CHECK(gengar_kernel_schedule_event(&f.k, 2000000ULL, &ev, &hA) == GENGAR_OK && hA != 0);
    CHECK(gengar_kernel_schedule_event(&f.k, 3000000ULL, &ev, &hB) == GENGAR_OK && hB != 0);
    CHECK(gengar_kernel_cancel_event(&f.k, hB) == GENGAR_OK);
    CHECK(gengar_kernel_cancel_event(&f.k, hB) == GENGAR_ERR_INVALID_HANDLE);
    CHECK(gengar_kernel_schedule_event(&f.k, 4000000ULL, &ev, &hC) == GENGAR_OK && hC != hB);
    CHECK(gengar_kernel_cancel_event(&f.k, hB) == GENGAR_ERR_INVALID_HANDLE); /* stale handle after slot reuse */

    cst.cancel_on_first = hC;
    cst.try_register_in_dispatch = 1;
    CHECK(gengar_kernel_advance_to(&f.k, 6000000ULL) == GENGAR_OK);
    CHECK(cst.events_fired == 1); /* A fired once; B cancelled; C cancelled during A */
    CHECK(cst.busy_rc == GENGAR_ERR_BUSY);

    /* Resumable work budget on same-time rescheduling loop */
    cst.try_register_in_dispatch = 0;
    cst.resched_zero = 1;
    gengar_kernel_set_work_budget(&f.k, 0, 5);
    CHECK(gengar_kernel_schedule_event(&f.k, 0, &ev, &hD) == GENGAR_OK);
    CHECK(gengar_kernel_step(&f.k) == GENGAR_ERR_BUDGET);
    CHECK(f.k.state == GENGAR_STATE_PAUSED_BUDGET);
    CHECK(cst.events_fired == 6); /* 1 + 5 */
    cst.resched_zero = 0;
    CHECK(gengar_kernel_step(&f.k) == GENGAR_OK);
    CHECK(cst.events_fired == 7);

    /* Crash/restart hooks + fault accounting */
    gengar_move_t kill_mv, rec_mv;
    gengar_move_init(&kill_mv);
    kill_mv.kind = VAPOR_MOVE_PERISH_SONG; kill_mv.target_node = 0; kill_mv.duration_steps = 0;
    gengar_move_init(&rec_mv);
    rec_mv.kind = VAPOR_MOVE_RECOVER; rec_mv.target_node = 0;
    CHECK(gengar_kernel_apply_move(&f.k, &kill_mv) == GENGAR_OK);
    CHECK(gengar_kernel_apply_move(&f.k, &rec_mv) == GENGAR_OK);
    CHECK(cst.crashes == 1 && cst.restarts == 1);

    gengar_result_t res;
    CHECK(gengar_kernel_finalize(&f.k, &res) == GENGAR_OK);
    CHECK(res.faults_injected >= 10); /* 3 reported + 7 fault_count_fn + move faults */

    /* Sequence exhaustion check */
    CHECK(gengar_kernel_reset(&f.k, 1) == GENGAR_OK);
    CHECK(gengar_kernel_cancel_event(&f.k, hA) == GENGAR_ERR_INVALID_HANDLE);
    f.k.next_tie_seq = UINT64_MAX;
    CHECK(gengar_kernel_schedule_event(&f.k, 1000ULL, &ev, NULL) == GENGAR_ERR_SEQ_EXHAUSTED);
}

/* ============================================================================
 * 7. Scoped Fault Lifetimes (V2 vs V1)
 * ============================================================================ */
static void test_scoped_fault_lifetimes(void) {
    /* PerishSong on node 0 (dur=4) and node 1 (dur=4) at step 1; Refresh node 0 at step 2.
     * In V2: node 0 survives, node 1 STILL crashes at step 5!
     * In V1: global cure_gen cancels both! */
    gengar_move_t moves[3];
    gengar_move_init(&moves[0]);
    moves[0].kind = VAPOR_MOVE_PERISH_SONG; moves[0].at_step = 1; moves[0].target_node = 0; moves[0].duration_steps = 4;
    gengar_move_init(&moves[1]);
    moves[1].kind = VAPOR_MOVE_PERISH_SONG; moves[1].at_step = 1; moves[1].target_node = 1; moves[1].duration_steps = 4;
    gengar_move_init(&moves[2]);
    moves[2].kind = VAPOR_MOVE_REFRESH; moves[2].at_step = 2; moves[2].target_node = 0;

    uint32_t order_buf[3];
    gengar_run_opts_t opts;
    memset(&opts, 0, sizeof(opts));
    opts.struct_size = sizeof(opts);
    opts.abi_version = GENGAR_CAP_ABI_VERSION;
    opts.seed = 77;
    opts.step_dt_ns = 1000000ULL;
    opts.steps = 10;
    opts.order_buf = order_buf;
    opts.order_cap = 3;

    test_fixture_t f_v2, f_v1;
    fixture_init(&f_v2, GENGAR_SIM_VERSION_GENGAR_V2);
    fixture_init(&f_v1, GENGAR_SIM_VERSION_VAPOR_V1);

    gengar_result_t r_v2, r_v1;
    CHECK(gengar_kernel_run_steps(&f_v2.k, &opts, moves, 3, &r_v2) == GENGAR_OK);
    CHECK(gengar_kernel_run_steps(&f_v1.k, &opts, moves, 3, &r_v1) == GENGAR_OK);

    CHECK(gengar_net_node_is_crashed(&f_v2.net, 0) == 0);
    CHECK(gengar_net_node_is_crashed(&f_v2.net, 1) == 1); /* V2 scoped cure preserved node 1 countdown! */
    CHECK(gengar_net_node_is_crashed(&f_v1.net, 0) == 0);
    CHECK(gengar_net_node_is_crashed(&f_v1.net, 1) == 0); /* V1 global cure_gen compat */

    /* Replacement test: ThunderWave on node 0 at step 1 (dur=2 -> expires step 3),
     * replaced at step 2 with dur=5 (expires step 7). At step 4, node 0 must STILL be stalled! */
    gengar_move_t rep[2];
    gengar_move_init(&rep[0]);
    rep[0].kind = VAPOR_MOVE_THUNDER_WAVE; rep[0].at_step = 1; rep[0].target_node = 0; rep[0].duration_steps = 2;
    gengar_move_init(&rep[1]);
    rep[1].kind = VAPOR_MOVE_THUNDER_WAVE; rep[1].at_step = 2; rep[1].target_node = 0; rep[1].duration_steps = 5;

    test_fixture_t f_rep;
    fixture_init(&f_rep, GENGAR_SIM_VERSION_GENGAR_V2);
    gengar_schedule_t rsched;
    CHECK(gengar_schedule_compile(rep, 2, order_buf, 3, &rsched) == GENGAR_OK);
    CHECK(gengar_kernel_set_schedule(&f_rep.k, &rsched) == GENGAR_OK);
    CHECK(gengar_kernel_reset(&f_rep.k, 11) == GENGAR_OK);
    CHECK(gengar_kernel_run_until(&f_rep.k, 5, 0, 0, 0) == GENGAR_OK);
    CHECK(gengar_net_node_is_stalled(&f_rep.net, 0) == 1); /* old step-3 expiry was cancelled! */
    CHECK(gengar_kernel_run_until(&f_rep.k, 9, 0, 0, 0) == GENGAR_OK);
    CHECK(gengar_net_node_is_stalled(&f_rep.net, 0) == 0); /* new step-7 expiry fired! */
}

int main(void) {
    test_abi_layouts();
    test_catalog();
    test_scenario_versioning();
    test_lifecycle_and_pausing();
    test_event_driven_skip();
    test_events_registry_and_budget();
    test_scoped_fault_lifetimes();
    printf("[PASS] gengar_m2_test: all 7 M2 kernel & C ABI suites passed\n");
    return 0;
}
