// gengar/scenario_layer.asm — Optional Gengar Scenario Layer
module_version 2, 0, 0

import "src/scenario.hydro" as scenario

region rodata, align=8
	emit scenario.rodata
end

region text, align=16
	emit scenario.text
end
