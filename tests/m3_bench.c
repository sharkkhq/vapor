/* tests/m3_bench.c — M3 Hook Overhead Benchmark (Disabled vs Pass-Through vs Active) */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "gengar.h"

static uint64_t now_mono_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static int32_t passthrough_hook(uint64_t ctx, const gengar_op_req_t *req, gengar_rng_t *rng, gengar_hook_decision_t *dec) {
    (void)ctx; (void)req; (void)rng;
    dec->action = GENGAR_DECISION_PASS;
    return GENGAR_OK;
}

static int32_t active_delay_hook(uint64_t ctx, const gengar_op_req_t *req, gengar_rng_t *rng, gengar_hook_decision_t *dec) {
    (void)ctx; (void)req;
    dec->action = GENGAR_DECISION_DELAY;
    dec->delay_ns = 100 + (gengar_rng_next_u64(rng) & 63ULL);
    return GENGAR_OK;
}

int main(void) {
    const int ITERS = 500000;
    gengar_hook_entry_t entries[4];
    gengar_policy_t pols[4];
    gengar_hook_registry_t reg;
    gengar_op_req_t req;
    gengar_hook_decision_t dec;
    memset(&req, 0, sizeof(req));
    req.op_kind = GENGAR_OP_NET_SEND;
    req.node_id = 0;

    /* 1. Disabled (no-hook fast path) */
    gengar_hooks_init(&reg, entries, 4, pols, 4, 0xBEEFULL);
    uint64_t t0 = now_mono_ns();
    for (int i = 0; i < ITERS; i++) {
        req.op_id = (uint64_t)i;
        gengar_hooks_eval(&reg, &req, &dec);
    }
    uint64_t dt_disabled = now_mono_ns() - t0;

    /* 2. Pass-through hook */
    gengar_hook_desc_t hd1 = {1, 0, GENGAR_OP_NET_SEND, 0, GENGAR_NODE_ALL, 0, (uint64_t)(uintptr_t)passthrough_hook, 0};
    gengar_hooks_register(&reg, &hd1);
    t0 = now_mono_ns();
    for (int i = 0; i < ITERS; i++) {
        req.op_id = (uint64_t)i;
        gengar_hooks_eval(&reg, &req, &dec);
    }
    uint64_t dt_pass = now_mono_ns() - t0;

    /* 3. Active hook (DELAY + RNG draw) */
    gengar_hooks_set_enabled(&reg, 1, 0);
    gengar_hook_desc_t hd2 = {2, 0, GENGAR_OP_NET_SEND, 0, GENGAR_NODE_ALL, 0, (uint64_t)(uintptr_t)active_delay_hook, 0};
    gengar_hooks_register(&reg, &hd2);
    t0 = now_mono_ns();
    for (int i = 0; i < ITERS; i++) {
        req.op_id = (uint64_t)i;
        gengar_hooks_eval(&reg, &req, &dec);
    }
    uint64_t dt_active = now_mono_ns() - t0;

    printf("M3 Hook Eval Benchmark (%d iters):\n", ITERS);
    printf("  disabled (no-hook): %.2f ns/op\n", (double)dt_disabled / ITERS);
    printf("  pass-through hook:  %.2f ns/op\n", (double)dt_pass / ITERS);
    printf("  active delay+rng:   %.2f ns/op\n", (double)dt_active / ITERS);
    return 0;
}
