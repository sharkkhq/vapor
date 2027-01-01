// gengar/smt_layer.asm — Optional Freestanding Unown SMT Layer for Gengar
// Emits 0 bytes on import; callers emit `smt.text` alongside `gengar.text`.
// Zero libc, zero global mutable state, zero duplication of `std/mem.hydro`
// (which `gengar/lib.asm` already emits).
//
// Requires `-I . -I ../sapphire` (or `-I $SAPPHIRE_DIR`) when assembling/checking.
//
// Note on Sapphire 2.1.0 / drat.hydro interop:
//   `third_party/unown/unown/proof/drat.hydro` defines `alias proof_del = _proof_remove`
//   inside an inline `asm` block targeting a non-exported Hydro helper. Sapphire's
//   assembler compiles `drat.hydro` cleanly when imported from `.asm`, whereas Hydro's
//   `.hydro -> .hydro` import scanner rejects that private alias (which also affects
//   `bv_blast.hydro` and `array.hydro`). This `.asm` layer therefore imports `drat.hydro`
//   directly and exposes contract-checked Hydro trampolines (`drat_*`) so Hydro callers
//   invoke Unown's real DRAT recorder & verifier with zero modifications to Sapphire.

module_version 2, 0, 0

// Extra Sapphire stdlib modules required by Unown (not emitted by gengar/lib.asm)
import "std/alloc/seg.hydro" as seg
import "std/fmt.hydro" as sfmt
import "std/ds/hashmap.hydro" as hm
import "std/hash/fnv.hydro" as fnv
import "std/atomic.asm" as atom

// Pinned freestanding Unown SMT solver modules
import "third_party/unown/unown/abi/types.asm" as unown_abi
import "third_party/unown/unown/core/hash.hydro" as unown_hash
import "third_party/unown/unown/core/bignum.hydro" as unown_bignum
import "third_party/unown/unown/core/ast.hydro" as unown_ast
import "third_party/unown/unown/sat/cdcl.hydro" as unown_sat
import "third_party/unown/unown/proof/drat.hydro" as unown_drat
import "third_party/unown/unown/proof/fp_eval.hydro" as unown_fp_eval
import "third_party/unown/unown/proof/model_check.hydro" as unown_mc

// ============================================================================
// Contract-checked Hydro Trampolines for Unown DRAT Recorder & Verifier
// ============================================================================

// hydro: function drat_proof_init(p: *u8, alloc: *u8, enabled: bool)
contract drat_proof_init
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   none
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function drat_proof_free(p: *u8)
contract drat_proof_free
	inputs    abi.arg0
	outputs   none
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function drat_log_init(log: *u8, alloc: *u8)
contract drat_log_init
	inputs    abi.arg0, abi.arg1
	outputs   none
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function drat_log_free(log: *u8)
contract drat_log_free
	inputs    abi.arg0
	outputs   none
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function drat_log_add_clause(log: *u8, lits: *const u32, len: u32): bool
contract drat_log_add_clause
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

// hydro: function drat_verify(log: *const u8, proof: *const u8, alloc: *u8): bool
contract drat_verify
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.volatile, flags
	stack_net 0
end

region text, align=16
	emit seg.text
	emit sfmt.text
	emit hm.text
	emit fnv.text
	emit atom.text
	emit unown_hash.text
	emit unown_bignum.text
	emit unown_ast.text
	emit unown_sat.text
	emit unown_drat.text
	emit unown_fp_eval.text
	emit unown_mc.text

align 16
drat_proof_init:
	do
		frame save abi.lr, align 16
			invoke unown_drat.proof_init
		end
		ret
	end

align 16
drat_proof_free:
	do
		frame save abi.lr, align 16
			invoke unown_drat.proof_free
		end
		ret
	end

align 16
drat_log_init:
	do
		frame save abi.lr, align 16
			invoke unown_drat.log_init
		end
		ret
	end

align 16
drat_log_free:
	do
		frame save abi.lr, align 16
			invoke unown_drat.log_free
		end
		ret
	end

align 16
drat_log_add_clause:
	do
		frame save abi.lr, align 16
			invoke unown_drat.log_add_clause
		end
		ret
	end

align 16
drat_verify:
	do
		frame save abi.lr, align 16
			invoke unown_drat.verify
		end
		ret
	end
end

region rodata, align=8
	emit unown_hash.rodata
	emit unown_bignum.rodata
end
