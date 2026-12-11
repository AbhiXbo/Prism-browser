# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
# Build native C-ABI shared library (64 exported prism_* symbols, 35 C++20 modules)

CXX ?= g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -shared
INCLUDES := -I. -I../src_overlay -I../src_overlay/prism
SRCS := prism_cabi.cc $(shell find ../src_overlay/prism -name '*.cc' | LC_ALL=C sort)
HEADERS := prism_cabi.h $(shell find ../src_overlay/prism -name '*.h' | LC_ALL=C sort)

# On Windows, produce a regular DLL and statically link the GCC runtime so the
# library loads standalone (ctypes / dart:ffi) without extra MinGW DLLs on PATH.
ifeq ($(OS),Windows_NT)
LIB_NAME := prism_engine.dll
PLATFORM_FLAGS :=
STATIC_RUNTIME := -static -static-libgcc -static-libstdc++
else
UNAME_S := $(shell uname -s)
PLATFORM_FLAGS := -fPIC
STATIC_RUNTIME :=
ifeq ($(UNAME_S),Darwin)
LIB_NAME := libprism_engine.dylib
else
LIB_NAME := libprism_engine.so
endif
endif

all: $(LIB_NAME)

$(LIB_NAME): $(SRCS) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(PLATFORM_FLAGS) $(INCLUDES) $(SRCS) -o $(LIB_NAME) $(STATIC_RUNTIME)

clean:
	rm -f libprism_engine.so libprism_engine.dylib prism_engine.dll *.o *.d

.PHONY: all clean
