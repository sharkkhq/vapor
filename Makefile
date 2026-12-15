# VAPOR — Verification through Adversarial Perturbation and Operational Replay

SAPPHIRE      ?= $(HOME)/Projects/sapphire/sapphire
HYDRO         ?= $(HOME)/Projects/sapphire/hydro
SAPPHIRE_INC  ?= $(HOME)/Projects/sapphire
MULTIWIRE_DIR ?= $(firstword $(wildcard ../multiwire $(HOME)/Projects/multiwire))
BUILD_DIR     ?= build
QEMU_A64      ?= qemu-aarch64
CC            ?= cc
AR            ?= ar
HOST_OS       := $(shell uname -s)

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

.PHONY: all hydro check test lib test-c cli test-cli test-multiwire exe clean

all: check test lib test-c cli test-cli test-multiwire exe

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

# Compile Hydro (.hydro) sources to reproducible portable Sapphire assembly (.asm)
hydro: $(VAPOR_MODS) c_api/c_api.asm cli/vapor_cli.asm tests/test_core.asm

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

c_api/c_api.asm: c_api/c_api.hydro $(VAPOR_MODS) vapor/dispatch.asm
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

cli/vapor_cli.asm: cli/vapor_cli.hydro cli/host_io.asm $(VAPOR_MODS) vapor/dispatch.asm
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

tests/test_core.asm: tests/test_core.hydro $(VAPOR_MODS) vapor/dispatch.asm
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

tests/multiwire_vapor_test.asm: tests/multiwire_vapor_test.hydro $(VAPOR_MODS) vapor/dispatch.asm
	@if [ -n "$(MULTIWIRE_DIR)" ] && [ -d "$(MULTIWIRE_DIR)/multiwire" ]; then \
		$(HYDRO) compile -t portable --reproducible -I . -I $(MULTIWIRE_DIR) -I $(SAPPHIRE_INC) $< -o $@; \
	fi

# Static multi-OS/arch Sapphire contract verification (sysv_x64, aapcs64, darwin_a64)
check: $(VAPOR_DEPS) c_api/c_api.asm cli/vapor_cli.asm tests/test_core.asm
	$(SAPPHIRE) check --emit exe --prune --target sysv_x64,aapcs64,darwin_a64 --contracts tests/exe_smoke.asm
	$(SAPPHIRE) check --target sysv_x64,aapcs64,darwin_a64 --contracts tests/host_test.asm
	$(SAPPHIRE) check --check-unemitted --target sysv_x64,aapcs64,darwin_a64 --contracts -I . -I $(SAPPHIRE_INC) c_api/c_api.asm
	$(SAPPHIRE) check --emit obj --prune --target sysv_x64,aapcs64,darwin_a64 --contracts -I . -I $(SAPPHIRE_INC) c_api/c_abi.asm
	$(SAPPHIRE) check --target sysv_x64,aapcs64,darwin_a64 --contracts cli/vapor_host.asm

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

# Public C ABI libraries (ELF64 dual-arch .o + libvapor.a + libvapor.so on Linux)
$(BUILD_DIR)/vapor_c_x64.o: c_api/c_abi.asm c_api/c_api.asm $(VAPOR_DEPS) | $(BUILD_DIR)
	$(SAPPHIRE) build --emit obj --prune --target sysv_x64 -I . -I $(SAPPHIRE_INC) -o $@ $<
	@if command -v nm >/dev/null 2>&1; then \
		U=$$(nm -u $@ | wc -l); \
		test "$$U" -eq 0 || { echo "FAIL: $@ has $$U undefined symbols"; nm -u $@; exit 1; }; \
	fi

$(BUILD_DIR)/vapor_c_arm64.o: c_api/c_abi.asm c_api/c_api.asm $(VAPOR_DEPS) | $(BUILD_DIR)
	$(SAPPHIRE) build --emit obj --prune --target aapcs64 -I . -I $(SAPPHIRE_INC) -o $@ $<
	@if command -v nm >/dev/null 2>&1; then \
		U=$$(nm -u $@ | wc -l); \
		test "$$U" -eq 0 || { echo "FAIL: $@ has $$U undefined symbols"; nm -u $@; exit 1; }; \
	fi

$(BUILD_DIR)/libvapor.a: $(BUILD_DIR)/vapor_c_x64.o
	$(AR) rcs $@ $<

$(BUILD_DIR)/libvapor.so: $(BUILD_DIR)/vapor_c_x64.o
	$(CC) -shared -o $@ $<

lib: $(BUILD_DIR)/vapor_c_x64.o $(BUILD_DIR)/vapor_c_arm64.o $(BUILD_DIR)/libvapor.a
	@if [ "$(HOST_OS)" = "Linux" ]; then $(MAKE) $(BUILD_DIR)/libvapor.so; fi

test-c: lib include/vapor.h tests/c_api_test.c
	@if [ "$(HOST_OS)" = "Linux" ]; then \
		$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_api_test.c $(BUILD_DIR)/libvapor.a -o $(BUILD_DIR)/c_api_test_static && \
		./$(BUILD_DIR)/c_api_test_static && \
		$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_api_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lvapor -o $(BUILD_DIR)/c_api_test_shared && \
		./$(BUILD_DIR)/c_api_test_shared; \
	else \
		echo "[SKIP] ELF64 C ABI link test requires Linux host"; \
	fi

# Standalone freestanding CLI binary (x86_64 + aarch64)
$(BUILD_DIR)/vapor: cli/vapor_host.asm cli/vapor_cli.asm cli/host_io.asm $(VAPOR_DEPS) | $(BUILD_DIR)
	$(SAPPHIRE) build --target sysv_x64 -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/vapor_arm64: cli/vapor_host.asm cli/vapor_cli.asm cli/host_io.asm $(VAPOR_DEPS) | $(BUILD_DIR)
	$(SAPPHIRE) build --target aapcs64 -o $@ $<
	@chmod +x $@

cli: $(BUILD_DIR)/vapor $(BUILD_DIR)/vapor_arm64

test-cli: cli
	./$(BUILD_DIR)/vapor moves >/dev/null
	@H1=$$(./$(BUILD_DIR)/vapor self-test); \
	echo "$$H1"; \
	H2=$$($(QEMU_A64) ./$(BUILD_DIR)/vapor_arm64 self-test); \
	echo "$$H2"; \
	test "$$H1" = "$$H2" || { echo "FAIL: CLI self-test cross-arch mismatch"; exit 1; }
	@for f in examples/sandstorm_recovery.toml examples/crash_recovery.toml examples/toxic_escalation.toml; do \
		O1=$$(./$(BUILD_DIR)/vapor run "$$f"); \
		echo "$$O1"; \
		O2=$$($(QEMU_A64) ./$(BUILD_DIR)/vapor_arm64 run "$$f"); \
		test "$$O1" = "$$O2" || { echo "FAIL: CLI run mismatch on $$f"; exit 1; }; \
	done
	./$(BUILD_DIR)/vapor shrink examples/sandstorm_recovery.toml --target split-brain --out - >/dev/null

# Optional cross-project Multiwire (MWR1) real encrypted protocol verification
test-multiwire: $(VAPOR_DEPS) | $(BUILD_DIR)
	@if [ -n "$(MULTIWIRE_DIR)" ] && [ -d "$(MULTIWIRE_DIR)/multiwire" ]; then \
		$(SAPPHIRE) check --prune -I . -I $(MULTIWIRE_DIR) --target sysv_x64,aapcs64,darwin_a64 --contracts tests/multiwire_vapor_host.asm && \
		$(SAPPHIRE) build --target sysv_x64 -I . -I $(MULTIWIRE_DIR) -o $(BUILD_DIR)/multiwire_vapor_x64 tests/multiwire_vapor_host.asm && \
		$(SAPPHIRE) build --target aapcs64  -I . -I $(MULTIWIRE_DIR) -o $(BUILD_DIR)/multiwire_vapor_arm64 tests/multiwire_vapor_host.asm && \
		chmod +x $(BUILD_DIR)/multiwire_vapor_x64 $(BUILD_DIR)/multiwire_vapor_arm64 && \
		X64_OUT="$$(./$(BUILD_DIR)/multiwire_vapor_x64)" && \
		printf '%s\n' "$$X64_OUT" && \
		A64_OUT="$$($(QEMU_A64) ./$(BUILD_DIR)/multiwire_vapor_arm64)" && \
		X64_H="$$(printf '%s\n' "$$X64_OUT" | grep '^TRACE_HASH=')" && \
		A64_H="$$(printf '%s\n' "$$A64_OUT" | grep '^TRACE_HASH=')" && \
		test -n "$$X64_H" && test "$$X64_H" = "$$A64_H" && \
		echo "[PASS] Multiwire x VAPOR cross-arch parity: $$X64_H"; \
	else \
		echo "[SKIP] ../multiwire not present; standalone core/C/CLI suites verified"; \
	fi

# Dual-arch freestanding EXE1 smoke builds
exe: $(VAPOR_DEPS) | $(BUILD_DIR)
	$(SAPPHIRE) build --emit exe --target sysv_x64 --prune -o $(BUILD_DIR)/vapor_smoke_x64.exe tests/exe_smoke.asm
	$(SAPPHIRE) build --emit exe --target aapcs64  --prune -o $(BUILD_DIR)/vapor_smoke_arm64.exe tests/exe_smoke.asm

clean:
	rm -rf $(BUILD_DIR)
