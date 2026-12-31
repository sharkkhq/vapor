// vapor/coverage_layer.asm — Optional VAPOR Coverage Tracking Layer
// Zero bytes emitted on import; does NOT claim std/mem regions.

module_version 1, 0, 0

import "src/coverage.hydro" as coverage

region text, align=16
	emit coverage.text
end
