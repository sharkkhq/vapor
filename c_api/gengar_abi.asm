// Freestanding M2 Gengar C ABI object driver. All public symbols are STB_GLOBAL.
module_version 2, 0, 0

import "gengar/lib.asm" as gengar
import "./gengar_api.hydro" as capi

alias gengar_catalog_move_count = capi.gengar_catalog_move_count
alias gengar_catalog_move_kind_at = capi.gengar_catalog_move_kind_at
alias gengar_move_from_name = capi.gengar_move_from_name
alias gengar_move_name = capi.gengar_move_name
alias gengar_move_descriptive_name = capi.gengar_move_descriptive_name
alias gengar_move_summary = capi.gengar_move_summary
alias gengar_move_init = capi.gengar_move_init
alias gengar_move_is_cause = capi.gengar_move_is_cause
alias gengar_move_is_cure = capi.gengar_move_is_cure
alias gengar_schedule_compile = capi.gengar_schedule_compile
alias gengar_cap_desc_init = capi.gengar_cap_desc_init
alias gengar_kernel_init = capi.gengar_kernel_init
alias gengar_kernel_set_sim_version = capi.gengar_kernel_set_sim_version
alias gengar_kernel_set_step_dt = capi.gengar_kernel_set_step_dt
alias gengar_kernel_set_coverage = capi.gengar_kernel_set_coverage
alias gengar_kernel_set_event_driven = capi.gengar_kernel_set_event_driven
alias gengar_kernel_set_work_budget = capi.gengar_kernel_set_work_budget
alias gengar_kernel_set_schedule = capi.gengar_kernel_set_schedule
alias gengar_kernel_register_cap = capi.gengar_kernel_register_cap
alias gengar_kernel_register_net = capi.gengar_kernel_register_net
alias gengar_kernel_register_storage = capi.gengar_kernel_register_storage
alias gengar_kernel_register_clock = capi.gengar_kernel_register_clock
alias gengar_kernel_cap_rng = capi.gengar_kernel_cap_rng
alias gengar_kernel_cap_report_fault = capi.gengar_kernel_cap_report_fault
alias gengar_kernel_cap_save_state = capi.gengar_kernel_cap_save_state
alias gengar_kernel_cap_load_state = capi.gengar_kernel_cap_load_state
alias gengar_kernel_schedule_event = capi.gengar_kernel_schedule_event
alias gengar_kernel_peek_ns = capi.gengar_kernel_peek_ns
alias gengar_kernel_pop_event = capi.gengar_kernel_pop_event
alias gengar_kernel_cancel_event = capi.gengar_kernel_cancel_event
alias gengar_kernel_reset = capi.gengar_kernel_reset
alias gengar_kernel_apply_move = capi.gengar_kernel_apply_move
alias gengar_kernel_step_phase = capi.gengar_kernel_step_phase
alias gengar_kernel_step = capi.gengar_kernel_step
alias gengar_kernel_advance_to = capi.gengar_kernel_advance_to
alias gengar_kernel_run_until = capi.gengar_kernel_run_until
alias gengar_kernel_finalize = capi.gengar_kernel_finalize
alias gengar_kernel_run_steps = capi.gengar_kernel_run_steps
alias gengar_net_init = capi.gengar_net_init
alias gengar_net_set_payload_buf = capi.gengar_net_set_payload_buf
alias gengar_net_set_deliver_cb = capi.gengar_net_set_deliver_cb
alias gengar_net_set_base_latency = capi.gengar_net_set_base_latency
alias gengar_net_send = capi.gengar_net_send
alias gengar_net_recv = capi.gengar_net_recv
alias gengar_net_is_partitioned = capi.gengar_net_is_partitioned
alias gengar_net_node_is_crashed = capi.gengar_net_node_is_crashed
alias gengar_net_node_is_stalled = capi.gengar_net_node_is_stalled
alias gengar_storage_init = capi.gengar_storage_init
alias gengar_storage_put = capi.gengar_storage_put
alias gengar_storage_sync = capi.gengar_storage_sync
alias gengar_storage_get = capi.gengar_storage_get
alias gengar_storage_is_crashed = capi.gengar_storage_is_crashed
alias gengar_clock_init = capi.gengar_clock_init
alias gengar_clock_now_ns = capi.gengar_clock_now_ns
alias gengar_coverage_init = capi.gengar_coverage_init
alias gengar_coverage_reset = capi.gengar_coverage_reset
alias gengar_scenario_config_init = capi.gengar_scenario_config_init
alias gengar_scenario_meta_init = capi.gengar_scenario_meta_init
alias gengar_scenario_parse_toml = capi.gengar_scenario_parse_toml
alias gengar_scenario_format_toml = capi.gengar_scenario_format_toml
alias gengar_rng_seed = capi.gengar_rng_seed
alias gengar_rng_derive = capi.gengar_rng_derive
alias gengar_rng_next_u64 = capi.gengar_rng_next_u64
alias gengar_rng_range = capi.gengar_rng_range
alias gengar_hash_mix_u64 = capi.gengar_hash_mix_u64
alias gengar_hash_bytes = capi.gengar_hash_bytes

export gengar_catalog_move_count, function
export gengar_catalog_move_kind_at, function
export gengar_move_from_name, function
export gengar_move_name, function
export gengar_move_descriptive_name, function
export gengar_move_summary, function
export gengar_move_init, function
export gengar_move_is_cause, function
export gengar_move_is_cure, function
export gengar_schedule_compile, function
export gengar_cap_desc_init, function
export gengar_kernel_init, function
export gengar_kernel_set_sim_version, function
export gengar_kernel_set_step_dt, function
export gengar_kernel_set_coverage, function
export gengar_kernel_set_event_driven, function
export gengar_kernel_set_work_budget, function
export gengar_kernel_set_schedule, function
export gengar_kernel_register_cap, function
export gengar_kernel_register_net, function
export gengar_kernel_register_storage, function
export gengar_kernel_register_clock, function
export gengar_kernel_cap_rng, function
export gengar_kernel_cap_report_fault, function
export gengar_kernel_cap_save_state, function
export gengar_kernel_cap_load_state, function
export gengar_kernel_schedule_event, function
export gengar_kernel_peek_ns, function
export gengar_kernel_pop_event, function
export gengar_kernel_cancel_event, function
export gengar_kernel_reset, function
export gengar_kernel_apply_move, function
export gengar_kernel_step_phase, function
export gengar_kernel_step, function
export gengar_kernel_advance_to, function
export gengar_kernel_run_until, function
export gengar_kernel_finalize, function
export gengar_kernel_run_steps, function
export gengar_net_init, function
export gengar_net_set_payload_buf, function
export gengar_net_set_deliver_cb, function
export gengar_net_set_base_latency, function
export gengar_net_send, function
export gengar_net_recv, function
export gengar_net_is_partitioned, function
export gengar_net_node_is_crashed, function
export gengar_net_node_is_stalled, function
export gengar_storage_init, function
export gengar_storage_put, function
export gengar_storage_sync, function
export gengar_storage_get, function
export gengar_storage_is_crashed, function
export gengar_clock_init, function
export gengar_clock_now_ns, function
export gengar_coverage_init, function
export gengar_coverage_reset, function
export gengar_scenario_config_init, function
export gengar_scenario_meta_init, function
export gengar_scenario_parse_toml, function
export gengar_scenario_format_toml, function
export gengar_rng_seed, function
export gengar_rng_derive, function
export gengar_rng_next_u64, function
export gengar_rng_range, function
export gengar_hash_mix_u64, function
export gengar_hash_bytes, function

region rodata, alloc, align=16
	emit gengar.rodata
end

region text, alloc, exec, align=16
	emit gengar.text
	emit capi.text
end
