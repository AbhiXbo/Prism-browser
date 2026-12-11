# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
# Build, run, and clean native C++20 engine overlay & C-ABI test suites

CXX ?= g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -pthread
INCLUDES := -I../ffi -I../src_overlay
ifeq ($(OS),Windows_NT)
LDFLAGS := -L../ffi -lprism_engine -pthread
RUN_PREFIX := PATH="../ffi:$$PATH"
else
LDFLAGS := -L../ffi -Wl,-rpath,'$$ORIGIN/../ffi' -lprism_engine -pthread
RUN_PREFIX :=
endif

CORE_TESTS := \
	test_overlay_modules \
	test_adversarial_stress \
	test_memory_and_latency \
	test_profile_launch_verification

EXTENDED_TESTS := \
	test_cabi_core_stress \
	test_cabi_network_stress \
	test_cabi_graphics_stress \
	test_cabi_timing_stress \
	test_cabi_webrtc_stress \
	test_cabi_isolation_stress

all: test

test:
	$(MAKE) -C ../ffi all
	@set -e; \
	trap 'rm -f $(CORE_TESTS)' EXIT; \
	for t in $(CORE_TESTS); do \
		$(CXX) $(CXXFLAGS) $(INCLUDES) $$t.cc -o $$t $(LDFLAGS); \
		$(RUN_PREFIX) ./$$t; \
	done

test-extended:
	$(MAKE) -C ../ffi all
	@set -e; \
	trap 'rm -f $(EXTENDED_TESTS)' EXIT; \
	for t in $(EXTENDED_TESTS); do \
		$(CXX) $(CXXFLAGS) $(INCLUDES) $$t.cc -o $$t $(LDFLAGS); \
		$(RUN_PREFIX) ./$$t; \
	done

clean:
	rm -f $(CORE_TESTS) $(EXTENDED_TESTS)

.PHONY: all test test-extended clean
