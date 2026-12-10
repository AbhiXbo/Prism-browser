# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
# Build native C-ABI shared library `libprism_engine.so` (28 exported symbols, 35 C++20 modules)

CXX ?= g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared
INCLUDES := -I. -I../src_overlay -I../src_overlay/prism
SRCS := prism_cabi.cc $(shell find ../src_overlay/prism -name '*.cc' | sort)

all: libprism_engine.so

libprism_engine.so: $(SRCS)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SRCS) -o libprism_engine.so

clean:
	rm -f libprism_engine.so

.PHONY: all clean
