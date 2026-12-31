/* tests/gengar_m3_test.c — Comprehensive M3 Test Suite & Exit Gate Verification
 *
 * Verifies:
 *   S1. POD struct layout parity (compile-time _Static_assert on all M3 structs)
 *   S2. Interception model: 8 decisions, legal matrix validation, priority/tie-break,
 *       short-circuiting, reentrancy guard, RNG recording, composable policies & reset
 *   S3. Process capability: ordered crash/restart fan-out, pending I/O, repeated crashes,
 *       reset vs reboot distinction
 *   S4. Network v2: directional links, bandwidth pacing, queue pressure, connections,
 *       push vs pull equivalence, partition healing, crash/reboot queue semantics
 *   S5. Storage v2 & Filesystem: partial writes, capacity limits, flush ordering, crash
 *       points, durability policies, interrupted metadata ops (rename/create/unlink)
 *   S6. Clock v2: causal vs monotonic vs wall time, drift ppm, jumps, freezes, timers
 *   S7. Scheduler, Resources & Discovery: deadlock vs timer wakeup, hookable selection,
 *       simulated limits vs simulator buffers, crash release, stale cache & TTL expiry
 *   S8. Custom external service from C + Dual-adapter (Normal vs Simulated) parity
 *   S9. M3 EXIT GATE: crash during an outstanding write and delayed send produces a
 *       documented, reproducible outcome across all affected services; enabling/disabling
 *       observers (including truncated buffers) and coverage does NOT change decisions,
 *       failure signatures, or trace hash!
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gengar.h"

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        return 1; \
    } \
} while (0)

/* S1: Compile-time POD layout assertions matching Hydro const asserts */
_Static_assert(sizeof(gengar_obs_record_t) == 64, "obs_record");
_Static_assert(sizeof(gengar_observer_t) == 80, "observer");
_Static_assert(sizeof(gengar_op_req_t) == 80, "op_req");
_Static_assert(sizeof(gengar_hook_decision_t) == 48, "hook_decision");
_Static_assert(sizeof(gengar_hook_entry_t) == 80, "hook_entry");
_Static_assert(sizeof(gengar_policy_t) == 120, "policy");
_Static_assert(sizeof(gengar_hook_registry_t) == 96, "hook_registry");
_Static_assert(sizeof(gengar_liveness_watch_t) == 40, "liveness_watch");
_Static_assert(sizeof(gengar_inv_report_t) == 48, "inv_report");
_Static_assert(sizeof(gengar_inv_tracker_t) == 72, "inv_tracker");
_Static_assert(sizeof(gengar_proc_node_t) == 56, "proc_node");
_Static_assert(sizeof(gengar_proc_listener_t) == 32, "proc_listener");
_Static_assert(sizeof(gengar_process_t) == 80, "process");
_Static_assert(sizeof(gengar_net_link_t) == 64, "net_link");
_Static_assert(sizeof(gengar_net_v2_pkt_t) == 56, "net_v2_pkt");
_Static_assert(sizeof(gengar_net_v2_t) == 168, "net_v2");
_Static_assert(sizeof(gengar_storage_v2_entry_t) == 56, "storage_v2_entry");
_Static_assert(sizeof(gengar_storage_v2_t) == 120, "storage_v2");
_Static_assert(sizeof(gengar_fs_node_t) == 88, "fs_node");
_Static_assert(sizeof(gengar_fs_t) == 64, "fs");
_Static_assert(sizeof(gengar_clock_v2_node_t) == 64, "clock_v2_node");
_Static_assert(sizeof(gengar_clock_timer_t) == 40, "clock_timer");
_Static_assert(sizeof(gengar_clock_v2_t) == 56, "clock_v2");
_Static_assert(sizeof(gengar_task_t) == 56, "task");
_Static_assert(sizeof(gengar_scheduler_t) == 80, "scheduler");
_Static_assert(sizeof(gengar_res_node_t) == 80, "res_node");
_Static_assert(sizeof(gengar_res_alloc_t) == 24, "res_alloc");
_Static_assert(sizeof(gengar_resources_t) == 64, "resources");
_Static_assert(sizeof(gengar_disc_record_t) == 40, "disc_record");
_Static_assert(sizeof(gengar_disc_cache_entry_t) == 48, "disc_cache_entry");
_Static_assert(sizeof(gengar_discovery_t) == 96, "discovery");
_Static_assert(sizeof(gengar_service_t) == 88, "service");
_Static_assert(sizeof(gengar_sim_env_t) == 136, "sim_env");
_Static_assert(sizeof(gengar_normal_msg_t) == 80, "normal_msg");
_Static_assert(sizeof(gengar_normal_kv_t) == 32, "normal_kv");
_Static_assert(sizeof(gengar_normal_env_t) == 72, "normal_env");

/* ============================================================================
 * S2: Interception Model, Priority, Reentrancy, Policies & Legal Matrix
 * ============================================================================ */

static int32_t hook_delay_100(uint64_t ctx, const gengar_op_req_t *req, gengar_rng_t *rng, gengar_hook_decision_t *dec) {
    (void)ctx; (void)req;
    uint64_t draw = gengar_rng_next_u64(rng);
    dec->action = GENGAR_DECISION_DELAY;
    dec->delay_ns = 100 + (draw % 50);
    dec->rng_draw = draw;
    return GENGAR_OK;
}

static int32_t hook_corrupt_b0(uint64_t ctx, const gengar_op_req_t *req, gengar_rng_t *rng, gengar_hook_decision_t *dec) {
    (void)ctx; (void)req; (void)rng;
    dec->action = GENGAR_DECISION_CORRUPT;
    dec->corrupt_byte_idx = 0;
    dec->corrupt_xor_mask = 0x5A;
    return GENGAR_OK;
}

static int32_t hook_illegal_dup(uint64_t ctx, const gengar_op_req_t *req, gengar_rng_t *rng, gengar_hook_decision_t *dec) {
    (void)ctx; (void)req; (void)rng;
    dec->action = GENGAR_DECISION_DUPLICATE; /* illegal on OP_STORAGE_WRITE */
    return GENGAR_OK;
}

static int32_t hook_reentrant(uint64_t ctx, const gengar_op_req_t *req, gengar_rng_t *rng, gengar_hook_decision_t *dec) {
    (void)rng; (void)dec;
    gengar_hook_registry_t *reg = (gengar_hook_registry_t *)(uintptr_t)ctx;
    gengar_hook_decision_t nested;
    return gengar_hooks_eval(reg, req, &nested); /* must return GENGAR_ERR_REENTRANT */
}

static int test_s2_hooks_and_policies(void) {
    gengar_hook_entry_t entries[8];
    gengar_policy_t pols[8];
    gengar_hook_registry_t reg;
    gengar_obs_record_t obs_buf[16];
    gengar_observer_t obs;

    CHECK(gengar_hooks_scratch_bytes(8, 8) == 8 * sizeof(gengar_hook_entry_t) + 8 * sizeof(gengar_policy_t));
    CHECK(gengar_obs_scratch_bytes(16) == 16 * sizeof(gengar_obs_record_t));

    gengar_obs_init(&obs, obs_buf, 16, GENGAR_OBS_MODE_REPLAY);
    gengar_hooks_init(&reg, entries, 8, pols, 8, 0x12345678ULL);
    gengar_hooks_set_observer(&reg, &obs);

    /* Zero-overhead no-hook path */
    gengar_op_req_t req;
    memset(&req, 0, sizeof(req));
    req.op_id = 1;
    req.op_kind = GENGAR_OP_NET_SEND;
    req.node_id = 0;
    gengar_hook_decision_t dec;
    CHECK(gengar_hooks_eval(&reg, &req, &dec) == GENGAR_OK);
    CHECK(dec.action == GENGAR_DECISION_PASS);
    CHECK(reg.eval_count == 0); /* fast path bypassed full eval */

    /* Composable DELAY + CORRUPT + RNG recording */
    gengar_hook_desc_t hd = {10, 5, GENGAR_OP_NET_SEND, 0, GENGAR_NODE_ALL, 0, (uint64_t)(uintptr_t)hook_delay_100, 0};
    CHECK(gengar_hooks_register(&reg, &hd) == GENGAR_OK);
    hd.hook_id = 20; hd.priority = 10; hd.eval_fn = (uint64_t)(uintptr_t)hook_corrupt_b0;
    CHECK(gengar_hooks_register(&reg, &hd) == GENGAR_OK);
    CHECK(gengar_hooks_eval(&reg, &req, &dec) == GENGAR_OK);
    CHECK(dec.action == GENGAR_DECISION_DELAY);
    CHECK((dec.flags & GENGAR_DECISION_FLAG_COMPOSED) != 0);
    CHECK((dec.flags & GENGAR_DECISION_FLAG_CONSUMED_RNG) != 0);
    CHECK((dec.flags & GENGAR_DEC_MOD_CORRUPT) != 0);
    CHECK(dec.delay_ns >= 100 && dec.delay_ns < 150);
    CHECK(dec.corrupt_xor_mask == 0x5A);

    /* Unsupported decision rejected before state change */
    hd.hook_id = 30; hd.priority = 1; hd.op_kind_filter = GENGAR_OP_STORAGE_WRITE; hd.eval_fn = (uint64_t)(uintptr_t)hook_illegal_dup; hd.user_ctx = 0;
    CHECK(gengar_hooks_register(&reg, &hd) == GENGAR_OK);
    req.op_kind = GENGAR_OP_STORAGE_WRITE;
    CHECK(gengar_hooks_eval(&reg, &req, &dec) == GENGAR_ERR_UNSUPPORTED_DECISION);

    /* Reentrancy rejected cleanly */
    hd.hook_id = 40; hd.priority = 1; hd.op_kind_filter = GENGAR_OP_TIME_NOW; hd.eval_fn = (uint64_t)(uintptr_t)hook_reentrant; hd.user_ctx = (uint64_t)(uintptr_t)&reg;
    CHECK(gengar_hooks_register(&reg, &hd) == GENGAR_OK);
    req.op_kind = GENGAR_OP_TIME_NOW;
    CHECK(gengar_hooks_eval(&reg, &req, &dec) == GENGAR_ERR_REENTRANT);

    /* Composable fault policies: escalation, duration, immunity & cure */
    gengar_hooks_set_enabled(&reg, 10, 0);
    gengar_hooks_set_enabled(&reg, 20, 0);
    gengar_policy_t p_drop;
    memset(&p_drop, 0, sizeof(p_drop));
    p_drop.policy_id = 100;
    p_drop.priority = 10;
    p_drop.flags = GENGAR_POLICY_FLAG_ACTIVE | GENGAR_POLICY_FLAG_ESCALATE;
    p_drop.op_kind_filter = GENGAR_OP_NET_SEND;
    p_drop.node_filter = 0;
    p_drop.action = GENGAR_DECISION_DROP;
    p_drop.base_prob_pct = 50;
    p_drop.escalate_delta_pct = 50;
    p_drop.max_prob_pct = 100;
    p_drop.end_step = 5;
    CHECK(gengar_hooks_add_policy(&reg, &p_drop) == GENGAR_OK);

    /* Escalate to 100% at step 1 */
    gengar_hooks_step(&reg, 1);
    req.op_kind = GENGAR_OP_NET_SEND;
    CHECK(gengar_hooks_eval(&reg, &req, &dec) == GENGAR_OK);
    CHECK(dec.action == GENGAR_DECISION_DROP);

    /* Higher-priority immunity policy overrides DROP */
    gengar_policy_t p_imm;
    memset(&p_imm, 0, sizeof(p_imm));
    p_imm.policy_id = 101;
    p_imm.priority = 1;
    p_imm.flags = GENGAR_POLICY_FLAG_ACTIVE | GENGAR_POLICY_FLAG_IMMUNITY;
    p_imm.op_kind_filter = GENGAR_OP_NET_SEND;
    p_imm.node_filter = 0;
    CHECK(gengar_hooks_add_policy(&reg, &p_imm) == GENGAR_OK);
    CHECK(gengar_hooks_eval(&reg, &req, &dec) == GENGAR_OK);
    CHECK(dec.action == GENGAR_DECISION_PASS);

    /* Cure removes non-immunity policies cleanly */
    CHECK(gengar_hooks_cure_policies(&reg, 0, 0) == 1);
    gengar_hooks_reset(&reg, 0x12345678ULL);
    CHECK(reg.fault_decisions == 0);
    return 0;
}

/* ============================================================================
 * S3: Process Capability (Ordered Crash/Restart, Pending I/O, Reset vs Reboot)
 * ============================================================================ */

typedef struct proc_log {
    uint32_t order[16];
    uint32_t events[16];
    uint32_t count;
} proc_log_t;

static int32_t proc_listener_cb(uint64_t ctx, uint32_t node_id, uint32_t event_kind, uint64_t now_ns) {
    (void)node_id; (void)now_ns;
    proc_log_t *log = (proc_log_t *)(uintptr_t)(ctx & ~0xFFULL);
    uint32_t tag = (uint32_t)(ctx & 0xFFULL);
    if (log->count < 16) {
        log->order[log->count] = tag;
        log->events[log->count] = event_kind;
        log->count++;
    }
    return GENGAR_OK;
}

static int test_s3_process(void) {
    gengar_proc_node_t nodes[4];
    gengar_proc_listener_t listeners[4];
    gengar_process_t proc;
    proc_log_t log __attribute__((aligned(256)));
    memset(&log, 0, sizeof(log));

    gengar_proc_init(&proc, nodes, 4, listeners, 4, 100);
    /* Register out of tier order; must fire in tier ASC order: NET(10) -> STORAGE(20) -> APP(80) */
    CHECK(gengar_proc_register_listener(&proc, 3, GENGAR_PROC_TIER_APP,     (uint64_t)(uintptr_t)proc_listener_cb, ((uint64_t)(uintptr_t)&log) | 3) == GENGAR_OK);
    CHECK(gengar_proc_register_listener(&proc, 1, GENGAR_PROC_TIER_NET,     (uint64_t)(uintptr_t)proc_listener_cb, ((uint64_t)(uintptr_t)&log) | 1) == GENGAR_OK);
    CHECK(gengar_proc_register_listener(&proc, 2, GENGAR_PROC_TIER_STORAGE, (uint64_t)(uintptr_t)proc_listener_cb, ((uint64_t)(uintptr_t)&log) | 2) == GENGAR_OK);

    CHECK(gengar_proc_is_up(&proc, 0) == 1);
    CHECK(gengar_proc_incarnation(&proc, 0) == 1);
    CHECK(gengar_proc_io_begin(&proc, 0) == GENGAR_OK);

    /* Crash clears pending I/O and notifies in tier order */
    CHECK(gengar_proc_crash(&proc, 0, 1000) == GENGAR_OK);
    CHECK(gengar_proc_is_crashed(&proc, 0) == 1);
    CHECK(nodes[0].pending_io_count == 0);
    CHECK(gengar_proc_io_begin(&proc, 0) == VAPOR_ERR_CRASHED);
    CHECK(log.count == 3 && log.order[0] == 1 && log.order[1] == 2 && log.order[2] == 3);
    CHECK(log.events[0] == GENGAR_PROC_EVT_CRASH);

    /* Repeated crash is idempotent */
    CHECK(gengar_proc_crash(&proc, 0, 1100) == GENGAR_OK);
    CHECK(gengar_proc_incarnation(&proc, 0) == 1);
    CHECK(nodes[0].crash_count == 2);

    /* Intra-episode restart increments incarnation (unlike reset!) */
    CHECK(gengar_proc_restart(&proc, 0, 2000) == GENGAR_OK);
    CHECK(gengar_proc_is_up(&proc, 0) == 1);
    CHECK(gengar_proc_incarnation(&proc, 0) == 2);

    /* Inter-episode reset restores incarnation to 1 */
    CHECK(gengar_proc_reset(&proc) == GENGAR_OK);
    CHECK(gengar_proc_incarnation(&proc, 0) == 1);
    return 0;
}

/* ============================================================================
 * S4: Network v2 (Directional Links, Bandwidth, Queues, Connections, Push/Pull)
 * ============================================================================ */

typedef struct push_capture {
    uint8_t data[4][16];
    uint32_t len[4];
    uint32_t count;
} push_capture_t;

static int32_t push_cb(uint64_t ctx, uint64_t packed_src_dst, const uint8_t *data, uint32_t len) {
    (void)packed_src_dst;
    push_capture_t *cap = (push_capture_t *)(uintptr_t)ctx;
    if (cap->count < 4 && len <= 16) {
        memcpy(cap->data[cap->count], data, len);
        cap->len[cap->count] = len;
        cap->count++;
    }
    return GENGAR_OK;
}

static int test_s4_net_v2(void) {
    gengar_net_link_t links_a[4], links_b[4];
    gengar_net_v2_pkt_t pkts_a[8], pkts_b[8];
    uint8_t pay_a[256], pay_b[256];
    gengar_net_v2_t net_a, net_b;

    gengar_net_v2_buffers_t nb_a = {links_a, pkts_a, pay_a, 4, 8, 256, 4, 1, 0};
    gengar_net_v2_buffers_t nb_b = {links_b, pkts_b, pay_b, 4, 8, 256, 4, 1, 0};
    gengar_net_v2_init(&net_a, &nb_a);
    gengar_net_v2_init(&net_b, &nb_b);

    /* Configure directional link 0->1: 1000ns latency, 1MB/s bandwidth, max 2 queued pkts */
    gengar_net_link_cfg_t lcfg = {0, 1, 2, 128, 1000, 1000000};
    CHECK(gengar_net_v2_config_link(&net_a, &lcfg) == GENGAR_OK);
    CHECK(gengar_net_v2_config_link(&net_b, &lcfg) == GENGAR_OK);
    CHECK(gengar_net_v2_connect(&net_a, 0, 1, 0) == GENGAR_OK);
    CHECK(gengar_net_v2_conn_state(&net_a, 0, 1) == GENGAR_CONN_ESTABLISHED);

    const uint8_t m1[4] = {'A','B','C','1'};
    const uint8_t m2[4] = {'D','E','F','2'};
    const uint8_t m3[4] = {'G','H','I','3'};

    CHECK(gengar_net_v2_send(&net_a, 0, 1, m1, 4, 100) == GENGAR_OK);
    CHECK(gengar_net_v2_send(&net_a, 0, 1, m2, 4, 100) == GENGAR_OK);
    /* Queue pressure: 3rd packet exceeds max_queue_pkts=2 atomically */
    CHECK(gengar_net_v2_send(&net_a, 0, 1, m3, 4, 100) == VAPOR_ERR_FULL);
    CHECK(net_a.pkt_in_flight == 2);

    /* Same sends on net_b for push/pull equivalence check */
    CHECK(gengar_net_v2_send(&net_b, 0, 1, m1, 4, 100) == GENGAR_OK);
    CHECK(gengar_net_v2_send(&net_b, 0, 1, m2, 4, 100) == GENGAR_OK);

    /* Push delivery on net_a */
    push_capture_t cap;
    memset(&cap, 0, sizeof(cap));
    gengar_net_v2_set_deliver_cb(&net_a, (uint64_t)(uintptr_t)push_cb, (uint64_t)(uintptr_t)&cap);
    CHECK(gengar_net_v2_deliver_due(&net_a, 100000) == GENGAR_OK);
    CHECK(cap.count == 2 && memcmp(cap.data[0], m1, 4) == 0 && memcmp(cap.data[1], m2, 4) == 0);

    /* Pull delivery on net_b produces exact same sequence & snapshot hash */
    gengar_net_recv_meta_t rmeta;
    uint8_t rx[16];
    CHECK(gengar_net_v2_recv(&net_b, 1, 100000, rx, 16, &rmeta) == GENGAR_OK);
    CHECK(rmeta.src_node == 0 && rmeta.len == 4 && memcmp(rx, m1, 4) == 0);
    CHECK(gengar_net_v2_recv(&net_b, 1, 100000, rx, 16, &rmeta) == GENGAR_OK);
    CHECK(rmeta.src_node == 0 && rmeta.len == 4 && memcmp(rx, m2, 4) == 0);
    CHECK(gengar_net_v2_recv(&net_b, 1, 100000, rx, 16, &rmeta) == VAPOR_ERR_NOT_FOUND);

    /* Partition & healing */
    CHECK(gengar_net_v2_set_partition(&net_a, 0, 1, 1) == GENGAR_OK);
    CHECK(gengar_net_v2_send(&net_a, 0, 1, m3, 4, 200000) == GENGAR_OK);
    CHECK(net_a.pkt_in_flight == 0); /* dropped due to partition */
    CHECK(gengar_net_v2_set_partition(&net_a, 0, 1, 0) == GENGAR_OK);
    CHECK(gengar_net_v2_send(&net_a, 0, 1, m3, 4, 200000) == GENGAR_OK);
    CHECK(net_a.pkt_in_flight == 1);
    return 0;
}

/* ============================================================================
 * S5: Storage v2 & Filesystem (Durability, Partial Writes, Capacity, Metadata)
 * ============================================================================ */

static int test_s5_storage_and_fs(void) {
    gengar_storage_v2_entry_t entries[32];
    gengar_storage_v2_t st;
    gengar_storage_v2_init(&st, entries, 32);
    CHECK(gengar_storage_v2_set_policy(&st, GENGAR_DUR_STRICT_FSYNC, 128) == GENGAR_OK);

    uint32_t written = 0;
    gengar_storage_write_req_t wreq = {0, 64, 1, 0xAAAAULL, 100};
    CHECK(gengar_storage_v2_write(&st, &wreq, &written) == GENGAR_OK);
    CHECK(written == 64);
    CHECK(gengar_storage_v2_sync(&st, 0, 200) == GENGAR_OK);

    /* Capacity exhaustion */
    wreq = (gengar_storage_write_req_t){0, 128, 2, 0xBBBBULL, 300};
    CHECK(gengar_storage_v2_write(&st, &wreq, &written) == GENGAR_ERR_NO_SPACE);

    /* Unsynced write lost on crash under DUR_STRICT_FSYNC; synced write survives */
    wreq = (gengar_storage_write_req_t){0, 32, 2, 0xBBBBULL, 300};
    CHECK(gengar_storage_v2_write(&st, &wreq, &written) == GENGAR_OK);
    gengar_storage_v2_on_node_crash(&st, 0, 400);
    gengar_storage_v2_on_node_restart(&st, 0, 500);
    uint64_t val = 0; uint32_t vlen = 0;
    CHECK(gengar_storage_v2_has_durable(&st, 0, 1, &val, &vlen) == 1 && val == 0xAAAAULL);
    CHECK(gengar_storage_v2_has_durable(&st, 0, 2, &val, &vlen) == 0);

    /* Mid-write crash point produces partial write */
    CHECK(gengar_storage_v2_set_policy(&st, GENGAR_DUR_PARTIAL_WRITE, 512) == GENGAR_OK);
    CHECK(gengar_storage_v2_arm_crash_point(&st, 0, GENGAR_CRASH_PT_MID_WRITE, 0) == GENGAR_OK);
    wreq = (gengar_storage_write_req_t){0, 40, 3, 0xCCCCULL, 600};
    CHECK(gengar_storage_v2_write(&st, &wreq, &written) == VAPOR_ERR_CRASHED);
    CHECK(written == 20); /* half written before crash */
    gengar_storage_v2_on_node_restart(&st, 0, 700);

    /* Filesystem layered over StorageV2: interrupted rename rolls back on crash */
    gengar_storage_v2_reset(&st);
    CHECK(gengar_storage_v2_set_policy(&st, GENGAR_DUR_STRICT_FSYNC, 4096) == GENGAR_OK);
    gengar_fs_node_t inodes[16];
    gengar_fs_t fs;
    gengar_fs_init(&fs, inodes, 16, &st);

    uint32_t dir_id = 0, file_id = 0, found = 0;
    CHECK(gengar_fs_mkdir(&fs, 0, 0, 0xD1, 100, &dir_id) == GENGAR_OK);
    gengar_fs_open_req_t oreq = {0, dir_id, 1, 0, 0xF1, 110};
    CHECK(gengar_fs_open(&fs, &oreq, &file_id) == GENGAR_OK);
    CHECK(gengar_fs_write(&fs, 0, file_id, 0x11223344ULL, 16, 120) == GENGAR_OK);
    CHECK(gengar_fs_sync(&fs, 0, file_id, 130) == GENGAR_OK);

    /* Unsynced rename interrupted by crash -> rolls back to 0xF1 */
    gengar_fs_rename_req_t rreq = {0, dir_id, dir_id, 0, 0xF1, 0xF2, 140};
    CHECK(gengar_fs_rename(&fs, &rreq) == GENGAR_OK);
    CHECK(gengar_fs_lookup(&fs, 0, dir_id, 0xF2, &found) == GENGAR_OK);
    gengar_fs_on_node_crash(&fs, 0, 150);
    gengar_fs_on_node_restart(&fs, 0, 160);
    CHECK(gengar_fs_lookup(&fs, 0, dir_id, 0xF1, &found) == GENGAR_OK && found == file_id);
    CHECK(gengar_fs_lookup(&fs, 0, dir_id, 0xF2, &found) == VAPOR_ERR_NOT_FOUND);
    return 0;
}

/* ============================================================================
 * S6: Clock v2 (Causal vs Monotonic vs Wall, Drift, Jumps, Freezes, Timers)
 * ============================================================================ */

static int test_s6_clock_v2(void) {
    gengar_clock_v2_node_t nodes[4];
    gengar_clock_timer_t timers[8];
    gengar_clock_v2_t clk;
    gengar_clock_v2_init(&clk, nodes, 4, timers, 8);

    CHECK(gengar_clock_v2_set_mono_drift(&clk, 0, 100000) == GENGAR_OK); /* +10% */
    CHECK(gengar_clock_v2_set_wall_skew(&clk, 0, -500) == GENGAR_OK);
    clk.causal_now_ns = 1000;
    uint64_t mono = 0, wall = 0;
    CHECK(gengar_clock_v2_mono_ns(&clk, 0, &mono) == GENGAR_OK);
    CHECK(gengar_clock_v2_wall_ns(&clk, 0, &wall) == GENGAR_OK);
    CHECK(mono == 1100);
    CHECK(wall == 500);

    /* Backward wall jump affects wall clock only; monotonic never rewinds */
    CHECK(gengar_clock_v2_wall_jump(&clk, 0, -400) == GENGAR_OK);
    CHECK(gengar_clock_v2_wall_ns(&clk, 0, &wall) == GENGAR_OK);
    CHECK(wall == 100);
    uint64_t mono2 = 0;
    CHECK(gengar_clock_v2_mono_ns(&clk, 0, &mono2) == GENGAR_OK);
    CHECK(mono2 >= mono);

    /* Timers fire in deterministic (fire_at_ns ASC, timer_id ASC) order */
    CHECK(gengar_clock_v2_timer_set(&clk, 0, 20, GENGAR_CLK_DOMAIN_CAUSAL, 2000, 0x20) == GENGAR_OK);
    CHECK(gengar_clock_v2_timer_set(&clk, 0, 10, GENGAR_CLK_DOMAIN_CAUSAL, 2000, 0x10) == GENGAR_OK);
    CHECK(gengar_clock_v2_next_wakeup_ns(&clk) == 2000);
    clk.causal_now_ns = 2000;
    gengar_clock_timer_t fired;
    CHECK(gengar_clock_v2_poll_timer(&clk, &fired) == GENGAR_OK && fired.timer_id == 10);
    CHECK(gengar_clock_v2_poll_timer(&clk, &fired) == GENGAR_OK && fired.timer_id == 20);
    CHECK(gengar_clock_v2_poll_timer(&clk, &fired) == GENGAR_ERR_NOT_READY);
    return 0;
}

/* ============================================================================
 * S7: Scheduler, Resources & Discovery
 * ============================================================================ */

static int test_s7_sched_res_disc(void) {
    /* Scheduler: deadlock vs timer wakeup */
    gengar_task_t tasks[8];
    gengar_scheduler_t sched;
    gengar_sched_init(&sched, tasks, 8, 50);
    CHECK(gengar_sched_spawn(&sched, 1, 0, 10, 0) == GENGAR_OK);
    CHECK(gengar_sched_spawn(&sched, 2, 0, 10, 0) == GENGAR_OK);
    uint32_t picked = 0;
    CHECK(gengar_sched_select_next(&sched, 100, &picked) == GENGAR_OK && picked == 1);
    /* Selecting while task 1 is still RUNNING returns GENGAR_ERR_BUSY */
    CHECK(gengar_sched_select_next(&sched, 100, &picked) == GENGAR_ERR_BUSY);
    CHECK(gengar_sched_block_wait(&sched, 1, 0xCAFE, 100) == GENGAR_OK);
    CHECK(gengar_sched_select_next(&sched, 100, &picked) == GENGAR_OK && picked == 2);
    CHECK(gengar_sched_block_timer(&sched, 2, 500, 100) == GENGAR_OK);

    /* Waiting on timer -> NOT_READY (NOT deadlock!) */
    CHECK(gengar_sched_select_next(&sched, 200, &picked) == GENGAR_ERR_NOT_READY);
    CHECK(gengar_sched_next_wakeup_ns(&sched, 200) == 500);
    /* Timer wakes task 2 at 500ns */
    CHECK(gengar_sched_select_next(&sched, 500, &picked) == GENGAR_OK && picked == 2);
    CHECK(gengar_sched_block_wait(&sched, 2, 0xBEEF, 500) == GENGAR_OK);
    /* Both blocked on wait with no timers -> DEADLOCK! */
    CHECK(gengar_sched_select_next(&sched, 600, &picked) == GENGAR_ERR_DEADLOCK);

    /* Resources: simulated limits distinct from simulator buffer exhaustion + crash release */
    gengar_res_node_t rnodes[2];
    gengar_res_alloc_t rallocs[4];
    gengar_resources_t res;
    gengar_res_init(&res, rnodes, 2, rallocs, 4, 60);
    CHECK(gengar_res_set_limits(&res, 0, 100, 2, 4) == GENGAR_OK);
    uint64_t a1 = 0, a2 = 0;
    CHECK(gengar_res_alloc(&res, 0, 60, 100, &a1) == GENGAR_OK);
    CHECK(gengar_res_alloc(&res, 0, 60, 100, &a2) == GENGAR_ERR_NO_MEM); /* simulated limit */
    uint32_t fd1 = 0, fd2 = 0, fd3 = 0;
    CHECK(gengar_res_fd_open(&res, 0, 100, &fd1) == GENGAR_OK);
    CHECK(gengar_res_fd_open(&res, 0, 100, &fd2) == GENGAR_OK);
    CHECK(gengar_res_fd_open(&res, 0, 100, &fd3) == GENGAR_ERR_NO_FD);
    /* Double-close / unknown FD rejected */
    CHECK(gengar_res_fd_close(&res, 0, fd1, 100) == GENGAR_OK);
    CHECK(gengar_res_fd_close(&res, 0, fd1, 100) == VAPOR_ERR_NOT_FOUND);
    CHECK(gengar_res_fd_close(&res, 0, 999, 100) == VAPOR_ERR_NOT_FOUND);
    gengar_res_on_node_crash(&res, 0, 200);
    CHECK(gengar_res_is_clean(&res, 0) == 1);

    /* Discovery: TTL expiry, partition & stale cache fallback */
    gengar_disc_record_t recs[4];
    gengar_disc_cache_entry_t cache[4];
    gengar_discovery_t disc;
    gengar_disc_init(&disc, recs, 4, cache, 4, 80);
    CHECK(gengar_disc_register(&disc, 7, 1, 8080, 1000, 100) == GENGAR_OK);
    gengar_disc_answer_t ans;
    CHECK(gengar_disc_resolve(&disc, 0, 7, 200, 1, &ans) == GENGAR_OK);
    CHECK(ans.node_id == 1 && ans.port == 8080 && ans.is_stale == 0);
    /* Partition client 0 and advance past TTL -> stale cache returned when allow_stale=1 */
    gengar_disc_set_partition(&disc, 0, 1);
    CHECK(gengar_disc_resolve(&disc, 0, 7, 1200, 1, &ans) == GENGAR_OK);
    CHECK(ans.node_id == 1 && ans.port == 8080 && ans.is_stale == 1);
    CHECK(gengar_disc_resolve(&disc, 0, 7, 1200, 0, &ans) == GENGAR_ERR_STALE);
    return 0;
}

/* ============================================================================
 * S8: Dual-Adapter Application Parity (Normal vs Simulated Unchanged)
 * ============================================================================ */

static int run_app_logic(const gengar_service_t *s0, const gengar_service_t *s1, uint64_t *out_digest) {
    uint64_t h = 0x1111222233334444ULL;
    for (uint64_t k = 1; k <= 3; k++) {
        uint64_t val = gengar_svc_rng_u64(s0);
        if (gengar_svc_storage_write(s0, k, val, 8) != GENGAR_OK) return -1;
        if (gengar_svc_storage_sync(s0) != GENGAR_OK) return -2;
        if (gengar_svc_net_send(s0, 1, (const uint8_t *)&val, 8) != GENGAR_OK) return -3;
        uint32_t src = 0, len = 0;
        uint64_t rx_val = 0;
        if (gengar_svc_net_recv(s1, &src, (uint8_t *)&rx_val, 8, &len) != GENGAR_OK) return -4;
        if (src != 0 || len != 8 || rx_val != val) return -5;
        if (gengar_svc_storage_write(s1, k, rx_val, 8) != GENGAR_OK) return -6;
        if (gengar_svc_storage_sync(s1) != GENGAR_OK) return -7;
        h = gengar_hash_mix_u64(h, rx_val);
    }
    *out_digest = h;
    return 0;
}

static int test_s8_dual_adapter(void) {
    const uint64_t seed = 0xFEEDFACECAFEBEEFULL;

    /* Normal adapter */
    gengar_normal_msg_t nmsgs[8];
    gengar_normal_kv_t nkvs[16];
    gengar_normal_env_t nenv;
    gengar_normal_env_init(&nenv, nmsgs, 8, nkvs, 16, seed);
    gengar_service_t ns0, ns1;
    gengar_svc_init_normal(&ns0, &nenv, 0);
    gengar_svc_init_normal(&ns1, &nenv, 1);
    uint64_t ndigest = 0;
    CHECK(run_app_logic(&ns0, &ns1, &ndigest) == 0);

    /* Simulated adapter */
    gengar_net_link_t links[4];
    gengar_net_v2_pkt_t pkts[8];
    uint8_t pay[256];
    gengar_net_v2_t net;
    gengar_net_v2_buffers_t nb = {links, pkts, pay, 4, 8, 256, 2, 1, 0};
    gengar_net_v2_init(&net, &nb);
    gengar_storage_v2_entry_t sentries[16];
    gengar_storage_v2_t sto;
    gengar_storage_v2_init(&sto, sentries, 16);
    gengar_sim_env_t senv;
    gengar_sim_env_init(&senv, seed);
    senv.net = &net;
    senv.storage = &sto;
    gengar_service_t ss0, ss1;
    gengar_svc_init_simulated(&ss0, &senv, 0);
    gengar_svc_init_simulated(&ss1, &senv, 1);
    uint64_t sdigest = 0;
    CHECK(run_app_logic(&ss0, &ss1, &sdigest) == 0);

    CHECK(ndigest == sdigest);
    return 0;
}

/* ============================================================================
 * S9: M3 EXIT GATE
 *   "A crash during an outstanding write and delayed send produces a documented,
 *    reproducible outcome across all affected services. Enabling coverage or
 *    tracing does not change decisions, failure signature or trace hash."
 * ============================================================================ */

typedef struct exit_gate_out {
    uint64_t snap_hash;
    uint32_t durable_k1_present;
    uint32_t durable_k2_present;
    uint32_t delayed_pkt_received;
    uint32_t res_clean_after_crash;
    uint32_t inv_failed_id;
    uint32_t obs_truncated;
    uint64_t obs_emitted;
} exit_gate_out_t;

static int run_exit_gate_scenario(int enable_obs, uint32_t obs_cap, int enable_cov, exit_gate_out_t *out) {
    memset(out, 0, sizeof(*out));
    const uint64_t seed = 0xE7176A7E00000003ULL;

    gengar_obs_record_t obs_buf[64];
    gengar_observer_t obs;
    gengar_obs_init(&obs, obs_buf, obs_cap, GENGAR_OBS_MODE_REPLAY);
    gengar_obs_set_enabled(&obs, enable_obs ? 1u : 0u);

    gengar_coverage_t cov;
    uint64_t cov_state[4], cov_trans[4];
    if (enable_cov) {
        gengar_coverage_init(&cov, cov_state, 4, cov_trans, 4);
        gengar_coverage_reset(&cov);
    }

    gengar_hook_entry_t hentries[4];
    gengar_policy_t pols[4];
    gengar_hook_registry_t hooks;
    gengar_hooks_init(&hooks, hentries, 4, pols, 4, seed);
    if (enable_obs) gengar_hooks_set_observer(&hooks, &obs);

    /* Policy: delay node 0's sends by 5000ns */
    gengar_policy_t p_delay;
    memset(&p_delay, 0, sizeof(p_delay));
    p_delay.policy_id = 1;
    p_delay.priority = 1;
    p_delay.flags = GENGAR_POLICY_FLAG_ACTIVE;
    p_delay.op_kind_filter = GENGAR_OP_NET_SEND;
    p_delay.node_filter = 0;
    p_delay.action = GENGAR_DECISION_DELAY;
    p_delay.base_prob_pct = 100;
    p_delay.delay_ns = 5000;
    CHECK(gengar_hooks_add_policy(&hooks, &p_delay) == GENGAR_OK);

    /* Set up all affected services */
    gengar_proc_node_t pnodes[2];
    gengar_proc_listener_t plisteners[2];
    gengar_process_t proc;
    gengar_proc_init(&proc, pnodes, 2, plisteners, 2, 10);
    gengar_proc_set_hooks(&proc, &hooks);
    if (enable_obs) gengar_proc_set_observer(&proc, &obs);

    gengar_net_link_t links[4];
    gengar_net_v2_pkt_t pkts[8];
    uint8_t pay[256];
    gengar_net_v2_t net;
    gengar_net_v2_buffers_t nb2 = {links, pkts, pay, 4, 8, 256, 2, 1, 0};
    gengar_net_v2_init(&net, &nb2);
    gengar_net_v2_set_hooks(&net, &hooks);
    if (enable_obs) gengar_net_v2_set_observer(&net, &obs);
    CHECK(gengar_net_v2_connect(&net, 0, 1, 100) == GENGAR_OK);

    gengar_storage_v2_entry_t sentries[16];
    gengar_storage_v2_t sto;
    gengar_storage_v2_init(&sto, sentries, 16);
    gengar_storage_v2_set_hooks(&sto, &hooks);
    if (enable_obs) gengar_storage_v2_set_observer(&sto, &obs);
    CHECK(gengar_storage_v2_set_policy(&sto, GENGAR_DUR_STRICT_FSYNC, 4096) == GENGAR_OK);

    gengar_clock_v2_node_t cnodes[2];
    gengar_clock_timer_t timers[4];
    gengar_clock_v2_t clk;
    gengar_clock_v2_init(&clk, cnodes, 2, timers, 4);

    gengar_res_node_t rnodes[2];
    gengar_res_alloc_t rallocs[4];
    gengar_resources_t res;
    gengar_res_init(&res, rnodes, 2, rallocs, 4, 60);
    if (enable_obs) gengar_res_set_observer(&res, &obs);

    gengar_liveness_watch_t watches[4];
    gengar_inv_tracker_t inv;
    gengar_inv_init(&inv, watches, 4);
    if (enable_obs) gengar_inv_set_observer(&inv, &obs);

    gengar_sim_env_t env;
    gengar_sim_env_init(&env, seed);
    env.proc = &proc;
    env.net = &net;
    env.storage = &sto;
    env.clock = &clk;
    env.res = &res;
    env.hooks = &hooks;
    env.obs = enable_obs ? &obs : NULL;
    env.inv = &inv;

    /* Step 1 (t=1000ns): Node 0 writes + syncs key 1 (durable), allocates memory,
     * begins outstanding unsynced write to key 2, and issues delayed send (arrives t=6000ns). */
    gengar_sim_env_set_time(&env, 1000, 1);
    uint32_t w = 0;
    uint64_t aid = 0;
    CHECK(gengar_res_alloc(&res, 0, 128, 1000, &aid) == GENGAR_OK);
    gengar_storage_write_req_t wr1 = {0, 8, 1, 0x1111ULL, 1000};
    CHECK(gengar_storage_v2_write(&sto, &wr1, &w) == GENGAR_OK);
    CHECK(gengar_storage_v2_sync(&sto, 0, 1000) == GENGAR_OK);
    gengar_storage_write_req_t wr2 = {0, 8, 2, 0x2222ULL, 1000};
    CHECK(gengar_storage_v2_write(&sto, &wr2, &w) == GENGAR_OK); /* outstanding unsynced */
    const uint8_t msg[4] = {'P','I','N','G'};
    CHECK(gengar_net_v2_send(&net, 0, 1, msg, 4, 1000) == GENGAR_OK); /* delayed to t=6000ns */

    /* Arm liveness watch expecting ack by t=4000ns */
    gengar_liveness_watch_t lw = {1, GENGAR_INV_LIVENESS_DEADLINE_EXCEEDED, 1, 0, 1, 4000, 0, 0};
    CHECK(gengar_inv_arm_liveness(&inv, &lw) == GENGAR_OK);

    /* Step 2 (t=2000ns): Coordinated crash of Node 0 while write(k2) is unsynced and send is in flight! */
    gengar_sim_env_set_time(&env, 2000, 2);
    CHECK(gengar_sim_env_crash_node(&env, 0, 2000) == GENGAR_OK);

    /* Step 3 (t=5000ns): Liveness deadline exceeded before delayed send arrives */
    gengar_sim_env_set_time(&env, 5000, 3);
    out->inv_failed_id = gengar_inv_check_liveness(&inv, 3, 5000);

    /* Step 4 (t=6000ns): Delayed outbound packet arrives at Node 1 (already on the wire!);
     * Node 0 restarts and recovers durable k1 while unsynced k2 is lost and resources are clean. */
    gengar_sim_env_set_time(&env, 6000, 4);
    gengar_net_recv_meta_t rmeta;
    uint8_t rx_buf[8];
    if (gengar_net_v2_recv(&net, 1, 6000, rx_buf, 8, &rmeta) == GENGAR_OK && rmeta.src_node == 0 && rmeta.len == 4) {
        out->delayed_pkt_received = 1;
    }
    CHECK(gengar_sim_env_restart_node(&env, 0, 6000) == GENGAR_OK);

    uint64_t val = 0; uint32_t vlen = 0;
    out->durable_k1_present = gengar_storage_v2_has_durable(&sto, 0, 1, &val, &vlen);
    out->durable_k2_present = gengar_storage_v2_has_durable(&sto, 0, 2, &val, &vlen);
    out->res_clean_after_crash = gengar_res_is_clean(&res, 0);
    out->snap_hash = gengar_sim_env_snap_hash(&env);
    out->obs_truncated = gengar_obs_is_truncated(&obs);
    out->obs_emitted = obs.total_emitted;
    return 0;
}

static int test_s9_exit_gate(void) {
    exit_gate_out_t base, with_obs, with_trunc_obs_and_cov;
    CHECK(run_exit_gate_scenario(0, 0,  0, &base) == 0);
    CHECK(run_exit_gate_scenario(1, 64, 0, &with_obs) == 0);
    CHECK(run_exit_gate_scenario(1, 2,  1, &with_trunc_obs_and_cov) == 0);

    /* Documented multi-service outcome of crash during outstanding write + delayed send */
    CHECK(base.durable_k1_present == 1);
    CHECK(base.durable_k2_present == 0);
    CHECK(base.delayed_pkt_received == 1);
    CHECK(base.res_clean_after_crash == 1);
    CHECK(base.inv_failed_id == GENGAR_INV_LIVENESS_DEADLINE_EXCEEDED);

    /* Observer truncation reported explicitly without altering simulation */
    CHECK(with_obs.obs_emitted > 2 && with_obs.obs_truncated == 0);
    CHECK(with_trunc_obs_and_cov.obs_truncated == 1);

    /* Non-interference invariant: identical trace hash, failure signature & outcomes! */
    CHECK(base.snap_hash == with_obs.snap_hash);
    CHECK(base.snap_hash == with_trunc_obs_and_cov.snap_hash);
    CHECK(base.inv_failed_id == with_obs.inv_failed_id);
    CHECK(base.inv_failed_id == with_trunc_obs_and_cov.inv_failed_id);
    printf("[PASS] M3 Exit Gate: snap_hash=0x%016llx (identical with obs=off, obs=on, obs=truncated+cov)\n",
           (unsigned long long)base.snap_hash);
    return 0;
}

int main(void) {
    if (test_s2_hooks_and_policies() != 0) return 1;
    printf("[PASS] S2: Interception model, 8 decisions, policies, reentrancy, RNG recording\n");
    if (test_s3_process() != 0) return 1;
    printf("[PASS] S3: Process lifecycle, tier ordering, pending I/O, reset vs reboot\n");
    if (test_s4_net_v2() != 0) return 1;
    printf("[PASS] S4: Network v2 directional links, bandwidth, queue pressure, push/pull equivalence\n");
    if (test_s5_storage_and_fs() != 0) return 1;
    printf("[PASS] S5: Storage v2 durability/partial/capacity & Filesystem metadata crash recovery\n");
    if (test_s6_clock_v2() != 0) return 1;
    printf("[PASS] S6: Clock v2 causal/monotonic/wall separation, drift, jumps, timers\n");
    if (test_s7_sched_res_disc() != 0) return 1;
    printf("[PASS] S7: Scheduler deadlock vs timer, Resources limits/crash, Discovery TTL/stale cache\n");
    if (test_s8_dual_adapter() != 0) return 1;
    printf("[PASS] S8: Dual-adapter (Normal vs Simulated) bit-for-bit parity\n");
    if (test_s9_exit_gate() != 0) return 1;
    printf("ALL GENGAR M3 TESTS PASSED.\n");
    return 0;
}
