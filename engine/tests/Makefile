# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
# Build, run, and clean native C++20 engine overlay C-ABI test suites

CXX ?= g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -pthread
INCLUDES := -I../ffi
ifeq ($(OS),Windows_NT)
# Windows has no rpath; put the freshly built DLL on PATH for the test binaries.
LDFLAGS := -L../ffi -lprism_engine -pthread
RUN_PREFIX := PATH="../ffi:$$PATH"
else
LDFLAGS := -L../ffi -Wl,-rpath,'$$ORIGIN/../ffi' -lprism_engine -pthread
RUN_PREFIX :=
endif

OVERLAY_BIN := test_prism_cpp20_overlay_modules
ADVERSARIAL_BIN := test_prism_cpp20_adversarial_stress
MEMORY_LATENCY_BIN := test_prism_cpp20_memory_and_latency
TEST_BINS := $(OVERLAY_BIN) $(ADVERSARIAL_BIN) $(MEMORY_LATENCY_BIN)

EXTENDED_TESTS := \
	cpp_engine_v007_cabi_stress_test \
	cpp_engine_v008_10sym_stress_test \
	cpp_engine_v009_12sym_stress_test \
	cpp_engine_v010_14sym_stress_test \
	cpp_engine_v011_16sym_stress_test \
	cpp_engine_v012_18sym_stress_test

all: test

test:
	$(MAKE) -C ../ffi all
	@set -e; \
	trap 'rm -f $(TEST_BINS)' EXIT; \
	$(CXX) $(CXXFLAGS) $(INCLUDES) test_prism_cpp20_overlay_modules.cc -o $(OVERLAY_BIN) $(LDFLAGS); \
	$(RUN_PREFIX) ./$(OVERLAY_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) test_prism_cpp20_adversarial_stress.cc -o $(ADVERSARIAL_BIN) $(LDFLAGS); \
	$(RUN_PREFIX) ./$(ADVERSARIAL_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) test_prism_cpp20_memory_and_latency.cc -o $(MEMORY_LATENCY_BIN) $(LDFLAGS); \
	$(RUN_PREFIX) ./$(MEMORY_LATENCY_BIN)

test-extended:
	$(MAKE) -C ../ffi all
	@set -e; \
	trap 'rm -f $(EXTENDED_TESTS)' EXIT; \
	for t in $(EXTENDED_TESTS); do \
		$(CXX) $(CXXFLAGS) $(INCLUDES) $$t.cc -o $$t $(LDFLAGS); \
		$(RUN_PREFIX) ./$$t; \
	done

clean:
	rm -f $(TEST_BINS) $(EXTENDED_TESTS)

.PHONY: all test test-extended clean
