// tests/exe_smoke.asm — Dual-Arch Freestanding EXE1 Smoke Binary importing vapor/lib.asm
// Verifies W^X cleanliness & zero relocations across sysv_x64, aapcs64, darwin_a64.

import "vapor/lib.asm" as vapor
import "vapor/types.asm" as vt
import "vapor/net.asm" as vnet
import "vapor/storage.asm" as vsto
import "vapor/clock.asm" as vclk
import "vapor/coverage.asm" as vcov
import "vapor/engine.asm" as veng
import "vapor/scenario.asm" as vscn

export _start

region bss, write, nobits, align=16
	smoke_eng:    reserve u8[veng.VaporEngine.SIZE]
	smoke_caps:   reserve u8[vt.VaporCapability.SIZE * 4]
	smoke_evs:    reserve u8[vt.VaporEvent.SIZE * 16]
	smoke_net:    reserve u8[vnet.VaporNet.SIZE]
	smoke_nnodes: reserve u8[vnet.VaporNetNode.SIZE * 4]
	smoke_npkts:  reserve u8[vnet.VaporNetPacket.SIZE * 8]
	smoke_npbuf:  reserve u8[512]
	smoke_sto:    reserve u8[vsto.VaporStorage.SIZE]
	smoke_sent:   reserve u8[vsto.VaporStorageEntry.SIZE * 8]
	smoke_sbuf:   reserve u8[512]
	smoke_clk:    reserve u8[vclk.VaporClock.SIZE]
	smoke_cnodes: reserve u8[vclk.VaporClockNode.SIZE * 4]
	smoke_cov:    reserve u8[vcov.VaporCoverage.SIZE]
	smoke_sbits:  reserve u64[8]
	smoke_tbits:  reserve u64[8]
	smoke_moves:  reserve u8[vt.VaporMove.SIZE * 8]
	smoke_res:    reserve u8[vt.VaporResult.SIZE]
end

region rodata, alloc, align=8
	emit vapor.rodata
end

region text, exec, align=16
_start:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4, a5 @ abi.arg5
		let r0 @ abi.ret0
		let s_mcnt @ abi.s0
		frame save abi.lr, abi.s0, align 16
			addr @a0, smoke_net
			addr @a1, smoke_nnodes
			a2 = 4
			addr @a3, smoke_npkts
			a4 = 8
			invoke vnet.net_init

			addr @a0, smoke_net
			addr @a1, smoke_npbuf
			a2 = 512
			invoke vnet.net_set_payload_buf

			addr @a0, smoke_sto
			addr @a1, smoke_sent
			a2 = 8
			addr @a3, smoke_sbuf
			a4 = 512
			invoke vsto.storage_init

			addr @a0, smoke_clk
			addr @a1, smoke_cnodes
			a2 = 4
			invoke vclk.clock_init

			addr @a0, smoke_cov
			addr @a1, smoke_sbits
			a2 = 8
			addr @a3, smoke_tbits
			a4 = 8
			invoke vcov.coverage_init

			addr @a0, smoke_eng
			addr @a1, smoke_caps
			a2 = 4
			addr @a3, smoke_evs
			a4 = 16
			invoke veng.engine_init

			addr @a0, smoke_eng
			addr @a1, smoke_cov
			invoke veng.engine_set_coverage

			addr @a0, smoke_eng
			a1 = 1
			addr @a2, smoke_net
			invoke veng.engine_register_net

			addr @a0, smoke_eng
			a1 = 2
			addr @a2, smoke_sto
			invoke veng.engine_register_storage

			addr @a0, smoke_eng
			a1 = 3
			addr @a2, smoke_clk
			invoke veng.engine_register_clock

			movi @a0, 42
			a1 = 16
			a2 = 4
			addr @a3, smoke_moves
			a4 = 8
			invoke vscn.scenario_generate_swarm
			s_mcnt := r0

			addr @a0, smoke_eng
			movi @a1, 42
			a2 = 16
			addr @a3, smoke_moves
			a4 := s_mcnt
			addr @a5, smoke_res
			invoke veng.engine_run_steps
		end
		ret
	end
	emit vapor.text
end
