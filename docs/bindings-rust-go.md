# Gengar Binding Guidance for Rust and Go

Gengar ships a freestanding, zero-libc, zero-heap C ABI (`libgengar.a`, `libgengar.so`, and `include/gengar.h`). Every exported function takes at most 6 register arguments across `sysv_x64`, `aapcs64`, and `darwin_a64`.

Because Gengar never allocates memory internally, bindings in Rust, Go, or other host languages must honor three strict invariants:

1. **Caller-Owned Buffer & Handle Lifetime:** Every buffer passed into `gengar_kernel_init`, `gengar_explore_init`, `gengar_cov_v2_init`, or capability descriptors (`ctx` pointers) must remain pinned at a stable address for the entire lifetime of the handle (and never moved by a GC or `Vec` reallocation while registered).
2. **Callback Lifetime & Reentrancy:** Function pointers registered in `gengar_cap_desc_t` or `gengar_hook_desc_t` must be `extern "C"` (non-unwinding!) and must remain valid until the handle is destroyed or reset. Callbacks must not mutate registration tables during dispatch (`GENGAR_ERR_BUSY` / `GENGAR_ERR_REENTRANT`).
3. **Deterministic Reset Across Repeated Episodes:** Calling `gengar_kernel_run_steps` or `gengar_kernel_reset` invokes each capability's `reset_fn(ctx)` in deterministic registration order. Host state attached to `ctx` must clear all volatile episode state inside `reset_fn` so episode `N` never leaks state into episode `N+1`.

---

## Rust (`extern "C"` / `Pin<Box<T>>`)

```rust
use std::pin::Pin;

#[repr(C)]
pub struct AppState {
    pub ticks: u64,
    pub resets: u64,
}

pub extern "C" fn app_step(
    ctx: *mut core::ffi::c_void,
    _step: u32,
    _now_ns: u64,
    _rng: *mut GengarRng,
) -> i32 {
    // SAFETY: `ctx` points to a `Pin<Box<AppState>>` outliving `gengar_kernel_t`.
    // Never panic across the FFI boundary (`catch_unwind` if needed).
    let st = unsafe { &mut *(ctx as *mut AppState) };
    st.ticks += 1;
    0 // VAPOR_OK
}

pub extern "C" fn app_reset(ctx: *mut core::ffi::c_void) {
    let st = unsafe { &mut *(ctx as *mut AppState) };
    st.ticks = 0;
    st.resets += 1;
}
```

**Checklist for Rust bindings:**
- Pin all caller-owned backing arrays (`Box<[T]>`) and capability context structs (`Pin<Box<AppState>>`) before passing raw pointers to Gengar.
- Wrap every callback in `std::panic::catch_unwind` (or use `panic = "abort"`) so unwinding never crosses the `extern "C"` ABI boundary.
- Do not derive `Copy`/`Clone` on handles containing interior pointers (`gengar_kernel_t`, `gengar_explorer_t`); use `gengar_ckpt_kernel_fork` / `gengar_explore_state_save`+`load` to duplicate state safely.

---

## Go (`cgo` / `runtime/cgo.Handle`)

Go's garbage collector can move stack frames and prohibits storing Go pointers inside C structs passed across cgo boundaries (`GODEBUG=cgocheck=2`).

```go
package gengar

/*
#cgo CFLAGS: -I${SRCDIR}/../include
#cgo LDFLAGS: -L${SRCDIR}/../build -lgengar
#include "gengar.h"

extern int32_t goStepTrampoline(void *ctx, uint32_t step, uint64_t now_ns, vapor_rng_t *rng);
extern void    goResetTrampoline(void *ctx);
*/
import "C"
import (
    "runtime/cgo"
    "unsafe"
)

type AppState struct {
    Ticks  uint64
    Resets uint64
}

//export goStepTrampoline
func goStepTrampoline(ctx unsafe.Pointer, step C.uint32_t, nowNs C.uint64_t, rng *C.vapor_rng_t) C.int32_t {
    h := cgo.Handle(uintptr(ctx))
    st := h.Value().(*AppState)
    st.Ticks++
    return 0
}

//export goResetTrampoline
func goResetTrampoline(ctx unsafe.Pointer) {
    h := cgo.Handle(uintptr(ctx))
    st := h.Value().(*AppState)
    st.Ticks = 0
    st.Resets++
}
```

**Checklist for Go bindings:**
- Allocate Gengar handle structs and backing arrays via `C.calloc` (freed via `C.free` in `Close()`), never on the Go heap, so C-held pointers remain valid under `cgocheck=2`.
- Pass a `cgo.Handle` (cast to `unsafe.Pointer(uintptr(h))`) as `ctx`, and call `h.Delete()` only after the kernel/explorer is no longer used.
- Keep all callbacks deterministic: never spawn goroutines, read `time.Now()`, or iterate Go maps inside a Gengar callback!
