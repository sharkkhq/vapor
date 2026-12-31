// gengar/explore_layer.asm — Optional Gengar M5 Choice Points, Generator & Exploration Layer
module_version 2, 0, 0

import "src/choice.hydro" as choice
import "src/explore.hydro" as explore

region text, align=16
	emit choice.text
	emit explore.text
end
