// gengar/lib.asm — Gengar Batteries-Included Umbrella Package Module
// Deterministic simulation and fault injection for systems software.
// Zero bytes emitted on import; callers emit `gengar.rodata` and `gengar.text`.

module_version 2, 0, 0

import "std/mem.hydro" as smem
import "std/toml.hydro" as toml

import "gengar/kernel.asm" as kernel
import "gengar/coverage_layer.asm" as coverage_layer
import "gengar/scenario_layer.asm" as scenario_layer
import "gengar/services_layer.asm" as services_layer
import "gengar/replay_layer.asm" as replay_layer
import "gengar/explore_layer.asm" as explore_layer

region rodata, align=8
	emit kernel.rodata
	emit scenario_layer.rodata
	emit replay_layer.rodata
end

region text, align=16
	emit smem.text
	emit toml.text
	emit kernel.text
	emit coverage_layer.text
	emit scenario_layer.text
	emit services_layer.text
	emit replay_layer.text
	emit explore_layer.text
end
