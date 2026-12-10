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

clean:
	rm -f $(TEST_BINS)

.PHONY: all test clean
