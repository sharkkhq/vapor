/* examples/c_explore_example.c — Static/Shared C Example for Gengar M5
 * Verifies callback lifetime, caller-owned handle ownership, and deterministic
 * kernel/capability reset across repeated exploration episodes.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "gengar.h"

typedef struct app_state {
    uint64_t ticks;
    uint64_t resets;
    uint64_t faults;
} app_state_t;

static int32_t app_apply_move(gengar_kernel_t *k, gengar_cap_desc_t *desc, const gengar_move_t *mv) {
    app_state_t *st = (app_state_t *)(uintptr_t)desc->user_ctx;
    (void)mv;
    vapor_rng_t *rng = gengar_kernel_cap_rng(k, desc->id);
    st->faults += 1u + (rng ? (gengar_rng_next_u64(rng) & 1u) : 0u);
    return GENGAR_OK;
}

static int32_t app_step(gengar_kernel_t *k, gengar_cap_desc_t *desc, uint64_t now_ns) {
    app_state_t *st = (app_state_t *)(uintptr_t)desc->user_ctx;
    (void)k; (void)now_ns;
    st->ticks += 1u;
    return GENGAR_OK;
}

static int32_t app_check_inv(gengar_kernel_t *k, gengar_cap_desc_t *desc) {
    const app_state_t *st = (const app_state_t *)(uintptr_t)desc->user_ctx;
    (void)k;
    return (st->ticks <= 1000u) ? 0 : 9001;
}

static uint64_t app_snap_hash(gengar_kernel_t *k, gengar_cap_desc_t *desc) {
    const app_state_t *st = (const app_state_t *)(uintptr_t)desc->user_ctx;
    (void)k;
    return (st->ticks * 0x9E3779B97F4A7C15ULL) ^ (st->faults * 0xBF58476D1CE4E5B9ULL);
}

static int32_t app_reset(gengar_kernel_t *k, gengar_cap_desc_t *desc) {
    app_state_t *st = (app_state_t *)(uintptr_t)desc->user_ctx;
    (void)k;
    st->ticks = 0;
    st->faults = 0;
    st->resets += 1u;
    return GENGAR_OK;
}

int main(void) {
    /* Caller owns every buffer and callback context for the full kernel lifetime. */
    gengar_kernel_t k;
    gengar_cap_slot_t cap_slots[4];
    gengar_event_slot_t ev_slots[32];
    uint32_t heap_idx[32];
    gengar_fault_scope_t scopes[16];
    app_state_t app;
    memset(&app, 0, sizeof(app));

    gengar_kernel_buffers_t bufs;
    memset(&bufs, 0, sizeof(bufs));
    bufs.struct_size = sizeof(bufs);
    bufs.abi_version = GENGAR_CAP_ABI_VERSION;
    bufs.caps = cap_slots;
    bufs.cap_cap = 4;
    bufs.event_slots = ev_slots;
    bufs.event_heap = heap_idx;
    bufs.event_cap = 32;
    bufs.faults = scopes;
    bufs.fault_cap = 16;

    if (gengar_kernel_init(&k, &bufs) != GENGAR_OK) {
        fprintf(stderr, "kernel_init failed\n");
        return 1;
    }
    gengar_kernel_set_sim_version(&k, GENGAR_SIM_VERSION_GENGAR_V2);

    gengar_cap_desc_t desc;
    gengar_cap_desc_init(&desc);
    desc.id = 100;
    desc.kind = VAPOR_CAP_KIND_CUSTOM;
    desc.cap_version = 1;
    desc.user_ctx = (uint64_t)(uintptr_t)&app;
    desc.ops_mask = GENGAR_CAP_OP_RESET | GENGAR_CAP_OP_APPLY_MOVE |
                    GENGAR_CAP_OP_STEP | GENGAR_CAP_OP_CHECK_INV | GENGAR_CAP_OP_SNAP_HASH;
    desc.apply_move_fn = (uint64_t)(uintptr_t)app_apply_move;
    desc.step_fn = (uint64_t)(uintptr_t)app_step;
    desc.check_inv_fn = (uint64_t)(uintptr_t)app_check_inv;
    desc.snap_hash_fn = (uint64_t)(uintptr_t)app_snap_hash;
    desc.reset_fn = (uint64_t)(uintptr_t)app_reset;
    if (gengar_kernel_register_cap(&k, &desc) != GENGAR_OK) {
        fprintf(stderr, "register_cap failed\n");
        return 2;
    }

    /* Run 4 repeated episodes with identical seed to verify clean reset & determinism */
    gengar_move_t mv;
    gengar_move_init(&mv);
    mv.kind = VAPOR_MOVE_SMOKESCREEN;
    mv.cap_id = 100;
    mv.at_step = 2;
    mv.intensity_pct = 50;

    uint32_t order_buf[4];
    gengar_run_opts_t opts;
    memset(&opts, 0, sizeof(opts));
    opts.struct_size = sizeof(opts);
    opts.abi_version = GENGAR_CAP_ABI_VERSION;
    opts.seed = 0xC0FFEEULL;
    opts.steps = 8;
    opts.step_dt_ns = 1000000ULL;
    opts.order_buf = order_buf;
    opts.order_cap = 4;

    uint64_t ref_hash = 0;
    for (uint32_t ep = 0; ep < 4; ep++) {
        gengar_result_t res;
        int32_t rc = gengar_kernel_run_steps(&k, &opts, &mv, 1, &res);
        if (rc != GENGAR_OK || res.passed != 1) {
            fprintf(stderr, "episode %u failed rc=%d\n", ep, rc);
            return 3;
        }
        if (ep == 0) {
            ref_hash = res.trace_hash;
        } else if (res.trace_hash != ref_hash) {
            fprintf(stderr, "episode %u non-deterministic hash\n", ep);
            return 4;
        }
    }
    if (app.resets != 4u) {
        fprintf(stderr, "expected 4 resets, got %llu\n", (unsigned long long)app.resets);
        return 5;
    }

    printf("C_EXPLORE_EXAMPLE_OK resets=%llu trace_hash=0x%016llx\n",
           (unsigned long long)app.resets, (unsigned long long)ref_hash);
    return 0;
}
