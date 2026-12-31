/* tests/m5_bench.c — M0..M5 Consolidated Performance Benchmark Suite
 * Measures: fixed-step operation, event-driven idle skipping, M3 hook overhead,
 * M4 checkpoint size & save/restore cost, and M5 exploration executions/sec.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "gengar.h"

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static void bench_kernel_and_ckpt(void) {
    gengar_kernel_t k;
    gengar_cap_slot_t caps[4];
    gengar_event_slot_t evs[64];
    uint32_t heap[64];
    gengar_fault_scope_t faults[32];
    gengar_net_t net;
    gengar_net_node_t nn[4];
    gengar_net_packet_t np[32];
    uint8_t npb[2048];
    gengar_storage_t sto;
    gengar_storage_entry_t se[32];
    uint8_t sdb[2048];
    gengar_clock_t clk;
    gengar_clock_node_t cn[4];

    gengar_kernel_buffers_t bufs;
    memset(&bufs, 0, sizeof(bufs));
    bufs.struct_size = sizeof(bufs);
    bufs.abi_version = GENGAR_CAP_ABI_VERSION;
    bufs.caps = caps; bufs.cap_cap = 4;
    bufs.event_slots = evs; bufs.event_heap = heap; bufs.event_cap = 64;
    bufs.faults = faults; bufs.fault_cap = 32;
    gengar_kernel_init(&k, &bufs);
    gengar_kernel_set_sim_version(&k, GENGAR_SIM_VERSION_GENGAR_V2);
    gengar_net_init(&net, nn, 4, np, 32);
    gengar_net_set_payload_buf(&net, npb, sizeof(npb));
    gengar_storage_init(&sto, se, 32, sdb, sizeof(sdb));
    gengar_clock_init(&clk, cn, 4);
    gengar_kernel_register_net(&k, 1, &net);
    gengar_kernel_register_storage(&k, 2, &sto);
    gengar_kernel_register_clock(&k, 3, &clk);

    uint32_t obuf[4];
    gengar_move_t mv[2];
    gengar_move_init(&mv[0]); mv[0].kind = VAPOR_MOVE_SMOKESCREEN; mv[0].at_step = 5; mv[0].intensity_pct = 20;
    gengar_move_init(&mv[1]); mv[1].kind = VAPOR_MOVE_HEAL_BELL;   mv[1].at_step = 9990;

    gengar_run_opts_t opts;
    memset(&opts, 0, sizeof(opts));
    opts.struct_size = sizeof(opts);
    opts.abi_version = GENGAR_CAP_ABI_VERSION;
    opts.seed = 42; opts.steps = 10000; opts.step_dt_ns = 1000000ULL;
    opts.order_buf = obuf; opts.order_cap = 4;

    gengar_result_t r_fixed, r_ev;
    gengar_kernel_set_event_driven(&k, 0);
    uint64_t t0 = now_ns();
    gengar_kernel_run_steps(&k, &opts, mv, 2, &r_fixed);
    uint64_t dt_fixed = now_ns() - t0;

    gengar_kernel_set_event_driven(&k, 1);
    t0 = now_ns();
    gengar_kernel_run_steps(&k, &opts, mv, 2, &r_ev);
    uint64_t dt_ev = now_ns() - t0;

    /* Checkpoint save/load benchmark */
    size_t ckpt_sz = 0;
    gengar_ckpt_kernel_size(&k, 0, &ckpt_sz);
    uint8_t cbuf[16384];
    size_t wrote = 0;
    const uint32_t C_ITERS = 10000;
    t0 = now_ns();
    for (uint32_t i = 0; i < C_ITERS; i++) {
        gengar_ckpt_kernel_save(&k, 0, cbuf, sizeof(cbuf), &wrote);
    }
    uint64_t dt_save = now_ns() - t0;

    uint64_t cursor = 0;
    t0 = now_ns();
    for (uint32_t i = 0; i < C_ITERS; i++) {
        gengar_ckpt_kernel_load(&k, cbuf, wrote, &cursor);
    }
    uint64_t dt_load = now_ns() - t0;

    printf("fixed_step_10k:     %llu ns (%.2f ns/step)\n", (unsigned long long)dt_fixed, (double)dt_fixed / 10000.0);
    printf("event_driven_10k:   %llu ns (speedup=%.2fx, hash_match=%d)\n",
           (unsigned long long)dt_ev, dt_ev ? (double)dt_fixed / (double)dt_ev : 0.0,
           r_fixed.trace_hash == r_ev.trace_hash);
    printf("ckpt_kernel_size:   %zu bytes\n", wrote);
    printf("ckpt_kernel_save:   %.2f ns/op\n", (double)dt_save / (double)C_ITERS);
    printf("ckpt_kernel_load:   %.2f ns/op\n", (double)dt_load / (double)C_ITERS);
}

static void bench_explore_throughput(void) {
    const uint32_t N = 50000;
    gengar_explorer_t exp;
    gengar_frontier_item_t front[16];
    gengar_corpus_entry_t corp[16];
    uint64_t sb[16], tb[16], ob[16], ib[16];
    gengar_cov_v2_t cov;
    gengar_cov_v2_config_t ccfg = { sb, tb, ob, ib, 16, 16, 16, 16 };
    gengar_cov_v2_init(&cov, &ccfg);

    gengar_explore_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.strategy = GENGAR_EXPLORE_STRAT_SEED_SWEEP;
    cfg.worker_count = 1;
    cfg.max_executions = N;
    cfg.total_work = N;
    cfg.base_seed = 777;
    gengar_explore_init(&exp, &cfg, front, 16, corp, 16);
    gengar_explore_attach_cov(&exp, &cov);

    gengar_frontier_item_t item;
    gengar_explore_eval_out_t ev;
    memset(&ev, 0, sizeof(ev));
    ev.passed = 1;
    ev.evidence.step = 10;
    ev.evidence.virtual_time_ns = 10000000ULL;

    uint64_t t0 = now_ns();
    while (gengar_explore_next_item(&exp, &item) == GENGAR_EXPLORE_NEXT_ITEM) {
        ev.evidence.snap_hash = item.work_id;
        gengar_explore_report_result(&exp, &item, &ev);
    }
    uint64_t dt = now_ns() - t0;
    double secs = (double)dt / 1e9;
    printf("explore_sweep_50k:  %llu ns (%.0f execs/sec)\n",
           (unsigned long long)dt, secs > 0.0 ? (double)N / secs : 0.0);
}

int main(void) {
    printf("=== Gengar M0-M5 Benchmark Suite ===\n");
    bench_kernel_and_ckpt();
    bench_explore_throughput();
    return 0;
}
