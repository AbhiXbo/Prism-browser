# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
#
# Cross-platform CMake 3.20+ build for:
#   1. prism_engine — Native C++20 C-ABI shared library (35 modules, 64 symbols)
#   2. prismd       — Native C++20 Control Plane Daemon (zero Python runtime)

cmake_minimum_required(VERSION 3.20)

project(prismd
  VERSION 0.1.0
  DESCRIPTION "Prism Browser Native C++20 Control Plane Daemon and C-ABI Engine"
  LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
endif()

find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

# ------------------------------------------------------------------------------
# Repository paths
# ------------------------------------------------------------------------------
set(PRISM_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(PRISM_ENGINE_FFI_DIR "${PRISM_ROOT_DIR}/engine/ffi")
set(PRISM_ENGINE_OVERLAY_DIR "${PRISM_ROOT_DIR}/engine/src_overlay")
set(PRISM_ENGINE_PRISM_DIR "${PRISM_ENGINE_OVERLAY_DIR}/prism")

# ------------------------------------------------------------------------------
# Strict C++20 compiler flags across Linux, macOS, and Windows
# ------------------------------------------------------------------------------
add_library(prism_strict_warnings INTERFACE)
if(MSVC)
  target_compile_options(prism_strict_warnings INTERFACE
    /W4
    /WX
    /permissive-
    /EHsc
    /utf-8
    $<$<NOT:$<CONFIG:Debug>>:/O2>
  )
  target_compile_definitions(prism_strict_warnings INTERFACE
    _CRT_SECURE_NO_WARNINGS
  )
else()
  target_compile_options(prism_strict_warnings INTERFACE
    -Wall
    -Wextra
    -Wpedantic
    -Werror
    $<$<NOT:$<CONFIG:Debug>>:-O2>
  )
endif()

if(WIN32)
  target_compile_definitions(prism_strict_warnings INTERFACE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
  )
endif()

# ------------------------------------------------------------------------------
# Target 1: prism_engine (SHARED C-ABI library from prism_cabi.cc + 35 modules)
# ------------------------------------------------------------------------------
file(GLOB_RECURSE PRISM_ENGINE_MODULE_SOURCES CONFIGURE_DEPENDS
  "${PRISM_ENGINE_PRISM_DIR}/*.cc"
)
list(SORT PRISM_ENGINE_MODULE_SOURCES)
list(LENGTH PRISM_ENGINE_MODULE_SOURCES PRISM_ENGINE_MODULE_COUNT)

if(NOT PRISM_ENGINE_MODULE_COUNT EQUAL 35)
  message(FATAL_ERROR
    "Expected exactly 35 C++20 engine overlay modules under ${PRISM_ENGINE_PRISM_DIR}, "
    "found ${PRISM_ENGINE_MODULE_COUNT}."
  )
endif()

set(PRISM_ENGINE_SOURCES
  "${PRISM_ENGINE_FFI_DIR}/prism_cabi.cc"
  ${PRISM_ENGINE_MODULE_SOURCES}
)

add_library(prism_engine SHARED ${PRISM_ENGINE_SOURCES})

target_include_directories(prism_engine
  PUBLIC
    "${PRISM_ENGINE_FFI_DIR}"
    "${PRISM_ENGINE_OVERLAY_DIR}"
    "${PRISM_ENGINE_PRISM_DIR}"
)

target_compile_definitions(prism_engine PRIVATE PRISM_CABI_BUILDING=1)
target_link_libraries(prism_engine PRIVATE prism_strict_warnings)

set_target_properties(prism_engine PROPERTIES
  OUTPUT_NAME "prism_engine"
  POSITION_INDEPENDENT_CODE ON
  CXX_VISIBILITY_PRESET default
  WINDOWS_EXPORT_ALL_SYMBOLS OFF
)

if(APPLE)
  set_target_properties(prism_engine PROPERTIES
    MACOSX_RPATH ON
    INSTALL_NAME_DIR "@rpath"
  )
endif()

# ------------------------------------------------------------------------------
# Target 2: prismd (Native C++20 Control Plane Daemon executable)
# 1:1 parity with all daemon/src/*.cc translation units in daemon/Makefile
# ------------------------------------------------------------------------------
file(GLOB_RECURSE PRISMD_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
)
list(SORT PRISMD_SOURCES)
list(LENGTH PRISMD_SOURCES PRISMD_SOURCE_COUNT)

if(PRISMD_SOURCE_COUNT LESS 176)
  message(FATAL_ERROR
    "Expected at least 176 C++20 daemon translation units under ${CMAKE_CURRENT_SOURCE_DIR}/src, "
    "found ${PRISMD_SOURCE_COUNT}."
  )
endif()

add_executable(prismd ${PRISMD_SOURCES})

target_include_directories(prismd PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/vault"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/profiles"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/snapshots"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/network"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/anchors"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/audit"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/privacy"
)

target_link_libraries(prismd
  PRIVATE
    prism_engine
    OpenSSL::Crypto
    Threads::Threads
    prism_strict_warnings
)

if(WIN32)
  target_link_libraries(prismd PRIVATE ws2_32 crypt32)
elseif(APPLE)
  set_target_properties(prismd PROPERTIES
    BUILD_RPATH "@executable_path;@executable_path/../engine/ffi"
    INSTALL_RPATH "@executable_path;@executable_path/../engine/ffi"
  )
elseif(UNIX)
  set_target_properties(prismd PROPERTIES
    BUILD_RPATH "$ORIGIN;$ORIGIN/../engine/ffi"
    INSTALL_RPATH "$ORIGIN;$ORIGIN/../engine/ffi"
  )
endif()

# ------------------------------------------------------------------------------
# Self-test integration (CTest) & install rules
# ------------------------------------------------------------------------------
include(CTest)
if(BUILD_TESTING)
  add_test(
    NAME prismd_self_test
    COMMAND $<TARGET_FILE:prismd> --self-test
  )
endif()

include(GNUInstallDirs)
install(TARGETS prismd prism_engine
  RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
  LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
  ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)
