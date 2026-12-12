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
	test_cabi_isolation_stress \
	test_engine_coherence_matrix \
	test_engine_hardware_guards \
	test_engine_invariants \
	test_engine_security_bench \
	test_engine_thread_safety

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

SANITIZER_TESTS := \
	test_profile_launch_verification \
	test_engine_invariants

test-sanitizers:
	@set -e; \
	OVERLAY_SRCS=$$(find ../src_overlay/prism -name '*.cc' | sort); \
	trap 'rm -f $(addsuffix _san,$(SANITIZER_TESTS))' EXIT; \
	for t in $(SANITIZER_TESTS); do \
		$(CXX) -std=c++20 -Wall -Wextra -Wpedantic -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer $(INCLUDES) $$t.cc ../ffi/prism_cabi.cc $$OVERLAY_SRCS -pthread -o $${t}_san; \
		ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 ./$${t}_san; \
	done

clean:
	rm -f $(CORE_TESTS) $(EXTENDED_TESTS)

.PHONY: all test test-extended test-sanitizers clean
