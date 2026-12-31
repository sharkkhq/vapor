// tests/compose_sibling_test.asm — Multi-package composition smoke test
// Composes vapor/kernel.asm + vapor/coverage_layer.asm + tests/mock_sibling.hydro
// with a single shared std/mem.hydro emission and zero private leaf imports.

import "std/mem.hydro" as smem
import "vapor/kernel.asm" as vkern
import "vapor/coverage_layer.asm" as vcov
import "tests/mock_sibling.hydro" as sib

export _start

region bss, write, nobits, align=16
buf_a: reserve u8[64]
buf_b: reserve u8[64]
end

region text, exec, align=16
_start:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		frame save abi.lr, align 16
			addr @a0, buf_a
			addr @a1, buf_b
			a2 = 16
			invoke sib.sibling_copy_u64
		end
		ret
	end

	emit smem.text
	emit vkern.text
	emit vcov.text
	emit sib.text
end
