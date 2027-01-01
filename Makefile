# VAPOR — Verification through Adversarial Perturbation and Operational Replay
# Native Sapphire 2.0/2.1 integrated build (no external hydro binary, no generated .asm companions).

SAPPHIRE      ?= $(or $(shell command -v sapphire 2>/dev/null),$(firstword $(wildcard ../sapphire/sapphire $(HOME)/projects/sapphire/sapphire $(HOME)/Projects/sapphire/sapphire)),sapphire)
SAPPHIRE_DIR  ?= $(patsubst %/third_party/unown/unown/abi/types.asm,%,$(firstword $(wildcard $(patsubst %/,%,$(dir $(SAPPHIRE)))/third_party/unown/unown/abi/types.asm ../sapphire/third_party/unown/unown/abi/types.asm $(HOME)/projects/sapphire/third_party/unown/unown/abi/types.asm $(HOME)/Projects/sapphire/third_party/unown/unown/abi/types.asm)))
MULTIWIRE_DIR ?= $(firstword $(wildcard ../multiwire $(HOME)/projects/multiwire $(HOME)/Projects/multiwire))
BUILD_DIR     ?= build
CC            ?= cc
AR            ?= ar
HOST_OS       := $(shell uname -s)
HOST_ARCH     := $(shell uname -m)

ifeq ($(HOST_ARCH),aarch64)
HOST_ABI      := aapcs64
HOST_C_OBJ    := $(BUILD_DIR)/vapor_c_arm64.o
HOST_GENGAR_C_OBJ := $(BUILD_DIR)/gengar_c_arm64.o
else ifeq ($(HOST_ARCH),arm64)
HOST_ABI      := aapcs64
HOST_C_OBJ    := $(BUILD_DIR)/vapor_c_arm64.o
HOST_GENGAR_C_OBJ := $(BUILD_DIR)/gengar_c_arm64.o
else
HOST_ABI      := sysv_x64
HOST_C_OBJ    := $(BUILD_DIR)/vapor_c_x64.o
HOST_GENGAR_C_OBJ := $(BUILD_DIR)/gengar_c_x64.o
endif

SAPPHIRE_FLAGS ?=

DEPFILES := \
	$(BUILD_DIR)/vapor_test_x64.d \
	$(BUILD_DIR)/vapor_test_arm64.d \
	$(BUILD_DIR)/vapor_c_x64.d \
	$(BUILD_DIR)/vapor_c_arm64.d \
	$(BUILD_DIR)/gengar_c_x64.d \
	$(BUILD_DIR)/gengar_c_arm64.d \
	$(BUILD_DIR)/vapor_x64.d \
	$(BUILD_DIR)/vapor_arm64.d \
	$(BUILD_DIR)/custom_timer_x64.d \
	$(BUILD_DIR)/custom_timer_arm64.d \
	$(BUILD_DIR)/vapor_smoke_x64.d \
	$(BUILD_DIR)/vapor_smoke_arm64.d \
	$(BUILD_DIR)/dogfood_hydro_x64.d \
	$(BUILD_DIR)/dogfood_hydro_arm64.d \
	$(BUILD_DIR)/multiwire_vapor_x64.d \
	$(BUILD_DIR)/multiwire_vapor_arm64.d \
	$(BUILD_DIR)/unown_harness_x64.d \
	$(BUILD_DIR)/unown_harness_arm64.d

.PHONY: all check prove test lib test-c test-gengar test-m3 test-m4 test-m5 cli test-cli test-examples test-ruby-exe1 test-integrations test-baseline test-multiwire test-unown test-dogfood test-dogfood-corpus exe bench bench-m2 bench-m3 bench-m5 verify-release clean

all: check prove test lib test-c test-gengar test-m3 test-m4 test-m5 cli test-cli test-examples test-ruby-exe1 test-baseline test-multiwire test-unown test-dogfood test-dogfood-corpus exe

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

# Static multi-OS/arch Sapphire contract verification (sysv_x64, aapcs64, darwin_a64)
check:
	$(SAPPHIRE) check --emit exe --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only tests/exe_smoke.asm
	$(SAPPHIRE) check --emit exe --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only tests/compose_sibling_test.asm
	$(SAPPHIRE) check --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only tests/host_test.asm
	$(SAPPHIRE) check --emit obj --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only c_api/c_abi.asm
	$(SAPPHIRE) check --emit obj --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only c_api/gengar_abi.asm
	$(SAPPHIRE) check --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only cli/vapor_host.asm
	$(SAPPHIRE) check --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only examples/custom_timer_host.asm
	$(SAPPHIRE) check --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only examples/custom_kv_host.asm
	$(SAPPHIRE) check --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only examples/dual_adapter_host.asm
	$(SAPPHIRE) check --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only examples/interleaving_host.asm
	$(SAPPHIRE) check --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only examples/hydro_pkg_host.asm
	$(SAPPHIRE) check --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only tests/ruby_exe1_host.asm
	$(SAPPHIRE) check --prune --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only tests/dogfood/dogfood_host.asm
	$(SAPPHIRE) check --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only tests/prove_transval.asm
	@if [ -n "$(SAPPHIRE_DIR)" ] && [ -f "$(SAPPHIRE_DIR)/third_party/unown/unown/abi/types.asm" ]; then \
		$(SAPPHIRE) check --prune -I . -I $(SAPPHIRE_DIR) --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only examples/unown_harness_host.asm; \
	fi

# Formal SMT proofs, optimizer/cross-arch equivalence, and portable translation validation
prove:
	SAPPHIRE="$(SAPPHIRE)" bash ./scripts/verify_proofs.sh

# Native + cross-arch host verification suites (depfile-tracked)
$(BUILD_DIR)/vapor_test_x64: tests/host_test.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --target sysv_x64 --deps $(BUILD_DIR)/vapor_test_x64.d -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/vapor_test_arm64: tests/host_test.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --target aapcs64 --deps $(BUILD_DIR)/vapor_test_arm64.d -o $@ $<
	@chmod +x $@

test: $(BUILD_DIR)/vapor_test_x64 $(BUILD_DIR)/vapor_test_arm64
	./tests/verify_parity.sh $(BUILD_DIR) --host

# Public C ABI libraries (ELF64 dual-arch .o + libvapor.a + libvapor.so on Linux)
$(BUILD_DIR)/vapor_c_x64.o: c_api/c_abi.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --emit obj --prune --target sysv_x64 --deps $(BUILD_DIR)/vapor_c_x64.d -o $@ $<
	@if command -v nm >/dev/null 2>&1; then \
		U=$$(nm -u $@ | wc -l); \
		test "$$U" -eq 0 || { echo "FAIL: $@ has $$U undefined symbols"; nm -u $@; exit 1; }; \
	fi

$(BUILD_DIR)/vapor_c_arm64.o: c_api/c_abi.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --emit obj --prune --target aapcs64 --deps $(BUILD_DIR)/vapor_c_arm64.d -o $@ $<
	@if command -v nm >/dev/null 2>&1; then \
		U=$$(nm -u $@ | wc -l); \
		test "$$U" -eq 0 || { echo "FAIL: $@ has $$U undefined symbols"; nm -u $@; exit 1; }; \
	fi

$(BUILD_DIR)/libvapor.a: $(HOST_C_OBJ)
	$(AR) rcs $@ $<

$(BUILD_DIR)/libvapor.so: $(HOST_C_OBJ)
	$(CC) -shared -o $@ $<

$(BUILD_DIR)/gengar_c_x64.o: c_api/gengar_abi.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --emit obj --prune --target sysv_x64 --deps $(BUILD_DIR)/gengar_c_x64.d -o $@ $<
	@if command -v nm >/dev/null 2>&1; then \
		U=$$(nm -u $@ | wc -l); \
		test "$$U" -eq 0 || { echo "FAIL: $@ has $$U undefined symbols"; nm -u $@; exit 1; }; \
	fi

$(BUILD_DIR)/gengar_c_arm64.o: c_api/gengar_abi.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --emit obj --prune --target aapcs64 --deps $(BUILD_DIR)/gengar_c_arm64.d -o $@ $<
	@if command -v nm >/dev/null 2>&1; then \
		U=$$(nm -u $@ | wc -l); \
		test "$$U" -eq 0 || { echo "FAIL: $@ has $$U undefined symbols"; nm -u $@; exit 1; }; \
	fi

$(BUILD_DIR)/libgengar.a: $(HOST_GENGAR_C_OBJ)
	$(AR) rcs $@ $<

$(BUILD_DIR)/libgengar.so: $(HOST_GENGAR_C_OBJ)
	$(CC) -shared -o $@ $<

LIB_TARGETS := $(BUILD_DIR)/vapor_c_x64.o $(BUILD_DIR)/vapor_c_arm64.o $(BUILD_DIR)/libvapor.a \
               $(BUILD_DIR)/gengar_c_x64.o $(BUILD_DIR)/gengar_c_arm64.o $(BUILD_DIR)/libgengar.a
ifeq ($(HOST_OS),Linux)
LIB_TARGETS += $(BUILD_DIR)/libvapor.so $(BUILD_DIR)/libgengar.so
endif

lib: $(LIB_TARGETS)

test-c: lib include/vapor.h tests/c_api_test.c
	@if [ "$(HOST_OS)" = "Linux" ]; then \
		$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_api_test.c $(BUILD_DIR)/libvapor.a -o $(BUILD_DIR)/c_api_test_static && \
		./$(BUILD_DIR)/c_api_test_static && \
		$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_api_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lvapor -o $(BUILD_DIR)/c_api_test_shared && \
		./$(BUILD_DIR)/c_api_test_shared; \
	else \
		echo "[SKIP] ELF64 C ABI link test requires Linux host"; \
	fi

test-gengar: lib include/gengar.h tests/gengar_m2_test.c
	@if [ "$(HOST_OS)" = "Linux" ]; then \
		$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/gengar_m2_test.c $(BUILD_DIR)/libgengar.a -o $(BUILD_DIR)/gengar_m2_test_static && \
		./$(BUILD_DIR)/gengar_m2_test_static && \
		$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/gengar_m2_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lgengar -o $(BUILD_DIR)/gengar_m2_test_shared && \
		./$(BUILD_DIR)/gengar_m2_test_shared; \
	else \
		echo "[SKIP] ELF64 Gengar C ABI test requires Linux host"; \
	fi

test-m3: lib include/gengar.h tests/gengar_m3_test.c
	@if [ "$(HOST_OS)" = "Linux" ]; then \
		$(CC) -fPIE -pie -std=c11 -O2 -Wall -Wextra -Werror -I include tests/gengar_m3_test.c $(BUILD_DIR)/libgengar.a -o $(BUILD_DIR)/gengar_m3_test_static && \
		./$(BUILD_DIR)/gengar_m3_test_static && \
		$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I include tests/gengar_m3_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lgengar -o $(BUILD_DIR)/gengar_m3_test_shared && \
		./$(BUILD_DIR)/gengar_m3_test_shared; \
	else \
		echo "[SKIP] ELF64 Gengar M3 C ABI test requires Linux host"; \
	fi

test-m4: lib cli include/gengar.h tests/gengar_m4_test.c tests/verify_m4_parity.sh
	@if [ "$(HOST_OS)" = "Linux" ]; then \
		$(CC) -fPIE -pie -std=c11 -O2 -Wall -Wextra -Werror -I include tests/gengar_m4_test.c $(BUILD_DIR)/libgengar.a -o $(BUILD_DIR)/gengar_m4_test_static && \
		./$(BUILD_DIR)/gengar_m4_test_static && \
		$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I include tests/gengar_m4_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lgengar -o $(BUILD_DIR)/gengar_m4_test_shared && \
		./$(BUILD_DIR)/gengar_m4_test_shared && \
		bash ./tests/verify_m4_parity.sh $(BUILD_DIR); \
	else \
		echo "[SKIP] ELF64 Gengar M4 C ABI test requires Linux host"; \
	fi

test-m5: lib cli include/gengar.h tests/gengar_m5_test.c tests/verify_m5_parity.sh
	@if [ "$(HOST_OS)" = "Linux" ]; then \
		$(CC) -fPIE -pie -std=c11 -O2 -Wall -Wextra -Werror -I include tests/gengar_m5_test.c $(BUILD_DIR)/libgengar.a -o $(BUILD_DIR)/gengar_m5_test_static && \
		./$(BUILD_DIR)/gengar_m5_test_static && \
		$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I include tests/gengar_m5_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lgengar -o $(BUILD_DIR)/gengar_m5_test_shared && \
		./$(BUILD_DIR)/gengar_m5_test_shared && \
		bash ./tests/verify_m5_parity.sh $(BUILD_DIR)/gengar_arm64 $(BUILD_DIR)/gengar_x64; \
	else \
		echo "[SKIP] ELF64 Gengar M5 C ABI test requires Linux host"; \
	fi

bench-m5: lib include/gengar.h tests/m5_bench.c
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L -I include tests/m5_bench.c $(BUILD_DIR)/libgengar.a -o $(BUILD_DIR)/m5_bench
	./$(BUILD_DIR)/m5_bench

verify-release:
	bash ./scripts/verify_release_archive.sh

bench-m3: lib include/gengar.h tests/m3_bench.c
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L -I include tests/m3_bench.c $(BUILD_DIR)/libgengar.a -o $(BUILD_DIR)/m3_bench
	./$(BUILD_DIR)/m3_bench

bench-m2: lib include/gengar.h tests/m2_bench.c
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L -I include tests/m2_bench.c $(BUILD_DIR)/libgengar.a $(BUILD_DIR)/libvapor.a -o $(BUILD_DIR)/m2_bench
	./$(BUILD_DIR)/m2_bench

# M0 golden baseline regression check
test-baseline: lib include/vapor.h tests/m0_baseline_probe.c tests/baseline/m0_golden.json
	@if [ "$(HOST_OS)" = "Linux" ]; then \
		$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/m0_baseline_probe.c $(BUILD_DIR)/libvapor.a -o $(BUILD_DIR)/m0_baseline_probe && \
		./$(BUILD_DIR)/m0_baseline_probe > $(BUILD_DIR)/current_golden.json && \
		diff -u tests/baseline/m0_golden.json $(BUILD_DIR)/current_golden.json && \
		echo "[PASS] M0 golden JSON baseline parity verified" && \
		nm -g --defined-only $(BUILD_DIR)/vapor_c_arm64.o | awk '{print $$2, $$3}' | sort > $(BUILD_DIR)/cur_syms_arm64.txt && \
		nm -g --defined-only $(BUILD_DIR)/vapor_c_x64.o   | awk '{print $$2, $$3}' | sort > $(BUILD_DIR)/cur_syms_x64.txt && \
		diff -u tests/baseline/m0_symbols_arm64.txt $(BUILD_DIR)/cur_syms_arm64.txt && \
		diff -u tests/baseline/m0_symbols_x64.txt   $(BUILD_DIR)/cur_syms_x64.txt && \
		echo "[PASS] M0 exported C symbol parity verified (47 symbols)"; \
	else \
		echo "[SKIP] M0 baseline probe requires Linux host"; \
	fi

bench: lib include/vapor.h tests/m0_bench.c
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L -I include tests/m0_bench.c $(BUILD_DIR)/libvapor.a -o $(BUILD_DIR)/m0_bench
	./$(BUILD_DIR)/m0_bench

# Standalone freestanding CLI binary (x86_64 + aarch64)
$(BUILD_DIR)/vapor_x64: cli/vapor_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target sysv_x64 --deps $(BUILD_DIR)/vapor_x64.d -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/vapor_arm64: cli/vapor_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target aapcs64 --deps $(BUILD_DIR)/vapor_arm64.d -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/vapor: $(if $(filter aapcs64,$(HOST_ABI)),$(BUILD_DIR)/vapor_arm64,$(BUILD_DIR)/vapor_x64)
	cp $< $@
	@chmod +x $@

$(BUILD_DIR)/gengar_x64: $(BUILD_DIR)/vapor_x64
	cp $< $@
	@chmod +x $@

$(BUILD_DIR)/gengar_arm64: $(BUILD_DIR)/vapor_arm64
	cp $< $@
	@chmod +x $@

$(BUILD_DIR)/gengar: $(BUILD_DIR)/vapor
	cp $< $@
	@chmod +x $@

cli: $(BUILD_DIR)/vapor $(BUILD_DIR)/vapor_x64 $(BUILD_DIR)/vapor_arm64 $(BUILD_DIR)/gengar $(BUILD_DIR)/gengar_x64 $(BUILD_DIR)/gengar_arm64

$(BUILD_DIR)/custom_timer_x64: examples/custom_timer_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target sysv_x64 --deps $(BUILD_DIR)/custom_timer_x64.d -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/custom_timer_arm64: examples/custom_timer_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target aapcs64 --deps $(BUILD_DIR)/custom_timer_arm64.d -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/custom_kv_x64: examples/custom_kv_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target sysv_x64 -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/custom_kv_arm64: examples/custom_kv_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target aapcs64 -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/dual_adapter_x64: examples/dual_adapter_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target sysv_x64 -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/dual_adapter_arm64: examples/dual_adapter_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target aapcs64 -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/interleaving_x64: examples/interleaving_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target sysv_x64 -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/interleaving_arm64: examples/interleaving_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target aapcs64 -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/hydro_pkg_x64: examples/hydro_pkg_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target sysv_x64 -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/hydro_pkg_arm64: examples/hydro_pkg_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target aapcs64 -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/ruby_exe1_x64: tests/ruby_exe1_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target sysv_x64 -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/ruby_exe1_arm64: tests/ruby_exe1_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target aapcs64 -o $@ $<
	@chmod +x $@

test-examples: lib $(BUILD_DIR)/custom_timer_x64 $(BUILD_DIR)/custom_timer_arm64 $(BUILD_DIR)/custom_kv_x64 $(BUILD_DIR)/custom_kv_arm64 $(BUILD_DIR)/dual_adapter_x64 $(BUILD_DIR)/dual_adapter_arm64 $(BUILD_DIR)/interleaving_x64 $(BUILD_DIR)/interleaving_arm64 $(BUILD_DIR)/hydro_pkg_x64 $(BUILD_DIR)/hydro_pkg_arm64
	@for ex in custom_timer custom_kv dual_adapter interleaving hydro_pkg; do \
		if [ "$(HOST_ABI)" = "aapcs64" ]; then \
			A64="$$(./$(BUILD_DIR)/$${ex}_arm64)" && \
			X64="$$($${QEMU_X64:-qemu-x86_64} ./$(BUILD_DIR)/$${ex}_x64)"; \
		else \
			X64="$$(./$(BUILD_DIR)/$${ex}_x64)" && \
			A64="$$($${QEMU_A64:-qemu-aarch64} ./$(BUILD_DIR)/$${ex}_arm64)"; \
		fi && \
		printf '%s\n' "$$A64" && \
		test "$$A64" = "$$X64" && \
		echo "[PASS] $$ex example cross-arch parity" || exit 1; \
	done
	@if [ "$(HOST_OS)" = "Linux" ]; then \
		$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I include examples/c_explore_example.c $(BUILD_DIR)/libgengar.a -o $(BUILD_DIR)/c_explore_static && \
		./$(BUILD_DIR)/c_explore_static && \
		$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I include examples/c_explore_example.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lgengar -o $(BUILD_DIR)/c_explore_shared && \
		./$(BUILD_DIR)/c_explore_shared; \
	fi

test-ruby-exe1: $(BUILD_DIR)/ruby_exe1_x64 $(BUILD_DIR)/ruby_exe1_arm64
	@if [ "$(HOST_ABI)" = "aapcs64" ]; then \
		A64="$$(./$(BUILD_DIR)/ruby_exe1_arm64)" && \
		X64="$$($${QEMU_X64:-qemu-x86_64} ./$(BUILD_DIR)/ruby_exe1_x64)"; \
	else \
		X64="$$(./$(BUILD_DIR)/ruby_exe1_x64)" && \
		A64="$$($${QEMU_A64:-qemu-aarch64} ./$(BUILD_DIR)/ruby_exe1_arm64)"; \
	fi && \
	printf '%s\n' "$$A64" && \
	test "$$A64" = "$$X64" && \
	echo "[PASS] Ruby OS EXE1 service harness cross-arch parity"

test-integrations: test-ruby-exe1 test-multiwire test-unown

test-cli: cli
	./$(BUILD_DIR)/vapor moves >/dev/null
	./tests/verify_parity.sh $(BUILD_DIR) --cli

# Optional cross-project Multiwire (MWR1) real encrypted protocol verification
# Builds live $(MULTIWIRE_DIR)/src/*.hydro sources (staging canonical Sapphire 2.1 std/*.hydro
# imports into $(BUILD_DIR)/multiwire_staging/multiwire without mutating $(MULTIWIRE_DIR)).
test-multiwire: | $(BUILD_DIR)
	@if [ -n "$(MULTIWIRE_DIR)" ] && [ -d "$(MULTIWIRE_DIR)/src" ]; then \
		mkdir -p $(BUILD_DIR)/multiwire_staging/multiwire && \
		for f in bitpack pacer channels transport; do \
			sed 's|import "std/\([^"]*\)\.asm"|import "std/\1.hydro"|g' "$(MULTIWIRE_DIR)/src/$${f}.hydro" > "$(BUILD_DIR)/multiwire_staging/multiwire/$${f}.hydro" || exit 1; \
		done && \
		$(SAPPHIRE) check --prune -I . -I $(BUILD_DIR)/multiwire_staging --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only tests/multiwire_vapor_host.asm && \
		$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target sysv_x64 --deps $(BUILD_DIR)/multiwire_vapor_x64.d -I . -I $(BUILD_DIR)/multiwire_staging -o $(BUILD_DIR)/multiwire_vapor_x64 tests/multiwire_vapor_host.asm && \
		$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target aapcs64  --deps $(BUILD_DIR)/multiwire_vapor_arm64.d -I . -I $(BUILD_DIR)/multiwire_staging -o $(BUILD_DIR)/multiwire_vapor_arm64 tests/multiwire_vapor_host.asm && \
		chmod +x $(BUILD_DIR)/multiwire_vapor_x64 $(BUILD_DIR)/multiwire_vapor_arm64 && \
		if [ "$(HOST_ABI)" = "aapcs64" ]; then \
			A64_OUT="$$(./$(BUILD_DIR)/multiwire_vapor_arm64)" && \
			X64_OUT="$$($${QEMU_X64:-qemu-x86_64} ./$(BUILD_DIR)/multiwire_vapor_x64)"; \
		else \
			X64_OUT="$$(./$(BUILD_DIR)/multiwire_vapor_x64)" && \
			A64_OUT="$$($${QEMU_A64:-qemu-aarch64} ./$(BUILD_DIR)/multiwire_vapor_arm64)"; \
		fi && \
		printf '%s\n' "$$A64_OUT" && \
		test "$$A64_OUT" = "$$X64_OUT" && \
		X64_H="$$(printf '%s\n' "$$X64_OUT" | grep '^TRACE_HASH=')" && \
		A64_H="$$(printf '%s\n' "$$A64_OUT" | grep '^TRACE_HASH=')" && \
		test -n "$$X64_H" && test "$$X64_H" = "$$A64_H" && \
		echo "[PASS] Multiwire x VAPOR cross-arch parity: $$X64_H"; \
	else \
		if [ "$(REQUIRE_MULTIWIRE)" = "1" ] || [ "$(REQUIRE_INTEGRATIONS)" = "1" ]; then \
			echo "[FAIL] REQUIRE_MULTIWIRE/REQUIRE_INTEGRATIONS=1 but ../multiwire is absent"; \
			exit 1; \
		fi; \
		echo "[SKIP] ../multiwire not present; standalone core/C/CLI suites verified"; \
	fi

# Freestanding Gengar <-> Unown SMT prototype harness (requires Sapphire third_party/unown)
test-unown: | $(BUILD_DIR)
	@if [ -n "$(SAPPHIRE_DIR)" ] && [ -f "$(SAPPHIRE_DIR)/third_party/unown/unown/abi/types.asm" ]; then \
		$(SAPPHIRE) check --prune -I . -I $(SAPPHIRE_DIR) --target sysv_x64,aapcs64,darwin_a64 --contracts --failures-only examples/unown_harness_host.asm && \
		$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target sysv_x64 --deps $(BUILD_DIR)/unown_harness_x64.d -I . -I $(SAPPHIRE_DIR) -o $(BUILD_DIR)/unown_harness_x64 examples/unown_harness_host.asm && \
		$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target aapcs64  --deps $(BUILD_DIR)/unown_harness_arm64.d -I . -I $(SAPPHIRE_DIR) -o $(BUILD_DIR)/unown_harness_arm64 examples/unown_harness_host.asm && \
		chmod +x $(BUILD_DIR)/unown_harness_x64 $(BUILD_DIR)/unown_harness_arm64 && \
		if [ "$(HOST_OS)" = "Darwin" ] && [ "$(HOST_ABI)" = "aapcs64" ]; then \
			$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target darwin_a64 -I . -I $(SAPPHIRE_DIR) -o $(BUILD_DIR)/unown_harness_darwin_a64 examples/unown_harness_host.asm && \
			chmod +x $(BUILD_DIR)/unown_harness_darwin_a64 && \
			A64_OUT="$$(./$(BUILD_DIR)/unown_harness_darwin_a64)" && \
			printf '%s\n' "$$A64_OUT" && \
			printf '%s\n' "$$A64_OUT" | grep -Fq "UNOWN_HARNESS_OK" && \
			printf '%s\n' "$$A64_OUT" | grep -Eq "^UNOWN_HARNESS_HASH=0x[0-9a-fA-F]{16}$$" && \
			echo "[PASS] Gengar <-> Unown prototype harness (native darwin_a64; Linux x86_64/aarch64 built and contract-checked)"; \
		else \
			if [ "$(HOST_ABI)" = "aapcs64" ]; then \
				A64_OUT="$$(./$(BUILD_DIR)/unown_harness_arm64)" && \
				X64_OUT="$$($${QEMU_X64:-qemu-x86_64} ./$(BUILD_DIR)/unown_harness_x64)"; \
			else \
				X64_OUT="$$(./$(BUILD_DIR)/unown_harness_x64)" && \
				A64_OUT="$$($${QEMU_A64:-qemu-aarch64} ./$(BUILD_DIR)/unown_harness_arm64)"; \
			fi && \
			printf '%s\n' "$$A64_OUT" && \
			printf '%s\n' "$$A64_OUT" | grep -Fq "UNOWN_HARNESS_OK" && \
			printf '%s\n' "$$A64_OUT" | grep -Eq "^UNOWN_HARNESS_HASH=0x[0-9a-fA-F]{16}$$" && \
			test "$$A64_OUT" = "$$X64_OUT" && \
			echo "[PASS] Gengar <-> Unown prototype harness cross-arch parity"; \
		fi; \
	else \
		if [ "$(REQUIRE_UNOWN)" = "1" ] || [ "$(REQUIRE_INTEGRATIONS)" = "1" ]; then \
			echo "[FAIL] REQUIRE_UNOWN/REQUIRE_INTEGRATIONS=1 but $(SAPPHIRE_DIR)/third_party/unown is absent"; \
			exit 1; \
		fi; \
		echo "[SKIP] Sapphire third_party/unown not present; standalone suites verified"; \
	fi

# Gengar-on-Gengar dogfooding regression suite (Hydro H1-H4 + C ABI H5-H6/Canary + Corpus)
DOGFOOD_BUDGET ?= fast

$(BUILD_DIR)/dogfood_hydro_x64: tests/dogfood/dogfood_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target sysv_x64 --deps $(BUILD_DIR)/dogfood_hydro_x64.d -o $@ $<
	@chmod +x $@

$(BUILD_DIR)/dogfood_hydro_arm64: tests/dogfood/dogfood_host.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --prune --target aapcs64 --deps $(BUILD_DIR)/dogfood_hydro_arm64.d -o $@ $<
	@chmod +x $@

test-dogfood: lib $(BUILD_DIR)/dogfood_hydro_x64 $(BUILD_DIR)/dogfood_hydro_arm64
	@HYDRO_FLAG=""; \
	if [ "$(DOGFOOD_BUDGET)" = "deep" ]; then HYDRO_FLAG="--deep"; fi; \
	if [ "$(HOST_ABI)" = "aapcs64" ]; then \
		A64="$$(./$(BUILD_DIR)/dogfood_hydro_arm64 $$HYDRO_FLAG)" && \
		X64="$$($${QEMU_X64:-qemu-x86_64} ./$(BUILD_DIR)/dogfood_hydro_x64 $$HYDRO_FLAG)"; \
	else \
		X64="$$(./$(BUILD_DIR)/dogfood_hydro_x64 $$HYDRO_FLAG)" && \
		A64="$$($${QEMU_A64:-qemu-aarch64} ./$(BUILD_DIR)/dogfood_hydro_arm64 $$HYDRO_FLAG)"; \
	fi && \
	printf '%s\n' "$$A64" && \
	printf '%s\n' "$$A64" | grep -Fq "DOGFOOD_HYDRO_OK" && \
	printf '%s\n' "$$A64" | grep -Eq "^DOGFOOD_HYDRO_HASH=0x[0-9A-F]{16}$$" && \
	test "$$A64" = "$$X64" && \
	echo "[PASS] Gengar-on-Gengar Hydro meta-harness cross-arch parity (budget=$(DOGFOOD_BUDGET))"
	@if [ "$(HOST_OS)" = "Linux" ]; then \
		$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I include tests/dogfood/gengar_dogfood_test.c $(BUILD_DIR)/libgengar.a -o $(BUILD_DIR)/gengar_dogfood_static && \
		DOGFOOD_BUDGET=$(DOGFOOD_BUDGET) ./$(BUILD_DIR)/gengar_dogfood_static && \
		$(CC) -std=c11 -O2 -Wall -Wextra -Werror -I include tests/dogfood/gengar_dogfood_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lgengar -o $(BUILD_DIR)/gengar_dogfood_shared && \
		DOGFOOD_BUDGET=$(DOGFOOD_BUDGET) ./$(BUILD_DIR)/gengar_dogfood_shared; \
	fi

test-dogfood-corpus: cli
	./tests/dogfood/verify_dogfood_corpus.sh "$(BUILD_DIR)" tests/dogfood/corpus

# Dual-arch freestanding EXE1 smoke builds
$(BUILD_DIR)/vapor_smoke_x64.exe: tests/exe_smoke.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --emit exe --target sysv_x64 --prune --deps $(BUILD_DIR)/vapor_smoke_x64.d -o $@ $<

$(BUILD_DIR)/vapor_smoke_arm64.exe: tests/exe_smoke.asm | $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_FLAGS) --emit exe --target aapcs64 --prune --deps $(BUILD_DIR)/vapor_smoke_arm64.d -o $@ $<

exe: $(BUILD_DIR)/vapor_smoke_x64.exe $(BUILD_DIR)/vapor_smoke_arm64.exe

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPFILES)
