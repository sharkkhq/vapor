// Independent portable leaves for source-to-machine validation.
contract tv_sat_add
	inputs abi.arg0, abi.arg1
	outputs abi.ret0
	clobbers flags
	stack_net 0
	ensures abi.ret0 >=u old(abi.arg0) && abi.ret0 >=u old(abi.arg1)
	ensures abi.ret0 == if(no_uadd_ovf(old(abi.arg0), old(abi.arg1)), old(abi.arg0) + old(abi.arg1), 0xffffffffffffffff)
end
tv_sat_add:
	do
		let a @ abi.arg0, b @ abi.arg1, r @ abi.ret0
		r := a
		r += b
		if r <u b then
			r = 0
			r -= 1
		end
		ret
	end

contract tv_heap_left
	inputs abi.arg0
	outputs abi.ret0
	clobbers flags
	stack_net 0
	requires abi.arg0 <=u 0xffffffff
	ensures abi.ret0 >u old(abi.arg0) && abi.ret0 <=u 0x1ffffffff
	ensures abi.ret0 == old(abi.arg0) + old(abi.arg0) + 1
end
tv_heap_left:
	do
		let pos @ abi.arg0, r @ abi.ret0
		r := pos
		r += r
		r += 1
		ret
	end

contract tv_copy_disjoint
	inputs abi.arg0, abi.arg1
	outputs none
	clobbers abi.t0, flags
	stack_net 0
	reads abi.arg1, 8
	writes abi.arg0, 8
	disjoint abi.arg0, 8, abi.arg1, 8
	ensures mem64[old(abi.arg0)] == old(mem64[abi.arg1])
	ensures mem64[old(abi.arg1)] == old(mem64[abi.arg1])
end
tv_copy_disjoint:
	do
		let dst @ abi.arg0, src @ abi.arg1, value @ abi.t0
		value = mem64[src]
		mem64[dst] = value
		ret
	end

contract tv_flush_flags
	inputs abi.arg0
	outputs abi.ret0
	clobbers flags
	stack_net 0
	requires abi.arg0 <=u 0xffffffff
	ensures abi.ret0 == ((old(abi.arg0) | 4) & 0xfffffff7)
end
tv_flush_flags:
	do
		let flags_in @ abi.arg0, r @ abi.ret0
		r := flags_in
		r |= 4
		r &= 0xfffffffffffffff7
		ret
	end
