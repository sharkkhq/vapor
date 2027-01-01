// tests/multiwire_vapor_host.asm — Dual-Arch Cross-Project Multiwire (MWR1) x VAPOR Host Runner
// Imports vapor/lib.asm and live Multiwire sources staged under build/multiwire_staging.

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
import "std/crypto/fe25519.hydro" as fe25519
import "std/crypto/x25519.hydro" as x25519
import "std/crypto/sha256.hydro" as sha256
import "std/crypto/chacha20_poly1305.hydro" as aead
import "std/crypto/blake3.hydro" as blake3
import "std/crypto/noise.hydro" as noise
import "std/compress/lz4.hydro" as lz4
import "std/compress/zstd.hydro" as zstd
import "multiwire/bitpack.hydro" as mwr_bitpack
import "multiwire/pacer.hydro" as mwr_pacer
import "multiwire/channels.hydro" as mwr_channels
import "multiwire/transport.hydro" as mwr_transport
import "tests/multiwire_vapor_test.hydro" as mt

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

align 16
print_hex64:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1
		let s_val @ abi.s0, s_i @ abi.s1, s_buf @ abi.s2
		let t0 @ abi.t0, t1 @ abi.t1
		frame save abi.lr, abi.s0, abi.s1, abi.s2, align 16
			s_val := a0
			addr @s_buf, hex_buf
			t0 = 48
			mem8[s_buf + 0] = t0
			t0 = 120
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

// ---- Main Cross-Project Test Driver ----

align 16
host_main:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let a3 @ abi.arg3, a4 @ abi.arg4, a5 @ abi.arg5
		let r0 @ abi.ret0
		let t0 @ abi.t0, t1 @ abi.t1
		frame save abi.lr, align 16
			addr @a0, s_banner
			movi @a1, s_banner_e - s_banner
			invoke print_str

			// Seed combined cross-arch trace_hash accumulator
			addr @t0, trace_hash_out
			movi @t1, 0x4D57525641504F52 // "MWRVAPOR"
			mem64[t0] = t1

			// Populate PC-relative callback address table (zero relocations!)
			addr @t0, cb_table
			addr @t1, mt.mwr_cap_apply_move
			mem64[t0 + mt.MwrCbTable.apply_move_fn] = t1
			addr @t1, mt.mwr_cap_step
			mem64[t0 + mt.MwrCbTable.step_fn] = t1
			addr @t1, mt.mwr_cap_check_inv
			mem64[t0 + mt.MwrCbTable.check_inv_fn] = t1
			addr @t1, mt.mwr_cap_snap_hash
			mem64[t0 + mt.MwrCbTable.snap_hash_fn] = t1
			addr @t1, mt.mwr_cap_reset
			mem64[t0 + mt.MwrCbTable.reset_fn] = t1

			// 1. Sandstorm + Smokescreen + ConfuseRay + DoubleTeam -> Replay Reject & Reliable Convergence
			addr @a0, test_arena
			addr @a1, cb_table
			addr @a2, trace_hash_out
			invoke mt.test_1_sandstorm_chaos
			a2 := r0
			addr @a0, tn_1
			movi @a1, tn_1_e - tn_1
			invoke report_result

			// 2. WillOWisp 1-bit AEAD Corruption + Replay Anti-Poisoning Proof
			addr @a0, test_arena
			addr @a1, cb_table
			addr @a2, trace_hash_out
			invoke mt.test_2_will_o_wisp_aead
			a2 := r0
			addr @a0, tn_2
			movi @a1, tn_2_e - tn_2
			invoke report_result

			// 3. Whirlpool Asymmetric Network Partition + HealBell + Safeguard
			addr @a0, test_arena
			addr @a1, cb_table
			addr @a2, trace_hash_out
			invoke mt.test_3_whirlpool_partition
			a2 := r0
			addr @a0, tn_3
			movi @a1, tn_3_e - tn_3
			invoke report_result

			// 4. TrickRoom Clock Skew + Live Key Ratchet + Grace Scrub + Haze
			addr @a0, test_arena
			addr @a1, cb_table
			addr @a2, trace_hash_out
			invoke mt.test_4_trick_room_rekey
			a2 := r0
			addr @a0, tn_4
			movi @a1, tn_4_e - tn_4
			invoke report_result

			// 5. Automatic ddmin Shrinking of Seeded MWR1 App Bug (24 -> <=3 moves + repro.toml)
			addr @a0, test_arena
			addr @a1, cb_table
			addr @a2, trace_hash_out
			invoke mt.test_5_ddmin_shrink_mwr
			a2 := r0
			addr @a0, tn_5
			movi @a1, tn_5_e - tn_5
			invoke report_result

			// 6. Validate all 3 Example Declarative TOML Scenarios with scenario_parse_toml
			addr @a0, test_arena
			addr @a1, ex1_toml
			movi @a2, ex1_toml_e - ex1_toml
			a3 = 1
			addr @a4, trace_hash_out
			invoke mt.test_6_parse_example_one
			if r0:32 == 0 then
				addr @a0, test_arena
				addr @a1, ex2_toml
				movi @a2, ex2_toml_e - ex2_toml
				a3 = 2
				addr @a4, trace_hash_out
				invoke mt.test_6_parse_example_one
			end
			if r0:32 == 0 then
				addr @a0, test_arena
				addr @a1, ex3_toml
				movi @a2, ex3_toml_e - ex3_toml
				a3 = 3
				addr @a4, trace_hash_out
				invoke mt.test_6_parse_example_one
			end
			a2 := r0
			addr @a0, tn_6
			movi @a1, tn_6_e - tn_6
			invoke report_result

			// Print combined deterministic cross-arch trace_hash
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
emit fe25519.text
emit x25519.text
emit sha256.text
emit aead.text
emit blake3.text
emit noise.text
emit lz4.text
emit zstd.text
emit mwr_bitpack.text
emit mwr_pacer.text
emit mwr_channels.text
emit mwr_transport.text
emit mt.text

align 8
emit vapor.rodata

// ---- Embedded Example TOML Files ----
ex1_toml: incbin "../examples/sandstorm_recovery.toml"
ex1_toml_e:
ex2_toml: incbin "../examples/crash_recovery.toml"
ex2_toml_e:
ex3_toml: incbin "../examples/toxic_escalation.toml"
ex3_toml_e:

// ---- Test Strings ----
s_banner:    byte "=== VAPOR x Multiwire (MWR1) Real Cross-Project Verification ===\n"
s_banner_e:
s_pass:      byte "[PASS] "
s_fail:      byte "[FAIL] "
s_rc:        byte " rc="
s_nl:        byte "\n"
s_trace_hdr: byte "TRACE_HASH="
s_trace_hdr_e:
s_all_ok:    byte "=== ALL 6 MULTIWIRE x VAPOR TESTS PASSED ===\n"
s_all_ok_e:
s_some_fail: byte "=== SOME MULTIWIRE x VAPOR TESTS FAILED ===\n"
s_some_fail_e:

tn_1: byte "1. Sandstorm + Smokescreen(20%) + ConfuseRay(30%) + DoubleTeam(25%) -> Replay Reject & SACK Convergence"
tn_1_e:
tn_2: byte "2. WillOWisp 1-bit AEAD Corruption -> 100% Poly1305 Reject & Zero Replay Poisoning (Same-Nonce Retry OK)"
tn_2_e:
tn_3: byte "3. Whirlpool Asymmetric Partition (0->1, 1->0) + HealBell + Safeguard -> Full Reliable Convergence"
tn_3_e:
tn_4: byte "4. TrickRoom Clock Skew (+1000s / -500s) + Live Key Ratchet + Grace Scrub + Haze -> Monotonic Nonces"
tn_4_e:
tn_5: byte "5. Automatic ddmin Shrinking of Seeded MWR1 Bug (24 -> <=3 moves) + Double-Verified repro.toml Parity"
tn_5_e:
tn_6: byte "6. All 3 Declarative Example TOMLs (sandstorm_recovery, crash_recovery, toxic_escalation) Parse Cleanly"
tn_6_e:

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
cb_table:       reserve u8[mt.MwrCbTable.SIZE], align=8
test_arena:     reserve u8[mt.MWR_TEST_ARENA_BYTES], align=16
bss_end:
end
