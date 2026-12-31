// gengar/replay_layer.asm — Optional Gengar M4 Replay, Checkpoint & Shrink Layer
module_version 2, 0, 0

import "src/replay.hydro" as replay
import "src/checkpoint.hydro" as ckpt
import "src/shrink.hydro" as shrink

region rodata, align=8
	emit replay.rodata
	emit ckpt.rodata
end

region text, align=16
	emit replay.text
	emit ckpt.text
	emit shrink.text
end
