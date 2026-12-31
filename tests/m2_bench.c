/* tests/m2_bench.c — M2 Gengar Compiled-Schedule & Idle-Skip vs M0 VAPOR Benchmarks */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "gengar.h"

static uint64_t mono_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

#define REPS 7

static void bench_dense_same_step(void) {
    enum { N_MOVES = 256, STEPS = 20 };
    vapor_move_t moves[N_MOVES];
    uint32_t order_buf[N_MOVES];
    for (uint32_t i = 0; i < N_MOVES; ++i) {
        vapor_move_init(&moves[i]);
        moves[i].kind = (i % 2 == 0) ? VAPOR_MOVE_SMOKESCREEN : VAPOR_MOVE_TRICK_ROOM;
        moves[i].at_step = 5;
        moves[i].order_idx = N_MOVES - i;
        moves[i].intensity_pct = 10;
        moves[i].param_i64 = (int64_t)i * 1000;
    }

    /* Legacy M0 VaporEngine (O(N^2) scan) */
    vapor_engine_t eng;
    vapor_capability_t caps[4];
    vapor_event_t evs[512];
    vapor_net_t net; vapor_net_node_t nn[4]; vapor_net_packet_t np[16];
    vapor_clock_t clk; vapor_clock_node_t cn[4];
    vapor_engine_init(&eng, caps, 4, evs, 512);
    vapor_net_init(&net, nn, 4, np, 16);
    vapor_clock_init(&clk, cn, 4);
    vapor_engine_register_net(&eng, 1, &net);
    vapor_engine_register_clock(&eng, 2, &clk);
    vapor_run_opts_t vopts = { 42, 1000000ULL, STEPS, 0 };
    vapor_result_t vr;

    uint64_t t_m0[REPS];
    for (int r = 0; r < REPS; ++r) {
        uint64_t t0 = mono_ns();
        vapor_engine_run_steps(&eng, &vopts, moves, N_MOVES, &vr);
        t_m0[r] = mono_ns() - t0;
    }

    /* M2 GengarKernel (O(N log N) compile + O(1) cursor, SIM_VERSION_VAPOR_V1 for exact parity) */
    gengar_kernel_t k;
    gengar_cap_slot_t gcaps[4];
    gengar_event_slot_t gevs[512];
    uint32_t gheap[512];
    gengar_fault_scope_t gfaults[32];
    gengar_kernel_buffers_t gbufs = { sizeof(gbufs), GENGAR_CAP_ABI_VERSION, gcaps, 4, 0, gevs, gheap, 512, 0, gfaults, 32, 0 };
    gengar_kernel_init(&k, &gbufs);
    gengar_kernel_set_sim_version(&k, GENGAR_SIM_VERSION_VAPOR_V1);
    gengar_kernel_register_net(&k, 1, &net);
    gengar_kernel_register_clock(&k, 2, &clk);
    gengar_run_opts_t gopts = { sizeof(gopts), GENGAR_CAP_ABI_VERSION, 42, 1000000ULL, STEPS, N_MOVES, order_buf };
    gengar_result_t gr;

    uint64_t t_m2[REPS];
    for (int r = 0; r < REPS; ++r) {
        uint64_t t0 = mono_ns();
        gengar_kernel_run_steps(&k, &gopts, moves, N_MOVES, &gr);
        t_m2[r] = mono_ns() - t0;
    }

    qsort(t_m0, REPS, sizeof(uint64_t), cmp_u64);
    qsort(t_m2, REPS, sizeof(uint64_t), cmp_u64);
    printf("dense_same_step (256 moves @ step 5): M0_median=%" PRIu64 " ns, M2_median=%" PRIu64 " ns, speedup=%.2fx, hash_match=%d\n",
           t_m0[REPS/2], t_m2[REPS/2], (double)t_m0[REPS/2] / (double)(t_m2[REPS/2] ? t_m2[REPS/2] : 1),
           vr.trace_hash == gr.trace_hash);
}

static void bench_sparse_steps(void) {
    enum { STEPS = 10000 };
    vapor_move_t moves[2];
    uint32_t order_buf[2];
    vapor_move_init(&moves[0]); moves[0].kind = VAPOR_MOVE_MIST; moves[0].at_step = 0;
    vapor_move_init(&moves[1]); moves[1].kind = VAPOR_MOVE_MIST; moves[1].at_step = 5000;

    vapor_engine_t eng;
    vapor_capability_t caps[4];
    vapor_event_t evs[32];
    vapor_net_t net; vapor_net_node_t nn[4]; vapor_net_packet_t np[16];
    vapor_clock_t clk; vapor_clock_node_t cn[4];
    vapor_engine_init(&eng, caps, 4, evs, 32);
    vapor_net_init(&net, nn, 4, np, 16);
    vapor_clock_init(&clk, cn, 4);
    vapor_engine_register_net(&eng, 1, &net);
    vapor_engine_register_clock(&eng, 2, &clk);
    vapor_run_opts_t vopts = { 42, 1000000ULL, STEPS, 0 };
    vapor_result_t vr;

    uint64_t t_m0[REPS];
    for (int r = 0; r < REPS; ++r) {
        uint64_t t0 = mono_ns();
        vapor_engine_run_steps(&eng, &vopts, moves, 2, &vr);
        t_m0[r] = mono_ns() - t0;
    }

    gengar_kernel_t k;
    gengar_cap_slot_t gcaps[4];
    gengar_event_slot_t gevs[32];
    uint32_t gheap[32];
    gengar_fault_scope_t gfaults[16];
    gengar_kernel_buffers_t gbufs = { sizeof(gbufs), GENGAR_CAP_ABI_VERSION, gcaps, 4, 0, gevs, gheap, 32, 0, gfaults, 16, 0 };
    gengar_kernel_init(&k, &gbufs);
    gengar_kernel_set_sim_version(&k, GENGAR_SIM_VERSION_GENGAR_V2);
    gengar_kernel_set_event_driven(&k, 1);
    gengar_kernel_register_net(&k, 1, &net);
    gengar_kernel_register_clock(&k, 2, &clk);
    gengar_run_opts_t gopts = { sizeof(gopts), GENGAR_CAP_ABI_VERSION, 42, 1000000ULL, STEPS, 2, order_buf };
    gengar_result_t gr;

    uint64_t t_m2[REPS];
    for (int r = 0; r < REPS; ++r) {
        uint64_t t0 = mono_ns();
        gengar_kernel_run_steps(&k, &gopts, moves, 2, &gr);
        t_m2[r] = mono_ns() - t0;
    }

    qsort(t_m0, REPS, sizeof(uint64_t), cmp_u64);
    qsort(t_m2, REPS, sizeof(uint64_t), cmp_u64);
    printf("sparse_steps (10000 steps, 2 moves): M0_fixed=%" PRIu64 " ns, M2_event_driven=%" PRIu64 " ns, speedup=%.2fx, skipped=%" PRIu64 ", hash_match=%d\n",
           t_m0[REPS/2], t_m2[REPS/2], (double)t_m0[REPS/2] / (double)(t_m2[REPS/2] ? t_m2[REPS/2] : 1),
           k.idle_steps_skipped, vr.trace_hash == gr.trace_hash);
}

int main(void) {
    bench_dense_same_step();
    bench_sparse_steps();
    return 0;
}
