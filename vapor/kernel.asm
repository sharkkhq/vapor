// vapor/kernel.asm — Minimal VAPOR Freestanding Simulation Kernel Layer
// Zero bytes emitted on import; does NOT claim std/mem or std/toml regions so
// multi-package consumers (e.g., alongside Multiwire) compose without duplicate emits.

module_version 1, 0, 0

import "vapor/dispatch.asm" as dispatch
import "src/types.hydro" as types
import "src/net.hydro" as net
import "src/storage.hydro" as storage
import "src/clock.hydro" as clock
import "src/engine.hydro" as engine

region text, align=16
	emit dispatch.text
	emit types.text
	emit net.text
	emit storage.text
	emit clock.text
	emit engine.text
end
