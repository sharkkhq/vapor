// cli/host_io.asm — VAPOR Freestanding Cross-OS Host I/O & Process Execution Module
// Targets: `sysv_x64`, `aapcs64`, `darwin_a64`.
// Zero libc, zero heap, zero bytes emitted on import, 100% contract-verified.
// Callers emit `text`, `rodata`, and `bss`.

module_version 1, 0, 0

if_abi darwin_a64
	import "std/abi/darwin.asm" as osabi
else
	import "std/abi/linux.asm" as osabi
end
import "std/os/io.asm" as osio
import "std/os/fs.asm" as osfs
import "std/os/proc.asm" as osproc

_O_TEMP_EXCL = osabi.O_WRONLY | osabi.O_CREAT | osabi.O_EXCL | osabi.O_NOFOLLOW | osabi.O_CLOEXEC
_MODE_0600   = 0x180

// ============================================================================
// Hydro FFI Declarations & Machine-Checked Contracts
// ============================================================================

// hydro: function set_envp(envp: **const u8)
contract set_envp
	inputs    abi.arg0
	outputs   none
	clobbers  abi.t0, flags
	stack_max 0
	stack_net 0
end

// hydro: function write_stdout(ptr: *const u8, len: usize): i64
contract write_stdout
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.syscall_clobbers, flags
	stack_max 128
	stack_net 0
end

// hydro: function write_stderr(ptr: *const u8, len: usize)
contract write_stderr
	inputs    abi.arg0, abi.arg1
	outputs   none
	clobbers  abi.volatile_gp, abi.syscall_clobbers, flags
	stack_max 128
	stack_net 0
end

// hydro: function read_file(path_cstr: *const u8, buf: *u8, cap: usize): i64
contract read_file
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.syscall_clobbers, flags
	stack_max 128
	stack_net 0
end

// hydro: function write_file(path_cstr: *const u8, buf: *const u8, len: usize): i64
contract write_file
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.syscall_clobbers, flags
	stack_max 128
	stack_net 0
end

// hydro: function get_pid(): u64
contract get_pid
	inputs    none
	outputs   abi.ret0
	clobbers  abi.ret1, abi.syscall_clobbers, flags
	stack_max 0
	stack_net 0
end

// hydro: function write_temp_file_excl(path_cstr: *const u8, buf: *const u8, len: usize): i64
contract write_temp_file_excl
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.syscall_clobbers, flags
	stack_max 256
	stack_net 0
end

// hydro: function unlink_file(path_cstr: *const u8): i64
contract unlink_file
	inputs    abi.arg0
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.syscall_clobbers, flags
	stack_max 64
	stack_net 0
end

// hydro: function exec_oracle(cmd_cstr: *const u8, arg1_cstr: *const u8, arg2_cstr: *const u8): i32
contract exec_oracle
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile_gp, abi.syscall_clobbers, flags
	stack_max 256
	stack_net 0
end

// ============================================================================
// Regions (0 bytes emitted on import; caller places explicitly)
// ============================================================================

region rodata, align=8
_s_bin_sh:       byte "/bin/sh", 0
_s_dash_c:       byte "-c", 0
_s_vapor_arg0:   byte "vapor", 0
_s_default_path: byte "PATH=/usr/local/bin:/usr/bin:/bin", 0
end

region bss, nobits, align=8
_saved_envp: reserve u64, align=8
end

region text, align=16
	emit osio.text
	emit osfs.text
	emit osproc.text

// set_envp(arg0=envp)
align 4
set_envp:
	do
		let a0 @ abi.arg0, t0 @ abi.t0
		addr @t0, _saved_envp
		mem64[t0] = a0
		ret
	end

// write_stdout(arg0=ptr, arg1=len)
align 4
write_stdout:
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

// write_stderr(arg0=ptr, arg1=len)
align 4
write_stderr:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		frame save abi.lr, align 16
			a2 := a1
			a1 := a0
			a0 = osio.STDERR_FD
			invoke osio.write_all
		end
		ret
	end

// read_file(arg0=path_cstr, arg1=buf, arg2=cap) -> ret0 = bytes read or -errno
align 4
read_file:
	do
		frame save abi.lr, align 16
			invoke osfs.read_file_buf
		end
		ret
	end

// write_file(arg0=path_cstr, arg1=buf, arg2=len) -> ret0 = bytes written (>=0) or -errno
align 4
write_file:
	do
		let a2 @ abi.arg2, r0 @ abi.ret0, s_len @ abi.s0
		frame save abi.lr, abi.s0, align 16
			s_len := a2
			invoke osfs.write_file_all
			if r0 == 0 then
				r0 := s_len
			end
		end
		ret
	end

// get_pid() -> ret0 = current process ID (u64)
align 4
get_pid:
	if_abi darwin_a64
		mov x16, osabi.SYS_GETPID
		svc 0x80
		ret
	else
		do
			sys_trap osabi.SYS_GETPID
			ret
		end
	end

	// write_temp_file_excl(arg0=path_cstr, arg1=buf, arg2=len) -> ret0 = bytes written (>=0) or -errno (-17 on EEXIST)
	align 4
write_temp_file_excl:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0
		let s_path @ abi.s0, s_buf @ abi.s1, s_len @ abi.s2, s_fd @ abi.s3, s_wrc @ abi.s4
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, align 16
			s_path := a0
			s_buf  := a1
			s_len  := a2

			movi @a0, osabi.AT_FDCWD
			a1 := s_path
			movi @a2, _O_TEMP_EXCL
			movi @a3, _MODE_0600
			invoke osfs.openat
			if r0 <s 0 then
				goto .done
			end
			s_fd := r0

			if s_len == 0 then
				s_wrc = 0
			else
				a0 := s_fd
				a1 := s_buf
				a2 := s_len
				invoke osio.write_all
				s_wrc := r0
			end

			a0 := s_fd
			invoke osfs.close
			if s_wrc <s 0 then
				a0 := s_path
				invoke osfs.unlink
				r0 := s_wrc
			elseif r0 <s 0 then
				s_wrc := r0
				a0 := s_path
				invoke osfs.unlink
				r0 := s_wrc
			else
				r0 := s_wrc
			end
			.done:
		end
		ret
	end

// unlink_file(arg0=path_cstr) -> ret0 = 0 or -errno
align 4
unlink_file:
	do
		frame save abi.lr, align 16
			invoke osfs.unlink
		end
		ret
	end

// exec_oracle(arg0=cmd_cstr, arg1=arg1_cstr, arg2=arg2_cstr) -> ret0 = child exit code (0..255) or -1 on error
align 4
exec_oracle:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let r0 @ abi.ret0, t0 @ abi.t0, t1 @ abi.t1
		let s_cmd @ abi.s0, s_arg1 @ abi.s1, s_arg2 @ abi.s2, s_pid @ abi.s3
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, locals(argv: u64[8], dflt_env: u64[2], wstatus: i32), align 16
			s_cmd  := a0
			s_arg1 := a1
			s_arg2 := a2

			if s_cmd == 0 then
				r0 = -1
				goto .done
			end

			invoke osproc.fork
			if r0 <s 0 then
				r0 = -1
				goto .done
			end

			if r0 == 0 then
				// Child process: execve("/bin/sh", ["/bin/sh", "-c", cmd_cstr, "vapor", arg1?, arg2?, NULL], envp)
				addr @t0, _s_bin_sh
				mem64[stack + frame.argv + 0] = t0
				addr @t0, _s_dash_c
				mem64[stack + frame.argv + 8] = t0
				mem64[stack + frame.argv + 16] = s_cmd
				addr @t0, _s_vapor_arg0
				mem64[stack + frame.argv + 24] = t0
				if s_arg1 ~= 0 then
					mem64[stack + frame.argv + 32] = s_arg1
					if s_arg2 ~= 0 then
						mem64[stack + frame.argv + 40] = s_arg2
						t0 = 0
						mem64[stack + frame.argv + 48] = t0
					else
						t0 = 0
						mem64[stack + frame.argv + 40] = t0
					end
				else
					t0 = 0
					mem64[stack + frame.argv + 32] = t0
				end

				addr @t0, _saved_envp
				a2 = mem64[t0]
				if a2 == 0 then
					addr @t0, _s_default_path
					mem64[stack + frame.dflt_env + 0] = t0
					t0 = 0
					mem64[stack + frame.dflt_env + 8] = t0
					addr_stack @a2, frame.dflt_env
				end

				addr @a0, _s_bin_sh
				addr_stack @a1, frame.argv
				invoke osproc.execve
				a0 = 127
				invoke osproc.exit
			end

			// Parent process: wait4(pid, &wstatus, 0, NULL), retrying -EINTR
			s_pid := r0
			t0 = 0
			mem32[stack + frame.wstatus] = t0
			.wait_lp:
			a0 := s_pid
			addr_stack @a1, frame.wstatus
			a2 = 0
			a3 = 0
			invoke osproc.wait4
			if r0 <s 0 then
				movi @t0, -osabi.EINTR
				if r0 == t0 then
					goto .wait_lp
				end
				r0 = -1
				goto .done
			end

			// Extract exit code 0..255 from wait4 wstatus
			t0 = mem32[stack + frame.wstatus]
			t1 := t0
			t1 &= 0x7F
			if t1 == 0 then
				r0 := t0
				r0 >>= 8
				r0 &= 0xFF
			else
				r0 := t1
				r0 += 128
			end
			.done:
		end
		ret
	end

end
