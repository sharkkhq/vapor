// vapor/dispatch.asm — Portable Dual-Arch Indirect Callback Trampoline for VAPOR
// Zero bytes emitted on import; zero if_arch; works across sysv_x64, aapcs64, darwin_a64.

module_version 1, 0, 0

// ============================================================================
// Callback Contracts (omit stack_max; assert stack_net 0)
// ============================================================================

contract cb_apply_move
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_step
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_check_inv
	callback
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_snap_hash
	callback
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_reset
	callback
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_net_deliver
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_on_event
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_on_node
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_save_state
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_load_state
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_next_wakeup
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_fault_count
	callback
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_run_pred
	callback
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_hook_eval
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_obs_emit
	callback
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_proc_notify
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_svc_op
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_stream_io
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_shrink_match
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_shrink_validate
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_shrink_eval
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

contract cb_shrink_app_reduce
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// ============================================================================
// Exported Trampoline Contracts & Hydro FFI Declarations
// ============================================================================

// hydro: function call_apply_move(fn_ptr: u64, eng: *u8, cap: *u8, mv: *const u8): i32
contract call_apply_move
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_step(fn_ptr: u64, eng: *u8, cap: *u8, now_ns: u64): i32
contract call_step
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_check_inv(fn_ptr: u64, eng: *u8, cap: *u8): i32
contract call_check_inv
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_snap_hash(fn_ptr: u64, eng: *u8, cap: *u8): u64
contract call_snap_hash
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_reset(fn_ptr: u64, eng: *u8, cap: *u8): i32
contract call_reset
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_net_deliver(fn_ptr: u64, user_ctx: u64, packed_src_dst: u64, data: *const u8, len: u32): i32
contract call_net_deliver
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_on_event(fn_ptr: u64, eng: *u8, cap: *u8, ev: *const u8): i32
contract call_on_event
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_on_crash(fn_ptr: u64, eng: *u8, cap: *u8, node_id: u32): i32
contract call_on_crash
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_on_restart(fn_ptr: u64, eng: *u8, cap: *u8, node_id: u32): i32
contract call_on_restart
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_save_state(fn_ptr: u64, eng: *u8, cap: *u8, buf: *u8, cap_bytes: u32, out_written: *u32): i32
contract call_save_state
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4, abi.arg5
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_load_state(fn_ptr: u64, eng: *u8, cap: *u8, buf: *const u8, len_bytes: u32): i32
contract call_load_state
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_next_wakeup(fn_ptr: u64, eng: *u8, cap: *u8, now_ns: u64): u64
contract call_next_wakeup
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_fault_count(fn_ptr: u64, eng: *u8, cap: *u8): u64
contract call_fault_count
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_run_pred(fn_ptr: u64, eng: *u8, user_ctx: u64): i32
contract call_run_pred
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_hook_eval(fn_ptr: u64, user_ctx: u64, req: *const u8, rng: *u8, out_dec: *u8): i32
contract call_hook_eval
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_obs_emit(fn_ptr: u64, user_ctx: u64, rec: *const u8): i32
contract call_obs_emit
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_proc_notify(fn_ptr: u64, user_ctx: u64, node_id: u32, event_kind: u32, now_ns: u64): i32
contract call_proc_notify
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_svc_op(fn_ptr: u64, svc_ctx: u64, node_id: u32, a0: u64, a1: u64, a2: u64): i64
contract call_svc_op
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4, abi.arg5
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_stream_io(fn_ptr: u64, ctx: u64, buf: *u8, len: usize): i64
contract call_stream_io
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_shrink_match(fn_ptr: u64, ctx: u64, orig_res: *const u8, cand_res: *const u8): i32
contract call_shrink_match
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_shrink_validate(fn_ptr: u64, ctx: u64, cfg: *const u8, moves: *const u8, count: u32): i32
contract call_shrink_validate
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_shrink_eval(fn_ptr: u64, ctx: u64, cfg: *const u8, moves: *const u8, count: u32, out_res: *u8): i32
contract call_shrink_eval
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4, abi.arg5
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function call_shrink_app_reduce(fn_ptr: u64, ctx: u64, round_idx: u32, out_changed: *u32): i32
contract call_shrink_app_reduce
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// ============================================================================
// Region text: Portable Trampolines (Zero if_arch, NULL-safe)
// ============================================================================

region text, align=16

align 4
call_apply_move:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			invoke_ind @fn // advise:contract cb_apply_move
			.done:
		end
		ret
	end

align 4
call_step:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			invoke_ind @fn // advise:contract cb_step
			.done:
		end
		ret
	end

align 4
call_check_inv:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			invoke_ind @fn // advise:contract cb_check_inv
			.done:
		end
		ret
	end

align 4
call_snap_hash:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			invoke_ind @fn // advise:contract cb_snap_hash
			.done:
		end
		ret
	end

align 4
call_reset:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			invoke_ind @fn // advise:contract cb_reset
			.done:
		end
		ret
	end

align 4
call_net_deliver:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			a3 := a4
			invoke_ind @fn // advise:contract cb_net_deliver
			.done:
		end
		ret
	end

align 4
call_on_event:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			invoke_ind @fn // advise:contract cb_on_event
			.done:
		end
		ret
	end

align 4
call_on_crash:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			invoke_ind @fn // advise:contract cb_on_node
			.done:
		end
		ret
	end

align 4
call_on_restart:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			invoke_ind @fn // advise:contract cb_on_node
			.done:
		end
		ret
	end

align 4
call_save_state:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4, a5 @ abi.arg5
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			a3 := a4
			a4 := a5
			invoke_ind @fn // advise:contract cb_save_state
			.done:
		end
		ret
	end

align 4
call_load_state:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			a3 := a4
			invoke_ind @fn // advise:contract cb_load_state
			.done:
		end
		ret
	end

align 4
call_next_wakeup:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = -1
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			invoke_ind @fn // advise:contract cb_next_wakeup
			.done:
		end
		ret
	end

align 4
call_fault_count:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			invoke_ind @fn // advise:contract cb_fault_count
			.done:
		end
		ret
	end

align 4
call_run_pred:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			invoke_ind @fn // advise:contract cb_run_pred
			.done:
		end
		ret
	end

align 4
call_hook_eval:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			a3 := a4
			invoke_ind @fn // advise:contract cb_hook_eval
			.done:
		end
		ret
	end

align 4
call_obs_emit:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			invoke_ind @fn // advise:contract cb_obs_emit
			.done:
		end
		ret
	end

align 4
call_proc_notify:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			a3 := a4
			invoke_ind @fn // advise:contract cb_proc_notify
			.done:
		end
		ret
	end

align 4
call_svc_op:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4, a5 @ abi.arg5
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = -12
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			a3 := a4
			a4 := a5
			invoke_ind @fn // advise:contract cb_svc_op
			.done:
		end
		ret
	end

align 4
call_stream_io:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = -1
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			invoke_ind @fn // advise:contract cb_stream_io
			.done:
		end
		ret
	end

align 4
call_shrink_match:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 1
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			invoke_ind @fn // advise:contract cb_shrink_match
			.done:
		end
		ret
	end

align 4
call_shrink_validate:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			a3 := a4
			invoke_ind @fn // advise:contract cb_shrink_validate
			.done:
		end
		ret
	end

align 4
call_shrink_eval:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4, a5 @ abi.arg5
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = -1
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			a3 := a4
			a4 := a5
			invoke_ind @fn // advise:contract cb_shrink_eval
			.done:
		end
		ret
	end

align 4
call_shrink_app_reduce:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, fn @ abi.t0
		frame save abi.lr, align 16
			if a0 == 0 then
				r0 = 0
				goto .done
			end
			fn := a0
			a0 := a1
			a1 := a2
			a2 := a3
			invoke_ind @fn // advise:contract cb_shrink_app_reduce
			.done:
		end
		ret
	end

end
