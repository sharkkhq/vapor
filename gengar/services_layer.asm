// gengar/services_layer.asm — Gengar M3 Operation Hooks, Observers, Invariants & Simulated Services Layer
// Zero bytes emitted on import; composable alongside gengar/kernel.asm.

module_version 2, 0, 0

import "src/observe.hydro" as observe
import "src/hooks.hydro" as hooks
import "src/invariants.hydro" as invariants
import "src/process.hydro" as process
import "src/net_v2.hydro" as net_v2
import "src/storage_v2.hydro" as storage_v2
import "src/fs.hydro" as vfs
import "src/clock_v2.hydro" as clock_v2
import "src/scheduler.hydro" as scheduler
import "src/resources.hydro" as resources
import "src/discovery.hydro" as discovery
import "src/service.hydro" as service

region text, align=16
	emit observe.text
	emit hooks.text
	emit invariants.text
	emit process.text
	emit net_v2.text
	emit storage_v2.text
	emit vfs.text
	emit clock_v2.text
	emit scheduler.text
	emit resources.text
	emit discovery.text
	emit service.text
end
