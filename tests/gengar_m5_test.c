/* tests/gengar_m5_test.c — Comprehensive Gengar M5 C ABI Test Suite
 * Tests T1..T8: Coverage v2, Choice Points, Scenario Generator/Mutator,
 * Exploration Strategies & Limits, Persist/Resume Equivalence, Pruning vs Exhaustive
 * & Honest Deduplication, Parallel Worker Equivalence, and M4 Replay Confirmation.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "gengar.h"

static int g_failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        g_failures++; \
        return; \
    } \
} while (0)

/* Small C mirror of examples/interleaving_bank.hydro for C ABI exploration tests */
typedef struct bank_state {
    uint32_t mode;
    uint32_t lock_owner;
    uint32_t steps_done;
    uint32_t fail_inv;
    int64_t  a, b, c;
    uint32_t phase[2];
    int64_t  cached_a[2];
} bank_state_t;

static void bank_init(bank_state_t *st, uint32_t mode) {
    memset(st, 0, sizeof(*st));
    st->mode = mode;
    st->a = 100; st->b = 100; st->c = 0;
}

static uint32_t bank_runnable(const bank_state_t *st, uint32_t out[2]) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < 2; i++) {
        if (st->phase[i] < 3) {
            if (st->mode == 1 && st->phase[i] == 0 && st->lock_owner != 0 && st->lock_owner != i + 1)
                continue;
            out[n++] = i + 1;
        }
    }
    return n;
}

static void bank_step(bank_state_t *st, uint32_t tid) {
    uint32_t idx = tid - 1;
    st->steps_done++;
    if (st->phase[idx] == 0) {
        if (st->mode == 1) st->lock_owner = tid;
        st->cached_a[idx] = st->a;
        if (st->cached_a[idx] < 60) {
            st->phase[idx] = 3;
            if (st->mode == 1 && st->lock_owner == tid) st->lock_owner = 0;
        } else {
            st->phase[idx] = 1;
        }
    } else if (st->phase[idx] == 1) {
        st->a = st->cached_a[idx] - 60;
        st->phase[idx] = 2;
    } else if (st->phase[idx] == 2) {
        if (idx == 0) st->b += 60; else st->c += 60;
        st->phase[idx] = 3;
        if (st->mode == 1 && st->lock_owner == tid) st->lock_owner = 0;
    }
    int64_t sum = st->a + st->b + st->c;
    if (sum > 200 || (st->phase[0] == 3 && st->phase[1] == 3 && sum != 200)) {
        st->fail_inv = 3001;
    }
}

static uint64_t bank_hash(const bank_state_t *st) {
    uint64_t h = 0x42414E4B4D355631ULL;
    h ^= (uint64_t)st->a * 0x9E3779B97F4A7C15ULL;
    h ^= (uint64_t)st->b * 0xBF58476D1CE4E5B9ULL;
    h ^= (uint64_t)st->c * 0x94D049BB133111EBULL;
    h ^= ((uint64_t)st->phase[0] << 4) | ((uint64_t)st->phase[1] << 8) | ((uint64_t)st->lock_owner << 12);
    return h;
}

static void eval_bank(uint32_t mode, uint32_t strat, const gengar_frontier_item_t *it, gengar_explore_eval_out_t *ev) {
    memset(ev, 0, sizeof(*ev));
    bank_state_t st;
    bank_init(&st, mode);
    uint32_t seq[16];
    uint32_t seq_len = it->path_len;
    if (strat == GENGAR_EXPLORE_STRAT_SEED_SWEEP || strat == GENGAR_EXPLORE_STRAT_COV_GUIDED) {
        vapor_rng_t r;
        gengar_rng_seed(&r, it->seed);
        for (uint32_t k = 0; k < 6; k++) seq[k] = (uint32_t)(gengar_rng_next_u64(&r) & 1u);
        seq_len = 6;
    } else {
        for (uint32_t k = 0; k < seq_len && k < 16; k++) seq[k] = it->choices[k];
    }
    uint32_t run[2];
    for (uint32_t s = 0; s < seq_len; s++) {
        uint32_t n = bank_runnable(&st, run);
        if (n == 0) break;
        bank_step(&st, run[seq[s] % n]);
        if (st.fail_inv != 0) break;
    }
    uint32_t next_n = (st.fail_inv == 0) ? bank_runnable(&st, run) : 0;
    ev->passed = (st.fail_inv == 0) ? 1u : 0u;
    if (st.fail_inv != 0) {
        ev->fail_kind = VAPOR_FAIL_INVARIANT;
        ev->fail_cap_id = 3001;
        ev->fail_inv_code = st.fail_inv;
    }
    ev->next_choices_count = next_n;
    ev->evidence.step = st.steps_done;
    ev->evidence.live_nodes = next_n;
    ev->evidence.faults = (st.fail_inv != 0) ? 1u : 0u;
    ev->evidence.events = st.steps_done;
    ev->evidence.virtual_time_ns = (uint64_t)st.steps_done * 1000000ULL;
    ev->evidence.snap_hash = bank_hash(&st);
    ev->evidence.app_digest = (uint64_t)st.a ^ ((uint64_t)st.b << 16) ^ ((uint64_t)st.c << 32);
}

/* ============================================================================
 * T1: Coverage v2 (4 dimensions, merge, serialize/deserialize, corruption check)
 * ============================================================================ */
static void test_t1_coverage_v2(void) {
    uint64_t sb1[8], tb1[8], ob1[8], ib1[8];
    uint64_t sb2[8], tb2[8], ob2[8], ib2[8];
    gengar_cov_v2_t c1, c2;
    gengar_cov_v2_config_t cfg1 = { sb1, tb1, ob1, ib1, 8, 8, 8, 8 };
    gengar_cov_v2_config_t cfg2 = { sb2, tb2, ob2, ib2, 8, 8, 8, 8 };

    CHECK(gengar_cov_v2_init(&c1, &cfg1) == GENGAR_OK);
    CHECK(gengar_cov_v2_init(&c2, &cfg2) == GENGAR_OK);
    CHECK(c1.schema_version == GENGAR_COV_SCHEMA_V2);

    CHECK(gengar_cov_v2_record_state(&c1, 0x1111ULL) == 1);
    CHECK(gengar_cov_v2_record_state(&c1, 0x1111ULL) == 0);
    CHECK(gengar_cov_v2_record_transition(&c1, 1, 2, 0x1111ULL) == 1);
    CHECK(gengar_cov_v2_record_op(&c1, 1, 2, 0, 0) == 1);
    CHECK(gengar_cov_v2_record_inv(&c1, 3001, -1, 10) == 1);

    CHECK(gengar_cov_v2_record_state(&c2, 0x2222ULL) == 1);
    CHECK(gengar_cov_v2_record_op(&c2, 2, 1, 3, -1) == 1);

    CHECK(gengar_cov_v2_merge(&c1, &c2) == GENGAR_OK);
    CHECK(c1.unique_states == 2);
    CHECK(c1.unique_ops == 2);
    CHECK(c1.unique_invs == 1);
    uint64_t d1 = gengar_cov_v2_digest(&c1);
    CHECK(d1 != 0);

    uint8_t buf[512];
    size_t sz = gengar_cov_v2_serialized_size(&c1);
    size_t written = 0;
    CHECK(sz <= sizeof(buf));
    CHECK(gengar_cov_v2_serialize(&c1, buf, sizeof(buf), &written) == GENGAR_OK);
    CHECK(written == sz);

    gengar_cov_v2_reset(&c2);
    CHECK(gengar_cov_v2_deserialize(&c2, buf, written) == GENGAR_OK);
    CHECK(gengar_cov_v2_digest(&c2) == d1);
    CHECK(c2.unique_states == 2 && c2.unique_ops == 2 && c2.unique_invs == 1);

    /* Corrupt payload -> must reject without mutating c2 */
    buf[written - 1] ^= 0xFF;
    CHECK(gengar_cov_v2_deserialize(&c2, buf, written) == GENGAR_ERR_CORRUPT);
    CHECK(gengar_cov_v2_digest(&c2) == d1);
}

/* ============================================================================
 * T2: Deterministic Choice Points (causal order, tasks, deliveries, log)
 * ============================================================================ */
static void test_t2_choice_points(void) {
    gengar_choice_point_t cp;
    gengar_choice_point_init(&cp, GENGAR_CHOICE_DOMAIN_FAULT, 3, 3000000ULL);
    CHECK(gengar_choice_point_add(&cp, 50, 200, 1, 0) == GENGAR_OK);
    CHECK(gengar_choice_point_add(&cp, 10, 100, 2, 0) == GENGAR_OK);
    CHECK(gengar_choice_point_add(&cp, 5,  100, 3, 0) == GENGAR_OK);
    CHECK(gengar_choice_point_add(&cp, 10, 100, 2, 0) == GENGAR_ERR_DUPLICATE_ID);
    CHECK(cp.count == 3);
    /* Sorted by (causal_key ASC, option_id ASC) */
    CHECK(cp.options[0].option_id == 5 && cp.options[0].causal_key == 100);
    CHECK(cp.options[1].option_id == 10 && cp.options[1].causal_key == 100);
    CHECK(cp.options[2].option_id == 50 && cp.options[2].causal_key == 200);
    CHECK(cp.default_index == 0);

    gengar_choice_record_t recs[8];
    gengar_choice_log_t log;
    gengar_choice_log_init(&log, recs, 8);
    gengar_choice_option_t chosen;
    CHECK(gengar_choice_select(&cp, cp.default_index, &log, &chosen) == GENGAR_OK);
    CHECK(chosen.option_id == 5 && log.len == 1 && recs[0].chosen_option_id == 5);

    /* Enumerate runnable tasks from GengarScheduler */
    gengar_scheduler_t sched;
    gengar_task_t tasks[8];
    gengar_sched_init(&sched, tasks, 8, 50);
    CHECK(gengar_sched_spawn(&sched, 20, 0, 2, 0) == GENGAR_OK);
    CHECK(gengar_sched_spawn(&sched, 10, 0, 1, 0) == GENGAR_OK);
    CHECK(gengar_sched_spawn(&sched, 30, 0, 1, 0) == GENGAR_OK);
    CHECK(gengar_choice_enum_tasks(&sched, 1, 1000, &cp) == GENGAR_OK);
    CHECK(cp.count == 3);
    CHECK(cp.options[0].option_id == 10 && cp.options[1].option_id == 30 && cp.options[2].option_id == 20);

    /* Enumerate head-of-line deliveries from GengarNetV2 (preserves per-link causal order!) */
    gengar_net_v2_t net;
    gengar_net_link_t links[16];
    gengar_net_v2_pkt_t pkts[16];
    uint8_t pbuf[1024];
    gengar_net_v2_buffers_t nbufs;
    memset(&nbufs, 0, sizeof(nbufs));
    nbufs.links = links; nbufs.link_cap = 16;
    nbufs.pkts = pkts; nbufs.pkt_cap = 16;
    nbufs.payload_buf = pbuf; nbufs.payload_cap = sizeof(pbuf);
    nbufs.node_cap = 4; nbufs.cap_id = 1;
    gengar_net_v2_init(&net, &nbufs);
    uint8_t msg[4] = { 1, 2, 3, 4 };
    CHECK(gengar_net_v2_send(&net, 0, 1, msg, 4, 1000) == GENGAR_OK); /* seq 1 on link 0->1 */
    CHECK(gengar_net_v2_send(&net, 0, 1, msg, 4, 1000) == GENGAR_OK); /* seq 2 behind seq 1 on link 0->1 */
    CHECK(gengar_net_v2_send(&net, 2, 3, msg, 4, 1000) == GENGAR_OK); /* seq 3 on independent link 2->3 */
    CHECK(gengar_choice_enum_deliveries(&net, 100000000ULL, 2, &cp) == GENGAR_OK);
    /* Only head-of-line per link: seq 1 (0->1) and seq 3 (2->3), NOT seq 2! */
    CHECK(cp.count == 2);
    CHECK((cp.options[0].option_id == 1 && cp.options[1].option_id == 3) ||
          (cp.options[0].option_id == 3 && cp.options[1].option_id == 1));
}

/* ============================================================================
 * T3: Valid Scenario Generator & Mutator
 * ============================================================================ */
static void test_t3_generator_mutator(void) {
    gengar_gen_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.seed = 0x123456789ABCDEF0ULL;
    cfg.step_dt_ns = 1000000ULL;
    cfg.app_input_seed = 999;
    cfg.node_count = 4;
    cfg.max_steps = 50;
    cfg.cap_mask = (1u << VAPOR_CAP_KIND_NET) | (1u << VAPOR_CAP_KIND_STORAGE) | (1u << VAPOR_CAP_KIND_CLOCK);
    cfg.min_moves = 3;
    cfg.max_moves = 8;

    gengar_gen_scenario_t scn;
    vapor_move_t moves[16];
    gengar_gen_result_t res;
    CHECK(gengar_gen_scenario(&cfg, &scn, moves, 16, &res) == GENGAR_OK);
    CHECK(res.move_count >= 3 && res.move_count <= 8);
    CHECK(gengar_gen_validate_scenario(&scn, moves, res.move_count, cfg.cap_mask) == GENGAR_OK);

    vapor_rng_t rng;
    gengar_rng_seed(&rng, 0xCAFEBABEULL);
    uint32_t mcnt = res.move_count;
    uint32_t applied = 0;
    for (int i = 0; i < 64; i++) {
        int32_t mrc = gengar_gen_mutate_scenario(&scn, moves, &mcnt, 16, &cfg, &rng);
        if (mrc == GENGAR_OK) applied++;
        /* Whether accepted or rejected+rolled back, scenario must ALWAYS remain valid! */
        CHECK(gengar_gen_validate_scenario(&scn, moves, mcnt, cfg.cap_mask) == GENGAR_OK);
    }
    CHECK(applied > 0);
}

/* ============================================================================
 * T4 & T5: Exploration Strategies, Limits, Checkpoint Branching & Persist/Resume
 * ============================================================================ */
static void test_t4_t5_explore_persist_resume(void) {
    /* Uninterrupted run: budget = 64 on buggy model */
    gengar_explorer_t exp_full;
    gengar_frontier_item_t front_full[256];
    gengar_corpus_entry_t corp_full[128];
    uint64_t sb1[16], tb1[16], ob1[16], ib1[16];
    gengar_cov_v2_t cov_full;
    gengar_cov_v2_config_t ccfg1 = { sb1, tb1, ob1, ib1, 16, 16, 16, 16 };
    gengar_cov_v2_init(&cov_full, &ccfg1);

    gengar_explore_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.strategy = GENGAR_EXPLORE_STRAT_SCHED_ENUM;
    cfg.worker_count = 1;
    cfg.max_depth = 8;
    cfg.max_executions = 64;
    cfg.base_seed = 42;
    cfg.branch_factor = 2;

    CHECK(gengar_explore_init(&exp_full, &cfg, front_full, 256, corp_full, 128) == GENGAR_OK);
    gengar_explore_attach_cov(&exp_full, &cov_full);

    gengar_frontier_item_t item;
    gengar_explore_eval_out_t ev;
    uint64_t order_full[64];
    uint32_t n_full = 0;
    while (gengar_explore_next_item(&exp_full, &item) == GENGAR_EXPLORE_NEXT_ITEM) {
        order_full[n_full++] = item.work_id;
        eval_bank(0, cfg.strategy, &item, &ev);
        CHECK(gengar_explore_report_result(&exp_full, &item, &ev) == GENGAR_OK);
    }
    CHECK(exp_full.stats.stop_reason == GENGAR_EXPLORE_STOP_EXHAUSTED);
    CHECK(exp_full.stats.exhaustive_claim == 1);
    CHECK(exp_full.stats.failures_found > 0);

    /* Interrupted run: budget = 20 -> save "GEXP" -> load into fresh explorer -> continue to 64 */
    gengar_explorer_t exp_p1, exp_p2;
    gengar_frontier_item_t front_p1[256], front_p2[256];
    gengar_corpus_entry_t corp_p1[128], corp_p2[128];
    uint64_t sb2[16], tb2[16], ob2[16], ib2[16];
    uint64_t sb3[16], tb3[16], ob3[16], ib3[16];
    gengar_cov_v2_t cov_p1, cov_p2;
    gengar_cov_v2_config_t ccfg2 = { sb2, tb2, ob2, ib2, 16, 16, 16, 16 };
    gengar_cov_v2_config_t ccfg3 = { sb3, tb3, ob3, ib3, 16, 16, 16, 16 };
    gengar_cov_v2_init(&cov_p1, &ccfg2);
    gengar_cov_v2_init(&cov_p2, &ccfg3);

    gengar_explore_config_t cfg_p1 = cfg;
    cfg_p1.max_executions = 20;
    CHECK(gengar_explore_init(&exp_p1, &cfg_p1, front_p1, 256, corp_p1, 128) == GENGAR_OK);
    gengar_explore_attach_cov(&exp_p1, &cov_p1);

    uint64_t order_resumed[64];
    uint32_t n_resumed = 0;
    while (gengar_explore_next_item(&exp_p1, &item) == GENGAR_EXPLORE_NEXT_ITEM) {
        order_resumed[n_resumed++] = item.work_id;
        eval_bank(0, cfg_p1.strategy, &item, &ev);
        CHECK(gengar_explore_report_result(&exp_p1, &item, &ev) == GENGAR_OK);
    }
    CHECK(exp_p1.stats.stop_reason == GENGAR_EXPLORE_STOP_WORK_LIMIT);
    CHECK(exp_p1.stats.exhaustive_claim == 0);
    CHECK(exp_p1.stats.unexplored_frontier > 0);

    uint8_t state_buf[65536];
    size_t saved = 0;
    CHECK(gengar_explore_state_save(&exp_p1, state_buf, sizeof(state_buf), &saved) == GENGAR_OK);
    CHECK(saved == gengar_explore_state_serialized_size(&exp_p1));

    CHECK(gengar_explore_init(&exp_p2, &cfg, front_p2, 256, corp_p2, 128) == GENGAR_OK);
    gengar_explore_attach_cov(&exp_p2, &cov_p2);
    CHECK(gengar_explore_state_load(&exp_p2, state_buf, saved) == GENGAR_OK);
    /* Corrupt copy rejected */
    state_buf[saved - 1] ^= 0x01;
    CHECK(gengar_explore_state_load(&exp_p2, state_buf, saved) == GENGAR_ERR_CORRUPT);

    exp_p2.cfg.max_executions = 64;
    exp_p2.stats.stop_reason = GENGAR_EXPLORE_STOP_RUNNING;
    while (gengar_explore_next_item(&exp_p2, &item) == GENGAR_EXPLORE_NEXT_ITEM) {
        order_resumed[n_resumed++] = item.work_id;
        eval_bank(0, exp_p2.cfg.strategy, &item, &ev);
        CHECK(gengar_explore_report_result(&exp_p2, &item, &ev) == GENGAR_OK);
    }

    /* Exact equivalence: same choice sequence, executions, failures, corpus, coverage! */
    CHECK(n_resumed == n_full);
    CHECK(memcmp(order_resumed, order_full, n_full * sizeof(uint64_t)) == 0);
    CHECK(exp_p2.stats.executions == exp_full.stats.executions);
    CHECK(exp_p2.stats.failures_found == exp_full.stats.failures_found);
    CHECK(exp_p2.stats.corpus_count == exp_full.stats.corpus_count);
    CHECK(exp_p2.stats.cov_digest == exp_full.stats.cov_digest);
    CHECK(exp_p2.stats.exhaustive_claim == 1);
}

/* ============================================================================
 * T6: Pruning vs Exhaustive Enumeration & Honest Deduplication
 * ============================================================================ */
static void test_t6_pruning_and_honest_dedup(void) {
    /* Compare exhaustive (PRUNE_NONE) vs exact-evidence pruning (PRUNE_EXACT_EVIDENCE) */
    gengar_explorer_t exp_pruned;
    gengar_frontier_item_t front[256];
    gengar_corpus_entry_t corp[128];
    gengar_state_evidence_t visited[128];
    gengar_explore_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.strategy = GENGAR_EXPLORE_STRAT_SCHED_ENUM;
    cfg.prune_mode = GENGAR_EXPLORE_PRUNE_EXACT_EVIDENCE;
    cfg.worker_count = 1;
    cfg.max_depth = 8;
    cfg.max_executions = 64;
    cfg.base_seed = 42;
    cfg.branch_factor = 2;

    CHECK(gengar_explore_init(&exp_pruned, &cfg, front, 256, corp, 128) == GENGAR_OK);
    gengar_explore_attach_visited(&exp_pruned, visited, 128);

    gengar_frontier_item_t item;
    gengar_explore_eval_out_t ev;
    while (gengar_explore_next_item(&exp_pruned, &item) == GENGAR_EXPLORE_NEXT_ITEM) {
        eval_bank(0, cfg.strategy, &item, &ev);
        CHECK(gengar_explore_report_result(&exp_pruned, &item, &ev) == GENGAR_OK);
    }
    /* Pruning reduces executions and finds the bug, AND honestly clears exhaustive_claim! */
    CHECK(exp_pruned.stats.pruned_count > 0);
    CHECK(exp_pruned.stats.failures_found > 0);
    CHECK(exp_pruned.stats.exhaustive_claim == 0);

    /* Honest deduplication: same snap_hash with different app_digest must NOT collide as equal! */
    gengar_state_evidence_t e1, e2;
    memset(&e1, 0, sizeof(e1));
    memset(&e2, 0, sizeof(e2));
    e1.snap_hash = 0xDEADBEEFULL; e1.app_digest = 1;
    e2.snap_hash = 0xDEADBEEFULL; e2.app_digest = 2;
    CHECK(gengar_explore_evidence_eq(&e1, &e2) == 0);
    e2.app_digest = 1;
    CHECK(gengar_explore_evidence_eq(&e1, &e2) == 1);
}

/* ============================================================================
 * T7: Parallel Worker Partitioning & Canonical Merge Equivalence (1 vs 4 workers)
 * ============================================================================ */
static void test_t7_parallel_workers(void) {
    /* Seed sweep over 32 seeds: 1 worker vs 4 workers must match identically! */
    gengar_explorer_t single, merged, worker;
    gengar_frontier_item_t f1[64], fm[64], fw[64];
    gengar_corpus_entry_t c1[64], cm[64], cw[64];
    uint64_t sb1[16], tb1[16], ob1[16], ib1[16];
    uint64_t sbm[16], tbm[16], obm[16], ibm[16];
    uint64_t sbw[16], tbw[16], obw[16], ibw[16];
    gengar_cov_v2_t cov1, covm, covw;
    gengar_cov_v2_config_t cc1 = { sb1, tb1, ob1, ib1, 16, 16, 16, 16 };
    gengar_cov_v2_config_t ccm = { sbm, tbm, obm, ibm, 16, 16, 16, 16 };
    gengar_cov_v2_config_t ccw = { sbw, tbw, obw, ibw, 16, 16, 16, 16 };

    gengar_cov_v2_init(&cov1, &cc1);
    gengar_explore_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.strategy = GENGAR_EXPLORE_STRAT_SEED_SWEEP;
    cfg.worker_count = 1;
    cfg.max_executions = 32;
    cfg.total_work = 32;
    cfg.base_seed = 1000;

    CHECK(gengar_explore_init(&single, &cfg, f1, 64, c1, 64) == GENGAR_OK);
    gengar_explore_attach_cov(&single, &cov1);
    gengar_frontier_item_t item;
    gengar_explore_eval_out_t ev;
    while (gengar_explore_next_item(&single, &item) == GENGAR_EXPLORE_NEXT_ITEM) {
        eval_bank(0, cfg.strategy, &item, &ev);
        gengar_explore_report_result(&single, &item, &ev);
    }
    gengar_explore_sort_corpus(&single);

    /* 4 parallel workers */
    gengar_cov_v2_init(&covm, &ccm);
    CHECK(gengar_explore_init(&merged, &cfg, fm, 64, cm, 64) == GENGAR_OK);
    gengar_explore_attach_cov(&merged, &covm);
    merged.stats.exhaustive_claim = 1;

    for (uint32_t w = 0; w < 4; w++) {
        gengar_cov_v2_init(&covw, &ccw);
        gengar_explore_config_t wcfg = cfg;
        wcfg.worker_id = w;
        wcfg.worker_count = 4;
        CHECK(gengar_explore_init(&worker, &wcfg, fw, 64, cw, 64) == GENGAR_OK);
        gengar_explore_attach_cov(&worker, &covw);
        while (gengar_explore_next_item(&worker, &item) == GENGAR_EXPLORE_NEXT_ITEM) {
            eval_bank(0, wcfg.strategy, &item, &ev);
            gengar_explore_report_result(&worker, &item, &ev);
        }
        CHECK(gengar_explore_merge_results(&merged, &worker) == GENGAR_OK);
    }

    CHECK(merged.stats.executions == single.stats.executions);
    CHECK(merged.stats.failures_found == single.stats.failures_found);
    CHECK(merged.stats.cov_digest == single.stats.cov_digest);
    CHECK(merged.corpus_len == single.corpus_len);
    for (uint32_t i = 0; i < single.corpus_len; i++) {
        CHECK(merged.corpus[i].fail_inv_code == single.corpus[i].fail_inv_code);
        CHECK(gengar_explore_evidence_eq(&merged.corpus[i].evidence, &single.corpus[i].evidence) == 1);
    }
}

/* ============================================================================
 * T8: M4 Replay Confirmation & Divergent Classification
 * ============================================================================ */
static void test_t8_confirm_and_divergent(void) {
    gengar_explorer_t exp;
    gengar_frontier_item_t front[8];
    gengar_corpus_entry_t corp[8];
    gengar_explore_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.strategy = GENGAR_EXPLORE_STRAT_SEED_SWEEP;
    cfg.worker_count = 1;
    cfg.max_executions = 4;
    cfg.total_work = 4;
    CHECK(gengar_explore_init(&exp, &cfg, front, 8, corp, 8) == GENGAR_OK);

    gengar_corpus_entry_t e_ok, e_div;
    memset(&e_ok, 0, sizeof(e_ok));
    e_ok.fail_kind = VAPOR_FAIL_INVARIANT;
    e_ok.fail_cap_id = 3001;
    e_ok.fail_inv_code = 3001;
    e_ok.evidence.snap_hash = 0xAABBCCDDULL;
    e_div = e_ok;

    gengar_confirm_replay_t rep_match = { 0, VAPOR_FAIL_INVARIANT, 3001, 3001, 0xAABBCCDDULL };
    gengar_confirm_replay_t rep_diff  = { 0, VAPOR_FAIL_INVARIANT, 3001, 3001, 0x11223344ULL };

    CHECK(gengar_explore_confirm_failure(&exp, &e_ok, &rep_match) == GENGAR_OK);
    CHECK(e_ok.confirm_status == GENGAR_EXPLORE_FAIL_CONFIRMED);
    CHECK(exp.stats.failures_confirmed == 1);

    CHECK(gengar_explore_confirm_failure(&exp, &e_div, &rep_diff) == GENGAR_ERR_DIVERGENCE);
    CHECK(e_div.confirm_status == GENGAR_EXPLORE_FAIL_DIVERGENT);
    CHECK(exp.stats.failures_divergent == 1);
}

int main(void) {
    test_t1_coverage_v2();
    test_t2_choice_points();
    test_t3_generator_mutator();
    test_t4_t5_explore_persist_resume();
    test_t6_pruning_and_honest_dedup();
    test_t7_parallel_workers();
    test_t8_confirm_and_divergent();

    if (g_failures != 0) {
        fprintf(stderr, "GENGAR M5 TEST FAILED (%d failures)\n", g_failures);
        return 1;
    }
    printf("GENGAR_M5_TESTS_PASS (T1..T8)\n");
    return 0;
}
