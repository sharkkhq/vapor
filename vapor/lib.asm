// vapor/lib.asm — VAPOR Umbrella Package Module
// Verification through Adversarial Perturbation and Operational Replay (0 bytes emitted on import).
// Callers emit `vapor.rodata` and `vapor.text`.

module_version 1, 0, 0

import "std/mem.asm" as smem
import "std/toml.asm" as toml

import "vapor/dispatch.asm" as dispatch
import "vapor/types.asm" as types
import "vapor/net.asm" as net
import "vapor/storage.asm" as storage
import "vapor/clock.asm" as clock
import "vapor/coverage.asm" as coverage
import "vapor/engine.asm" as engine
import "vapor/scenario.asm" as scenario

region rodata, align=8
	emit scenario.rodata
end

region text, align=16
	emit smem.text
	emit toml.text
	emit dispatch.text
	emit types.text
	emit net.text
	emit storage.text
	emit clock.text
	emit coverage.text
	emit engine.text
	emit scenario.text
end
