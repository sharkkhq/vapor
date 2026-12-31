// vapor/scenario_layer.asm — Optional VAPOR Scenario Parser, Swarm Generator & Shrinker Layer
// Zero bytes emitted on import; does NOT claim std/mem or std/toml regions.

module_version 1, 0, 0

import "src/scenario.hydro" as scenario

region rodata, align=8
	emit scenario.rodata
end

region text, align=16
	emit scenario.text
end
