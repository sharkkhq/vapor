# VAPOR — Verification through Adversarial Perturbation and Operational Replay

SAPPHIRE  ?= $(HOME)/Projects/sapphire/sapphire
HYDRO     ?= $(HOME)/Projects/sapphire/hydro
SAPPHIRE_INC ?= $(HOME)/Projects/sapphire
BUILD_DIR ?= build
QEMU_A64  ?= qemu-aarch64

HYDRO_FLAGS := compile -t portable --reproducible -I . -I $(SAPPHIRE_INC)

VAPOR_MODS := \
	vapor/types.asm \
	vapor/net.asm \
	vapor/storage.asm \
	vapor/clock.asm \
	vapor/coverage.asm \
	vapor/engine.asm \
	vapor/scenario.asm

VAPOR_DEPS := vapor/lib.asm vapor/dispatch.asm $(VAPOR_MODS)

.PHONY: all hydro check test exe clean

all: check test exe

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

# Compile Hydro (.hydro) sources to reproducible portable Sapphire assembly (.asm)
hydro: $(VAPOR_MODS) tests/test_core.asm

vapor/types.asm: src/types.hydro
	@mkdir -p vapor
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

vapor/net.asm: src/net.hydro vapor/types.asm vapor/dispatch.asm
	@mkdir -p vapor
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

vapor/storage.asm: src/storage.hydro vapor/types.asm
	@mkdir -p vapor
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

vapor/clock.asm: src/clock.hydro vapor/types.asm
	@mkdir -p vapor
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

vapor/coverage.asm: src/coverage.hydro vapor/types.asm
	@mkdir -p vapor
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

vapor/engine.asm: src/engine.hydro vapor/types.asm vapor/dispatch.asm vapor/net.asm vapor/storage.asm vapor/clock.asm vapor/coverage.asm
	@mkdir -p vapor
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

vapor/scenario.asm: src/scenario.hydro vapor/types.asm vapor/engine.asm
	@mkdir -p vapor
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

tests/test_core.asm: tests/test_core.hydro $(VAPOR_MODS) vapor/dispatch.asm
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

# Static multi-OS/arch Sapphire contract verification (sysv_x64, aapcs64, darwin_a64)
check: $(VAPOR_DEPS) tests/test_core.asm
	$(SAPPHIRE) check --emit exe --prune --target sysv_x64,aapcs64,darwin_a64 --contracts tests/exe_smoke.asm
	$(SAPPHIRE) check --target sysv_x64,aapcs64,darwin_a64 --contracts tests/host_test.asm

# Native x86-64 + QEMU AArch64 host verification suites
$(BUILD_DIR)/vapor_test_x64: tests/host_test.asm $(VAPOR_DEPS) tests/test_core.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --target sysv_x64 -o $@ tests/host_test.asm
	@chmod +x $@

$(BUILD_DIR)/vapor_test_arm64: tests/host_test.asm $(VAPOR_DEPS) tests/test_core.asm | $(BUILD_DIR)
	$(SAPPHIRE) build --target aapcs64 -o $@ tests/host_test.asm
	@chmod +x $@

test: $(BUILD_DIR)/vapor_test_x64 $(BUILD_DIR)/vapor_test_arm64
	@X64_OUT="$$(./$(BUILD_DIR)/vapor_test_x64)"; \
	printf '%s\n' "$$X64_OUT"; \
	A64_OUT="$$($(QEMU_A64) ./$(BUILD_DIR)/vapor_test_arm64)"; \
	printf '%s\n' "$$A64_OUT"; \
	X64_HASH="$$(printf '%s\n' "$$X64_OUT" | grep '^TRACE_HASH=')"; \
	A64_HASH="$$(printf '%s\n' "$$A64_OUT" | grep '^TRACE_HASH=')"; \
	if [ -z "$$X64_HASH" ] || [ "$$X64_HASH" != "$$A64_HASH" ]; then \
		echo "FAIL: cross-arch TRACE_HASH mismatch: x86_64='$$X64_HASH' vs aarch64='$$A64_HASH'"; \
		exit 1; \
	fi; \
	echo "[PASS] Cross-arch determinism verified: x86_64 == aarch64 ($$X64_HASH)"

# Dual-arch freestanding EXE1 smoke builds
exe: $(VAPOR_DEPS) | $(BUILD_DIR)
	$(SAPPHIRE) build --emit exe --target sysv_x64 --prune -o $(BUILD_DIR)/vapor_smoke_x64.exe tests/exe_smoke.asm
	$(SAPPHIRE) build --emit exe --target aapcs64  --prune -o $(BUILD_DIR)/vapor_smoke_arm64.exe tests/exe_smoke.asm

clean:
	rm -rf $(BUILD_DIR)
