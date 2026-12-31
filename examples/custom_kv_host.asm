// Freestanding host for the M3 Custom KV External Service example.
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
import "examples/custom_kv_service.hydro" as app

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

align 16
host_main:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4, a5 @ abi.arg5, r0 @ abi.ret0
		frame save abi.lr, align 16
			addr @a0, cb_tbl
			addr @a1, app.kv_on_event
			addr @a2, app.kv_on_crash
			addr @a3, app.kv_on_restart
			addr @a4, app.kv_check_inv
			addr @a5, app.kv_snap_hash
			invoke app.kv_bind_cbs

			addr @a0, cb_tbl
			addr @a1, app.kv_reset
			addr @a2, trace_hex
			invoke app.run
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
emit app.text
align 8
emit gengar.rodata
success: byte "CUSTOM_KV_OK\nTRACE_HASH=0x"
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
cb_tbl:    reserve u8[48]
trace_hex: reserve u8[16]
bss_end:
end
