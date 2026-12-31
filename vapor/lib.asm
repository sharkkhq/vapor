// vapor/lib.asm — VAPOR Batteries-Included Umbrella Package Module
// Verification through Adversarial Perturbation and Operational Replay (0 bytes emitted on import).
// Callers emit `vapor.rodata` and `vapor.text`.
// For multi-package composition where the host already emits std/mem or std/toml,
// import `vapor/kernel.asm`, `vapor/coverage_layer.asm`, and `vapor/scenario_layer.asm` directly.

module_version 1, 0, 0

import "std/mem.hydro" as smem
import "std/toml.hydro" as toml

import "vapor/kernel.asm" as kernel
import "vapor/coverage_layer.asm" as coverage_layer
import "vapor/scenario_layer.asm" as scenario_layer

region rodata, align=8
	emit kernel.rodata
	emit scenario_layer.rodata
end

region text, align=16
	emit smem.text
	emit toml.text
	emit kernel.text
	emit coverage_layer.text
	emit scenario_layer.text
end
