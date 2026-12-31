// Freestanding host for the Gengar-on-Gengar regression suite.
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
import "tests/dogfood/dogfood_suite.hydro" as suite

ehdr:
	if_abi darwin_a64
		emit mo_exe.hdr_minimal_bss(entry=_start, base=ehdr, text_end=text_end, file_end=file_end, bss_size=bss_end - bss_start)
	else
		emit elf_exe.wx(entry=_start, text_end=text_end, mem_end=bss_end)
	end

contract host_entry
	inputs abi.arg0, abi.arg1
	outputs abi.ret0
	clobbers abi.volatile, flags
	stack_net 0
end

align 16
_start:
	if_abi darwin_a64
		mov x9, sp
		and x9, x9, -16
		mov sp, x9
		bl host_entry
		mov x16, dsys.SYS_EXIT
		svc 0x80
		brk 0
	elseif_arch aarch64
		ldr x0, [sp]
		add x1, sp, 8
		mov x9, sp
		and x9, x9, -16
		mov sp, x9
		bl host_entry
		mov x8, lsys.SYS_EXIT_GROUP
		svc 0
		brk 0
	else
		mov rdi, qword [rsp]
		lea rsi, [rsp + 8]
		and rsp, -16
		call host_entry
		mov rdi, rax
		mov eax, lsys.SYS_EXIT_GROUP
		syscall
		ud2
	end

align 16
host_entry:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4, r0 @ abi.ret0
		let t0 @ abi.t0, t1 @ abi.t1
		frame save abi.lr, align 16
			addr @t0, callbacks
			addr @t1, suite.hook_cb
			mem64[t0 + suite.Callbacks.hook] = t1
			addr @t1, suite.observer_cb
			mem64[t0 + suite.Callbacks.observer] = t1
			addr @t1, suite.step_cb
			mem64[t0 + suite.Callbacks.step] = t1
			addr @t1, suite.snap_cb
			mem64[t0 + suite.Callbacks.snap] = t1
			addr @t1, suite.wake_cb
			mem64[t0 + suite.Callbacks.wake] = t1
			addr @t1, suite.deliver_cb
			mem64[t0 + suite.Callbacks.deliver] = t1
			a2 := t0
			addr @a3, arena
			addr @a4, trace_hex
			invoke suite.dogfood_run
			if r0 == 0 then
				a0 = osio.STDOUT_FD
				addr @a1, success
				movi @a2, success_end - success
				invoke osio.write_all
				if r0 >=s 0 then
					a0 = osio.STDOUT_FD
					addr @a1, trace_hex
					a2 = 16
					invoke osio.write_all
					if r0 >=s 0 then
						a0 = osio.STDOUT_FD
						addr @a1, nl
						a2 = 1
						invoke osio.write_all
						if r0 >=s 0 then
							r0 = 0
						end
					end
				end
			end
		end
		ret
	end

emit osio.text
emit gengar.text
emit suite.text
align 8
emit gengar.rodata
success: byte "DOGFOOD_HYDRO_OK\nDOGFOOD_HYDRO_HASH=0x"
success_end:
nl: byte "\n"
text_end:
	if_abi darwin_a64
		align 0x4000
	else
		align 0x1000
	end
file_end:

region bss, address=file_end
bss_start:
callbacks: reserve u8[48]
trace_hex: reserve u8[16]
arenastart: align 16
arena: reserve u8[262144]
bss_end:
end
