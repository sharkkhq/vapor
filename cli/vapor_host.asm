// cli/vapor_host.asm — Standalone Freestanding VAPOR CLI Native Host Spine
// Targets: `sysv_x64` (Linux x86-64 ELF64), `aapcs64` (Linux AArch64 ELF64), `darwin_a64` (macOS ARM64 Mach-O).
// Zero libc, zero linker, zero heap, zero relocations, strict W^X.

if_abi darwin_a64
	org 0x100000000
	import "std/macho64_exe.asm" as mo_exe
	import "std/abi/darwin.asm" as dsys
else
	org 0x400000
	import "std/elf64_exe.asm" as elf_exe
	import "std/abi/linux.asm" as lsys
end
import "vapor/lib.asm" as vapor
import "src/replay.hydro" as vrep
import "src/explore.hydro" as vexp
import "examples/interleaving_bank.hydro" as bank
import "cli/host_io.asm" as hio
import "examples/ref_protocol.hydro" as refp
import "cli/vapor_cli.hydro" as vcli

ehdr:
	if_abi darwin_a64
		emit mo_exe.hdr_minimal_bss(entry=_start, base=ehdr, text_end=text_end, file_end=file_end, bss_size=bss_end - bss_start)
	else
		emit elf_exe.wx(entry=_start, text_end=text_end, mem_end=bss_end)
	end

// ---- Contracts ----

contract host_entry
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// ---- Entry Point (_start -> host_entry(argc, argv, envp) -> exit) ----

align 16
_start:
	if_abi darwin_a64
		// dyld LC_MAIN enters with x0=argc, x1=argv, x2=envp
		mov x9, sp
		and x9, x9, -16
		mov sp, x9
		bl host_entry
		mov x16, dsys.SYS_EXIT
		svc 0x80
		brk 0
	elseif_arch aarch64
		// Linux AArch64 initial stack: [sp]=argc, sp+8=argv, argv+(argc+1)*8=envp
		ldr x0, [sp]
		add x1, sp, 8
		add x2, x0, 1
		add x2, x1, x2, lsl 3
		mov x9, sp
		and x9, x9, -16
		mov sp, x9
		bl host_entry
		mov x8, lsys.SYS_EXIT_GROUP
		svc 0
		brk 0
	else
		// Linux x86-64 initial stack: [rsp]=argc, rsp+8=argv, argv+(argc+1)*8=envp
		mov rdi, qword [rsp]
		lea rsi, [rsp + 8]
		lea rdx, [rsi + rdi * 8 + 8]
		and rsp, -16
		call host_entry
		mov rdi, rax
		mov eax, lsys.SYS_EXIT_GROUP
		syscall
		ud2
	end

// ---- Host Entry Bridge (populates PC-relative callback table & invokes cli_main) ----

align 16
host_entry:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let t0 @ abi.t0, t1 @ abi.t1
		frame save abi.lr, align 16
			addr @t0, cli_cb_table
			addr @t1, refp.ref_proto_apply_move
			mem64[t0 + vcli.CliCbTable.apply_move_fn] = t1
			addr @t1, refp.ref_proto_step
			mem64[t0 + vcli.CliCbTable.step_fn] = t1
			addr @t1, refp.ref_proto_check_inv
			mem64[t0 + vcli.CliCbTable.check_inv_fn] = t1
			addr @t1, refp.ref_proto_snap_hash
			mem64[t0 + vcli.CliCbTable.snap_hash_fn] = t1
			addr @t1, refp.ref_proto_reset
			mem64[t0 + vcli.CliCbTable.reset_fn] = t1

			addr @a3, cli_workspace
			addr @a4, cli_cb_table
			invoke vcli.cli_main
		end
		ret
	end

// ---- Emitted Code & Rodata ----
emit hio.text
emit vapor.text
emit vrep.text
emit vexp.text
emit bank.text
emit refp.text
emit vcli.text

align 8
emit hio.rodata
align 8
emit vapor.rodata
align 8
emit vrep.rodata
align 8
emit vcli.rodata

text_end:
	if_abi darwin_a64
		align 0x4000
	else
		align 0x1000
	end
file_end:

region bss, address=file_end
bss_start:
	emit hio.bss
cli_cb_table:  reserve u8[vcli.CliCbTable.SIZE], align=8
cli_workspace: reserve u8[vcli.CliWorkspace.SIZE], align=16
bss_end:
end
