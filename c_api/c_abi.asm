// c_api/c_abi.asm — Freestanding Dual-Arch C ABI Object Driver for VAPOR (`--emit obj --prune`)
// Bundles VAPOR Core (Types, Dispatch, Net, Storage, Clock, Coverage, Engine, Scenario)
// plus the C ABI wrappers (`c_api/c_api.asm`) into a single relocatable ELF64 object
// (`libvapor.a` / `libvapor.so`) with:
//   - Zero libc calls, zero OS syscalls, zero heap allocations, zero float/SIMD
//   - Zero global mutable state, zero DT_TEXTREL, zero undefined symbols (`nm -u`)
//   - Strictly STB_GLOBAL `vapor_*` public C symbols (all internal symbols STB_LOCAL)

import "vapor/lib.asm" as vapor
import "./c_api.hydro" as capi

// ============================================================================
// Public C ABI Symbol Exports (Zero-Byte Aliases -> Section-Relative STT_FUNC)
// ============================================================================

alias vapor_engine_init             = capi.vapor_engine_init
alias vapor_engine_set_coverage     = capi.vapor_engine_set_coverage
alias vapor_engine_set_step_dt      = capi.vapor_engine_set_step_dt
alias vapor_engine_register_cap     = capi.vapor_engine_register_cap
alias vapor_engine_register_net     = capi.vapor_engine_register_net
alias vapor_engine_register_storage = capi.vapor_engine_register_storage
alias vapor_engine_register_clock   = capi.vapor_engine_register_clock
alias vapor_engine_schedule_event   = capi.vapor_engine_schedule_event
alias vapor_engine_peek_ns          = capi.vapor_engine_peek_ns
alias vapor_engine_pop_event        = capi.vapor_engine_pop_event
alias vapor_engine_reset_all        = capi.vapor_engine_reset_all
alias vapor_engine_apply_move       = capi.vapor_engine_apply_move
alias vapor_engine_run_steps        = capi.vapor_engine_run_steps

alias vapor_net_init                = capi.vapor_net_init
alias vapor_net_set_payload_buf     = capi.vapor_net_set_payload_buf
alias vapor_net_set_deliver_cb      = capi.vapor_net_set_deliver_cb
alias vapor_net_set_base_latency    = capi.vapor_net_set_base_latency
alias vapor_net_send                = capi.vapor_net_send
alias vapor_net_recv                = capi.vapor_net_recv
alias vapor_net_is_partitioned      = capi.vapor_net_is_partitioned
alias vapor_net_node_is_crashed     = capi.vapor_net_node_is_crashed
alias vapor_net_node_is_stalled     = capi.vapor_net_node_is_stalled

alias vapor_storage_init            = capi.vapor_storage_init
alias vapor_storage_put             = capi.vapor_storage_put
alias vapor_storage_sync            = capi.vapor_storage_sync
alias vapor_storage_get             = capi.vapor_storage_get
alias vapor_storage_is_crashed      = capi.vapor_storage_is_crashed

alias vapor_clock_init              = capi.vapor_clock_init
alias vapor_clock_now_ns            = capi.vapor_clock_now_ns

alias vapor_coverage_init           = capi.vapor_coverage_init
alias vapor_coverage_reset          = capi.vapor_coverage_reset

alias vapor_move_init               = capi.vapor_move_init
alias vapor_move_from_name          = capi.vapor_move_from_name
alias vapor_move_name               = capi.vapor_move_name
alias vapor_move_is_cause           = capi.vapor_move_is_cause
alias vapor_move_is_cure            = capi.vapor_move_is_cure

alias vapor_scenario_config_init    = capi.vapor_scenario_config_init
alias vapor_scenario_parse_toml     = capi.vapor_scenario_parse_toml
alias vapor_scenario_generate_swarm = capi.vapor_scenario_generate_swarm
alias vapor_scenario_shrink         = capi.vapor_scenario_shrink
alias vapor_scenario_format_toml    = capi.vapor_scenario_format_toml

alias vapor_rng_seed                = capi.vapor_rng_seed
alias vapor_rng_derive              = capi.vapor_rng_derive
alias vapor_rng_next_u64            = capi.vapor_rng_next_u64
alias vapor_rng_range               = capi.vapor_rng_range
alias vapor_hash_mix_u64            = capi.vapor_hash_mix_u64
alias vapor_hash_bytes              = capi.vapor_hash_bytes

export vapor_engine_init, function
export vapor_engine_set_coverage, function
export vapor_engine_set_step_dt, function
export vapor_engine_register_cap, function
export vapor_engine_register_net, function
export vapor_engine_register_storage, function
export vapor_engine_register_clock, function
export vapor_engine_schedule_event, function
export vapor_engine_peek_ns, function
export vapor_engine_pop_event, function
export vapor_engine_reset_all, function
export vapor_engine_apply_move, function
export vapor_engine_run_steps, function

export vapor_net_init, function
export vapor_net_set_payload_buf, function
export vapor_net_set_deliver_cb, function
export vapor_net_set_base_latency, function
export vapor_net_send, function
export vapor_net_recv, function
export vapor_net_is_partitioned, function
export vapor_net_node_is_crashed, function
export vapor_net_node_is_stalled, function

export vapor_storage_init, function
export vapor_storage_put, function
export vapor_storage_sync, function
export vapor_storage_get, function
export vapor_storage_is_crashed, function

export vapor_clock_init, function
export vapor_clock_now_ns, function

export vapor_coverage_init, function
export vapor_coverage_reset, function

export vapor_move_init, function
export vapor_move_from_name, function
export vapor_move_name, function
export vapor_move_is_cause, function
export vapor_move_is_cure, function

export vapor_scenario_config_init, function
export vapor_scenario_parse_toml, function
export vapor_scenario_generate_swarm, function
export vapor_scenario_shrink, function
export vapor_scenario_format_toml, function

export vapor_rng_seed, function
export vapor_rng_derive, function
export vapor_rng_next_u64, function
export vapor_rng_range, function
export vapor_hash_mix_u64, function
export vapor_hash_bytes, function

// ============================================================================
// Read-Only Data & Executable Text Sections
// ============================================================================

region rodata, alloc, align=16
	emit vapor.rodata
end

region text, alloc, exec, align=16
	emit vapor.text
	emit capi.text
end
