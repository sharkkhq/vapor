// gengar/coverage_layer.asm — Optional Gengar Coverage Layer
module_version 2, 0, 0

import "src/coverage.hydro" as coverage

region text, align=16
	emit coverage.text
end
