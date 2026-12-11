# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
# Build native C++20 Control Plane Daemon `prismd` (Zero Python Runtime)

CXX ?= g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -pthread -DPRISM_CABI_BUILDING=1
INCLUDES := -Isrc -Isrc/core -Isrc/vault -Isrc/profiles -Isrc/snapshots -Isrc/network -Isrc/anchors -Isrc/audit -Isrc/privacy -I../engine/ffi -I../engine/src_overlay -I../engine/src_overlay/prism
LDFLAGS := -pthread
ifeq ($(OS),Windows_NT)
LDFLAGS += -static -static-libgcc -static-libstdc++ -lcrypto -lws2_32 -lcrypt32
else
LDFLAGS += -lcrypto
endif

DAEMON_SRCS := $(shell find src -name '*.cc' | sort)
ENGINE_SRCS := ../engine/ffi/prism_cabi.cc $(shell find ../engine/src_overlay/prism -name '*.cc' | sort)

all: prismd

prismd: $(DAEMON_SRCS) $(ENGINE_SRCS)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(DAEMON_SRCS) $(ENGINE_SRCS) -o prismd $(LDFLAGS)

test: prismd
	./prismd --self-test

clean:
	rm -f prismd prismd.exe

.PHONY: all test clean
