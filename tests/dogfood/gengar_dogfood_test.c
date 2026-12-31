/* Gengar-on-Gengar: bounded exploration, reduction, replay and wire contracts. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "gengar.h"

#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); \
} } while (0)
#define OK(x) CHECK((x) == GENGAR_OK)
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

enum { BANK = 3001, MOVES = 5, DEPTH = 3, WORK = 32, WORDS = 16 };
static unsigned scale = 1;

/* A delay in the overlap window lets both transfers read before either debits.
 * The fixed model rechecks the balance under the lock. */
static int32_t transfer(uint64_t fixed, const vapor_scenario_config_t *cfg,
                        const vapor_move_t *moves, uint32_t n, vapor_result_t *r) {
    unsigned delayed = 0, first = 0, second = 0;
    for (uint32_t i = 0; i < n; ++i) {
        const vapor_move_t *m = &moves[i];
        if (m->at_step >= cfg->steps) continue;
        if (m->kind == VAPOR_MOVE_SMOKESCREEN)
            delayed = m->intensity_pct >= 40 && m->intensity_pct <= 60;
        if (m->kind == VAPOR_MOVE_CONFUSE_RAY) first = 1;
        if (m->kind == VAPOR_MOVE_TRICK_ROOM) second = 1;
    }
    unsigned a = 100, b = 100, c = 0;
    unsigned cached = a;
    if (first) { a -= 60; b += 60; }
    if (fixed || !delayed) cached = a;
    if (second && cached >= 60) { a = cached - 60; c += 60; }
    uint64_t h = gengar_hash_mix_u64(0x42414e4b4d355631ULL, fixed);
    h = gengar_hash_mix_u64(h, a);
    h = gengar_hash_mix_u64(h, b);
    h = gengar_hash_mix_u64(h, c);
    h = gengar_hash_mix_u64(h, (3ULL << 32) | 3); /* both tasks done */
    h = gengar_hash_mix_u64(h, (uint64_t)(second && !c) << 32);
    *r = (vapor_result_t){ .passed = a + b + c == 200, .trace_hash = h,
                           .steps_run = cfg->steps, .moves_applied = n };
    if (!r->passed) {
        r->fail_kind = VAPOR_FAIL_INVARIANT;
        r->fail_cap_id = BANK;
        r->fail_inv_code = BANK;
        r->fail_step = 6;
    }
    return GENGAR_OK;
}

static vapor_scenario_config_t scenario(const uint32_t path[DEPTH], vapor_move_t *m) {
    static const unsigned intensity[] = {20, 58, 80};
    vapor_scenario_config_t cfg = { .name = "bank", .name_len = 4, .seed = 42,
        .seeds = 1, .steps = 12, .step_ms = 1, .move_count = MOVES };
    for (unsigned i = 0; i < MOVES; ++i) {
        gengar_move_init(&m[i]);
        m[i].kind = VAPOR_MOVE_SPIKES;
        m[i].at_step = i + 1;
        m[i].move_seed = cfg.seed + i;
        m[i].order_idx = i;
    }
    m[1].kind = VAPOR_MOVE_SMOKESCREEN;
    m[1].intensity_pct = intensity[path[0]];
    if (path[1]) m[2].kind = VAPOR_MOVE_CONFUSE_RAY;
    if (path[2]) m[4].kind = VAPOR_MOVE_TRICK_ROOM;
    return cfg;
}

typedef struct {
    gengar_explorer_t exp;
    gengar_frontier_item_t frontier[WORK];
    gengar_corpus_entry_t corpus[WORK];
    gengar_state_evidence_t visited[WORK];
    gengar_cov_v2_t cov;
    uint64_t bits[4][WORDS];
    unsigned leaves;
} run_t;

static void init_cov(gengar_cov_v2_t *cov, uint64_t bits[4][WORDS]) {
    gengar_cov_v2_config_t cc = { bits[0], bits[1], bits[2], bits[3],
                                  WORDS, WORDS, WORDS, WORDS };
    OK(gengar_cov_v2_init(cov, &cc));
}

static void init(run_t *r, gengar_explore_config_t cfg) {
    memset(r, 0, sizeof(*r));
    init_cov(&r->cov, r->bits);
    OK(gengar_explore_init(&r->exp, &cfg, r->frontier, WORK, r->corpus, WORK));
    gengar_explore_attach_cov(&r->exp, &r->cov);
    gengar_explore_attach_visited(&r->exp, r->visited, WORK);
}

static void evaluate(run_t *r, const gengar_frontier_item_t *it, unsigned fixed) {
    unsigned enumerating = r->exp.cfg.strategy == GENGAR_EXPLORE_STRAT_SCHED_ENUM;
    unsigned depth = enumerating ? it->path_len : DEPTH;
    uint32_t path[DEPTH] = {0};
    vapor_rng_t rng;
    gengar_rng_seed(&rng, it->seed);
    CHECK(depth <= DEPTH);
    for (unsigned i = 0; i < depth; ++i) {
        gengar_choice_point_t cp;
        gengar_choice_option_t opt;
        gengar_choice_point_init(&cp, GENGAR_CHOICE_DOMAIN_FAULT, i, i * 1000000);
        for (unsigned j = 0; j < (i ? 2u : 3u); ++j)
            OK(gengar_choice_point_add(&cp, j + 1, j, j, 0));
        if (enumerating) OK(gengar_choice_select(&cp, it->choices[i], NULL, &opt));
        else OK(gengar_choice_select_prng(&cp, &rng, NULL, &opt));
        path[i] = opt.tag;
    }
    vapor_move_t moves[MOVES];
    vapor_scenario_config_t cfg = scenario(path, moves);
    vapor_result_t res;
    OK(transfer(fixed, &cfg, moves, MOVES, &res));
    if (enumerating && depth == DEPTH) {
        unsigned leaf = 4 * path[0] + 2 * path[1] + path[2];
        CHECK(!(r->leaves & (1u << leaf)));
        r->leaves |= 1u << leaf;
        CHECK(res.passed == (fixed || leaf != 7));
    }
    gengar_explore_eval_out_t ev = { .passed = res.passed, .fail_kind = res.fail_kind,
        .fail_cap_id = res.fail_cap_id, .fail_inv_code = res.fail_inv_code,
        .next_choices_count = depth == DEPTH ? 0 : depth ? 2 : 3,
        .evidence = { .step = depth, .virtual_time_ns = depth * 1000000,
            .snap_hash = res.trace_hash, .faults = path[0] == 1 } };
    /* A pending delay changes future behavior even at identical balances. */
    if (res.passed && ev.evidence.faults)
        ev.evidence.snap_hash = gengar_hash_mix_u64(res.trace_hash, VAPOR_MOVE_SMOKESCREEN);
    /* Sweep novelty is per execution, not relative to a worker's history.
     * Otherwise each partition retains its first hit instead of presenting
     * all equivalent candidates to the canonical representative selector. */
    if (r->exp.cfg.strategy == GENGAR_EXPLORE_STRAT_SEED_SWEEP) {
        gengar_cov_v2_t local;
        uint64_t bits[4][WORDS];
        init_cov(&local, bits);
        ev.cov_new_hits = gengar_cov_v2_record_state(&local, ev.evidence.snap_hash);
        if (!res.passed)
            ev.cov_new_hits += gengar_cov_v2_record_inv(&local, res.fail_inv_code, -1, res.fail_cap_id);
        OK(gengar_cov_v2_merge(&r->cov, &local));
    }
    gengar_cov_v2_record_transition(&r->cov, path[1], path[2], res.trace_hash);
    gengar_cov_v2_record_op(&r->cov, VAPOR_MOVE_SMOKESCREEN, path[0], path[1], path[2]);
    OK(gengar_explore_report_result(&r->exp, it, &ev));
}

static void advance(run_t *r, uint64_t limit, unsigned fixed) {
    while (r->exp.stats.executions < limit) {
        gengar_frontier_item_t it;
        int rc = gengar_explore_next_item(&r->exp, &it);
        if (rc == GENGAR_EXPLORE_DONE) return;
        CHECK(rc == GENGAR_EXPLORE_NEXT_ITEM);
        evaluate(r, &it, fixed);
    }
}

static void equivalent(const run_t *a, const run_t *b) {
    CHECK(a->exp.stats.executions == b->exp.stats.executions);
    CHECK(a->exp.stats.failures_found == b->exp.stats.failures_found);
    CHECK(a->exp.corpus_len == b->exp.corpus_len);
    for (size_t i = 0; i < a->exp.corpus_len * sizeof(*a->corpus); ++i) {
        unsigned x = ((const unsigned char *)a->corpus)[i];
        unsigned y = ((const unsigned char *)b->corpus)[i];
        if (x != y) {
            fprintf(stderr, "strategy %u: corpus byte %zu: %u != %u\n", a->exp.cfg.strategy, i, x, y);
            exit(1);
        }
    }
    CHECK(!memcmp(a->bits, b->bits, sizeof(a->bits)));
}

static void workers(const run_t *full) {
    static const unsigned shuffled[] = {3, 1, 2, 0};
    for (unsigned n = 1; n <= 4; n *= 2) {
        run_t part[4];
        for (unsigned i = 0; i < n; ++i) {
            gengar_explore_config_t cfg = full->exp.cfg;
            cfg.worker_count = n;
            cfg.worker_id = i;
            init(&part[i], cfg);
            advance(&part[i], UINT64_MAX, 0);
        }
        for (unsigned reverse = 0; reverse < 2; ++reverse) {
            run_t merged;
            init(&merged, full->exp.cfg);
            for (unsigned i = 0; i < n; ++i) {
                unsigned id = !reverse ? i : n == 4 ? shuffled[i] : n - i - 1;
                OK(gengar_explore_merge_results(&merged.exp, &part[id].exp));
            }
            equivalent(full, &merged);
        }
    }
}

static void resume(const run_t *full) {
    uint64_t total = full->exp.stats.executions;
    vapor_rng_t rng;
    gengar_rng_seed(&rng, full->exp.cfg.base_seed);
    for (unsigned i = 0; i < 8 * scale; ++i) {
        uint64_t cut = i == 0 ? 0 : i == 1 ? total : gengar_rng_next_u64(&rng) % total;
        run_t first, last;
        init(&first, full->exp.cfg);
        advance(&first, cut, 0);
        CHECK(first.exp.stats.executions == cut);
        size_t len = gengar_explore_state_serialized_size(&first.exp), written;
        uint8_t *data = malloc(len);
        CHECK(data);
        OK(gengar_explore_state_save(&first.exp, data, len, &written));
        CHECK(written == len);
        init(&last, full->exp.cfg);
        OK(gengar_explore_state_load(&last.exp, data, len));
        free(data);
        advance(&last, UINT64_MAX, 0);
        gengar_explore_sort_corpus(&last.exp);
        equivalent(full, &last);
        CHECK(!(first.leaves & last.leaves) && (first.leaves | last.leaves) == full->leaves);
        CHECK(!memcmp(&last.exp.stats, &full->exp.stats, sizeof(last.exp.stats)));
        CHECK(last.exp.visited_len == full->exp.visited_len);
        CHECK(!memcmp(last.visited, full->visited, last.exp.visited_len * sizeof(*last.visited)));
    }
}

static gengar_explore_config_t config(uint32_t strategy) {
    return (gengar_explore_config_t){ .strategy = strategy, .worker_count = 1,
        .base_seed = 42, .total_work = WORK, .branch_factor = 3, .max_depth = DEPTH };
}

static void explore(uint32_t failing[DEPTH]) {
    const unsigned strategies[] = { GENGAR_EXPLORE_STRAT_SEED_SWEEP,
        GENGAR_EXPLORE_STRAT_SCHED_ENUM, GENGAR_EXPLORE_STRAT_COV_GUIDED };
    run_t r;
    for (unsigned i = 0; i < COUNT(strategies); ++i) {
        init(&r, config(strategies[i]));
        advance(&r, UINT64_MAX, 0);
        gengar_explore_sort_corpus(&r.exp);
        CHECK(r.exp.stats.stop_reason == GENGAR_EXPLORE_STOP_EXHAUSTED);
        CHECK(r.exp.stats.exhaustive_claim == (strategies[i] != GENGAR_EXPLORE_STRAT_COV_GUIDED));
        CHECK(r.exp.stats.failures_found > 0);
        resume(&r);
        if (strategies[i] == GENGAR_EXPLORE_STRAT_SEED_SWEEP) {
            CHECK(r.exp.stats.executions == WORK);
            workers(&r);
        } else if (strategies[i] == GENGAR_EXPLORE_STRAT_SCHED_ENUM) {
            /* Independent Cartesian oracle: one overlap among 3 x 2 x 2 leaves. */
            CHECK(r.exp.stats.executions == 1 + 3 + 6 + 12 && r.leaves == (1u << 12) - 1);
            CHECK(r.exp.stats.failures_found == 1);
            const gengar_corpus_entry_t *e = &r.corpus[r.exp.corpus_len - 1];
            CHECK(e->fail_inv_code == BANK && e->path_len == DEPTH);
            memcpy(failing, e->choices, DEPTH * sizeof(*failing));
            CHECK(failing[0] == 1 && failing[1] == 1 && failing[2] == 1);
        } else CHECK(r.exp.stats.executions > WORK);
    }
    gengar_explore_config_t cfg = config(GENGAR_EXPLORE_STRAT_SCHED_ENUM);
    init(&r, cfg);
    advance(&r, UINT64_MAX, 1);
    CHECK(r.exp.stats.exhaustive_claim && !r.exp.stats.failures_found && r.leaves == (1u << 12) - 1);
    cfg.prune_mode = GENGAR_EXPLORE_PRUNE_EXACT_EVIDENCE;
    init(&r, cfg);
    advance(&r, UINT64_MAX, 0);
    CHECK(r.exp.visited_len && r.exp.stats.pruned_count && !r.exp.stats.exhaustive_claim);
    CHECK(r.exp.stats.failures_found == 1);
    gengar_explore_sort_corpus(&r.exp);
    resume(&r);
    cfg.prune_mode = GENGAR_EXPLORE_PRUNE_NONE;
    cfg.max_depth = DEPTH - 1;
    init(&r, cfg);
    advance(&r, UINT64_MAX, 0);
    CHECK(r.exp.truncated && !r.exp.stats.exhaustive_claim);
}

static void oracle(const vapor_result_t *r) {
    CHECK(!r->passed && r->fail_kind == VAPOR_FAIL_INVARIANT);
    CHECK(r->fail_cap_id == BANK && r->fail_inv_code == BANK);
}

typedef struct {
    uint8_t toml[4096];
    size_t len;
    vapor_result_t result;
} repro_t;

static void shrink(const uint32_t path[DEPTH], repro_t *repro) {
    for (unsigned i = 0; i < 2 * scale; ++i) {
        vapor_move_t input[MOVES], output[MOVES], scratch[MOVES];
        vapor_scenario_config_t cfg = scenario(path, input), out;
        input[1].intensity_pct -= i;
        uint32_t order[MOVES];
        gengar_shrink_plan_t plan = { .orig_cfg = &cfg, .out_cfg = &out,
            .in_moves = input, .out_moves = output, .scratch_moves = scratch,
            .order_buf = order, .in_count = MOVES, .eval_fn = (uintptr_t)transfer,
            .flags = GENGAR_SHRINK_FLAG_VERIFY_TWICE };
        gengar_shrink_report_t report = {0};
        OK(gengar_shrink_v2(NULL, &plan, &report));
        oracle(&report.orig_result);
        CHECK(!report.budget_exhausted && report.final_move_count == 3);
        CHECK(report.final_steps < cfg.steps && output[0].intensity_pct < input[1].intensity_pct);
        repro_t candidate;
        OK(gengar_shrink_verify_standalone(NULL, &plan, candidate.toml,
            sizeof(candidate.toml), &candidate.len, &report));
        CHECK(report.verified_twice && candidate.len);
        oracle(&report.final_result);
        vapor_scenario_config_t parsed;
        gengar_scenario_meta_t meta;
        OK(gengar_scenario_parse_toml((char *)candidate.toml, candidate.len, &parsed, &meta, scratch, MOVES));
        OK(transfer(0, &parsed, scratch, parsed.move_count, &candidate.result));
        oracle(&candidate.result);
        CHECK(candidate.result.trace_hash == report.final_trace_hash);
        vapor_result_t fixed;
        OK(transfer(1, &parsed, scratch, parsed.move_count, &fixed));
        CHECK(fixed.passed);
        if (!i) *repro = candidate;
    }
}

int main(int argc, char **argv) {
    const char *budget = getenv("DOGFOOD_BUDGET");
    if (budget && !strcmp(budget, "deep")) scale = 8;
    else CHECK(!budget || !strcmp(budget, "fast"));
    CHECK(argc == 1 || (argc == 3 && !strcmp(argv[1], "--emit-corpus")));
    uint32_t path[DEPTH] = {0};
    repro_t repro = {0};
    explore(path);
    shrink(path, &repro);
    puts("H6: exploration, resume, merge and shrink passed");
    return 0;
}
