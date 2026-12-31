#include "vapor.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define SEED UINT64_C(0x5641504f5200c5)
#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d: %s failed\n", __func__, __LINE__, #expr); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

enum { WARMUPS = 3, REPS = 15, STEP_NS = 1000000, DRIVER = 99 };

/* Each fixture contains all caller-owned simulation storage. Timing samples,
 * reporting metadata and the library's internal stack are not part of it. */
typedef struct {
    vapor_engine_t engine;
    vapor_run_opts_t opts;
    vapor_result_t result;
} run_t;

typedef struct {
    uint64_t ns, hash;
    size_t bytes;
    uint32_t steps, moves, replays;
} sample_t;

static uint64_t now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static sample_t run_steps(run_t *r, uint32_t steps, const vapor_move_t *moves,
                          uint32_t count, size_t bytes) {
    r->opts = (vapor_run_opts_t){ .seed = SEED, .step_dt_ns = STEP_NS, .steps = steps };
    uint64_t start = now_ns();
    int32_t rc = vapor_engine_run_steps(&r->engine, &r->opts, moves, count, &r->result);
    uint64_t elapsed = now_ns() - start;
    CHECK(rc == VAPOR_OK);
    CHECK(r->result.passed && r->result.steps_run == steps);
    CHECK(r->result.moves_applied == count);
    return (sample_t){ elapsed, r->result.trace_hash, bytes, steps, count, 0 };
}

static sample_t sparse_steps(void) {
    struct {
        run_t run;
        vapor_capability_t caps[3];
        vapor_move_t moves[4];
        vapor_net_t net;
        vapor_net_node_t nodes[2];
        vapor_net_packet_t packets[1];
        uint8_t payload[32];
        vapor_storage_t storage;
        vapor_storage_entry_t entries[1];
        uint8_t data[64];
        vapor_clock_t clock;
        vapor_clock_node_t clocks[2];
    } f = {0};
    vapor_engine_t *eng = &f.run.engine;
    vapor_engine_init(eng, f.caps, COUNT(f.caps), NULL, 0);
    vapor_net_init(&f.net, f.nodes, COUNT(f.nodes), f.packets, COUNT(f.packets));
    vapor_net_set_payload_buf(&f.net, f.payload, sizeof(f.payload));
    vapor_storage_init(&f.storage, f.entries, COUNT(f.entries), f.data, sizeof(f.data));
    vapor_clock_init(&f.clock, f.clocks, COUNT(f.clocks));
    CHECK(vapor_engine_register_net(eng, 1, &f.net) == VAPOR_OK);
    CHECK(vapor_engine_register_storage(eng, 2, &f.storage) == VAPOR_OK);
    CHECK(vapor_engine_register_clock(eng, 3, &f.clock) == VAPOR_OK);
    f.moves[0] = (vapor_move_t){ .kind = VAPOR_MOVE_SMOKESCREEN, .cap_id = 1,
                                 .at_step = 100, .intensity_pct = 30 };
    f.moves[1] = (vapor_move_t){ .kind = VAPOR_MOVE_TRICK_ROOM, .cap_id = 3,
                                 .at_step = 700, .param_i64 = STEP_NS };
    f.moves[2] = (vapor_move_t){ .kind = VAPOR_MOVE_WILL_O_WISP, .cap_id = 2, .at_step = 1300 };
    f.moves[3] = (vapor_move_t){ .kind = VAPOR_MOVE_RECOVER, .cap_id = 2, .at_step = 1900 };
    return run_steps(&f.run, 2000, f.moves, COUNT(f.moves), sizeof(f));
}

static sample_t dense_same_step_moves(void) {
    struct {
        run_t run;
        vapor_move_t moves[64];
    } f = {0};
    vapor_engine_init(&f.run.engine, NULL, 0, NULL, 0);
    for (uint32_t i = 0; i < COUNT(f.moves); ++i) {
        f.moves[i] = (vapor_move_t){ .kind = VAPOR_MOVE_SMOKESCREEN, .at_step = 10,
                                     .order_idx = COUNT(f.moves) - i, .intensity_pct = i + 1 };
    }
    return run_steps(&f.run, 100, f.moves, COUNT(f.moves), sizeof(f));
}

static int32_t VAPOR_ABI enqueue(vapor_engine_t *eng, vapor_capability_t *cap) {
    vapor_event_t *event = (vapor_event_t *)(uintptr_t)cap->user_ctx;
    for (uint32_t i = 0; i < eng->event_cap; ++i) {
        event->a0 = i;
        uint64_t delay = (1 + (i * 73) % 199) * STEP_NS;
        int32_t rc = vapor_engine_schedule_event(eng, delay, event);
        if (rc != VAPOR_OK) return rc;
    }
    return VAPOR_OK;
}

static sample_t pending_events(void) {
    struct {
        run_t run;
        vapor_capability_t caps[1], driver;
        vapor_event_t heap[256], event;
    } f = {0};
    vapor_engine_init(&f.run.engine, f.caps, COUNT(f.caps), f.heap, COUNT(f.heap));
    f.driver.id = DRIVER;
    f.driver.user_ctx = (uintptr_t)&f.event;
    f.driver.reset_fn = (uintptr_t)enqueue;
    CHECK(vapor_engine_register_cap(&f.run.engine, &f.driver) == VAPOR_OK);
    sample_t s = run_steps(&f.run, 200, NULL, 0, sizeof(f));
    CHECK(f.run.result.events_processed == COUNT(f.heap) && !f.run.engine.event_count);
    return s;
}

enum { PACKETS = 128, PAYLOAD = 32 };

typedef struct {
    vapor_net_t net;
    uint8_t message[PAYLOAD];
} sender_t;

static int32_t VAPOR_ABI send_burst(vapor_engine_t *eng, vapor_capability_t *cap, uint64_t now) {
    if (eng->cur_step != 0) return VAPOR_OK;
    sender_t *s = (sender_t *)(uintptr_t)cap->user_ctx;
    for (uint32_t i = 0; i < PACKETS; ++i) {
        s->message[0] = (uint8_t)i;
        int32_t rc = vapor_net_send(&s->net, now, 0, 1, s->message, sizeof(s->message));
        if (rc != VAPOR_OK) return rc;
    }
    return VAPOR_OK;
}

static int32_t VAPOR_ABI deliver(uint64_t ctx, uint64_t route, const uint8_t *data, uint32_t len) {
    (void)ctx;
    (void)route;
    return len == PAYLOAD && data && data[0] < PACKETS ? VAPOR_OK : VAPOR_ERR_INVAL;
}

static sample_t packet_backlog(void) {
    struct {
        run_t run;
        vapor_capability_t caps[2], driver;
        vapor_move_t moves[2];
        sender_t sender;
        vapor_net_node_t nodes[2];
        vapor_net_packet_t packets[2 * PACKETS];
        uint8_t payload[2 * PACKETS * PAYLOAD];
    } f = {0};
    vapor_net_t *net = &f.sender.net;
    vapor_engine_init(&f.run.engine, f.caps, COUNT(f.caps), NULL, 0);
    vapor_net_init(net, f.nodes, COUNT(f.nodes), f.packets, COUNT(f.packets));
    vapor_net_set_payload_buf(net, f.payload, sizeof(f.payload));
    vapor_net_set_base_latency(net, 40 * STEP_NS);
    vapor_net_set_deliver_cb(net, (uintptr_t)deliver, 0);
    CHECK(vapor_engine_register_net(&f.run.engine, 1, net) == VAPOR_OK);
    f.driver.id = DRIVER;
    f.driver.user_ctx = (uintptr_t)&f.sender;
    f.driver.step_fn = (uintptr_t)send_burst;
    CHECK(vapor_engine_register_cap(&f.run.engine, &f.driver) == VAPOR_OK);
    f.moves[0] = (vapor_move_t){ .kind = VAPOR_MOVE_SANDSTORM, .cap_id = 1,
                                 .intensity_pct = 60, .param_i64 = 30 * STEP_NS };
    f.moves[1] = (vapor_move_t){ .kind = VAPOR_MOVE_CONFUSE_RAY, .cap_id = 1, .order_idx = 1,
                                 .intensity_pct = 80, .param_i64 = 50 * STEP_NS };
    sample_t s = run_steps(&f.run, 200, f.moves, COUNT(f.moves), sizeof(f));
    CHECK(net->sent_count == PACKETS && net->duplicated_count && net->dropped_count);
    CHECK(!net->pkt_in_flight && net->delivered_count + net->dropped_count == PACKETS + net->duplicated_count);
    return s;
}

enum { KEYS = 8, VALUE = 32, CYCLES = 10 };

typedef struct {
    vapor_storage_t storage;
    uint8_t value[VALUE];
} writer_t;

static int32_t VAPOR_ABI overwrite(vapor_engine_t *eng, vapor_capability_t *cap, uint64_t now) {
    (void)now;
    writer_t *w = (writer_t *)(uintptr_t)cap->user_ctx;
    if (vapor_storage_is_crashed(&w->storage, 0)) return VAPOR_OK;
    w->value[0] = (uint8_t)eng->cur_step;
    for (uint32_t key = 0; key < KEYS; ++key) {
        w->value[1] = (uint8_t)key;
        int32_t rc = vapor_storage_put(&w->storage, 0, key, w->value, sizeof(w->value));
        if (rc != VAPOR_OK) return rc;
    }
    return vapor_storage_sync(&w->storage, 0);
}

static sample_t storage_compaction(void) {
    struct {
        run_t run;
        vapor_capability_t caps[2], driver;
        vapor_move_t moves[2 * CYCLES];
        writer_t writer;
        vapor_storage_entry_t entries[KEYS];
        /* Room for live volatile and durable slices, but not another generation. */
        uint8_t data[2 * KEYS * VALUE];
    } f = {0};
    vapor_storage_t *st = &f.writer.storage;
    vapor_engine_init(&f.run.engine, f.caps, COUNT(f.caps), NULL, 0);
    vapor_storage_init(st, f.entries, COUNT(f.entries), f.data, sizeof(f.data));
    CHECK(vapor_engine_register_storage(&f.run.engine, 1, st) == VAPOR_OK);
    f.driver.id = DRIVER;
    f.driver.user_ctx = (uintptr_t)&f.writer;
    f.driver.step_fn = (uintptr_t)overwrite;
    CHECK(vapor_engine_register_cap(&f.run.engine, &f.driver) == VAPOR_OK);
    for (uint32_t i = 0; i < CYCLES; ++i) {
        f.moves[2*i] = (vapor_move_t){ .kind = VAPOR_MOVE_WILL_O_WISP, .cap_id = 1, .at_step = 20*i + 18 };
        f.moves[2*i+1] = (vapor_move_t){ .kind = VAPOR_MOVE_RECOVER, .cap_id = 1, .at_step = 20*i + 19 };
    }
    sample_t s = run_steps(&f.run, 200, f.moves, COUNT(f.moves), sizeof(f));
    CHECK(st->crash_count == CYCLES && st->recover_count == CYCLES);
    CHECK(st->sync_count == s.steps - CYCLES && st->write_count == KEYS * st->sync_count);
    return s;
}

typedef struct {
    uint32_t replays, phase;
} bug_t;

static int32_t VAPOR_ABI reset_bug(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    bug_t *bug = (bug_t *)(uintptr_t)cap->user_ctx;
    ++bug->replays;
    bug->phase = 0;
    return VAPOR_OK;
}

static int32_t VAPOR_ABI apply_bug(vapor_engine_t *eng, vapor_capability_t *cap, const vapor_move_t *mv) {
    (void)eng;
    bug_t *bug = (bug_t *)(uintptr_t)cap->user_ctx;
    if (mv->kind == VAPOR_MOVE_WHIRLPOOL) bug->phase = 1;
    if (bug->phase == 1 && mv->kind == VAPOR_MOVE_HEAL_BELL) bug->phase = 2;
    return VAPOR_OK;
}

static int32_t VAPOR_ABI check_bug(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    bug_t *bug = (bug_t *)(uintptr_t)cap->user_ctx;
    return bug->phase == 2 ? 777 : VAPOR_OK;
}

static sample_t shrinking(void) {
    struct {
        vapor_engine_t engine;
        vapor_capability_t caps[1], driver;
        bug_t bug;
        vapor_move_t input[36], output[36], scratch[36];
        vapor_shrink_plan_t plan;
        vapor_shrink_result_t result;
    } f = {0};
    vapor_engine_init(&f.engine, f.caps, COUNT(f.caps), NULL, 0);
    f.driver.id = DRIVER;
    f.driver.user_ctx = (uintptr_t)&f.bug;
    f.driver.reset_fn = (uintptr_t)reset_bug;
    f.driver.apply_move_fn = (uintptr_t)apply_bug;
    f.driver.check_inv_fn = (uintptr_t)check_bug;
    CHECK(vapor_engine_register_cap(&f.engine, &f.driver) == VAPOR_OK);
    for (uint32_t i = 0; i < COUNT(f.input); ++i) {
        f.input[i] = (vapor_move_t){ .kind = VAPOR_MOVE_SMOKESCREEN, .at_step = 2*i,
                                     .order_idx = i, .intensity_pct = i + 1, .move_seed = SEED + i };
    }
    f.input[9].kind = VAPOR_MOVE_WHIRLPOOL;
    f.input[21].kind = VAPOR_MOVE_HEAL_BELL;
    f.plan.in_moves = f.input;
    f.plan.in_count = COUNT(f.input);
    f.plan.out_moves = f.output;
    f.plan.scratch_moves = f.scratch;
    uint64_t start = now_ns();
    int32_t rc = vapor_scenario_shrink(&f.engine, SEED, 80, &f.plan, &f.result);
    uint64_t elapsed = now_ns() - start;
    CHECK(rc == VAPOR_OK && f.bug.replays > 0);
    CHECK(f.result.original_count == COUNT(f.input) && f.result.shrunk_count == 2);
    CHECK(f.output[0].kind == VAPOR_MOVE_WHIRLPOOL && f.output[1].kind == VAPOR_MOVE_HEAL_BELL);
    const vapor_result_t *r = &f.result.result;
    CHECK(!r->passed && r->fail_kind == VAPOR_FAIL_INVARIANT && r->fail_cap_id == DRIVER);
    CHECK(r->fail_inv_code == 777 && r->fail_step == 42);
    return (sample_t){ elapsed, r->trace_hash, sizeof(f), 80, COUNT(f.input), f.bug.replays };
}

static int compare_ns(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static void benchmark(const char *name, sample_t (*run)(void)) {
    uint64_t times[REPS];
    sample_t first = run(), last = first;
    for (int i = 1; i < WARMUPS + REPS; ++i) {
        last = run();
        if (last.hash != first.hash || last.replays != first.replays) {
            fprintf(stderr, "%s: nondeterministic iteration %d\n", name, i + 1);
            exit(EXIT_FAILURE);
        }
        if (i >= WARMUPS) times[i - WARMUPS] = last.ns;
    }
    qsort(times, REPS, sizeof(times[0]), compare_ns);
    /* Nearest-rank quartiles for 15 samples: ranks 4, 8 and 12. */
    uint64_t p25 = times[REPS / 4], median = times[REPS / 2], p75 = times[3 * REPS / 4];
    CHECK(median > 0);
    double rate = (last.replays ? 1.0 : last.steps) * 1e9 / median;
    printf("    \"%s\": {\n", name);
    printf("      \"steps\": %" PRIu32 ", \"moves\": %" PRIu32 ",\n", last.steps, last.moves);
    printf("      \"median_ns\": %" PRIu64 ", \"min_ns\": %" PRIu64 ", \"max_ns\": %" PRIu64 ",\n",
           median, times[0], times[REPS - 1]);
    printf("      \"p25_ns\": %" PRIu64 ", \"p75_ns\": %" PRIu64 ", \"iqr_ns\": %" PRIu64 ",\n",
           p25, p75, p75 - p25);
    printf("      \"ops_per_sec\": %.3f, \"unit\": \"%s/s\",\n", rate, last.replays ? "shrinks" : "steps");
    printf("      \"peak_caller_storage_bytes\": %zu,\n", last.bytes);
    if (last.replays) printf("      \"replay_count\": %" PRIu32 ",\n", last.replays);
    printf("      \"trace_hash\": \"0x%016" PRIx64 "\"\n    }", last.hash);
}

int main(void) {
    static const struct {
        const char *name;
        sample_t (*run)(void);
    } workloads[] = {
        { "sparse_steps", sparse_steps },
        { "dense_same_step_moves", dense_same_step_moves },
        { "pending_events", pending_events },
        { "packet_backlog", packet_backlog },
        { "storage_compaction", storage_compaction },
        { "shrinking", shrinking }
    };
    printf("{\n  \"warmups\": %d, \"repetitions\": %d,\n  \"workloads\": {\n", WARMUPS, REPS);
    for (size_t i = 0; i < COUNT(workloads); ++i) {
        if (i) puts(",");
        benchmark(workloads[i].name, workloads[i].run);
    }
    puts("\n  }\n}");
    return fflush(stdout) == 0 && !ferror(stdout) ? EXIT_SUCCESS : EXIT_FAILURE;
}
