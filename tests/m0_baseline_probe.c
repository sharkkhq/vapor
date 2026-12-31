/* tests/m0_baseline_probe.c — M0 Baseline ABI, Vectors, Boundaries, Sweep & Shrink Probe
 * Captures machine-readable golden fixtures for VAPOR before Sapphire 2.0 migration.
 * Zero external dependencies; strict C99 (-Wall -Wextra -Werror).
 */

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "vapor.h"

#define ALIGNOF(T) offsetof(struct { char _c; T _x; }, _x)

static void print_json_escaped(const char *s, size_t n) {
    putchar('"');
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"') fputs("\\\"", stdout);
        else if (c == '\\') fputs("\\\\", stdout);
        else if (c == '\n') fputs("\\n", stdout);
        else if (c == '\r') fputs("\\r", stdout);
        else if (c == '\t') fputs("\\t", stdout);
        else if (c < 0x20) printf("\\u%04x", (unsigned)c);
        else putchar((int)c);
    }
    putchar('"');
}

/* ============================================================================
 * 1. ABI Inventory
 * ============================================================================ */

#define EMIT_STRUCT_BEGIN(name, T) \
    printf("    \"%s\": { \"size\": %zu, \"align\": %zu, \"fields\": {", name, sizeof(T), ALIGNOF(T))
#define EMIT_FIELD(T, f, comma) \
    printf("%s\"%s\": %zu", (comma) ? ", " : "", #f, offsetof(T, f))
#define EMIT_STRUCT_END(comma) \
    printf("} }%s\n", (comma) ? "," : "")

static void emit_abi_json(void) {
    printf("  \"abi\": {\n");
    printf("    \"pointer_size\": %zu,\n", sizeof(void *));
    printf("    \"opaque_handle_size\": %zu,\n", sizeof(uint64_t));
    printf("    \"structs\": {\n");

    EMIT_STRUCT_BEGIN("vapor_rng_t", vapor_rng_t);
    EMIT_FIELD(vapor_rng_t, s0, 0); EMIT_FIELD(vapor_rng_t, s1, 1);
    EMIT_FIELD(vapor_rng_t, s2, 1); EMIT_FIELD(vapor_rng_t, s3, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_move_t", vapor_move_t);
    EMIT_FIELD(vapor_move_t, kind, 0); EMIT_FIELD(vapor_move_t, cap_id, 1);
    EMIT_FIELD(vapor_move_t, at_step, 1); EMIT_FIELD(vapor_move_t, duration_steps, 1);
    EMIT_FIELD(vapor_move_t, target_node, 1); EMIT_FIELD(vapor_move_t, intensity_pct, 1);
    EMIT_FIELD(vapor_move_t, param_u32, 1); EMIT_FIELD(vapor_move_t, order_idx, 1);
    EMIT_FIELD(vapor_move_t, param_i64, 1); EMIT_FIELD(vapor_move_t, move_seed, 1);
    EMIT_FIELD(vapor_move_t, flags, 1); EMIT_FIELD(vapor_move_t, extra_u64, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_event_t", vapor_event_t);
    EMIT_FIELD(vapor_event_t, deliver_at_ns, 0); EMIT_FIELD(vapor_event_t, tie_seq, 1);
    EMIT_FIELD(vapor_event_t, cap_id, 1); EMIT_FIELD(vapor_event_t, kind, 1);
    EMIT_FIELD(vapor_event_t, src_node, 1); EMIT_FIELD(vapor_event_t, dst_node, 1);
    EMIT_FIELD(vapor_event_t, a0, 1); EMIT_FIELD(vapor_event_t, a1, 1);
    EMIT_FIELD(vapor_event_t, a2, 1); EMIT_FIELD(vapor_event_t, a3, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_capability_t", vapor_capability_t);
    EMIT_FIELD(vapor_capability_t, id, 0); EMIT_FIELD(vapor_capability_t, kind, 1);
    EMIT_FIELD(vapor_capability_t, flags, 1); EMIT_FIELD(vapor_capability_t, name_hash, 1);
    EMIT_FIELD(vapor_capability_t, user_ctx, 1); EMIT_FIELD(vapor_capability_t, apply_move_fn, 1);
    EMIT_FIELD(vapor_capability_t, step_fn, 1); EMIT_FIELD(vapor_capability_t, check_inv_fn, 1);
    EMIT_FIELD(vapor_capability_t, snap_hash_fn, 1); EMIT_FIELD(vapor_capability_t, reset_fn, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_result_t", vapor_result_t);
    EMIT_FIELD(vapor_result_t, passed, 0); EMIT_FIELD(vapor_result_t, fail_kind, 1);
    EMIT_FIELD(vapor_result_t, fail_cap_id, 1); EMIT_FIELD(vapor_result_t, fail_inv_code, 1);
    EMIT_FIELD(vapor_result_t, fail_step, 1); EMIT_FIELD(vapor_result_t, steps_run, 1);
    EMIT_FIELD(vapor_result_t, moves_applied, 1); EMIT_FIELD(vapor_result_t, events_processed, 1);
    EMIT_FIELD(vapor_result_t, trace_hash, 1); EMIT_FIELD(vapor_result_t, final_now_ns, 1);
    EMIT_FIELD(vapor_result_t, seed, 1); EMIT_FIELD(vapor_result_t, faults_injected, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_run_opts_t", vapor_run_opts_t);
    EMIT_FIELD(vapor_run_opts_t, seed, 0); EMIT_FIELD(vapor_run_opts_t, step_dt_ns, 1);
    EMIT_FIELD(vapor_run_opts_t, steps, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_scenario_config_t", vapor_scenario_config_t);
    EMIT_FIELD(vapor_scenario_config_t, name, 0); EMIT_FIELD(vapor_scenario_config_t, seed, 1);
    EMIT_FIELD(vapor_scenario_config_t, name_len, 1); EMIT_FIELD(vapor_scenario_config_t, seeds, 1);
    EMIT_FIELD(vapor_scenario_config_t, steps, 1); EMIT_FIELD(vapor_scenario_config_t, step_ms, 1);
    EMIT_FIELD(vapor_scenario_config_t, shrink, 1); EMIT_FIELD(vapor_scenario_config_t, move_count, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_shrink_plan_t", vapor_shrink_plan_t);
    EMIT_FIELD(vapor_shrink_plan_t, in_moves, 0); EMIT_FIELD(vapor_shrink_plan_t, out_moves, 1);
    EMIT_FIELD(vapor_shrink_plan_t, scratch_moves, 1); EMIT_FIELD(vapor_shrink_plan_t, in_count, 1);
    EMIT_FIELD(vapor_shrink_plan_t, out_count, 1); EMIT_FIELD(vapor_shrink_plan_t, max_iters, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_shrink_result_t", vapor_shrink_result_t);
    EMIT_FIELD(vapor_shrink_result_t, result, 0);
    EMIT_FIELD(vapor_shrink_result_t, original_count, 1);
    EMIT_FIELD(vapor_shrink_result_t, shrunk_count, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_net_node_t", vapor_net_node_t);
    EMIT_FIELD(vapor_net_node_t, stalled, 0); EMIT_FIELD(vapor_net_node_t, crashed, 1);
    EMIT_FIELD(vapor_net_node_t, disabled, 1); EMIT_FIELD(vapor_net_node_t, toxic_level, 1);
    EMIT_FIELD(vapor_net_node_t, partition_mask, 1); EMIT_FIELD(vapor_net_node_t, disable_err, 1);
    EMIT_FIELD(vapor_net_node_t, disable_pct, 1); EMIT_FIELD(vapor_net_node_t, perish_at_step, 1);
    EMIT_FIELD(vapor_net_node_t, stall_until_step, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_net_packet_t", vapor_net_packet_t);
    EMIT_FIELD(vapor_net_packet_t, deliver_at_ns, 0); EMIT_FIELD(vapor_net_packet_t, pkt_seq, 1);
    EMIT_FIELD(vapor_net_packet_t, src_node, 1); EMIT_FIELD(vapor_net_packet_t, dst_node, 1);
    EMIT_FIELD(vapor_net_packet_t, payload_off, 1); EMIT_FIELD(vapor_net_packet_t, payload_len, 1);
    EMIT_FIELD(vapor_net_packet_t, flags, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_net_t", vapor_net_t);
    EMIT_FIELD(vapor_net_t, nodes, 0); EMIT_FIELD(vapor_net_t, pkts, 1);
    EMIT_FIELD(vapor_net_t, payload_buf, 1); EMIT_FIELD(vapor_net_t, deliver_fn, 1);
    EMIT_FIELD(vapor_net_t, master_seed, 1); EMIT_FIELD(vapor_net_t, faults_injected, 1);
    EMIT_FIELD(vapor_net_t, node_cap, 1); EMIT_FIELD(vapor_net_t, in_deliver, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_storage_entry_t", vapor_storage_entry_t);
    EMIT_FIELD(vapor_storage_entry_t, node_id, 0); EMIT_FIELD(vapor_storage_entry_t, flags, 1);
    EMIT_FIELD(vapor_storage_entry_t, key, 1); EMIT_FIELD(vapor_storage_entry_t, vol_off, 1);
    EMIT_FIELD(vapor_storage_entry_t, dur_off, 1); EMIT_FIELD(vapor_storage_entry_t, dur_hash, 1);
    EMIT_FIELD(vapor_storage_entry_t, vol_hash, 1); EMIT_FIELD(vapor_storage_entry_t, sync_gen, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_storage_t", vapor_storage_t);
    EMIT_FIELD(vapor_storage_t, entries, 0); EMIT_FIELD(vapor_storage_t, data_buf, 1);
    EMIT_FIELD(vapor_storage_t, write_count, 1); EMIT_FIELD(vapor_storage_t, faults_injected, 1);
    EMIT_FIELD(vapor_storage_t, entry_cap, 1); EMIT_FIELD(vapor_storage_t, master_seed, 1);
    EMIT_FIELD(vapor_storage_t, cap_id, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_clock_node_t", vapor_clock_node_t);
    EMIT_FIELD(vapor_clock_node_t, skew_ns, 0); EMIT_FIELD(vapor_clock_node_t, frozen_ns, 1);
    EMIT_FIELD(vapor_clock_node_t, frozen, 1); EMIT_FIELD(vapor_clock_node_t, freeze_until_step, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_clock_t", vapor_clock_t);
    EMIT_FIELD(vapor_clock_t, nodes, 0); EMIT_FIELD(vapor_clock_t, global_skew_ns, 1);
    EMIT_FIELD(vapor_clock_t, last_now_ns, 1); EMIT_FIELD(vapor_clock_t, faults_injected, 1);
    EMIT_FIELD(vapor_clock_t, node_cap, 1); EMIT_FIELD(vapor_clock_t, cur_step, 1);
    EMIT_FIELD(vapor_clock_t, safeguard_until_step, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_coverage_t", vapor_coverage_t);
    EMIT_FIELD(vapor_coverage_t, state_bits, 0); EMIT_FIELD(vapor_coverage_t, trans_bits, 1);
    EMIT_FIELD(vapor_coverage_t, unique_states, 1); EMIT_FIELD(vapor_coverage_t, unique_transitions, 1);
    EMIT_FIELD(vapor_coverage_t, total_samples, 1); EMIT_FIELD(vapor_coverage_t, state_words, 1);
    EMIT_FIELD(vapor_coverage_t, trans_words, 1); EMIT_FIELD(vapor_coverage_t, last_move_kind, 1);
    EMIT_STRUCT_END(1);

    EMIT_STRUCT_BEGIN("vapor_engine_t", vapor_engine_t);
    EMIT_FIELD(vapor_engine_t, caps, 0); EMIT_FIELD(vapor_engine_t, events, 1);
    EMIT_FIELD(vapor_engine_t, cov, 1); EMIT_FIELD(vapor_engine_t, rng, 1);
    EMIT_FIELD(vapor_engine_t, seed, 1); EMIT_FIELD(vapor_engine_t, now_ns, 1);
    EMIT_FIELD(vapor_engine_t, next_tie_seq, 1); EMIT_FIELD(vapor_engine_t, step_dt_ns, 1);
    EMIT_FIELD(vapor_engine_t, trace_hash, 1); EMIT_FIELD(vapor_engine_t, events_processed, 1);
    EMIT_FIELD(vapor_engine_t, moves_applied, 1); EMIT_FIELD(vapor_engine_t, faults_injected, 1);
    EMIT_FIELD(vapor_engine_t, cap_cap, 1); EMIT_FIELD(vapor_engine_t, cap_count, 1);
    EMIT_FIELD(vapor_engine_t, event_cap, 1); EMIT_FIELD(vapor_engine_t, event_count, 1);
    EMIT_FIELD(vapor_engine_t, cur_step, 1); EMIT_FIELD(vapor_engine_t, last_move_kind, 1);
    EMIT_FIELD(vapor_engine_t, fail_kind, 1); EMIT_FIELD(vapor_engine_t, fail_cap_id, 1);
    EMIT_FIELD(vapor_engine_t, fail_inv_code, 1); EMIT_FIELD(vapor_engine_t, fail_step, 1);
    EMIT_FIELD(vapor_engine_t, cure_gen, 1);
    EMIT_STRUCT_END(0);

    printf("    }\n  },\n");
}

/* ============================================================================
 * 2. PRNG, Hash, Move Catalog & Same-Step Ordering Vectors
 * ============================================================================ */

typedef struct {
    uint32_t order[8];
    uint32_t count;
} order_rec_t;

static int32_t VAPOR_ABI order_apply_move(vapor_engine_t *eng, vapor_capability_t *cap, const vapor_move_t *mv) {
    (void)eng;
    order_rec_t *r = (order_rec_t *)(uintptr_t)cap->user_ctx;
    if (r->count < 8) r->order[r->count++] = mv->param_u32;
    return 0;
}

static int32_t VAPOR_ABI order_reset(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    order_rec_t *r = (order_rec_t *)(uintptr_t)cap->user_ctx;
    r->count = 0;
    return 0;
}

static void init_move(vapor_move_t *mv, uint32_t kind, uint32_t at_step, uint32_t cap_id) {
    vapor_move_init(mv);
    mv->kind = kind;
    mv->at_step = at_step;
    mv->cap_id = cap_id;
}

static void emit_vectors_json(void) {
    printf("  \"vectors\": {\n");

    /* PRNG seed + next_u64 */
    vapor_rng_t rng;
    vapor_rng_seed(&rng, UINT64_C(0x123456789ABCDEF0));
    printf("    \"rng_seed_hex\": [\"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\"],\n",
           rng.s0, rng.s1, rng.s2, rng.s3);
    printf("    \"rng_next_8\": [");
    for (int i = 0; i < 8; ++i) {
        uint64_t v = vapor_rng_next_u64(&rng);
        printf("%s\"0x%016" PRIx64 "\"", i ? ", " : "", v);
    }
    printf("],\n");

    /* Domain-separated derivation */
    static const struct { const char *name; uint64_t dom; } domains[] = {
        {"ENGINE", VAPOR_DOMAIN_ENGINE}, {"NET", VAPOR_DOMAIN_NET},
        {"STORAGE", VAPOR_DOMAIN_STORAGE}, {"CLOCK", VAPOR_DOMAIN_CLOCK},
        {"SWARM", VAPOR_DOMAIN_SWARM}, {"MOVE", VAPOR_DOMAIN_MOVE}
    };
    printf("    \"domains\": {\n");
    for (size_t d = 0; d < sizeof(domains) / sizeof(domains[0]); ++d) {
        vapor_rng_t dr;
        vapor_rng_derive(&dr, UINT64_C(0xCAFEBABE00000001), domains[d].dom, (uint64_t)d);
        printf("      \"%s\": { \"const\": \"0x%016" PRIx64 "\", \"first_4\": [",
               domains[d].name, domains[d].dom);
        for (int i = 0; i < 4; ++i) {
            printf("%s\"0x%016" PRIx64 "\"", i ? ", " : "", vapor_rng_next_u64(&dr));
        }
        printf("] }%s\n", (d + 1 < sizeof(domains) / sizeof(domains[0])) ? "," : "");
    }
    printf("    },\n");

    /* rng_range edge bounds */
    static const uint64_t bounds[] = { 0, 1, 2, 7, 100, UINT64_MAX };
    vapor_rng_seed(&rng, UINT64_C(0x9988776655443322));
    printf("    \"rng_range\": [");
    for (size_t i = 0; i < sizeof(bounds) / sizeof(bounds[0]); ++i) {
        uint64_t v = vapor_rng_range(&rng, bounds[i]);
        printf("%s{\"bound\": \"%" PRIu64 "\", \"val\": \"%" PRIu64 "\"}", i ? ", " : "", bounds[i], v);
    }
    printf("],\n");

    /* hash_mix_u64 & hash_bytes */
    uint64_t hm0 = vapor_hash_mix_u64(0, 0);
    uint64_t hm1 = vapor_hash_mix_u64(UINT64_C(0xCBF29CE484222325), UINT64_C(0xDEADBEEFCAFEBABE));
    static const uint8_t msg[] = "VAPOR-M0-BASELINE";
    uint64_t hb = vapor_hash_bytes(msg, sizeof(msg) - 1);
    uint64_t hb_empty = vapor_hash_bytes(msg, 0);
    printf("    \"hashes\": { \"mix_0_0\": \"0x%016" PRIx64 "\", \"mix_deadbeef\": \"0x%016" PRIx64 "\", \"bytes_msg\": \"0x%016" PRIx64 "\", \"bytes_empty\": \"0x%016" PRIx64 "\" },\n",
           hm0, hm1, hb, hb_empty);

    /* Move catalog: all 12 cause moves (1..12) + all 6 cure moves (101..106) */
    static const uint32_t all_move_ids[18] = {
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
        101, 102, 103, 104, 105, 106
    };
    printf("    \"moves\": [\n");
    for (size_t idx = 0; idx < 18; ++idx) {
        uint32_t k = all_move_ids[idx];
        size_t nlen = 0;
        const char *nm = vapor_move_name(k, &nlen);
        uint32_t rt = nm ? vapor_move_from_name(nm, nlen) : 0;
        printf("      {\"id\": %u, \"name\": \"%s\", \"roundtrip\": %u, \"is_cause\": %u, \"is_cure\": %u}%s\n",
               k, nm ? nm : "", rt, vapor_move_is_cause(k), vapor_move_is_cure(k), (idx < 17) ? "," : "");
    }
    printf("    ],\n");
    printf("    \"aliases\": { \"Aromatherapy\": %u, \"aromatherapy\": %u, \"heAlbEll\": %u, \"SANDSTORM\": %u, \"unknown\": %u },\n",
           vapor_move_from_name("Aromatherapy", 12),
           vapor_move_from_name("aromatherapy", 12),
           vapor_move_from_name("heAlbEll", 8),
           vapor_move_from_name("SANDSTORM", 9),
           vapor_move_from_name("NotAMove", 8));

    /* Derived move seeds from TOML */
    static const char toml_src[] =
        "[vapor]\nname = \"vec\"\nseed = 42\nsteps = 10\nstep_ms = 1\n"
        "[[move]]\nat_step = 1\nname = \"Smokescreen\"\nintensity = 25\n"
        "[[move]]\nat_step = 2\nname = \"Aromatherapy\"\n"
        "[[move]]\nat_step = 3\nname = \"TrickRoom\"\nskew_ns = -5000\n";
    vapor_scenario_config_t cfg;
    vapor_move_t pmoves[4];
    int32_t prc = vapor_scenario_parse_toml(toml_src, strlen(toml_src), &cfg, pmoves, 4);
    printf("    \"derived_move_seeds\": { \"parse_rc\": %d, \"count\": %u, \"seeds\": [", prc, cfg.move_count);
    for (uint32_t i = 0; i < cfg.move_count; ++i) {
        printf("%s\"0x%016" PRIx64 "\"", i ? ", " : "", pmoves[i].move_seed);
    }
    printf("], \"trick_room_skew_ns\": %" PRId64 " },\n", pmoves[2].param_i64);

    /* Identical (at_step, order_idx) tie-breaking */
    vapor_engine_t eng;
    vapor_capability_t caps[2];
    vapor_event_t evs[16];
    order_rec_t rec;
    memset(&rec, 0, sizeof(rec));
    vapor_engine_init(&eng, caps, 2, evs, 16);
    vapor_capability_t c;
    memset(&c, 0, sizeof(c));
    c.id = 100;
    c.kind = VAPOR_CAP_KIND_CUSTOM;
    c.user_ctx = (uint64_t)(uintptr_t)&rec;
    c.apply_move_fn = (uint64_t)(uintptr_t)order_apply_move;
    c.reset_fn = (uint64_t)(uintptr_t)order_reset;
    vapor_engine_register_cap(&eng, &c);

    vapor_move_t sm[4];
    for (uint32_t i = 0; i < 4; ++i) {
        init_move(&sm[i], VAPOR_MOVE_SMOKESCREEN, 2, 100);
        sm[i].order_idx = (i < 2) ? 5u : 1u; /* idx 2,3 share order_idx=1; idx 0,1 share order_idx=5 */
        sm[i].param_u32 = 100u + i;
    }
    vapor_run_opts_t opts = { .seed = 7, .step_dt_ns = 1000000ULL, .steps = 4, ._pad = 0 };
    vapor_result_t res;
    vapor_engine_run_steps(&eng, &opts, sm, 4, &res);
    printf("    \"identical_step_order_tiebreak\": { \"applied_param_u32\": [");
    for (uint32_t i = 0; i < rec.count; ++i) {
        printf("%s%u", i ? ", " : "", rec.order[i]);
    }
    printf("], \"trace_hash\": \"0x%016" PRIx64 "\" }\n", res.trace_hash);

    printf("  },\n");
}

/* ============================================================================
 * 3. Step Boundary Characterization
 * ============================================================================ */

typedef struct {
    int32_t fail_at_step;
    int32_t code;
} fail_cap_t;

static int32_t VAPOR_ABI fail_check_inv(vapor_engine_t *eng, vapor_capability_t *cap) {
    fail_cap_t *f = (fail_cap_t *)(uintptr_t)cap->user_ctx;
    if ((int32_t)eng->cur_step == f->fail_at_step) return f->code;
    return 0;
}

static int32_t VAPOR_ABI final_drain_step(vapor_engine_t *eng, vapor_capability_t *cap, uint64_t now_ns) {
    (void)cap;
    (void)now_ns;
    if (eng->cur_step == 0) {
        vapor_event_t ev;
        memset(&ev, 0, sizeof(ev));
        ev.kind = VAPOR_EVENT_KIND_CUSTOM;
        /* Schedule one zero-delay event and one exact final-drain event at steps * step_dt_ns (5ms) */
        vapor_engine_schedule_event(eng, 0, &ev);
        vapor_engine_schedule_event(eng, 5000000ULL, &ev);
    }
    return 0;
}

static void emit_boundaries_json(void) {
    printf("  \"boundaries\": {\n");

    vapor_engine_t eng;
    vapor_capability_t caps[4];
    vapor_event_t evs[32];
    vapor_result_t res;

    /* 1. Zero steps */
    vapor_engine_init(&eng, caps, 4, evs, 32);
    vapor_run_opts_t opts0 = { .seed = 1, .step_dt_ns = 1000000ULL, .steps = 0, ._pad = 0 };
    vapor_engine_run_steps(&eng, &opts0, NULL, 0, &res);
    printf("    \"zero_steps\": { \"passed\": %u, \"steps_run\": %u, \"final_now_ns\": %" PRIu64 ", \"trace_hash\": \"0x%016" PRIx64 "\" },\n",
           res.passed, res.steps_run, res.final_now_ns, res.trace_hash);

    /* 2. Simultaneous expiry and replacement */
    vapor_net_t net;
    vapor_net_node_t nn[2];
    vapor_net_packet_t np[8];
    vapor_engine_init(&eng, caps, 4, evs, 32);
    vapor_net_init(&net, nn, 2, np, 8);
    vapor_engine_register_net(&eng, 1, &net);
    vapor_move_t rep_moves[2];
    init_move(&rep_moves[0], VAPOR_MOVE_SMOKESCREEN, 1, 0);
    rep_moves[0].duration_steps = 3;
    rep_moves[0].intensity_pct = 40;
    init_move(&rep_moves[1], VAPOR_MOVE_SMOKESCREEN, 4, 0); /* step 1 + 3 = 4 exact expiry step */
    rep_moves[1].duration_steps = 5;
    rep_moves[1].intensity_pct = 80;
    vapor_run_opts_t opts_rep = { .seed = 9, .step_dt_ns = 1000000ULL, .steps = 6, ._pad = 0 };
    vapor_engine_run_steps(&eng, &opts_rep, rep_moves, 2, &res);
    printf("    \"expiry_and_replacement\": { \"passed\": %u, \"final_drop_pct\": %u, \"events_processed\": %u, \"trace_hash\": \"0x%016" PRIx64 "\" },\n",
           res.passed, net.drop_pct, res.events_processed, res.trace_hash);

    /* 3. Zero-delay event & final drain (scheduled during step 0 so run_steps reset doesn't clear it) */
    vapor_engine_init(&eng, caps, 4, evs, 32);
    vapor_capability_t cfd;
    memset(&cfd, 0, sizeof(cfd));
    cfd.id = 250; cfd.kind = VAPOR_CAP_KIND_CUSTOM;
    cfd.step_fn = (uint64_t)(uintptr_t)final_drain_step;
    vapor_engine_register_cap(&eng, &cfd);
    vapor_event_t zev;
    memset(&zev, 0, sizeof(zev));
    zev.kind = VAPOR_EVENT_KIND_CUSTOM;
    int32_t sch0 = vapor_engine_schedule_event(&eng, 0, &zev);
    uint64_t peek0 = vapor_engine_peek_ns(&eng);
    vapor_event_t popped;
    uint32_t pop0 = vapor_engine_pop_event(&eng, &popped);
    vapor_run_opts_t opts_ev = { .seed = 11, .step_dt_ns = 1000000ULL, .steps = 5, ._pad = 0 };
    vapor_engine_run_steps(&eng, &opts_ev, NULL, 0, &res);
    printf("    \"zero_delay_and_final_drain\": { \"sch0\": %d, \"peek0\": %" PRIu64 ", \"pop0\": %u, \"events_processed\": %u, \"final_now_ns\": %" PRIu64 ", \"trace_hash\": \"0x%016" PRIx64 "\" },\n",
           sch0, peek0, pop0, res.events_processed, res.final_now_ns, res.trace_hash);

    /* 4. Saturated time */
    vapor_engine_init(&eng, caps, 4, evs, 32);
    vapor_run_opts_t opts_sat = { .seed = 13, .step_dt_ns = UINT64_MAX / 2ULL + 10ULL, .steps = 4, ._pad = 0 };
    vapor_engine_run_steps(&eng, &opts_sat, NULL, 0, &res);
    printf("    \"saturated_time\": { \"passed\": %u, \"steps_run\": %u, \"final_now_ns\": \"0x%016" PRIx64 "\", \"trace_hash\": \"0x%016" PRIx64 "\" },\n",
           res.passed, res.steps_run, res.final_now_ns, res.trace_hash);

    /* 5. First-failure ordering (two caps failing on same step 3) */
    vapor_engine_init(&eng, caps, 4, evs, 32);
    fail_cap_t fc1 = { .fail_at_step = 3, .code = 111 };
    fail_cap_t fc2 = { .fail_at_step = 3, .code = 222 };
    vapor_capability_t c1, c2;
    memset(&c1, 0, sizeof(c1));
    c1.id = 201; c1.kind = VAPOR_CAP_KIND_CUSTOM;
    c1.user_ctx = (uint64_t)(uintptr_t)&fc1;
    c1.check_inv_fn = (uint64_t)(uintptr_t)fail_check_inv;
    memset(&c2, 0, sizeof(c2));
    c2.id = 202; c2.kind = VAPOR_CAP_KIND_CUSTOM;
    c2.user_ctx = (uint64_t)(uintptr_t)&fc2;
    c2.check_inv_fn = (uint64_t)(uintptr_t)fail_check_inv;
    vapor_engine_register_cap(&eng, &c1);
    vapor_engine_register_cap(&eng, &c2);
    vapor_run_opts_t opts_ff = { .seed = 17, .step_dt_ns = 1000000ULL, .steps = 10, ._pad = 0 };
    vapor_engine_run_steps(&eng, &opts_ff, NULL, 0, &res);
    printf("    \"first_failure_order\": { \"passed\": %u, \"fail_kind\": %u, \"fail_cap_id\": %u, \"fail_inv_code\": %d, \"fail_step\": %u, \"steps_run\": %u, \"trace_hash\": \"0x%016" PRIx64 "\" },\n",
           res.passed, res.fail_kind, res.fail_cap_id, res.fail_inv_code, res.fail_step, res.steps_run, res.trace_hash);

    /* 6. Null callback safety */
    vapor_engine_init(&eng, caps, 4, evs, 32);
    vapor_capability_t cnull;
    memset(&cnull, 0, sizeof(cnull));
    cnull.id = 300; cnull.kind = VAPOR_CAP_KIND_CUSTOM;
    vapor_engine_register_cap(&eng, &cnull);
    vapor_move_t nmv;
    init_move(&nmv, VAPOR_MOVE_SMOKESCREEN, 1, 300);
    vapor_run_opts_t opts_null = { .seed = 19, .step_dt_ns = 1000000ULL, .steps = 3, ._pad = 0 };
    vapor_engine_run_steps(&eng, &opts_null, &nmv, 1, &res);
    printf("    \"null_callbacks\": { \"passed\": %u, \"moves_applied\": %u, \"trace_hash\": \"0x%016" PRIx64 "\" }\n",
           res.passed, res.moves_applied, res.trace_hash);

    printf("  },\n");
}

/* ============================================================================
 * 4. Multi-Seed Sweep (20 seeds)
 * ============================================================================ */

static void emit_sweep_json(void) {
    printf("  \"sweep\": [\n");
    vapor_engine_t eng;
    vapor_capability_t caps[4];
    vapor_event_t evs[64];
    vapor_net_t net;
    vapor_net_node_t nn[4];
    vapor_net_packet_t np[16];
    uint8_t pbuf[512];
    vapor_storage_t sto;
    vapor_storage_entry_t sent[8];
    uint8_t sbuf[512];
    vapor_clock_t clk;
    vapor_clock_node_t cnodes[4];

    for (uint64_t seed = 1000; seed < 1020; ++seed) {
        vapor_engine_init(&eng, caps, 4, evs, 64);
        vapor_net_init(&net, nn, 4, np, 16);
        vapor_net_set_payload_buf(&net, pbuf, sizeof(pbuf));
        vapor_storage_init(&sto, sent, 8, sbuf, sizeof(sbuf));
        vapor_clock_init(&clk, cnodes, 4);
        vapor_engine_register_net(&eng, 1, &net);
        vapor_engine_register_storage(&eng, 2, &sto);
        vapor_engine_register_clock(&eng, 3, &clk);

        vapor_move_t moves[12];
        uint32_t mcnt = vapor_scenario_generate_swarm(seed, 40, 4, moves, 12);
        vapor_run_opts_t opts = { .seed = seed, .step_dt_ns = 1000000ULL, .steps = 40, ._pad = 0 };
        vapor_result_t res;
        vapor_engine_run_steps(&eng, &opts, moves, mcnt, &res);
        printf("    {\"seed\": %" PRIu64 ", \"steps\": %u, \"now_ns\": %" PRIu64 ", \"moves_applied\": %u, \"events\": %u, \"faults\": %" PRIu64 ", \"passed\": %u, \"fail_code\": %d, \"fail_step\": %u, \"trace_hash\": \"0x%016" PRIx64 "\"}%s\n",
               seed, res.steps_run, res.final_now_ns, res.moves_applied, res.events_processed,
               res.faults_injected, res.passed, res.fail_inv_code, res.fail_step, res.trace_hash,
               (seed < 1019) ? "," : "");
    }
    printf("  ],\n");
}

/* ============================================================================
 * 5. Shrinking with Alternate Reachable Failure + Double-Replay
 * ============================================================================ */

typedef struct {
    uint32_t saw_a;
    uint32_t saw_b;
    uint32_t saw_alt;
} shrink_state_t;

static int32_t VAPOR_ABI shrink_reset(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    shrink_state_t *st = (shrink_state_t *)(uintptr_t)cap->user_ctx;
    st->saw_a = 0; st->saw_b = 0; st->saw_alt = 0;
    return 0;
}

static int32_t VAPOR_ABI shrink_apply(vapor_engine_t *eng, vapor_capability_t *cap, const vapor_move_t *mv) {
    (void)eng;
    shrink_state_t *st = (shrink_state_t *)(uintptr_t)cap->user_ctx;
    if (mv->kind == VAPOR_MOVE_WHIRLPOOL && mv->target_node == 1) st->saw_a = 1;
    if (mv->kind == VAPOR_MOVE_WILL_O_WISP && mv->target_node == 2) st->saw_b = 1;
    if (mv->kind == VAPOR_MOVE_DISABLE && mv->target_node == 3) st->saw_alt = 1;
    return 0;
}

static int32_t VAPOR_ABI shrink_check(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    shrink_state_t *st = (shrink_state_t *)(uintptr_t)cap->user_ctx;
    /* Primary failure (777) requires BOTH saw_a and saw_b.
     * Alternate failure (888) triggers if saw_alt is set WITHOUT saw_a (reachable during ddmin!). */
    if (st->saw_a && st->saw_b) return 777;
    if (st->saw_alt && !st->saw_a) return 888;
    return 0;
}

static uint64_t VAPOR_ABI shrink_snap(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    shrink_state_t *st = (shrink_state_t *)(uintptr_t)cap->user_ctx;
    return ((uint64_t)st->saw_a << 2) | ((uint64_t)st->saw_b << 1) | (uint64_t)st->saw_alt;
}

static void emit_shrink_json(void) {
    vapor_engine_t eng;
    vapor_capability_t caps[2];
    vapor_event_t evs[64];
    shrink_state_t st;
    memset(&st, 0, sizeof(st));

    vapor_engine_init(&eng, caps, 2, evs, 64);
    vapor_capability_t c;
    memset(&c, 0, sizeof(c));
    c.id = 400; c.kind = VAPOR_CAP_KIND_CUSTOM;
    c.user_ctx = (uint64_t)(uintptr_t)&st;
    c.reset_fn = (uint64_t)(uintptr_t)shrink_reset;
    c.apply_move_fn = (uint64_t)(uintptr_t)shrink_apply;
    c.check_inv_fn = (uint64_t)(uintptr_t)shrink_check;
    c.snap_hash_fn = (uint64_t)(uintptr_t)shrink_snap;
    vapor_engine_register_cap(&eng, &c);

    vapor_move_t in_moves[24];
    vapor_move_t out_moves[24];
    vapor_move_t scratch[24];
    for (uint32_t i = 0; i < 24; ++i) {
        init_move(&in_moves[i], VAPOR_MOVE_SMOKESCREEN, i + 1, 0);
        in_moves[i].intensity_pct = 10;
        in_moves[i].order_idx = i;
        in_moves[i].move_seed = UINT64_C(1000) + i; /* positive i64 for strict TOML v1.0 */
    }
    /* Embed primary 2-move trigger (idx 5 + idx 18) and alternate 1-move trigger (idx 12) */
    init_move(&in_moves[5], VAPOR_MOVE_WHIRLPOOL, 6, 0);
    in_moves[5].target_node = 1; in_moves[5].param_i64 = 2; in_moves[5].order_idx = 5; in_moves[5].move_seed = 5005;

    init_move(&in_moves[12], VAPOR_MOVE_DISABLE, 13, 0);
    in_moves[12].target_node = 3; in_moves[12].order_idx = 12; in_moves[12].move_seed = 5012;

    init_move(&in_moves[18], VAPOR_MOVE_WILL_O_WISP, 19, 0);
    in_moves[18].target_node = 2; in_moves[18].order_idx = 18; in_moves[18].move_seed = 5018;

    vapor_run_opts_t opts = { .seed = 2026, .step_dt_ns = 1000000ULL, .steps = 30, ._pad = 0 };
    vapor_shrink_plan_t plan;
    memset(&plan, 0, sizeof(plan));
    plan.in_moves = in_moves;
    plan.out_moves = out_moves;
    plan.scratch_moves = scratch;
    plan.in_count = 24;

    vapor_shrink_result_t sres;
    int32_t src = vapor_scenario_shrink(&eng, opts.seed, opts.steps, &plan, &sres);

    vapor_scenario_config_t cfg;
    vapor_scenario_config_init(&cfg);
    memcpy(cfg.name, "m0_shrink_alt", 13);
    cfg.name_len = 13;
    cfg.seed = opts.seed;
    cfg.seeds = 1;
    cfg.steps = opts.steps;
    cfg.step_ms = 1;
    cfg.move_count = sres.shrunk_count;

    char toml_buf[2048];
    size_t tlen = vapor_scenario_format_toml(&cfg, out_moves, sres.shrunk_count, toml_buf, sizeof(toml_buf));

    vapor_scenario_config_t reparsed_cfg;
    vapor_move_t reparsed_moves[24];
    int32_t reparse_rc = vapor_scenario_parse_toml(toml_buf, tlen, &reparsed_cfg, reparsed_moves, 24);

    vapor_result_t r1, r2;
    memset(&r1, 0, sizeof(r1));
    memset(&r2, 0, sizeof(r2));
    if (reparse_rc == VAPOR_OK) {
        vapor_engine_run_steps(&eng, &opts, reparsed_moves, reparsed_cfg.move_count, &r1);
        vapor_engine_run_steps(&eng, &opts, reparsed_moves, reparsed_cfg.move_count, &r2);
    }

    printf("  \"shrink\": {\n");
    printf("    \"shrink_rc\": %d,\n", src);
    printf("    \"original_count\": %u,\n", sres.original_count);
    printf("    \"shrunk_count\": %u,\n", sres.shrunk_count);
    printf("    \"fail_inv_code\": %d,\n", sres.result.fail_inv_code);
    printf("    \"fail_cap_id\": %u,\n", sres.result.fail_cap_id);
    printf("    \"fail_step\": %u,\n", sres.result.fail_step);
    printf("    \"shrunk_trace_hash\": \"0x%016" PRIx64 "\",\n", sres.result.trace_hash);
    printf("    \"reparse_rc\": %d,\n", reparse_rc);
    printf("    \"replay1_hash\": \"0x%016" PRIx64 "\",\n", r1.trace_hash);
    printf("    \"replay2_hash\": \"0x%016" PRIx64 "\",\n", r2.trace_hash);
    printf("    \"double_replay_match\": %s,\n",
           (reparse_rc == VAPOR_OK && r1.trace_hash == sres.result.trace_hash && r2.trace_hash == r1.trace_hash && r1.fail_inv_code == 777) ? "true" : "false");
    printf("    \"minimized_toml\": ");
    print_json_escaped(toml_buf, tlen);
    printf("\n  }\n");
}

int main(void) {
    printf("{\n");
    emit_abi_json();
    emit_vectors_json();
    emit_boundaries_json();
    emit_sweep_json();
    emit_shrink_json();
    printf("}\n");
    return 0;
}
