// tests/host_test.asm — Dual-Arch + macOS (sysv_x64, aapcs64, darwin_a64) Verification Suite for VAPOR

if_abi darwin_a64
	org 0x100000000
	import "std/macho64_exe.asm" as mo_exe
	import "std/abi/darwin.asm" as dsys
else
	org 0x400000
	import "std/elf64_exe.asm" as elf_exe
	import "std/abi/linux.asm" as lsys
end
import "std/os/io.asm" as osio
import "vapor/lib.asm" as vapor
import "tests/test_core.hydro" as tc

ehdr:
	if_abi darwin_a64
		emit mo_exe.hdr_minimal_bss(entry=_start, base=ehdr, text_end=text_end, file_end=file_end, bss_size=bss_end - bss_start)
	else
		emit elf_exe.wx(entry=_start, text_end=text_end, mem_end=bss_end)
	end

// ---- Contracts ----

contract print_str
	inputs    abi.arg0, abi.arg1
	outputs   none
	clobbers  abi.volatile_gp, flags
	stack_net 0
end

contract print_hex64
	inputs    abi.arg0
	outputs   none
	clobbers  abi.volatile_gp, flags
	stack_net 0
end

contract report_result
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   none
	clobbers  abi.volatile_gp, flags
	stack_net 0
end

contract host_main
	inputs    none
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// ---- Entry Point ----

align 16
_start:
	if_abi darwin_a64
		bl host_main
		mov x16, dsys.SYS_EXIT
		svc 0x80
		brk 0
	elseif_arch aarch64
		bl host_main
		mov x8, lsys.SYS_EXIT_GROUP
		svc 0
		brk 0
	else
		and rsp, -16
		call host_main
		mov rdi, rax
		mov eax, lsys.SYS_EXIT_GROUP
		syscall
		ud2
	end

// ---- Helpers ----

// print_str(arg0=ptr, arg1=len)
align 16
print_str:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		frame save abi.lr, align 16
			a2 := a1
			a1 := a0
			a0 = osio.STDOUT_FD
			invoke osio.write_all
		end
		ret
	end

// print_hex64(arg0=val) -> writes "0x" + 16 uppercase hex chars
align 16
print_hex64:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1
		let s_val @ abi.s0, s_i @ abi.s1, s_buf @ abi.s2
		let t0 @ abi.t0, t1 @ abi.t1
		frame save abi.lr, abi.s0, abi.s1, abi.s2, align 16
			s_val := a0
			addr @s_buf, hex_buf
			t0 = 48  // '0'
			mem8[s_buf + 0] = t0
			t0 = 120 // 'x'
			mem8[s_buf + 1] = t0
			s_i = 0
			while s_i <u 16 do
				t0 := s_val
				t0 >>= 60
				t0 &= 15
				if t0 <u 10 then
					t0 += 48
				else
					t0 += 55
				end
				t1 := s_buf
				t1 += 2
				t1 += s_i
				mem8[t1] = t0
				s_val <<= 4
				s_i += 1
			end
			a0 := s_buf
			a1 = 18
			invoke print_str
		end
		ret
	end

// report_result(arg0=name_ptr, arg1=name_len, arg2=rc)
align 16
report_result:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let t0 @ abi.t0, t1 @ abi.t1
		let s_name @ abi.s0, s_len @ abi.s1, s_rc @ abi.s2
		frame save abi.lr, abi.s0, abi.s1, abi.s2, align 16
			s_name := a0
			s_len  := a1
			s_rc   := a2
			if s_rc:32 == 0 then
				addr @a0, s_pass
				a1 = 7
				invoke print_str
				a0 := s_name
				a1 := s_len
				invoke print_str
				addr @a0, s_nl
				a1 = 1
				invoke print_str
				addr @t0, n_pass
				t1 = mem64[t0]
				t1 += 1
				mem64[t0] = t1
			else
				addr @a0, s_fail
				a1 = 7
				invoke print_str
				a0 := s_name
				a1 := s_len
				invoke print_str
				addr @a0, s_rc
				a1 = 4
				invoke print_str
				addr @t0, rc_buf
				t1 := s_rc
				t1 &= 0xFF
				a0 = 0
				while t1 >=u 10 do
					t1 -= 10
					a0 += 1
				end
				a0 += 48
				mem8[t0 + 0] = a0
				t1 += 48
				mem8[t0 + 1] = t1
				a0 := t0
				a1 = 2
				invoke print_str
				addr @a0, s_nl
				a1 = 1
				invoke print_str
				addr @t0, n_fail
				t1 = mem64[t0]
				t1 += 1
				mem64[t0] = t1
			end
		end
		ret
	end

// ---- Main Test Driver ----

align 16
host_main:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0
		let t0 @ abi.t0, t1 @ abi.t1
		frame save abi.lr, align 16
			addr @a0, s_banner
			movi @a1, s_banner_e - s_banner
			invoke print_str

			// Populate PC-relative callback address table (zero relocations!)
			addr @t0, cb_table
			addr @t1, tc.custom_cap_apply_move
			mem64[t0 + tc.TestCbTable.apply_move_fn] = t1
			addr @t1, tc.custom_cap_step
			mem64[t0 + tc.TestCbTable.step_fn] = t1
			addr @t1, tc.custom_cap_check_inv
			mem64[t0 + tc.TestCbTable.check_inv_fn] = t1
			addr @t1, tc.custom_cap_snap_hash
			mem64[t0 + tc.TestCbTable.snap_hash_fn] = t1
			addr @t1, tc.custom_cap_reset
			mem64[t0 + tc.TestCbTable.reset_fn] = t1
			addr @t1, tc.custom_net_deliver
			mem64[t0 + tc.TestCbTable.net_deliver_fn] = t1

			// 1. Struct sizes, alignment, domain-separated PRNG & saturating math
			addr @a0, test_arena
			invoke tc.test_1_types_prng
			a2 := r0
			addr @a0, tn_1
			movi @a1, tn_1_e - tn_1
			invoke report_result

			// 2. Discrete-event min-heap tie-break determinism & saturating delay
			addr @a0, test_arena
			invoke tc.test_2_event_heap
			a2 := r0
			addr @a0, tn_2
			movi @a1, tn_2_e - tn_2
			invoke report_result

			// 3. CAP_NET adversarial moves + HealBell / Haze / Safeguard recovery
			addr @a0, test_arena
			invoke tc.test_3_cap_net
			a2 := r0
			addr @a0, tn_3
			movi @a1, tn_3_e - tn_3
			invoke report_result

			// 4. CAP_STORAGE WillOWisp crash-at-write, Recover vs Reset & invariant
			addr @a0, test_arena
			invoke tc.test_4_cap_storage
			a2 := r0
			addr @a0, tn_4
			movi @a1, tn_4_e - tn_4
			invoke report_result

			// 5. CAP_CLOCK TrickRoom skew, ThunderWave freeze & Haze reset
			addr @a0, test_arena
			invoke tc.test_5_cap_clock
			a2 := r0
			addr @a0, tn_5
			movi @a1, tn_5_e - tn_5
			invoke report_result

			// 6. Custom programmable capability via vapor/dispatch.asm indirect CBs
			addr @a0, test_arena
			addr @a1, cb_table
			invoke tc.test_6_custom_capability
			a2 := r0
			addr @a0, tn_6
			movi @a1, tn_6_e - tn_6
			invoke report_result

			// 7. Declarative vapor.toml parser, Aromatherapy alias, float reject & round-trip
			addr @a0, test_arena
			invoke tc.test_7_toml_roundtrip
			a2 := r0
			addr @a0, tn_7
			movi @a1, tn_7_e - tn_7
			invoke report_result

			// 8. Automatic ddmin shrinking (40 -> <=3 moves) + double-replay + repro.toml
			addr @a0, test_arena
			addr @a1, cb_table
			invoke tc.test_8_ddmin_shrink
			a2 := r0
			addr @a0, tn_8
			movi @a1, tn_8_e - tn_8
			invoke report_result

			// 9. Coverage telemetry & cross-arch trace_hash determinism proof
			addr @a0, test_arena
			addr @a1, cb_table
			addr @a2, trace_hash_out
			invoke tc.test_9_coverage_determinism
			a2 := r0
			addr @a0, tn_9
			movi @a1, tn_9_e - tn_9
			invoke report_result

			// Print deterministic cross-arch trace_hash
			addr @a0, s_trace_hdr
			movi @a1, s_trace_hdr_e - s_trace_hdr
			invoke print_str
			addr @t0, trace_hash_out
			a0 = mem64[t0]
			invoke print_hex64
			addr @a0, s_nl
			a1 = 1
			invoke print_str

			// Summary & exit code
			addr @t0, n_fail
			t1 = mem64[t0]
			if t1 ~= 0 then
				addr @a0, s_some_fail
				movi @a1, s_some_fail_e - s_some_fail
				invoke print_str
				r0 = 1
			else
				addr @a0, s_all_ok
				movi @a1, s_all_ok_e - s_all_ok
				invoke print_str
				r0 = 0
			end
		end
		ret
	end

// ---- Emitted Library & Test Code + Rodata ----
emit osio.text
emit vapor.text
emit tc.text

align 8
emit vapor.rodata
align 8
emit tc.rodata

// ---- Test Strings ----
s_banner:    byte "=== VAPOR Milestone 1 Dual-Arch Host Verification ===\n"
s_banner_e:
s_pass:      byte "[PASS] "
s_fail:      byte "[FAIL] "
s_rc:        byte " rc="
s_nl:        byte "\n"
s_trace_hdr: byte "TRACE_HASH="
s_trace_hdr_e:
s_all_ok:    byte "=== ALL 9 VAPOR TESTS PASSED ===\n"
s_all_ok_e:
s_some_fail: byte "=== SOME VAPOR TESTS FAILED ===\n"
s_some_fail_e:

tn_1: byte "1. Struct sizes/alignment + domain-separated Xoshiro256**/SplitMix64 + saturating math"
tn_1_e:
tn_2: byte "2. Discrete-event min-heap (deliver_at_ns, tie_seq) determinism & u64 saturation"
tn_2_e:
tn_3: byte "3. CAP_NET (Smokescreen/ConfuseRay/DoubleTeam/Sandstorm/Spikes/WillOWisp/Whirlpool + Cures)"
tn_3_e:
tn_4: byte "4. CAP_STORAGE WillOWisp crash-at-write + Recover (durable survives) vs Reset (full wipe)"
tn_4_e:
tn_5: byte "5. CAP_CLOCK TrickRoom skew + ThunderWave freeze + Haze reset (causal now_ns intact)"
tn_5_e:
tn_6: byte "6. Custom CAP_KIND_CUSTOM & net deliver callback via vapor/dispatch.asm indirect trampolines"
tn_6_e:
tn_7: byte "7. Declarative vapor.toml parser (Aromatherapy alias, float reject, malformed reject, round-trip)"
tn_7_e:
tn_8: byte "8. Automatic Zeller ddmin shrinking (40 -> <=3 moves) + double-replay + repro.toml parity"
tn_8_e:
tn_9: byte "9. Coverage telemetry (unique states & transitions) + bit-identical replay trace_hash"
tn_9_e:

text_end:
	if_abi darwin_a64
		align 0x4000
	else
		align 0x1000
	end
file_end:

region bss, address=file_end
bss_start:
n_pass:         reserve u64, align=8
n_fail:         reserve u64, align=8
trace_hash_out: reserve u64, align=8
rc_buf:         reserve u8[8], align=8
hex_buf:        reserve u8[24], align=8
cb_table:       reserve u8[tc.TestCbTable.SIZE], align=8
test_arena:     reserve u8[tc.TEST_ARENA_BYTES], align=16
bss_end:
end
