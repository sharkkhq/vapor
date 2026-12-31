/* tests/gengar_m4_test.c — Comprehensive M4 C ABI Test Suite
 * Covers: .ggr replay/trace/counterexample format, streaming I/O, malformed/truncated/version
 * rejection, strict replay & first-divergence diagnosis, explain (readable + JSON),
 * restorable checkpoints & fork (Kernel + M3 SimEnv into different addresses with pending
 * timers, delayed payloads, dirty storage, active hooks & crashed node), and shrink_v2
 * (>3-move interdependent failure, pair deletion, horizon, targets, non-monotonic params,
 * stronger oracle, invalid vs passing separation, checkpoint prefix + fresh verification,
 * budget exhaustion, decision stream reduction, standalone TOML double-run verification).
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include "gengar.h"

/* ============================================================================
 * T1: Exact POD Struct Layout Verification
 * ============================================================================ */
_Static_assert(sizeof(gengar_ggr_header_t) == 64, "GgrHeader size");
_Static_assert(sizeof(gengar_ggr_cap_entry_t) == 24, "GgrCapEntry size");
_Static_assert(sizeof(gengar_ggr_record_t) == 72, "GgrRecord size");
_Static_assert(sizeof(gengar_ggr_result_t) == 56, "GgrResultRecord size");
_Static_assert(sizeof(gengar_ggr_bundle_t) == 176, "GgrBundle size");
_Static_assert(sizeof(gengar_ggr_decode_out_t) == 200, "GgrDecodeOut size");
_Static_assert(sizeof(gengar_ggr_stream_writer_t) == 56, "GgrStreamWriter size");
_Static_assert(sizeof(gengar_ggr_stream_reader_t) == 64, "GgrStreamReader size");
_Static_assert(sizeof(gengar_ggr_recorder_t) == 48, "GgrRecorder size");
_Static_assert(sizeof(gengar_ggr_divergence_t) == 88, "GgrDivergence size");
_Static_assert(sizeof(gengar_ggr_replayer_t) == 112, "GgrReplayer size");
_Static_assert(sizeof(gengar_shrink_decision_t) == 32, "GengarShrinkDecision size");
_Static_assert(sizeof(gengar_shrink_plan_t) == 152, "GengarShrinkPlan size");
_Static_assert(sizeof(gengar_shrink_report_t) == 208, "GengarShrinkReport size");

/* ============================================================================
 * T2 & T3: .ggr Format, Streaming, Strict Replay & Explain
 * ============================================================================ */

typedef struct {
	uint8_t *buf;
	size_t   cap;
	size_t   len;
	size_t   rpos;
	uint32_t flushes;
	uint32_t fills;
} mem_stream_t;

static int64_t mem_flush_cb(uint64_t ctx, uint8_t *data, size_t len) {
	mem_stream_t *ms = (mem_stream_t *)(uintptr_t)ctx;
	if (ms->len + len > ms->cap) return -1;
	memcpy(ms->buf + ms->len, data, len);
	ms->len += len;
	ms->flushes++;
	return (int64_t)len;
}

static int64_t mem_fill_cb(uint64_t ctx, uint8_t *dst, size_t cap) {
	mem_stream_t *ms = (mem_stream_t *)(uintptr_t)ctx;
	if (ms->rpos >= ms->len) return 0;
	size_t avail = ms->len - ms->rpos;
	size_t take = avail < cap ? avail : cap;
	if (take > 13) take = 13; /* force tiny multi-chunk streaming reads */
	memcpy(dst, ms->buf + ms->rpos, take);
	ms->rpos += take;
	ms->fills++;
	return (int64_t)take;
}

static void test_ggr_format_replay_explain(void) {
	printf("[M4 T2/T3] .ggr format, streaming, strict replay & explain...\n");

	/* Build causal chain with GgrRecorder */
	gengar_ggr_record_t recs[16];
	gengar_ggr_recorder_t rec;
	gengar_ggr_recorder_init(&rec, recs, 16);

	gengar_ggr_record_t tmpl;
	memset(&tmpl, 0, sizeof(tmpl));
	tmpl.now_ns = 1000000; tmpl.step = 1; tmpl.rec_kind = GGR_REC_MOVE;
	tmpl.cap_id = 1; tmpl.node_id = 0; tmpl.op_kind = VAPOR_MOVE_WHIRLPOOL;
	tmpl.action_or_status = 100; tmpl.arg0 = 0x1111; tmpl.digest = 0xAAAA0001ULL;
	uint64_t s1 = gengar_ggr_recorder_emit(&rec, &tmpl);
	assert(s1 == 1);

	gengar_ggr_recorder_set_parent(&rec, s1);
	tmpl.now_ns = 2000000; tmpl.step = 2; tmpl.rec_kind = GGR_REC_OP_DECISION;
	tmpl.cap_id = 1; tmpl.node_id = 0; tmpl.op_kind = 10;
	tmpl.action_or_status = GENGAR_DECISION_DELAY; tmpl.arg0 = 500000; tmpl.digest = 0xAAAA0002ULL;
	uint64_t s2 = gengar_ggr_recorder_emit(&rec, &tmpl);
	assert(s2 == 2 && recs[1].parent_seq == 1);

	gengar_ggr_recorder_set_parent(&rec, s2);
	tmpl.now_ns = 3000000; tmpl.step = 3; tmpl.rec_kind = GGR_REC_FAILURE;
	tmpl.cap_id = 4; tmpl.node_id = VAPOR_NODE_ALL; tmpl.op_kind = 1;
	tmpl.action_or_status = -77; tmpl.arg0 = 2; tmpl.digest = 0xDEAD0003ULL;
	uint64_t s3 = gengar_ggr_recorder_emit(&rec, &tmpl);
	assert(s3 == 3 && recs[2].parent_seq == 2 && rec.count == 3);

	const char *scn = "[gengar]\nschema_version = 2\nsim_version = 2\nseed = 42\nsteps = 10\n";
	gengar_ggr_cap_entry_t caps[2] = {
		{ 1, 1, 2, 2, 0x12345678ULL },
		{ 4, 0, 1, 2, 0x9ABCDEF0ULL }
	};

	gengar_ggr_bundle_t b;
	memset(&b, 0, sizeof(b));
	b.hdr.artifact_kind = GGR_ARTIFACT_REPLAY;
	b.hdr.sim_version = GENGAR_SIM_VERSION_GENGAR_V2;
	b.hdr.seed = 42;
	b.hdr.steps = 10;
	b.hdr.step_dt_ns = 1000000;
	b.scenario_ptr = (const uint8_t *)scn;
	b.scenario_len = (uint32_t)strlen(scn);
	b.caps_ptr = caps;
	b.cap_count = 2;
	b.decisions_ptr = recs;
	b.decision_count = 3;
	b.trace_ptr = recs;
	b.trace_count = 3;
	b.has_result = 1;
	b.result.passed = 0;
	b.result.fail_kind = 1;
	b.result.fail_cap_id = 4;
	b.result.fail_inv_code = -77;
	b.result.fail_step = 3;
	b.result.steps_done = 3;
	b.result.trace_hash = 0xDEAD0003ULL;

	size_t expected_sz = gengar_ggr_encoded_size(&b);
	assert(expected_sz > 64);

	uint8_t wire[4096];
	size_t out_len = 0;
	assert(gengar_ggr_encode(&b, wire, expected_sz - 1, &out_len) == GENGAR_ERR_BUF_TOO_SMALL);
	assert(out_len == expected_sz);
	assert(gengar_ggr_encode(&b, wire, sizeof(wire), &out_len) == GENGAR_OK);
	assert(out_len == expected_sz);

	/* Streaming encode into small 17-byte chunk buffer must match byte-for-byte */
	uint8_t stream_backing[4096];
	mem_stream_t ms = { stream_backing, sizeof(stream_backing), 0, 0, 0, 0 };
	uint8_t wbuf[17];
	gengar_ggr_stream_writer_t sw;
	assert(gengar_ggr_stream_writer_init(&sw, wbuf, sizeof(wbuf), (uint64_t)(uintptr_t)mem_flush_cb, (uint64_t)(uintptr_t)&ms) == GENGAR_OK);
	assert(gengar_ggr_encode_stream(&b, &sw) == GENGAR_OK);
	assert(ms.len == out_len && ms.flushes > 5);
	assert(memcmp(wire, stream_backing, out_len) == 0);

	/* Streaming reader round-trip */
	uint8_t rbuf[19], read_back[4096];
	gengar_ggr_stream_reader_t sr;
	assert(gengar_ggr_stream_reader_init(&sr, rbuf, sizeof(rbuf), 0, (uint64_t)(uintptr_t)mem_fill_cb, (uint64_t)(uintptr_t)&ms) == GENGAR_OK);
	assert(gengar_ggr_stream_read_exact(&sr, read_back, out_len) == GENGAR_OK);
	assert(ms.fills > 5 && memcmp(wire, read_back, out_len) == 0);

	/* Decode round-trip */
	uint8_t dec_scn[512];
	gengar_ggr_cap_entry_t dec_caps[4];
	gengar_ggr_record_t dec_decs[8], dec_trace[8];
	gengar_ggr_decode_out_t dout;
	memset(&dout, 0, sizeof(dout));
	dout.scenario_buf = dec_scn; dout.scenario_cap = sizeof(dec_scn);
	dout.caps_buf = dec_caps; dout.cap_cap = 4;
	dout.decisions_buf = dec_decs; dout.decision_cap = 8;
	dout.trace_buf = dec_trace; dout.trace_cap = 8;

	assert(gengar_ggr_decode(wire, out_len, &dout) == GENGAR_OK);
	assert(dout.hdr.seed == 42 && dout.cap_count == 2 && dout.decision_count == 3 && dout.trace_count == 3);
	assert(dout.has_result == 1 && dout.result.trace_hash == 0xDEAD0003ULL);
	assert(memcmp(dec_decs, recs, sizeof(gengar_ggr_record_t) * 3) == 0);

	/* Also verify TRACE and COUNTEREXAMPLE artifact kinds */
	b.hdr.artifact_kind = GGR_ARTIFACT_TRACE;
	assert(gengar_ggr_encode(&b, wire, sizeof(wire), &out_len) == GENGAR_OK);
	assert(gengar_ggr_decode(wire, out_len, &dout) == GENGAR_OK && dout.hdr.artifact_kind == GGR_ARTIFACT_TRACE);
	b.hdr.artifact_kind = GGR_ARTIFACT_COUNTEREXAMPLE;
	assert(gengar_ggr_encode(&b, wire, sizeof(wire), &out_len) == GENGAR_OK);
	assert(gengar_ggr_decode(wire, out_len, &dout) == GENGAR_OK && dout.hdr.artifact_kind == GGR_ARTIFACT_COUNTEREXAMPLE);

	/* Malformed / truncated / bad version / unknown req_flags / corrupt checksum */
	assert(gengar_ggr_decode(wire, 10, &dout) == GENGAR_ERR_TRUNCATED);
	assert(gengar_ggr_decode(wire, out_len - 5, &dout) == GENGAR_ERR_TRUNCATED);

	uint8_t bad[4096];
	memcpy(bad, wire, out_len);
	bad[out_len - 1] ^= 0xFF; /* flip payload byte -> integrity hash fails */
	assert(gengar_ggr_decode(bad, out_len, &dout) == GENGAR_ERR_CORRUPT);

	memcpy(bad, wire, out_len);
	bad[4] = 99; /* unknown format_major */
	assert(gengar_ggr_decode(bad, out_len, &dout) == GENGAR_ERR_UNSUPPORTED_VERSION);

	memcpy(bad, wire, out_len);
	bad[19] = 0x80; /* unknown req_flags high bit */
	assert(gengar_ggr_decode(bad, out_len, &dout) == GENGAR_ERR_UNSUPPORTED_VERSION);

	/* Strict Replayer: exact match */
	gengar_ggr_replayer_t rep;
	gengar_ggr_replayer_init(&rep, dec_decs, 3);
	assert(gengar_ggr_replayer_check_caps(&rep, dec_caps, 2, caps, 2) == GENGAR_OK);
	for (uint32_t i = 0; i < 3; i++) assert(gengar_ggr_replayer_consume(&rep, &recs[i]) == GENGAR_OK);
	assert(gengar_ggr_replayer_finish(&rep, &dout.result, &b.result) == GENGAR_OK);

	/* Incompatible capability version */
	gengar_ggr_cap_entry_t bad_caps[2] = { caps[0], caps[1] };
	bad_caps[1].cap_version = 99;
	gengar_ggr_replayer_init(&rep, dec_decs, 3);
	assert(gengar_ggr_replayer_check_caps(&rep, dec_caps, 2, bad_caps, 2) == GENGAR_ERR_INCOMPATIBLE);
	assert(rep.div.kind == GGR_DIV_INCOMPATIBLE_CAP && rep.div.expected_cap_id == 4);

	/* Modified decision at record 1 */
	gengar_ggr_record_t mod_rec = recs[1];
	mod_rec.action_or_status = GENGAR_DECISION_DROP;
	gengar_ggr_replayer_init(&rep, dec_decs, 3);
	assert(gengar_ggr_replayer_consume(&rep, &recs[0]) == GENGAR_OK);
	assert(gengar_ggr_replayer_consume(&rep, &mod_rec) == GENGAR_ERR_DIVERGENCE);
	assert(rep.div.kind == GGR_DIV_ACTION_MISMATCH && rep.div.record_idx == 1);
	assert(rep.div.expected_action == GENGAR_DECISION_DELAY && rep.div.actual_action == GENGAR_DECISION_DROP);

	/* Extra unconsumed decision */
	gengar_ggr_replayer_init(&rep, dec_decs, 3);
	assert(gengar_ggr_replayer_consume(&rep, &recs[0]) == GENGAR_OK);
	assert(gengar_ggr_replayer_finish(&rep, &dout.result, &b.result) == GENGAR_ERR_DIVERGENCE);
	assert(rep.div.kind == GGR_DIV_EXTRA_DECISION && rep.div.record_idx == 1);

	/* Missing decision (simulation asks for 4th) */
	gengar_ggr_replayer_init(&rep, dec_decs, 2);
	assert(gengar_ggr_replayer_consume(&rep, &recs[0]) == GENGAR_OK);
	assert(gengar_ggr_replayer_consume(&rep, &recs[1]) == GENGAR_OK);
	assert(gengar_ggr_replayer_consume(&rep, &recs[2]) == GENGAR_ERR_DIVERGENCE);
	assert(rep.div.kind == GGR_DIV_MISSING_DECISION && rep.div.record_idx == 2);

	/* Explain divergence & timeline (readable + JSON) */
	uint8_t txt[2048];
	size_t n1 = gengar_ggr_explain_divergence(&rep.div, 0, txt, sizeof(txt) - 1);
	assert(n1 > 0); txt[n1] = 0;
	assert(strstr((const char *)txt, "missing_decision") != NULL);

	size_t n2 = gengar_ggr_explain_divergence(&rep.div, 1, txt, sizeof(txt) - 1);
	assert(n2 > 0); txt[n2] = 0;
	assert(strstr((const char *)txt, "\"divergence\":\"missing_decision\"") != NULL);

	size_t n3 = gengar_ggr_explain_timeline(recs, 3, &b.result, 0, txt, sizeof(txt) - 1);
	assert(n3 > 0); txt[n3] = 0;
	assert(strstr((const char *)txt, "TIMELINE records=3") != NULL);

	size_t n4 = gengar_ggr_explain_timeline(recs, 3, &b.result, 1, txt, sizeof(txt) - 1);
	assert(n4 > 0); txt[n4] = 0;
	assert(strstr((const char *)txt, "\"records\":[") != NULL);

	printf("  [PASS] T2/T3 .ggr format, streaming, strict replay & explain\n");
}

/* ============================================================================
 * T4: Restorable Checkpoints & Fork (Kernel + M3 SimEnv into Different Addresses)
 * ============================================================================ */

typedef struct {
	uint64_t counter;
	uint64_t accum;
} ckpt_cap_state_t;

static int32_t ckpt_cap_reset(gengar_kernel_t *k, gengar_cap_desc_t *d) {
	(void)k;
	ckpt_cap_state_t *st = (ckpt_cap_state_t *)(uintptr_t)d->user_ctx;
	st->counter = 0; st->accum = 0x13579BDFULL;
	return GENGAR_OK;
}

static int32_t ckpt_cap_step(gengar_kernel_t *k, gengar_cap_desc_t *d, uint64_t now_ns) {
	(void)k;
	ckpt_cap_state_t *st = (ckpt_cap_state_t *)(uintptr_t)d->user_ctx;
	st->counter++;
	st->accum = (st->accum * 6364136223846793005ULL) ^ (now_ns + st->counter);
	return GENGAR_OK;
}

static uint64_t ckpt_cap_snap(gengar_kernel_t *k, gengar_cap_desc_t *d) {
	(void)k;
	ckpt_cap_state_t *st = (ckpt_cap_state_t *)(uintptr_t)d->user_ctx;
	return st->accum ^ st->counter;
}

static int32_t ckpt_cap_save(gengar_kernel_t *k, gengar_cap_desc_t *d, uint8_t *buf, uint32_t cap, uint32_t *out_len) {
	(void)k;
	ckpt_cap_state_t *st = (ckpt_cap_state_t *)(uintptr_t)d->user_ctx;
	*out_len = 16;
	if (!buf || cap < 16) return GENGAR_ERR_BUF_TOO_SMALL;
	memcpy(buf, &st->counter, 8);
	memcpy(buf + 8, &st->accum, 8);
	return GENGAR_OK;
}

static int32_t ckpt_cap_load(gengar_kernel_t *k, gengar_cap_desc_t *d, const uint8_t *buf, uint32_t len) {
	(void)k;
	ckpt_cap_state_t *st = (ckpt_cap_state_t *)(uintptr_t)d->user_ctx;
	if (len != 16) return GENGAR_ERR_CORRUPT;
	memcpy(&st->counter, buf, 8);
	memcpy(&st->accum, buf + 8, 8);
	return GENGAR_OK;
}

static void setup_ckpt_kernel(gengar_kernel_t *k, gengar_cap_slot_t *caps, gengar_event_slot_t *ev_slots,
                              uint32_t *ev_heap, gengar_fault_scope_t *faults, ckpt_cap_state_t *st) {
	gengar_kernel_buffers_t bufs = {
		.struct_size = sizeof(gengar_kernel_buffers_t),
		.abi_version = GENGAR_CAP_ABI_VERSION,
		.caps = caps, .cap_cap = 4,
		.event_slots = ev_slots, .event_heap = ev_heap, .event_cap = 32,
		.faults = faults, .fault_cap = 16
	};
	assert(gengar_kernel_init(k, &bufs) == GENGAR_OK);
	gengar_kernel_set_sim_version(k, GENGAR_SIM_VERSION_GENGAR_V2);
	gengar_kernel_set_step_dt(k, 1000000);

	gengar_cap_desc_t d;
	gengar_cap_desc_init(&d);
	d.id = 10;
	d.kind = 0;
	d.cap_version = 1;
	d.ops_mask = GENGAR_CAP_OP_RESET | GENGAR_CAP_OP_STEP | GENGAR_CAP_OP_SNAP_HASH
	           | GENGAR_CAP_OP_SAVE_STATE | GENGAR_CAP_OP_LOAD_STATE;
	d.user_ctx = (uint64_t)(uintptr_t)st;
	d.reset_fn = (uint64_t)(uintptr_t)ckpt_cap_reset;
	d.step_fn = (uint64_t)(uintptr_t)ckpt_cap_step;
	d.snap_hash_fn = (uint64_t)(uintptr_t)ckpt_cap_snap;
	d.save_state_fn = (uint64_t)(uintptr_t)ckpt_cap_save;
	d.load_state_fn = (uint64_t)(uintptr_t)ckpt_cap_load;
	assert(gengar_kernel_register_cap(k, &d) == GENGAR_OK);
}

typedef struct {
	gengar_sim_env_t          env;
	gengar_process_t          proc;
	gengar_proc_node_t        pnodes[4];
	gengar_proc_listener_t    plisteners[4];
	gengar_net_v2_t           net;
	gengar_net_link_t         links[8];
	gengar_net_v2_pkt_t       pkts[16];
	uint8_t                   pbuf[2048];
	gengar_storage_v2_t       sto;
	gengar_storage_v2_entry_t sentries[16];
	gengar_clock_v2_t         clk;
	gengar_clock_v2_node_t    cnodes[4];
	gengar_clock_timer_t      timers[16];
	gengar_hook_registry_t    hooks;
	gengar_hook_entry_t       hentries[8];
	gengar_policy_t           policies[8];
} env_bundle_t;

static void init_env_bundle(env_bundle_t *b, uint64_t seed) {
	memset(b, 0, sizeof(*b));
	gengar_sim_env_init(&b->env, seed);
	gengar_proc_init(&b->proc, b->pnodes, 4, b->plisteners, 4, 1);
	gengar_net_v2_buffers_t nb = { b->links, b->pkts, b->pbuf, 8, 16, sizeof(b->pbuf), 4, 2, 0 };
	gengar_net_v2_init(&b->net, &nb);
	gengar_storage_v2_init(&b->sto, b->sentries, 16);
	assert(gengar_storage_v2_set_policy(&b->sto, GENGAR_DUR_STRICT_FSYNC, 4096) == GENGAR_OK);
	gengar_clock_v2_init(&b->clk, b->cnodes, 4, b->timers, 16);
	gengar_hooks_init(&b->hooks, b->hentries, 8, b->policies, 8, seed + 5);

	/* Register active DELAY policy on NET_SEND */
	gengar_policy_t pol;
	memset(&pol, 0, sizeof(pol));
	pol.policy_id = 77;
	pol.priority = 10;
	pol.flags = GENGAR_POLICY_FLAG_ACTIVE;
	pol.op_kind_filter = GENGAR_OP_NET_SEND;
	pol.node_filter = 0;
	pol.action = GENGAR_DECISION_DELAY;
	pol.base_prob_pct = 100;
	pol.delay_ns = 3000000;
	assert(gengar_hooks_add_policy(&b->hooks, &pol) == GENGAR_OK);

	gengar_net_v2_set_hooks(&b->net, &b->hooks);
	gengar_storage_v2_set_hooks(&b->sto, &b->hooks);
	gengar_clock_v2_set_hooks(&b->clk, &b->hooks);

	b->env.proc = &b->proc;
	b->env.net = &b->net;
	b->env.storage = &b->sto;
	b->env.clock = &b->clk;
	b->env.hooks = &b->hooks;
}

static void test_checkpoints_and_fork(void) {
	printf("[M4 T4] Restorable checkpoints & fork (Kernel + M3 SimEnv)...\n");

	/* 1. Kernel checkpoint + restore into different address + fork */
	gengar_kernel_t k1;
	gengar_cap_slot_t caps1[4];
	gengar_event_slot_t evs1[32];
	uint32_t heap1[32];
	gengar_fault_scope_t faults1[16];
	ckpt_cap_state_t st1 = {0, 0};
	setup_ckpt_kernel(&k1, caps1, evs1, heap1, faults1, &st1);

	assert(gengar_kernel_reset(&k1, 0xCAFEBABEULL) == GENGAR_OK);
	for (int s = 0; s < 5; s++) assert(gengar_kernel_step(&k1) == GENGAR_OK);

	size_t need = 0;
	assert(gengar_ckpt_kernel_size(&k1, 64, &need) == GENGAR_OK && need > 48);
	uint8_t *blob = (uint8_t *)malloc(need + 512);
	assert(blob != NULL);
	size_t saved_len = 0;
	assert(gengar_ckpt_kernel_save(&k1, 12345ULL, blob, need + 512, &saved_len) == GENGAR_OK);

	/* Validation rejects corrupt blob before mutating live state */
	uint8_t *corrupt = (uint8_t *)malloc(saved_len);
	memcpy(corrupt, blob, saved_len);
	corrupt[saved_len - 1] ^= 0x55;
	uint64_t out_cur = 0;
	uint64_t orig_hash_before = k1.trace_hash;
	assert(gengar_ckpt_kernel_load(&k1, corrupt, saved_len, &out_cur) == GENGAR_ERR_CORRUPT);
	assert(k1.trace_hash == orig_hash_before);
	free(corrupt);

	/* Restore into DIFFERENT memory addresses (heap-allocated kernel & backing arrays) */
	gengar_kernel_t *k2 = (gengar_kernel_t *)calloc(1, sizeof(*k2));
	gengar_cap_slot_t *caps2 = (gengar_cap_slot_t *)calloc(4, sizeof(*caps2));
	gengar_event_slot_t *evs2 = (gengar_event_slot_t *)calloc(32, sizeof(*evs2));
	uint32_t *heap2 = (uint32_t *)calloc(32, sizeof(*heap2));
	gengar_fault_scope_t *faults2 = (gengar_fault_scope_t *)calloc(16, sizeof(*faults2));
	ckpt_cap_state_t *st2 = (ckpt_cap_state_t *)calloc(1, sizeof(*st2));
	setup_ckpt_kernel(k2, caps2, evs2, heap2, faults2, st2);

	assert(gengar_ckpt_kernel_load(k2, blob, saved_len, &out_cur) == GENGAR_OK);
	assert(out_cur == 12345ULL && st2->counter == st1.counter && st2->accum == st1.accum);

	/* Continue both uninterrupted k1 and restored k2 for 10 more steps -> exact parity! */
	for (int s = 0; s < 10; s++) {
		assert(gengar_kernel_step(&k1) == GENGAR_OK);
		assert(gengar_kernel_step(k2) == GENGAR_OK);
	}
	vapor_result_t r1, r2;
	assert(gengar_kernel_finalize(&k1, &r1) == GENGAR_OK);
	assert(gengar_kernel_finalize(k2, &r2) == GENGAR_OK);
	assert(r1.trace_hash == r2.trace_hash && st1.accum == st2->accum);

	/* Fork isolation: fork k2 into k3, mutate k3, verify k2 unchanged */
	gengar_kernel_t k3;
	gengar_cap_slot_t caps3[4];
	gengar_event_slot_t evs3[32];
	uint32_t heap3[32];
	gengar_fault_scope_t faults3[16];
	ckpt_cap_state_t st3 = {0, 0};
	setup_ckpt_kernel(&k3, caps3, evs3, heap3, faults3, &st3);
	/* Re-load mid-run snapshot into k2 then fork to k3 */
	assert(gengar_ckpt_kernel_load(k2, blob, saved_len, &out_cur) == GENGAR_OK);
	uint8_t *scratch = (uint8_t *)malloc(need + 512);
	assert(gengar_ckpt_kernel_fork(k2, &k3, scratch, need + 512) == GENGAR_OK);
	uint64_t k2_accum_before = st2->accum;
	assert(gengar_kernel_step(&k3) == GENGAR_OK);
	assert(st3.accum != k2_accum_before && st2->accum == k2_accum_before);

	free(blob); free(scratch); free(k2); free(caps2); free(evs2); free(heap2); free(faults2); free(st2);

	/* 2. Full M3 GengarSimEnv checkpoint & restore into DIFFERENT address:
	 *    pending timer + delayed network payload + dirty volatile storage + active hook + crashed node! */
	env_bundle_t *e1 = (env_bundle_t *)calloc(1, sizeof(*e1));
	env_bundle_t *e2 = (env_bundle_t *)calloc(1, sizeof(*e2));
	env_bundle_t *e3 = (env_bundle_t *)calloc(1, sizeof(*e3));
	init_env_bundle(e1, 0x99887766ULL);
	init_env_bundle(e2, 0x11111111ULL); /* completely different initial seed & address */
	init_env_bundle(e3, 0x22222222ULL);

	gengar_sim_env_set_time(&e1->env, 1000000, 1);
	/* Dirty volatile write on node 0 + durable write on node 0 */
	uint32_t bw = 0;
	gengar_storage_write_req_t wr1 = {0, 64, 100, 0xBEEF1111ULL, 1000000};
	assert(gengar_storage_v2_write(&e1->sto, &wr1, &bw) == GENGAR_OK);
	assert(gengar_storage_v2_sync(&e1->sto, 0, 1000000) == GENGAR_OK);
	gengar_storage_write_req_t wr2 = {0, 32, 101, 0xCAFE2222ULL, 1500000};
	assert(gengar_storage_v2_write(&e1->sto, &wr2, &bw) == GENGAR_OK); /* dirty! */
	/* Delayed network send from node 0 -> node 1 (policy delays by 3ms -> due at 4.5ms) */
	assert(gengar_net_v2_connect(&e1->net, 0, 1, 1000000) == GENGAR_OK);
	const uint8_t payload[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	assert(gengar_net_v2_send(&e1->net, 0, 1, payload, 8, 1500000) == GENGAR_OK);
	/* Pending timer on node 1 firing at 5ms */
	assert(gengar_clock_v2_timer_set(&e1->clk, 1, 99, GENGAR_CLK_DOMAIN_MONO, 5000000, 0x777ULL) == GENGAR_OK);
	/* Crash node 2 */
	assert(gengar_sim_env_crash_node(&e1->env, 2, 1500000) == GENGAR_OK);

	/* Save SimEnv checkpoint */
	size_t esz = 0;
	assert(gengar_ckpt_env_size(&e1->env, &esz) == GENGAR_OK && esz > 48);
	uint8_t *eblob = (uint8_t *)malloc(esz + 1024);
	size_t elen = 0;
	assert(gengar_ckpt_env_save(&e1->env, eblob, esz + 1024, &elen) == GENGAR_OK);
	assert(elen == esz);

	/* Restore into e2 (different address) and fork into e3 */
	assert(gengar_ckpt_env_load(&e2->env, eblob, elen) == GENGAR_OK);
	assert(gengar_sim_env_snap_hash(&e1->env) == gengar_sim_env_snap_hash(&e2->env));

	uint8_t *escr = (uint8_t *)malloc(esz + 1024);
	assert(gengar_ckpt_env_fork(&e2->env, &e3->env, escr, esz + 1024) == GENGAR_OK);
	assert(gengar_sim_env_snap_hash(&e3->env) == gengar_sim_env_snap_hash(&e2->env));

	/* Continue both e1 and e2 through delivery, timer firing, sync & restart */
	gengar_sim_env_set_time(&e1->env, 5000000, 5);
	gengar_sim_env_set_time(&e2->env, 5000000, 5);
	uint8_t rx1[16], rx2[16];
	gengar_net_recv_meta_t m1, m2;
	assert(gengar_net_v2_recv(&e1->net, 1, 5000000, rx1, sizeof(rx1), &m1) == GENGAR_OK);
	assert(gengar_net_v2_recv(&e2->net, 1, 5000000, rx2, sizeof(rx2), &m2) == GENGAR_OK);
	assert(m1.src_node == m2.src_node && m1.len == 8 && m2.len == 8 && memcmp(rx1, rx2, 8) == 0);

	gengar_clock_timer_t t1, t2;
	assert(gengar_clock_v2_poll_timer(&e1->clk, &t1) == GENGAR_OK);
	assert(gengar_clock_v2_poll_timer(&e2->clk, &t2) == GENGAR_OK);
	assert(t1.timer_id == 99 && t2.timer_id == 99 && t1.user_ctx == 0x777ULL && t2.user_ctx == 0x777ULL);

	assert(gengar_storage_v2_sync(&e1->sto, 0, 5000000) == GENGAR_OK);
	assert(gengar_storage_v2_sync(&e2->sto, 0, 5000000) == GENGAR_OK);
	assert(gengar_sim_env_restart_node(&e1->env, 2, 5000000) == GENGAR_OK);
	assert(gengar_sim_env_restart_node(&e2->env, 2, 5000000) == GENGAR_OK);

	uint64_t h_e1 = gengar_sim_env_snap_hash(&e1->env);
	uint64_t h_e2 = gengar_sim_env_snap_hash(&e2->env);
	uint64_t h_e3 = gengar_sim_env_snap_hash(&e3->env);
	assert(h_e1 == h_e2);
	/* Fork isolation: e3 was NOT stepped, so its hash remains the checkpoint hash */
	assert(h_e3 != h_e1);

	free(eblob); free(escr); free(e1); free(e2); free(e3);
	printf("  [PASS] T4 Restorable checkpoints & fork (Kernel + M3 SimEnv)\n");
}

/* ============================================================================
 * T5: Expanded Counterexample Reduction (shrink_v2 & verify_standalone)
 * ============================================================================ */

typedef struct {
	uint32_t ckpt_calls;
	uint32_t fresh_calls;
	uint32_t invalid_rejected;
	uint32_t require_strong_hash;
	uint64_t target_detail_tag;
	gengar_shrink_decision_t *dec_ptr;
	uint32_t *dec_cnt_ptr;
} shrink_ctx_t;

/* Synthetic >3-move interdependent failure + non-monotonic parameter [40..60] + horizon >= 12 */
static int32_t eval_four_move_failure(uint64_t ctx, const vapor_scenario_config_t *cfg,
                                      const vapor_move_t *moves, uint32_t count, vapor_result_t *res) {
	shrink_ctx_t *sc = (shrink_ctx_t *)(uintptr_t)ctx;
	sc->fresh_calls++;
	memset(res, 0, sizeof(*res));
	res->passed = 1;
	res->steps_run = cfg->steps;
	res->moves_applied = count;
	uint64_t h = 0x5348524B00000001ULL ^ cfg->seed;
	int has_m1 = 0, has_m2 = 0, has_m3 = 0, has_m4 = 0;
	for (uint32_t i = 0; i < count; i++) {
		h = (h * 1099511628211ULL) ^ ((uint64_t)moves[i].kind << 32) ^ moves[i].move_seed ^ moves[i].intensity_pct;
		if (moves[i].at_step > cfg->steps) continue;
		if (moves[i].kind == VAPOR_MOVE_SMOKESCREEN && moves[i].intensity_pct >= 40 && moves[i].intensity_pct <= 60) has_m1 = 1;
		if (moves[i].kind == VAPOR_MOVE_CONFUSE_RAY) has_m2 = 1;
		if (moves[i].kind == VAPOR_MOVE_TRICK_ROOM) has_m3 = 1;
		if (moves[i].kind == VAPOR_MOVE_WILL_O_WISP) has_m4 = 1;
	}
	res->trace_hash = h;
	if (cfg->steps >= 12 && has_m1 && has_m2 && has_m3 && has_m4) {
		res->passed = 0;
		res->fail_kind = 1;
		res->fail_cap_id = 2;
		res->fail_inv_code = -404;
		res->fail_step = 12;
		res->steps_run = 12;
	}
	return GENGAR_OK;
}

static int32_t ckpt_prefix_eval(uint64_t ctx, const vapor_scenario_config_t *cfg,
                                const vapor_move_t *moves, uint32_t count, vapor_result_t *res) {
	shrink_ctx_t *sc = (shrink_ctx_t *)(uintptr_t)ctx;
	sc->ckpt_calls++;
	int32_t rc = eval_four_move_failure(ctx, cfg, moves, count, res);
	sc->fresh_calls--; /* don't double-count ckpt call as fresh */
	return rc;
}

static int32_t validate_no_zero_duration_spikes(uint64_t ctx, const vapor_scenario_config_t *cfg,
                                                const vapor_move_t *moves, uint32_t count) {
	shrink_ctx_t *sc = (shrink_ctx_t *)(uintptr_t)ctx;
	(void)cfg;
	for (uint32_t i = 0; i < count; i++) {
		/* Reject intensity == 0 on SMOKESCREEN as structurally invalid (not passing!) */
		if (moves[i].kind == VAPOR_MOVE_SMOKESCREEN && moves[i].intensity_pct == 0) {
			sc->invalid_rejected++;
			return GENGAR_ERR_INVALID_CANDIDATE;
		}
	}
	return GENGAR_OK;
}

static int32_t strong_match_cb(uint64_t ctx, const vapor_result_t *orig, const vapor_result_t *cand) {
	(void)ctx;
	return (orig->fail_step == cand->fail_step) ? 1 : 0;
}

static void test_shrink_v2(void) {
	printf("[M4 T5] Expanded counterexample reduction (shrink_v2 & standalone verify)...\n");

	vapor_scenario_config_t orig_cfg, out_cfg;
	memset(&orig_cfg, 0, sizeof(orig_cfg));
	memcpy(orig_cfg.name, "four_move_bug", 13);
	orig_cfg.name_len = 13;
	orig_cfg.seed = 777;
	orig_cfg.seeds = 1;
	orig_cfg.steps = 100;
	orig_cfg.step_ms = 10;
	orig_cfg.move_count = 10;

	vapor_move_t in_moves[10], out_moves[10], scr_moves[10];
	uint32_t order_buf[10];
	for (uint32_t i = 0; i < 10; i++) {
		gengar_move_init(&in_moves[i]);
		in_moves[i].at_step = i + 1;
		in_moves[i].move_seed = 0x1000ULL + i;
		in_moves[i].order_idx = i;
	}
	/* 4 required moves + 6 noise moves */
	in_moves[0].kind = VAPOR_MOVE_SPIKES;       in_moves[0].intensity_pct = 80; /* noise */
	in_moves[1].kind = VAPOR_MOVE_SMOKESCREEN;  in_moves[1].intensity_pct = 58; /* required, non-monotonic [40..60] */
	in_moves[2].kind = VAPOR_MOVE_DOUBLE_TEAM;  in_moves[2].intensity_pct = 50; /* noise */
	in_moves[3].kind = VAPOR_MOVE_CONFUSE_RAY;  in_moves[3].intensity_pct = 75; /* required */
	in_moves[4].kind = VAPOR_MOVE_SANDSTORM;    in_moves[4].intensity_pct = 30; /* noise */
	in_moves[5].kind = VAPOR_MOVE_TRICK_ROOM;   in_moves[5].param_i64 = 5000000;/* required */
	in_moves[6].kind = VAPOR_MOVE_THUNDER_WAVE; in_moves[6].duration_steps = 5; /* noise */
	in_moves[7].kind = VAPOR_MOVE_TOXIC;        in_moves[7].intensity_pct = 20; /* noise */
	in_moves[8].kind = VAPOR_MOVE_WILL_O_WISP;  in_moves[8].param_u32 = 3;      /* required */
	in_moves[9].kind = VAPOR_MOVE_DISABLE;      in_moves[9].param_i64 = -6;     /* noise */

	gengar_shrink_decision_t in_decs[3] = {
		{1, 1, 1, 10, GENGAR_DECISION_DELAY, 100},
		{2, 2, 1, 10, GENGAR_DECISION_DROP, 0},
		{3, 3, 1, 10, GENGAR_DECISION_PASS, 0},
	};
	gengar_shrink_decision_t out_decs[3], scr_decs[3];

	shrink_ctx_t sctx;
	memset(&sctx, 0, sizeof(sctx));

	gengar_shrink_plan_t plan;
	memset(&plan, 0, sizeof(plan));
	plan.orig_cfg = &orig_cfg;
	plan.out_cfg = &out_cfg;
	plan.in_moves = in_moves;
	plan.out_moves = out_moves;
	plan.scratch_moves = scr_moves;
	plan.order_buf = order_buf;
	plan.in_decisions = in_decs;
	plan.out_decisions = out_decs;
	plan.scratch_decisions = scr_decs;
	plan.in_count = 10;
	plan.in_decision_count = 3;
	plan.max_evals = 2048;
	plan.flags = GENGAR_SHRINK_FLAG_VERIFY_TWICE | GENGAR_SHRINK_FLAG_USE_CKPT_PREFIX;
	plan.user_ctx = (uint64_t)(uintptr_t)&sctx;
	plan.eval_fn = (uint64_t)(uintptr_t)eval_four_move_failure;
	plan.match_fn = (uint64_t)(uintptr_t)strong_match_cb;
	plan.validate_fn = (uint64_t)(uintptr_t)validate_no_zero_duration_spikes;
	plan.ckpt_prefix_fn = (uint64_t)(uintptr_t)ckpt_prefix_eval;

	gengar_shrink_report_t report;
	memset(&report, 0, sizeof(report));
	assert(gengar_shrink_v2(NULL, &plan, &report) == GENGAR_OK);

	assert(report.orig_move_count == 10);
	assert(report.final_move_count == 4); /* exact 4 interdependent moves retained! */
	assert(report.orig_steps == 100 && report.final_steps == 12); /* horizon reduced! */
	assert(report.invalid_candidates > 0); /* invalid candidates separated from passing! */
	assert(report.passing_candidates > 0);
	assert(report.checkpoint_hits > 0 && report.fresh_verifications > 0);
	assert(report.budget_exhausted == 0);
	/* Non-monotonic SMOKESCREEN intensity reduced from 58 into [40..57] without breaking */
	assert(out_moves[0].kind == VAPOR_MOVE_SMOKESCREEN && out_moves[0].intensity_pct >= 40 && out_moves[0].intensity_pct < 58);
	/* Decision stream reduced to 0 (all decisions turned into PASS & trimmed) */
	assert(report.final_decision_count == 0);

	/* Standalone TOML emission + reparse + double-run verification */
	uint8_t toml_buf[8192];
	size_t toml_len = 0;
	assert(gengar_shrink_verify_standalone(NULL, &plan, toml_buf, sizeof(toml_buf), &toml_len, &report) == GENGAR_OK);
	assert(toml_len > 0 && report.verified_twice == 1 && report.final_trace_hash != 0);

	uint32_t min_intensity = out_moves[0].intensity_pct;

	/* Budget exhaustion test: tiny budget reports budget_exhausted == 1 honestly */
	plan.max_evals = 3;
	gengar_shrink_report_t brep;
	memset(&brep, 0, sizeof(brep));
	assert(gengar_shrink_v2(NULL, &plan, &brep) == GENGAR_OK);
	assert(brep.budget_exhausted == 1 && brep.remaining_work > 0);

	printf("  [PASS] T5 shrink_v2 (10->4 moves, steps 100->%u, intensity 58->%u, invalid=%u, ckpt_hits=%u, fresh=%u, verified_twice=%u)\n",
	       report.final_steps, min_intensity, report.invalid_candidates,
	       report.checkpoint_hits, report.fresh_verifications, report.verified_twice);
}

int main(void) {
	test_ggr_format_replay_explain();
	test_checkpoints_and_fork();
	test_shrink_v2();
	printf("[ALL M4 TESTS PASSED]\n");
	return 0;
}
