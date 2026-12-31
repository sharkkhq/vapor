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
        m[i].target_node = 0;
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

static void emit(const char *dir, const char *name, const void *data, size_t len) {
    size_t size = strlen(dir) + strlen(name) + 2;
    char *path = malloc(size);
    CHECK(path);
    snprintf(path, size, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(data, 1, len, f) != len || fclose(f)) {
        perror(path);
        exit(1);
    }
    free(path);
}

enum format { REPLAY, KERNEL, ENV, COVERAGE, EXPLORER };

typedef struct {
    gengar_kernel_t kernel;
    gengar_cap_slot_t caps[2];
    gengar_event_slot_t slots[4];
    uint32_t heap[4];
    gengar_fault_scope_t faults[2];
    uint64_t cursor;
    gengar_sim_env_t env;
    run_t run;
} destination_t;

static void populate(destination_t *d, unsigned seed) {
    memset(d, 0, sizeof(*d));
    gengar_kernel_buffers_t bufs = { .struct_size = sizeof(bufs), .abi_version = GENGAR_CAP_ABI_VERSION,
        .caps = d->caps, .cap_cap = COUNT(d->caps), .event_slots = d->slots,
        .event_heap = d->heap, .event_cap = COUNT(d->heap),
        .faults = d->faults, .fault_cap = COUNT(d->faults) };
    OK(gengar_kernel_init(&d->kernel, &bufs));
    OK(gengar_kernel_set_sim_version(&d->kernel, GENGAR_SIM_VERSION_GENGAR_V2));
    OK(gengar_kernel_reset(&d->kernel, seed));
    gengar_event_t ev = { .cap_id = 1, .kind = VAPOR_EVENT_KIND_NET_DELIVER,
        .src_node = 0, .dst_node = 1, .a0 = seed, .a1 = seed + 1 };
    gengar_event_handle_t ev_handle = 0;
    OK(gengar_kernel_schedule_event(&d->kernel, (uint64_t)(seed + 3) * 1000000ULL, &ev, &ev_handle));
    for (unsigned s = 0; s < seed; ++s) OK(gengar_kernel_step(&d->kernel));
    CHECK(d->kernel.now_ns > 0 && d->kernel.cur_step == seed &&
          d->kernel.event_count == 1 && d->kernel.trace_hash != 0);
    d->cursor = seed;
    gengar_sim_env_init(&d->env, seed);
    gengar_sim_env_set_time(&d->env, seed * 1000000, seed);
    gengar_explore_config_t cfg = config(GENGAR_EXPLORE_STRAT_SCHED_ENUM);
    cfg.prune_mode = GENGAR_EXPLORE_PRUNE_EXACT_EVIDENCE;
    init(&d->run, cfg);
    advance(&d->run, seed, 0);
    CHECK(d->run.exp.corpus_len && d->run.exp.visited_len && d->run.exp.frontier_len);
}

static int load(enum format fmt, destination_t *d, const uint8_t *p, size_t n) {
    gengar_ggr_decode_out_t out = {0};
    switch (fmt) {
    case REPLAY: return gengar_ggr_decode(p, n, &out);
    case KERNEL: return gengar_ckpt_kernel_load(&d->kernel, p, n, &d->cursor);
    case ENV: return gengar_ckpt_env_load(&d->env, p, n);
    case COVERAGE: return gengar_cov_v2_deserialize(&d->run.cov, p, n);
    case EXPLORER: return gengar_explore_state_load(&d->run.exp, p, n);
    }
    abort();
}

/* GGR v1 hashes the header prefix and payload separately. Keep the checksum
 * valid for structural errors so they reach the section parser. */
static void rehash_ggr(uint8_t *p, size_t n) {
    uint64_t h = gengar_hash_mix_u64(0x4747523148415348ULL, gengar_hash_bytes(p, 56));
    h = gengar_hash_mix_u64(h, n - 64);
    h = gengar_hash_mix_u64(h, gengar_hash_bytes(p + 64, n - 64));
    memcpy(p + 56, &h, sizeof(h));
}

static void malformed(enum format fmt, const uint8_t *wire, size_t len) {
    /* Wire offsets, not native struct offsets. GCOV uses word counts for
     * lengths; GEXP stores opaque flags and validates its strategy instead. */
    static const struct {
        const char *magic;
        size_t header, hash, flags, length, count;
    } layout[] = {
        [REPLAY]   = { "GGR\0", 64, 56, 16, 48, 52 },
        [KERNEL]   = { "GCKP", 48, 32, 12, 16, 20 },
        [ENV]      = { "GCKP", 48, 32, 12, 16, 20 },
        [COVERAGE] = { "GCOV", 48, 40, 36, 8, 20 },
        [EXPLORER] = { "GEXP", 216, 208, 8, 204, 192 }
    };
    size_t header = layout[fmt].header;
    CHECK(len > header && !memcmp(wire, layout[fmt].magic, 4));
    destination_t dst, before;
    populate(&dst, 2);
    memcpy(&before, &dst, sizeof(dst));
    uint8_t *bad = malloc(2 * len);
    CHECK(bad);
    vapor_rng_t rng;
    gengar_rng_seed(&rng, 0x475247 + fmt);
    for (unsigned i = 0; i < 256 * scale; ++i) {
        size_t n = len;
        memcpy(bad, wire, n);
        uint64_t r = gengar_rng_next_u64(&rng);
        uint8_t bit = 1u << ((r >> 32) & 7);
        switch (i % 10) {
        case 0: bad[r % 4] ^= bit; break;
        case 1: bad[4] ^= bit; break;
        case 2: memset(bad + layout[fmt].flags, 0xff, 4); break;
        case 3: memset(bad + layout[fmt].length, 0xff, 4); break;
        case 4:
            memset(bad + layout[fmt].count, 0xff, 4);
            if (fmt == REPLAY) rehash_ggr(bad, n);
            break;
        case 5: bad[layout[fmt].hash + r % 8] ^= bit; break;
        case 6: n = i == 6 ? 0 : i == 16 ? len - 1 : r % len; break;
        case 7: {
            size_t extra = len - header;
            memcpy(bad + n, wire + header, extra);
            n += extra;
            if (fmt == REPLAY) {
                uint32_t payload = n - header;
                uint32_t cnt = 0;
                memcpy(bad + 48, &payload, sizeof(payload));
                memcpy(&cnt, bad + 52, sizeof(cnt));
                cnt *= 2;
                memcpy(bad + 52, &cnt, sizeof(cnt));
                rehash_ggr(bad, n);
            }
            break;
        }
        case 8:
            if (fmt == REPLAY) {
                memset(bad + header + 4, 0xff, 4);
                rehash_ggr(bad, n);
                break;
            }
            /* fall through */
        default: bad[header + r % (len - header)] ^= bit; break;
        }
        int rc = load(fmt, &dst, bad, n);
        if (rc == GENGAR_OK || memcmp(&dst, &before, sizeof(dst))) {
            fprintf(stderr, "%.4s format %d case %u: rc=%d, rejected input must leave state intact\n",
                    layout[fmt].magic, fmt, i, rc);
            exit(1);
        }
    }
    free(bad);
    OK(load(fmt, &dst, wire, len));
    CHECK(fmt == REPLAY || memcmp(&dst, &before, sizeof(dst)));
}

static void state_formats(void) {
    destination_t src, dst;
    populate(&src, 7);
    populate(&dst, 2);
    size_t cap, n;
    OK(gengar_ckpt_kernel_size(&src.kernel, 0, &cap));
    uint8_t *buf = malloc(cap);
    CHECK(buf);
    OK(gengar_ckpt_kernel_save(&src.kernel, src.cursor, buf, cap, &n));
    malformed(KERNEL, buf, n);
    OK(load(KERNEL, &dst, buf, n));
    CHECK(dst.cursor == src.cursor);
    CHECK(dst.kernel.trace_hash == src.kernel.trace_hash);
    CHECK(dst.kernel.now_ns == src.kernel.now_ns && dst.kernel.now_ns > 0);
    CHECK(dst.kernel.cur_step == src.kernel.cur_step && dst.kernel.cur_step > 0);
    CHECK(dst.kernel.event_count == src.kernel.event_count && dst.kernel.event_count > 0);
    free(buf);

    OK(gengar_ckpt_env_size(&src.env, &cap));
    buf = malloc(cap);
    CHECK(buf);
    OK(gengar_ckpt_env_save(&src.env, buf, cap, &n));
    malformed(ENV, buf, n);
    OK(load(ENV, &dst, buf, n));
    CHECK(gengar_sim_env_snap_hash(&src.env) == gengar_sim_env_snap_hash(&dst.env));
    free(buf);

    cap = gengar_cov_v2_serialized_size(&src.run.cov);
    buf = malloc(cap);
    CHECK(buf);
    OK(gengar_cov_v2_serialize(&src.run.cov, buf, cap, &n));
    malformed(COVERAGE, buf, n);
    OK(load(COVERAGE, &dst, buf, n));
    CHECK(!memcmp(src.run.bits, dst.run.bits, sizeof(src.run.bits)));
    free(buf);

    cap = gengar_explore_state_serialized_size(&src.run.exp);
    buf = malloc(cap);
    CHECK(buf);
    OK(gengar_explore_state_save(&src.run.exp, buf, cap, &n));
    malformed(EXPLORER, buf, n);
    free(buf);
}

static void replay(const repro_t *repro, const char *dir) {
    /* Translate the minimized overlap to runnable indices: both reads,
     * then finish the first transfer before committing the stale debit. */
    const unsigned schedule[] = {0, 1, 0, 0, 0, 0};
    gengar_ggr_record_t records[COUNT(schedule)], decoded[COUNT(schedule)];
    gengar_ggr_recorder_t recorder;
    gengar_ggr_recorder_init(&recorder, records, COUNT(records));
    const vapor_result_t *r = &repro->result;
    for (unsigned i = 0; i < COUNT(schedule); ++i) {
        gengar_ggr_record_t rec = { .step = i, .now_ns = i * 1000000,
            .rec_kind = GGR_REC_OP_DECISION, .cap_id = BANK, .node_id = VAPOR_NODE_ALL,
            .op_kind = 4, .action_or_status = schedule[i], .arg0 = i, .digest = r->trace_hash };
        CHECK(gengar_ggr_recorder_emit(&recorder, &rec) == i + 1);
    }
    gengar_ggr_cap_entry_t cap = { BANK, GENGAR_CAP_KIND_SCHEDULER, 1, GENGAR_CAP_ABI_VERSION, 0 };
    gengar_ggr_bundle_t bundle = {
        .hdr = { .artifact_kind = GGR_ARTIFACT_COUNTEREXAMPLE, .seed = 42,
            .sim_version = GENGAR_SIM_VERSION_GENGAR_V2, .steps = r->steps_run, .step_dt_ns = 1000000 },
        .scenario_ptr = repro->toml, .scenario_len = repro->len, .caps_ptr = &cap, .cap_count = 1,
        .decisions_ptr = records, .decision_count = COUNT(records), .has_result = 1,
        .result = { .passed = r->passed, .fail_kind = r->fail_kind, .fail_cap_id = r->fail_cap_id,
            .fail_inv_code = r->fail_inv_code, .fail_step = r->fail_step, .steps_done = COUNT(records),
            .trace_hash = r->trace_hash, .moves_applied = r->moves_applied }
    };
    size_t size = gengar_ggr_encoded_size(&bundle), n;
    uint8_t *wire = malloc(size);
    CHECK(wire);
    OK(gengar_ggr_encode(&bundle, wire, size, &n));
    CHECK(n == size);
    uint8_t scenario_buf[sizeof(repro->toml)];
    gengar_ggr_decode_out_t out = { .decisions_buf = decoded, .decision_cap = COUNT(decoded),
        .scenario_buf = scenario_buf, .scenario_cap = sizeof(scenario_buf) };
    OK(gengar_ggr_decode(wire, n, &out));
    CHECK(out.scenario_len == repro->len && !memcmp(scenario_buf, repro->toml, repro->len));
    CHECK(out.has_result && out.result.trace_hash == r->trace_hash && out.decision_count == COUNT(records));
    gengar_ggr_replayer_t rep;
    gengar_ggr_replayer_init(&rep, decoded, out.decision_count);
    for (unsigned i = 0; i < COUNT(records); ++i) OK(gengar_ggr_replayer_consume(&rep, &records[i]));
    OK(gengar_ggr_replayer_finish(&rep, &out.result, &bundle.result));
    records[1].action_or_status ^= 1;
    gengar_ggr_divergence_t div;
    CHECK(gengar_ggr_compare_traces(decoded, out.decision_count, records, COUNT(records), &div)
          == GENGAR_ERR_DIVERGENCE);
    CHECK(div.record_idx == 1 && div.kind == GGR_DIV_ACTION_MISMATCH);
    uint8_t text[2048];
    size_t used = gengar_ggr_explain_divergence(&div, 1, text, sizeof(text) - 1);
    CHECK(used && used < sizeof(text));
    text[used] = 0;
    CHECK(strstr((char *)text, "\"record_idx\":1,") && strstr((char *)text, "action_mismatch"));
    used = gengar_ggr_explain_timeline(decoded, out.decision_count, &out.result, 1, text, sizeof(text) - 1);
    CHECK(used && used < sizeof(text));
    text[used] = 0;
    CHECK(strstr((char *)text, "\"passed\":0") && strstr((char *)text, "\"fail_inv_code\":3001"));
    malformed(REPLAY, wire, n);
    if (dir) {
        CHECK(mkdir(dir, 0777) == 0 || errno == EEXIST);
        emit(dir, "bank_buggy.toml", repro->toml, repro->len);
        emit(dir, "bank_buggy.ggr", wire, n);
    }
    free(wire);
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
    state_formats();
    replay(&repro, argc == 3 ? argv[2] : NULL);
    puts("H5: GGR, GCKP, GCOV, GEXP and bank canary passed");
    return 0;
}
