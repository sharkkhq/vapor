// Freestanding M2 Gengar C ABI object driver. All public symbols are STB_GLOBAL.
module_version 2, 0, 0

import "gengar/lib.asm" as gengar
import "./gengar_api.hydro" as capi
import "./gengar_m3_api.hydro" as m3api
import "./gengar_m4_api.hydro" as m4api
import "./gengar_m5_api.hydro" as m5api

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

alias gengar_obs_scratch_bytes = m3api.gengar_obs_scratch_bytes
alias gengar_obs_init = m3api.gengar_obs_init
alias gengar_obs_reset = m3api.gengar_obs_reset
alias gengar_obs_set_enabled = m3api.gengar_obs_set_enabled
alias gengar_obs_set_filter = m3api.gengar_obs_set_filter
alias gengar_obs_set_callback = m3api.gengar_obs_set_callback
alias gengar_obs_is_truncated = m3api.gengar_obs_is_truncated
alias gengar_obs_record_at = m3api.gengar_obs_record_at
alias gengar_hooks_scratch_bytes = m3api.gengar_hooks_scratch_bytes
alias gengar_hooks_legal_decisions = m3api.gengar_hooks_legal_decisions
alias gengar_hooks_init = m3api.gengar_hooks_init
alias gengar_hooks_set_observer = m3api.gengar_hooks_set_observer
alias gengar_hooks_reset = m3api.gengar_hooks_reset
alias gengar_hooks_step = m3api.gengar_hooks_step
alias gengar_hooks_register = m3api.gengar_hooks_register
alias gengar_hooks_set_enabled = m3api.gengar_hooks_set_enabled
alias gengar_hooks_add_policy = m3api.gengar_hooks_add_policy
alias gengar_hooks_cure_policies = m3api.gengar_hooks_cure_policies
alias gengar_hooks_clear_policies = m3api.gengar_hooks_clear_policies
alias gengar_hooks_eval = m3api.gengar_hooks_eval
alias gengar_inv_init = m3api.gengar_inv_init
alias gengar_inv_set_observer = m3api.gengar_inv_set_observer
alias gengar_inv_reset = m3api.gengar_inv_reset
alias gengar_inv_record_failure = m3api.gengar_inv_record_failure
alias gengar_inv_arm_liveness = m3api.gengar_inv_arm_liveness
alias gengar_inv_satisfy_liveness = m3api.gengar_inv_satisfy_liveness
alias gengar_inv_check_liveness = m3api.gengar_inv_check_liveness
alias gengar_proc_init = m3api.gengar_proc_init
alias gengar_proc_set_hooks = m3api.gengar_proc_set_hooks
alias gengar_proc_set_observer = m3api.gengar_proc_set_observer
alias gengar_proc_reset = m3api.gengar_proc_reset
alias gengar_proc_register_listener = m3api.gengar_proc_register_listener
alias gengar_proc_is_up = m3api.gengar_proc_is_up
alias gengar_proc_is_crashed = m3api.gengar_proc_is_crashed
alias gengar_proc_incarnation = m3api.gengar_proc_incarnation
alias gengar_proc_io_begin = m3api.gengar_proc_io_begin
alias gengar_proc_io_end = m3api.gengar_proc_io_end
alias gengar_proc_crash = m3api.gengar_proc_crash
alias gengar_proc_restart = m3api.gengar_proc_restart
alias gengar_proc_snap_hash = m3api.gengar_proc_snap_hash
alias gengar_net_v2_init = m3api.gengar_net_v2_init
alias gengar_net_v2_set_hooks = m3api.gengar_net_v2_set_hooks
alias gengar_net_v2_set_observer = m3api.gengar_net_v2_set_observer
alias gengar_net_v2_set_deliver_cb = m3api.gengar_net_v2_set_deliver_cb
alias gengar_net_v2_reset = m3api.gengar_net_v2_reset
alias gengar_net_v2_config_link = m3api.gengar_net_v2_config_link
alias gengar_net_v2_set_partition = m3api.gengar_net_v2_set_partition
alias gengar_net_v2_connect = m3api.gengar_net_v2_connect
alias gengar_net_v2_disconnect = m3api.gengar_net_v2_disconnect
alias gengar_net_v2_conn_state = m3api.gengar_net_v2_conn_state
alias gengar_net_v2_send = m3api.gengar_net_v2_send
alias gengar_net_v2_deliver_due = m3api.gengar_net_v2_deliver_due
alias gengar_net_v2_recv = m3api.gengar_net_v2_recv
alias gengar_net_v2_on_node_crash = m3api.gengar_net_v2_on_node_crash
alias gengar_net_v2_on_node_restart = m3api.gengar_net_v2_on_node_restart
alias gengar_net_v2_next_wakeup_ns = m3api.gengar_net_v2_next_wakeup_ns
alias gengar_net_v2_snap_hash = m3api.gengar_net_v2_snap_hash
alias gengar_storage_v2_init = m3api.gengar_storage_v2_init
alias gengar_storage_v2_set_hooks = m3api.gengar_storage_v2_set_hooks
alias gengar_storage_v2_set_observer = m3api.gengar_storage_v2_set_observer
alias gengar_storage_v2_set_policy = m3api.gengar_storage_v2_set_policy
alias gengar_storage_v2_arm_crash_point = m3api.gengar_storage_v2_arm_crash_point
alias gengar_storage_v2_reset = m3api.gengar_storage_v2_reset
alias gengar_storage_v2_write = m3api.gengar_storage_v2_write
alias gengar_storage_v2_read = m3api.gengar_storage_v2_read
alias gengar_storage_v2_sync = m3api.gengar_storage_v2_sync
alias gengar_storage_v2_on_node_crash = m3api.gengar_storage_v2_on_node_crash
alias gengar_storage_v2_on_node_restart = m3api.gengar_storage_v2_on_node_restart
alias gengar_storage_v2_has_durable = m3api.gengar_storage_v2_has_durable
alias gengar_storage_v2_snap_hash = m3api.gengar_storage_v2_snap_hash
alias gengar_fs_init = m3api.gengar_fs_init
alias gengar_fs_set_hooks = m3api.gengar_fs_set_hooks
alias gengar_fs_set_observer = m3api.gengar_fs_set_observer
alias gengar_fs_reset = m3api.gengar_fs_reset
alias gengar_fs_mkdir = m3api.gengar_fs_mkdir
alias gengar_fs_open = m3api.gengar_fs_open
alias gengar_fs_close = m3api.gengar_fs_close
alias gengar_fs_write = m3api.gengar_fs_write
alias gengar_fs_read = m3api.gengar_fs_read
alias gengar_fs_truncate = m3api.gengar_fs_truncate
alias gengar_fs_rename = m3api.gengar_fs_rename
alias gengar_fs_unlink = m3api.gengar_fs_unlink
alias gengar_fs_sync = m3api.gengar_fs_sync
alias gengar_fs_lookup = m3api.gengar_fs_lookup
alias gengar_fs_on_node_crash = m3api.gengar_fs_on_node_crash
alias gengar_fs_on_node_restart = m3api.gengar_fs_on_node_restart
alias gengar_fs_snap_hash = m3api.gengar_fs_snap_hash
alias gengar_clock_v2_init = m3api.gengar_clock_v2_init
alias gengar_clock_v2_set_hooks = m3api.gengar_clock_v2_set_hooks
alias gengar_clock_v2_set_observer = m3api.gengar_clock_v2_set_observer
alias gengar_clock_v2_reset = m3api.gengar_clock_v2_reset
alias gengar_clock_v2_set_mono_drift = m3api.gengar_clock_v2_set_mono_drift
alias gengar_clock_v2_set_wall_skew = m3api.gengar_clock_v2_set_wall_skew
alias gengar_clock_v2_set_wall_drift = m3api.gengar_clock_v2_set_wall_drift
alias gengar_clock_v2_wall_jump = m3api.gengar_clock_v2_wall_jump
alias gengar_clock_v2_freeze = m3api.gengar_clock_v2_freeze
alias gengar_clock_v2_unfreeze = m3api.gengar_clock_v2_unfreeze
alias gengar_clock_v2_mono_ns = m3api.gengar_clock_v2_mono_ns
alias gengar_clock_v2_wall_ns = m3api.gengar_clock_v2_wall_ns
alias gengar_clock_v2_timer_set = m3api.gengar_clock_v2_timer_set
alias gengar_clock_v2_timer_cancel = m3api.gengar_clock_v2_timer_cancel
alias gengar_clock_v2_poll_timer = m3api.gengar_clock_v2_poll_timer
alias gengar_clock_v2_next_wakeup_ns = m3api.gengar_clock_v2_next_wakeup_ns
alias gengar_clock_v2_on_node_crash = m3api.gengar_clock_v2_on_node_crash
alias gengar_clock_v2_on_node_restart = m3api.gengar_clock_v2_on_node_restart
alias gengar_clock_v2_snap_hash = m3api.gengar_clock_v2_snap_hash
alias gengar_sched_init = m3api.gengar_sched_init
alias gengar_sched_set_hooks = m3api.gengar_sched_set_hooks
alias gengar_sched_set_observer = m3api.gengar_sched_set_observer
alias gengar_sched_reset = m3api.gengar_sched_reset
alias gengar_sched_spawn = m3api.gengar_sched_spawn
alias gengar_sched_yield = m3api.gengar_sched_yield
alias gengar_sched_block_wait = m3api.gengar_sched_block_wait
alias gengar_sched_block_timer = m3api.gengar_sched_block_timer
alias gengar_sched_wake_key = m3api.gengar_sched_wake_key
alias gengar_sched_wake_task = m3api.gengar_sched_wake_task
alias gengar_sched_complete = m3api.gengar_sched_complete
alias gengar_sched_on_node_crash = m3api.gengar_sched_on_node_crash
alias gengar_sched_ready_count = m3api.gengar_sched_ready_count
alias gengar_sched_ready_list = m3api.gengar_sched_ready_list
alias gengar_sched_next_wakeup_ns = m3api.gengar_sched_next_wakeup_ns
alias gengar_sched_select_next = m3api.gengar_sched_select_next
alias gengar_sched_snap_hash = m3api.gengar_sched_snap_hash
alias gengar_res_init = m3api.gengar_res_init
alias gengar_res_set_hooks = m3api.gengar_res_set_hooks
alias gengar_res_set_observer = m3api.gengar_res_set_observer
alias gengar_res_reset = m3api.gengar_res_reset
alias gengar_res_set_limits = m3api.gengar_res_set_limits
alias gengar_res_alloc = m3api.gengar_res_alloc
alias gengar_res_free = m3api.gengar_res_free
alias gengar_res_fd_open = m3api.gengar_res_fd_open
alias gengar_res_fd_close = m3api.gengar_res_fd_close
alias gengar_res_queue_acquire = m3api.gengar_res_queue_acquire
alias gengar_res_queue_release = m3api.gengar_res_queue_release
alias gengar_res_on_node_crash = m3api.gengar_res_on_node_crash
alias gengar_res_is_clean = m3api.gengar_res_is_clean
alias gengar_res_snap_hash = m3api.gengar_res_snap_hash
alias gengar_disc_init = m3api.gengar_disc_init
alias gengar_disc_set_hooks = m3api.gengar_disc_set_hooks
alias gengar_disc_set_observer = m3api.gengar_disc_set_observer
alias gengar_disc_reset = m3api.gengar_disc_reset
alias gengar_disc_set_partition = m3api.gengar_disc_set_partition
alias gengar_disc_register = m3api.gengar_disc_register
alias gengar_disc_unregister = m3api.gengar_disc_unregister
alias gengar_disc_expire = m3api.gengar_disc_expire
alias gengar_disc_on_node_crash = m3api.gengar_disc_on_node_crash
alias gengar_disc_resolve = m3api.gengar_disc_resolve
alias gengar_disc_snap_hash = m3api.gengar_disc_snap_hash
alias gengar_sim_env_init = m3api.gengar_sim_env_init
alias gengar_sim_env_set_time = m3api.gengar_sim_env_set_time
alias gengar_sim_env_crash_node = m3api.gengar_sim_env_crash_node
alias gengar_sim_env_restart_node = m3api.gengar_sim_env_restart_node
alias gengar_sim_env_snap_hash = m3api.gengar_sim_env_snap_hash
alias gengar_normal_env_init = m3api.gengar_normal_env_init
alias gengar_svc_init_simulated = m3api.gengar_svc_init_simulated
alias gengar_svc_init_normal = m3api.gengar_svc_init_normal
alias gengar_svc_net_send = m3api.gengar_svc_net_send
alias gengar_svc_net_recv = m3api.gengar_svc_net_recv
alias gengar_svc_storage_write = m3api.gengar_svc_storage_write
alias gengar_svc_storage_read = m3api.gengar_svc_storage_read
alias gengar_svc_storage_sync = m3api.gengar_svc_storage_sync
alias gengar_svc_clock_now = m3api.gengar_svc_clock_now
alias gengar_svc_rng_u64 = m3api.gengar_svc_rng_u64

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

export gengar_obs_scratch_bytes, function
export gengar_obs_init, function
export gengar_obs_reset, function
export gengar_obs_set_enabled, function
export gengar_obs_set_filter, function
export gengar_obs_set_callback, function
export gengar_obs_is_truncated, function
export gengar_obs_record_at, function
export gengar_hooks_scratch_bytes, function
export gengar_hooks_legal_decisions, function
export gengar_hooks_init, function
export gengar_hooks_set_observer, function
export gengar_hooks_reset, function
export gengar_hooks_step, function
export gengar_hooks_register, function
export gengar_hooks_set_enabled, function
export gengar_hooks_add_policy, function
export gengar_hooks_cure_policies, function
export gengar_hooks_clear_policies, function
export gengar_hooks_eval, function
export gengar_inv_init, function
export gengar_inv_set_observer, function
export gengar_inv_reset, function
export gengar_inv_record_failure, function
export gengar_inv_arm_liveness, function
export gengar_inv_satisfy_liveness, function
export gengar_inv_check_liveness, function
export gengar_proc_init, function
export gengar_proc_set_hooks, function
export gengar_proc_set_observer, function
export gengar_proc_reset, function
export gengar_proc_register_listener, function
export gengar_proc_is_up, function
export gengar_proc_is_crashed, function
export gengar_proc_incarnation, function
export gengar_proc_io_begin, function
export gengar_proc_io_end, function
export gengar_proc_crash, function
export gengar_proc_restart, function
export gengar_proc_snap_hash, function
export gengar_net_v2_init, function
export gengar_net_v2_set_hooks, function
export gengar_net_v2_set_observer, function
export gengar_net_v2_set_deliver_cb, function
export gengar_net_v2_reset, function
export gengar_net_v2_config_link, function
export gengar_net_v2_set_partition, function
export gengar_net_v2_connect, function
export gengar_net_v2_disconnect, function
export gengar_net_v2_conn_state, function
export gengar_net_v2_send, function
export gengar_net_v2_deliver_due, function
export gengar_net_v2_recv, function
export gengar_net_v2_on_node_crash, function
export gengar_net_v2_on_node_restart, function
export gengar_net_v2_next_wakeup_ns, function
export gengar_net_v2_snap_hash, function
export gengar_storage_v2_init, function
export gengar_storage_v2_set_hooks, function
export gengar_storage_v2_set_observer, function
export gengar_storage_v2_set_policy, function
export gengar_storage_v2_arm_crash_point, function
export gengar_storage_v2_reset, function
export gengar_storage_v2_write, function
export gengar_storage_v2_read, function
export gengar_storage_v2_sync, function
export gengar_storage_v2_on_node_crash, function
export gengar_storage_v2_on_node_restart, function
export gengar_storage_v2_has_durable, function
export gengar_storage_v2_snap_hash, function
export gengar_fs_init, function
export gengar_fs_set_hooks, function
export gengar_fs_set_observer, function
export gengar_fs_reset, function
export gengar_fs_mkdir, function
export gengar_fs_open, function
export gengar_fs_close, function
export gengar_fs_write, function
export gengar_fs_read, function
export gengar_fs_truncate, function
export gengar_fs_rename, function
export gengar_fs_unlink, function
export gengar_fs_sync, function
export gengar_fs_lookup, function
export gengar_fs_on_node_crash, function
export gengar_fs_on_node_restart, function
export gengar_fs_snap_hash, function
export gengar_clock_v2_init, function
export gengar_clock_v2_set_hooks, function
export gengar_clock_v2_set_observer, function
export gengar_clock_v2_reset, function
export gengar_clock_v2_set_mono_drift, function
export gengar_clock_v2_set_wall_skew, function
export gengar_clock_v2_set_wall_drift, function
export gengar_clock_v2_wall_jump, function
export gengar_clock_v2_freeze, function
export gengar_clock_v2_unfreeze, function
export gengar_clock_v2_mono_ns, function
export gengar_clock_v2_wall_ns, function
export gengar_clock_v2_timer_set, function
export gengar_clock_v2_timer_cancel, function
export gengar_clock_v2_poll_timer, function
export gengar_clock_v2_next_wakeup_ns, function
export gengar_clock_v2_on_node_crash, function
export gengar_clock_v2_on_node_restart, function
export gengar_clock_v2_snap_hash, function
export gengar_sched_init, function
export gengar_sched_set_hooks, function
export gengar_sched_set_observer, function
export gengar_sched_reset, function
export gengar_sched_spawn, function
export gengar_sched_yield, function
export gengar_sched_block_wait, function
export gengar_sched_block_timer, function
export gengar_sched_wake_key, function
export gengar_sched_wake_task, function
export gengar_sched_complete, function
export gengar_sched_on_node_crash, function
export gengar_sched_ready_count, function
export gengar_sched_ready_list, function
export gengar_sched_next_wakeup_ns, function
export gengar_sched_select_next, function
export gengar_sched_snap_hash, function
export gengar_res_init, function
export gengar_res_set_hooks, function
export gengar_res_set_observer, function
export gengar_res_reset, function
export gengar_res_set_limits, function
export gengar_res_alloc, function
export gengar_res_free, function
export gengar_res_fd_open, function
export gengar_res_fd_close, function
export gengar_res_queue_acquire, function
export gengar_res_queue_release, function
export gengar_res_on_node_crash, function
export gengar_res_is_clean, function
export gengar_res_snap_hash, function
export gengar_disc_init, function
export gengar_disc_set_hooks, function
export gengar_disc_set_observer, function
export gengar_disc_reset, function
export gengar_disc_set_partition, function
export gengar_disc_register, function
export gengar_disc_unregister, function
export gengar_disc_expire, function
export gengar_disc_on_node_crash, function
export gengar_disc_resolve, function
export gengar_disc_snap_hash, function
export gengar_sim_env_init, function
export gengar_sim_env_set_time, function
export gengar_sim_env_crash_node, function
export gengar_sim_env_restart_node, function
export gengar_sim_env_snap_hash, function
export gengar_normal_env_init, function
export gengar_svc_init_simulated, function
export gengar_svc_init_normal, function
export gengar_svc_net_send, function
export gengar_svc_net_recv, function
export gengar_svc_storage_write, function
export gengar_svc_storage_read, function
export gengar_svc_storage_sync, function
export gengar_svc_clock_now, function
export gengar_svc_rng_u64, function

// M4 Replay, Explain, Checkpoints, Fork & Shrink v2 aliases and exports
alias gengar_ggr_stream_writer_init = m4api.gengar_ggr_stream_writer_init
alias gengar_ggr_stream_write = m4api.gengar_ggr_stream_write
alias gengar_ggr_stream_flush = m4api.gengar_ggr_stream_flush
alias gengar_ggr_stream_reader_init = m4api.gengar_ggr_stream_reader_init
alias gengar_ggr_stream_read_exact = m4api.gengar_ggr_stream_read_exact
alias gengar_ggr_encoded_size = m4api.gengar_ggr_encoded_size
alias gengar_ggr_encode = m4api.gengar_ggr_encode
alias gengar_ggr_encode_stream = m4api.gengar_ggr_encode_stream
alias gengar_ggr_decode = m4api.gengar_ggr_decode
alias gengar_ggr_recorder_init = m4api.gengar_ggr_recorder_init
alias gengar_ggr_recorder_set_parent = m4api.gengar_ggr_recorder_set_parent
alias gengar_ggr_recorder_emit = m4api.gengar_ggr_recorder_emit
alias gengar_ggr_replayer_init = m4api.gengar_ggr_replayer_init
alias gengar_ggr_replayer_check_caps = m4api.gengar_ggr_replayer_check_caps
alias gengar_ggr_replayer_consume = m4api.gengar_ggr_replayer_consume
alias gengar_ggr_replayer_finish = m4api.gengar_ggr_replayer_finish
alias gengar_ggr_compare_traces = m4api.gengar_ggr_compare_traces
alias gengar_ggr_explain_divergence = m4api.gengar_ggr_explain_divergence
alias gengar_ggr_explain_timeline = m4api.gengar_ggr_explain_timeline
alias gengar_ckpt_kernel_size = m4api.gengar_ckpt_kernel_size
alias gengar_ckpt_kernel_save = m4api.gengar_ckpt_kernel_save
alias gengar_ckpt_kernel_validate = m4api.gengar_ckpt_kernel_validate
alias gengar_ckpt_kernel_load = m4api.gengar_ckpt_kernel_load
alias gengar_ckpt_kernel_fork = m4api.gengar_ckpt_kernel_fork
alias gengar_ckpt_env_size = m4api.gengar_ckpt_env_size
alias gengar_ckpt_env_save = m4api.gengar_ckpt_env_save
alias gengar_ckpt_env_validate = m4api.gengar_ckpt_env_validate
alias gengar_ckpt_env_load = m4api.gengar_ckpt_env_load
alias gengar_ckpt_env_fork = m4api.gengar_ckpt_env_fork
alias gengar_shrink_v2 = m4api.gengar_shrink_v2
alias gengar_shrink_verify_standalone = m4api.gengar_shrink_verify_standalone

export gengar_ggr_stream_writer_init, function
export gengar_ggr_stream_write, function
export gengar_ggr_stream_flush, function
export gengar_ggr_stream_reader_init, function
export gengar_ggr_stream_read_exact, function
export gengar_ggr_encoded_size, function
export gengar_ggr_encode, function
export gengar_ggr_encode_stream, function
export gengar_ggr_decode, function
export gengar_ggr_recorder_init, function
export gengar_ggr_recorder_set_parent, function
export gengar_ggr_recorder_emit, function
export gengar_ggr_replayer_init, function
export gengar_ggr_replayer_check_caps, function
export gengar_ggr_replayer_consume, function
export gengar_ggr_replayer_finish, function
export gengar_ggr_compare_traces, function
export gengar_ggr_explain_divergence, function
export gengar_ggr_explain_timeline, function
export gengar_ckpt_kernel_size, function
export gengar_ckpt_kernel_save, function
export gengar_ckpt_kernel_validate, function
export gengar_ckpt_kernel_load, function
export gengar_ckpt_kernel_fork, function
export gengar_ckpt_env_size, function
export gengar_ckpt_env_save, function
export gengar_ckpt_env_validate, function
export gengar_ckpt_env_load, function
export gengar_ckpt_env_fork, function
export gengar_shrink_v2, function
export gengar_shrink_verify_standalone, function

alias gengar_cov_v2_init = m5api.gengar_cov_v2_init
alias gengar_cov_v2_reset = m5api.gengar_cov_v2_reset
alias gengar_cov_v2_record_state = m5api.gengar_cov_v2_record_state
alias gengar_cov_v2_record_transition = m5api.gengar_cov_v2_record_transition
alias gengar_cov_v2_record_op = m5api.gengar_cov_v2_record_op
alias gengar_cov_v2_record_inv = m5api.gengar_cov_v2_record_inv
alias gengar_cov_v2_merge = m5api.gengar_cov_v2_merge
alias gengar_cov_v2_digest = m5api.gengar_cov_v2_digest
alias gengar_cov_v2_serialized_size = m5api.gengar_cov_v2_serialized_size
alias gengar_cov_v2_serialize = m5api.gengar_cov_v2_serialize
alias gengar_cov_v2_deserialize = m5api.gengar_cov_v2_deserialize
alias gengar_choice_point_init = m5api.gengar_choice_point_init
alias gengar_choice_point_add = m5api.gengar_choice_point_add
alias gengar_choice_enum_tasks = m5api.gengar_choice_enum_tasks
alias gengar_choice_enum_deliveries = m5api.gengar_choice_enum_deliveries
alias gengar_choice_log_init = m5api.gengar_choice_log_init
alias gengar_choice_log_reset = m5api.gengar_choice_log_reset
alias gengar_choice_select = m5api.gengar_choice_select
alias gengar_choice_select_prng = m5api.gengar_choice_select_prng
alias gengar_gen_validate_move = m5api.gengar_gen_validate_move
alias gengar_gen_validate_scenario = m5api.gengar_gen_validate_scenario
alias gengar_gen_scenario = m5api.gengar_gen_scenario
alias gengar_gen_mutate_scenario = m5api.gengar_gen_mutate_scenario
alias gengar_explore_work_id = m5api.gengar_explore_work_id
alias gengar_explore_partition_work = m5api.gengar_explore_partition_work
alias gengar_explore_evidence_eq = m5api.gengar_explore_evidence_eq
alias gengar_explore_init = m5api.gengar_explore_init
alias gengar_explore_attach_cov = m5api.gengar_explore_attach_cov
alias gengar_explore_attach_visited = m5api.gengar_explore_attach_visited
alias gengar_explore_seed_frontier = m5api.gengar_explore_seed_frontier
alias gengar_explore_next_item = m5api.gengar_explore_next_item
alias gengar_explore_report_result = m5api.gengar_explore_report_result
alias gengar_explore_confirm_failure = m5api.gengar_explore_confirm_failure
alias gengar_explore_sort_corpus = m5api.gengar_explore_sort_corpus
alias gengar_explore_merge_results = m5api.gengar_explore_merge_results
alias gengar_explore_state_serialized_size = m5api.gengar_explore_state_serialized_size
alias gengar_explore_state_save = m5api.gengar_explore_state_save
alias gengar_explore_state_load = m5api.gengar_explore_state_load

export gengar_cov_v2_init, function
export gengar_cov_v2_reset, function
export gengar_cov_v2_record_state, function
export gengar_cov_v2_record_transition, function
export gengar_cov_v2_record_op, function
export gengar_cov_v2_record_inv, function
export gengar_cov_v2_merge, function
export gengar_cov_v2_digest, function
export gengar_cov_v2_serialized_size, function
export gengar_cov_v2_serialize, function
export gengar_cov_v2_deserialize, function
export gengar_choice_point_init, function
export gengar_choice_point_add, function
export gengar_choice_enum_tasks, function
export gengar_choice_enum_deliveries, function
export gengar_choice_log_init, function
export gengar_choice_log_reset, function
export gengar_choice_select, function
export gengar_choice_select_prng, function
export gengar_gen_validate_move, function
export gengar_gen_validate_scenario, function
export gengar_gen_scenario, function
export gengar_gen_mutate_scenario, function
export gengar_explore_work_id, function
export gengar_explore_partition_work, function
export gengar_explore_evidence_eq, function
export gengar_explore_init, function
export gengar_explore_attach_cov, function
export gengar_explore_attach_visited, function
export gengar_explore_seed_frontier, function
export gengar_explore_next_item, function
export gengar_explore_report_result, function
export gengar_explore_confirm_failure, function
export gengar_explore_sort_corpus, function
export gengar_explore_merge_results, function
export gengar_explore_state_serialized_size, function
export gengar_explore_state_save, function
export gengar_explore_state_load, function

region rodata, alloc, align=16
	emit gengar.rodata
end

region text, alloc, exec, align=16
	emit gengar.text
	emit capi.text
	emit m3api.text
	emit m4api.text
	emit m5api.text
end
