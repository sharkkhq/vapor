// examples/unown_harness_host.asm — Freestanding Dual-Arch Host for Gengar <-> Unown Prototype
// Supports sysv_x64, aapcs64, and darwin_a64 with zero libc and zero global mutable state
// inside the solver/kernel (all arenas live in caller-owned BSS).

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
import "gengar/lib.asm" as gengar
import "gengar/smt_layer.asm" as smt
import "examples/unown_harness.hydro" as harness

ehdr:
	if_abi darwin_a64
		emit mo_exe.hdr_minimal_bss(entry=_start, base=ehdr, text_end=text_end, file_end=file_end, bss_size=bss_end - bss_start)
	else
		emit elf_exe.wx(entry=_start, text_end=text_end, mem_end=bss_end)
	end

contract host_main
	inputs    none
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

align 16
_start:
	if_abi darwin_a64
		mov x9, sp
		and x9, x9, -16
		mov sp, x9
		bl host_main
		mov x16, dsys.SYS_EXIT
		svc 0x80
		brk 0
	elseif_arch aarch64
		mov x9, sp
		and x9, x9, -16
		mov sp, x9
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

align 16
host_main:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, r0 @ abi.ret0
		let t0 @ abi.t0, t1 @ abi.t1, saved @ abi.s0
		frame save abi.lr, abi.s0, align 16
			// Populate Callbacks table
			addr @t0, callbacks
			addr @t1, harness.bank_cap_reset
			mem64[t0 + harness.Callbacks.cap_reset] = t1
			addr @t1, harness.bank_cap_apply_move
			mem64[t0 + harness.Callbacks.cap_apply_move] = t1
			addr @t1, harness.bank_cap_step
			mem64[t0 + harness.Callbacks.cap_step] = t1
			addr @t1, harness.bank_cap_check_inv
			mem64[t0 + harness.Callbacks.cap_check_inv] = t1
			addr @t1, harness.bank_cap_snap_hash
			mem64[t0 + harness.Callbacks.cap_snap_hash] = t1
			addr @t1, harness.oom_alloc_pages
			mem64[t0 + harness.Callbacks.seg_alloc_pages] = t1
			addr @t1, harness.oom_free_pages
			mem64[t0 + harness.Callbacks.seg_free_pages] = t1
			addr @t1, smt.drat_proof_init
			mem64[t0 + harness.Callbacks.drat_proof_init] = t1
			addr @t1, smt.drat_proof_free
			mem64[t0 + harness.Callbacks.drat_proof_free] = t1
			addr @t1, smt.drat_log_init
			mem64[t0 + harness.Callbacks.drat_log_init] = t1
			addr @t1, smt.drat_log_free
			mem64[t0 + harness.Callbacks.drat_log_free] = t1
			addr @t1, smt.drat_log_add_clause
			mem64[t0 + harness.Callbacks.drat_log_add] = t1
			addr @t1, smt.drat_verify
			mem64[t0 + harness.Callbacks.drat_verify] = t1

			// Populate HarnessArgs struct
			addr @a0, hargs
			mem64[a0 + harness.HarnessArgs.cbs] = t0
			addr @t1, solver_arena
			mem64[a0 + harness.HarnessArgs.arena_base] = t1
			movi @t1, 4194304
			mem64[a0 + harness.HarnessArgs.arena_size] = t1
			addr @t1, oom_pool
			mem64[a0 + harness.HarnessArgs.oom_pool] = t1
			movi @t1, 65536
			mem64[a0 + harness.HarnessArgs.oom_pool_size] = t1
			addr @t1, out_buf
			mem64[a0 + harness.HarnessArgs.out_buf] = t1
			movi @t1, 4096
			mem64[a0 + harness.HarnessArgs.out_cap] = t1
			addr @t1, out_len
			mem64[a0 + harness.HarnessArgs.out_len] = t1

			invoke harness.unown_harness_run
			saved := r0

			// Flush any recorded output to stdout and fail closed on write errors
			addr @t0, out_len
			a2 = mem64[t0]
			if a2 >u 0 then
				a0 = osio.STDOUT_FD
				addr @a1, out_buf
				invoke osio.write_all
				addr @t0, out_len
				t1 = mem64[t0]
				if r0 ~= t1 then
					if saved == 0 then
						saved = 1
					end
				end
			end

			// Normalize any non-zero error code to exit status 1 (full signed rc was printed to stdout)
			if saved ~= 0 then
				r0 = 1
			else
				r0 = 0
			end
		end
		ret
	end

emit osio.text
emit gengar.text
emit smt.text
emit harness.text
align 8
emit gengar.rodata
emit smt.rodata
emit harness.rodata
text_end:
	if_abi darwin_a64
		align 0x4000
	else
		align 0x1000
	end
file_end:

region bss, address=file_end
bss_start:
callbacks:    reserve u8[112]
hargs:        reserve u8[64]
out_len:      reserve u64[1]
out_buf:      reserve u8[4096]
oom_start:    align 16
oom_pool:     reserve u8[65536]
arena_start:  align 16
solver_arena: reserve u8[4194304]
bss_end:
end
