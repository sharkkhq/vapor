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
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

contract cb_step
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

contract cb_check_inv
	callback
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

contract cb_snap_hash
	callback
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

contract cb_reset
	callback
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

contract cb_net_deliver
	callback
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

// ============================================================================
// Exported Trampoline Contracts & Hydro FFI Declarations
// ============================================================================

// hydro: function call_apply_move(fn_ptr: u64, eng: *u8, cap: *u8, mv: *const u8): i32
contract call_apply_move
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

// hydro: function call_step(fn_ptr: u64, eng: *u8, cap: *u8, now_ns: u64): i32
contract call_step
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

// hydro: function call_check_inv(fn_ptr: u64, eng: *u8, cap: *u8): i32
contract call_check_inv
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

// hydro: function call_snap_hash(fn_ptr: u64, eng: *u8, cap: *u8): u64
contract call_snap_hash
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

// hydro: function call_reset(fn_ptr: u64, eng: *u8, cap: *u8): i32
contract call_reset
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
	stack_net 0
end

// hydro: function call_net_deliver(fn_ptr: u64, user_ctx: u64, packed_src_dst: u64, data: *const u8, len: u32): i32
contract call_net_deliver
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.farg0, abi.farg1, flags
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

end
